// P4-ENG-003, effect lanes (docs/contracts/P4-ENG-003-effect-lanes.md, D-696): automation lanes on the gain and
// frequency of a bell, the drive of a shaper and the Mix of a reverb. Row numbers are those of the contract.
//
// What a lane should give is worked out here from the parameters and the contract, never with engine code. The
// response of a bell comes from the cookbook coefficients, which the static bells are tested against.
//
// Row 6 against the base commit is a hash comparison of two render_cli binaries, outside this file.
#include "AllocCounter.h"
#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"
#include "TestUtils.h"

#include "dsp/MovingBell.h"
#include "dsp/RbjBiquad.h"
#include "engine/KickVoice.h"
#include "engine/LayerGraph.h"
#include "engine/LevelLanes.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <memory>
#include <numbers>
#include <random>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test;
using pid::BellSlot;
using pid::Fx;
using pid::LaneSlot;
using pid::Layer;
using pid::LayerSlot;
using pid::ShaperSlot;

namespace {

constexpr double kSr = 48000.0;
constexpr int kNote = 96; // 2093 Hz
const double kHz = 440.0 * std::exp2((kNote - 69) / 12.0);
constexpr std::array<RenderQuality, 4> kAll{RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference};
constexpr std::size_t kMixSlot = 8;

struct Point {
    float time, value, tension;
};
const std::vector<Point> kFive{{0.0f, 0.3f, 0.4f}, {0.2f, 0.9f, -0.4f}, {0.45f, 0.1f, 0.3f}, {0.8f, 0.7f, -0.2f}, {1.0f, 0.4f, 0.0f}};
const std::vector<Point> kHold{{0.0f, 1.0f, 0.0f}, {0.5f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}};

constexpr ParamId bellGain(std::uint32_t b) { return pid::bell(b, BellSlot::Gain); }
constexpr ParamId bellFreq(std::uint32_t b) { return pid::bell(b, BellSlot::Freq); }
constexpr ParamId drive(std::uint32_t g) { return pid::shaper(g, ShaperSlot::Drive); }
constexpr ParamId reverbMix(Fx f) { return pid::fx(f, kMixSlot); }

void setLane(ParamValues& v, std::uint32_t i, ParamId target, float depth, float ms, const std::vector<Point>& points) {
    v.set(pid::lane(i, LaneSlot::Enabled), 1.0f);
    v.set(pid::lane(i, LaneSlot::Target), static_cast<float>(target));
    v.set(pid::lane(i, LaneSlot::Depth), depth);
    v.set(pid::lane(i, LaneSlot::SyncMode), 0.0f);
    v.set(pid::lane(i, LaneSlot::LengthMs), ms);
    v.set(pid::lane(i, LaneSlot::PointCount), static_cast<float>(points.size()));
    for (std::uint32_t p = 0; p < points.size(); ++p) {
        v.set(pid::lanePoint(i, p, 0), points[p].time);
        v.set(pid::lanePoint(i, p, 1), points[p].value);
        v.set(pid::lanePoint(i, p, 2), points[p].tension);
    }
}

ParamValues lanesOff(ParamValues v) {
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) v.set(pid::lane(i, LaneSlot::Enabled), 0.0f);
    return v;
}

double laneValue(const ParamValues& v, std::uint32_t i, double seconds) {
    const double length = 0.001 * static_cast<double>(v.get(pid::lane(i, LaneSlot::LengthMs)));
    const auto n = static_cast<std::uint32_t>(v.getInt(pid::lane(i, LaneSlot::PointCount)));
    auto at = [&](std::uint32_t p, std::uint32_t field) { return static_cast<double>(v.get(pid::lanePoint(i, p, field))); };
    if (seconds < at(0, 0) * length) return at(0, 1);
    for (std::uint32_t p = 1; p < n; ++p) {
        const double a = at(p - 1, 0) * length, b = at(p, 0) * length;
        if (seconds >= b) continue;
        const double x = (seconds - a) / (b - a), k = -10.0 * at(p - 1, 2);
        const double shaped = std::abs(k) < 1e-9 ? x : (std::exp(k * x) - 1.0) / (std::exp(k) - 1.0);
        return at(p - 1, 1) + (at(p, 1) - at(p - 1, 1)) * shaped;
    }
    return at(n - 1, 1);
}

/// The value of the target at a moment, in its own unit: dB, Hz or Mix.
double expected(const ParamValues& q, ParamId target, double seconds) {
    const ParamSpec& spec = *ParamRegistry::instance().find(target);
    const bool octaves = spec.scale == ParamScale::Log;
    auto unit = [&](double x) { return octaves ? std::log2(x) : x; };
    const double lo = unit(spec.min), hi = unit(spec.max);
    double x = unit(q.get(target));
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i)
        if (q.getBool(pid::lane(i, LaneSlot::Enabled)) && q.getInt(pid::lane(i, LaneSlot::Target)) == static_cast<int>(target))
            x += static_cast<double>(q.get(pid::lane(i, LaneSlot::Depth))) * (hi - lo) * laneValue(q, i, seconds);
    x = std::clamp(x, lo, hi);
    return octaves ? std::exp2(x) : x;
}

/// One steady tone of 0.6 s on the tail, bus clipper off, nothing else on.
ParamValues carrier(float db = -20.0f) {
    ParamValues v;
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l) v.set(pid::layer(static_cast<Layer>(l), LayerSlot::Enabled), 0.0f);
    v.set(pid::fx(Fx::BusClip, pid::kFxEnabled), 0.0f);
    v.set(pid::kVoiceLengthSec, 0.6f);
    v.set(pid::layer(Layer::Tail, LayerSlot::Enabled), 1.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::Level), db);
    v.set(pid::layer(Layer::Tail, LayerSlot::Waveform), 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::KeyTrack), 1.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::PitchStart), 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpAttack), 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHold), 1000.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::LengthMode), 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::Repitch), 0.0f);
    return v;
}

void addShaper(ParamValues& v, std::uint32_t g, int position, int type = 0, float driveDb = 0.0f, float mix = 1.0f) {
    v.set(pid::shaper(g, ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(g, ShaperSlot::Route), static_cast<float>(Route::Tail));
    v.set(pid::shaper(g, ShaperSlot::Position), static_cast<float>(position));
    v.set(pid::shaper(g, ShaperSlot::Type), static_cast<float>(type));
    v.set(drive(g), driveDb);
    v.set(pid::shaper(g, ShaperSlot::Mix), mix);
}

void addBell(ParamValues& v, std::uint32_t b, int position, int type, double hz, float db, float q = 0.707f) {
    v.set(pid::bell(b, BellSlot::Enabled), 1.0f);
    v.set(pid::bell(b, BellSlot::Route), static_cast<float>(Route::Tail));
    v.set(pid::bell(b, BellSlot::Position), static_cast<float>(position));
    v.set(pid::bell(b, BellSlot::Type), static_cast<float>(type));
    v.set(bellFreq(b), static_cast<float>(hz));
    v.set(bellGain(b), db);
    v.set(pid::bell(b, BellSlot::Q), q);
}

void addReverb(ParamValues& v, Fx f, bool plate, float mix) {
    v.set(pid::fx(f, pid::kFxEnabled), 1.0f);
    v.set(pid::fx(f, pid::kFxRoute), static_cast<float>(Route::Tail));
    v.set(pid::fx(f, 2), plate ? 1.0f : 0.0f);
    v.set(pid::fx(f, 3), 1.0f);
    v.set(reverbMix(f), mix);
}

std::vector<float> render(const ParamValues& v, RenderQuality q = RenderQuality::Live, int note = kNote, double sr = kSr,
                          std::size_t block = 64) {
    return renderLive(v, q, note, 127, 150.0, sr, block);
}

/// The graph alone, `in` on the tail: without the voice's DC blocker, which does not commute with a moving Mix.
std::vector<float> throughGraph(const ParamValues& v, const std::vector<float>& in, RenderQuality quality) {
    const ParamValues q = v.quantised();
    LevelLanes lanes;
    lanes.prepare(kSr);
    lanes.start(q, 150.0);
    auto graph = std::make_unique<LayerGraph>();
    graph->prepare(kSr, 32, quality);
    graph->configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 40, &lanes);
    std::vector<float> out(in.size());
    std::array<const float*, kNumSources> src{};
    for (std::size_t i = 0; i < in.size(); i += 64) {
        src[static_cast<std::size_t>(Route::Tail)] = in.data() + i;
        graph->process(src, out.data() + i, std::min<std::size_t>(64, in.size() - i));
    }
    return out;
}

/// Level of the tone at `hz` around sample `at`, from a raised cosine window over about 2 ms.
double toneAt(const std::vector<float>& x, std::size_t at, double hz, double sr) {
    const auto half = static_cast<std::size_t>(2.0 * sr / hz);
    std::complex<double> sum{};
    for (std::size_t i = at - half; i <= at + half; ++i) {
        const double w = 0.5 + 0.5 * std::cos(std::numbers::pi * (static_cast<double>(i) - static_cast<double>(at)) / static_cast<double>(half));
        sum += w * static_cast<double>(x[i]) * std::polar(1.0, -2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr);
    }
    return std::abs(sum);
}

/// Response of a still bell at `at` Hz, in dB. `rate`: the one the bell runs at.
double responseDb(int type, double hz, double db, double q, double at, double rate) {
    using T = km::dsp::RbjType;
    constexpr std::array<T, 7> kTypes{T::Peak, T::LowCut, T::HighCut, T::LowShelf, T::HighShelf, T::Notch, T::BandPass};
    const auto c = km::dsp::rbjCoefs(kTypes[static_cast<std::size_t>(type)], rate, hz, db, q);
    const auto z = std::polar(1.0, -2.0 * std::numbers::pi * at / rate);
    return 20.0 * std::log10(std::max(1e-9, std::abs((c.b0 + z * (c.b1 + z * c.b2)) / (1.0 + z * (c.a1 + z * c.a2)))));
}

double worstDifference(const std::vector<float>& a, const std::vector<float>& b, std::size_t from = 0) {
    REQUIRE(a.size() == b.size());
    double worst = 0.0;
    for (std::size_t i = from; i < a.size(); ++i) worst = std::max(worst, std::abs(static_cast<double>(a[i]) - static_cast<double>(b[i])));
    return worst;
}

/// Largest change from one sample to the next.
double steepest(const std::vector<float>& x) {
    double worst = 0.0;
    for (std::size_t i = 1; i < x.size(); ++i) worst = std::max(worst, std::abs(static_cast<double>(x[i]) - static_cast<double>(x[i - 1])));
    return worst;
}

/// Largest distance in dB between the tone of a render with a moving bell 0 and the still response of the moment.
double bellError(const ParamValues& v, RenderQuality q, double sr, double bellRate) {
    const ParamValues used = v.quantised();
    ParamValues without = lanesOff(v);
    without.set(pid::bell(0, BellSlot::Enabled), 0.0f);
    const auto moved = render(v, q, kNote, sr), dry = render(without, q, kNote, sr);
    REQUIRE(allFinite(moved));
    const int type = used.getInt(pid::bell(0, BellSlot::Type));
    double worst = 0.0;
    std::size_t read = 0;
    for (double t = 0.02; t < 0.58; t += 0.0031) {
        const double want = responseDb(type, expected(used, bellFreq(0), t), type == 0 || type == 3 || type == 4 ? expected(used, bellGain(0), t) : 0.0,
                                       used.get(pid::bell(0, BellSlot::Q)), kHz, bellRate);
        if (want < -30.0) continue; // the middle of a notch
        const auto at = static_cast<std::size_t>(t * sr);
        worst = std::max(worst, std::abs(20.0 * std::log10(toneAt(moved, at, kHz, sr) / toneAt(dry, at, kHz, sr)) - want));
        ++read;
    }
    REQUIRE(read > 60);
    return worst;
}

/// A kick with a moving lane on every kind of target, alone and inside a run of shapers, on a layer and on the bus.
ParamValues busyKick() {
    ParamValues v;
    v.set(pid::kVoiceLengthSec, 0.5f);
    addShaper(v, 0, 1, 1, 9.0f);
    addBell(v, 0, 2, 0, 400.0, 3.0f, 2.0f);
    addShaper(v, 1, 3, 0, 3.0f, 0.7f);
    addBell(v, 1, 5, 3, 120.0, 2.0f);
    addReverb(v, Fx::ReverbA, false, 0.2f);
    addReverb(v, Fx::ReverbB, true, 0.1f);
    v.set(pid::fx(Fx::ReverbB, pid::kFxRoute), static_cast<float>(Route::Bus));
    setLane(v, 0, bellGain(0), 0.15f, 333.0f, kFive);
    setLane(v, 1, bellFreq(0), 0.2f, 210.0f, kFive);
    setLane(v, 2, drive(0), 0.2f, 171.0f, kFive);
    setLane(v, 3, drive(1), 0.1f, 290.0f, kFive);
    setLane(v, 4, bellFreq(1), -0.1f, 90.0f, kFive);
    setLane(v, 5, reverbMix(Fx::ReverbA), 0.5f, 250.0f, kFive);
    setLane(v, 6, reverbMix(Fx::ReverbB), 0.3f, 400.0f, kFive);
    setLane(v, 7, bellGain(1), -0.1f, 400.0f, kFive);
    return v;
}

} // namespace

// ------------------------------------------------------------------------------------- rows 1 to 3: bells

namespace {

using Type = km::dsp::RbjType;
constexpr std::array<Type, 7> kBellTypes{Type::Peak, Type::LowShelf, Type::HighShelf, Type::LowCut, Type::HighCut, Type::Notch, Type::BandPass};

/// A path of the bell over n base-rate samples: frequency in octaves, gain in dB.
struct Way {
    std::vector<float> octaves, db;
    std::vector<float> through(Type type, double q, std::vector<float> x, std::size_t factor = 1, std::size_t block = 32) const {
        km::dsp::MovingBell bell;
        bell.start(kSr * static_cast<double>(factor), type, q);
        for (std::size_t i = 0; i < octaves.size(); i += block)
            bell.process(x.data() + i * factor, octaves.data() + i, db.data() + i, std::min(block, octaves.size() - i), factor);
        return x;
    }
};
Way hold(std::size_t n, double hz, double db) {
    return {std::vector<float>(n, static_cast<float>(std::log2(hz))), std::vector<float>(n, static_cast<float>(db))};
}

} // namespace

TEST_CASE("a moving bell that holds still is the cookbook's bell", "[p4-eng-003][lanes][effect-lanes][moving-bell]") {
    for (const std::size_t factor : {std::size_t{1}, std::size_t{8}})
        for (const Type type : kBellTypes)
            for (const double hz : {20.0, 700.0, 15000.0, 20000.0})
                for (const double q : {0.1, 0.707, 40.0})
                    for (const double db : {-30.0, 13.0}) {
                        constexpr std::size_t n = 1024;
                        std::vector<float> x(n * factor, 0.0f);
                        x[0] = 1.0f;
                        const auto got = hold(n, hz, db).through(type, q, x, factor);
                        // The frequency the bell was given: octaves in a float.
                        const double given = std::exp2(static_cast<double>(static_cast<float>(std::log2(hz))));
                        const auto c = km::dsp::rbjCoefs(type, kSr * static_cast<double>(factor), given, db, q);
                        double s1 = 0.0, s2 = 0.0, worst = 0.0;
                        for (std::size_t i = 0; i < x.size(); ++i) {
                            const double in = i == 0 ? 1.0 : 0.0, y = c.b0 * in + s1;
                            s1 = c.b1 * in - c.a1 * y + s2;
                            s2 = c.b2 * in - c.a2 * y;
                            worst = std::max(worst, std::abs(y - static_cast<double>(got[i])));
                        }
                        INFO("type " << static_cast<int>(type) << ", " << hz << " Hz, Q " << q << ", " << db << " dB, rate x " << factor);
                        CHECK(worst < 2e-5);
                    }
}

TEST_CASE("a moving bell stays under its bound for the worst input", "[p4-eng-003][lanes][effect-lanes][moving-bell]") {
    // The peak for the worst input bounded by 1 is the sum over k of |response at m to an impulse at k|. The ways: the
    // worst found by the search behind peakGrowth(), and random ones with jumps.
    struct Case {
        std::size_t type;
        double q, hzA, hzB, dbA, dbB;
        std::size_t over;        ///< samples from A to B
        std::uint32_t lanes = 0; ///< more than 0: four jumps back and forth for each, on consecutive samples
    };
    std::vector<Case> cases{{0, 0.1, 12000, 12000, -30, -6, 1}, {0, 0.1, 12000, 12000, -6, -30, 1}, {0, 0.1, 20000, 1250, 0, 0, 1},
                            {0, 40.0, 6000, 6000, -30, -6, 1},  {0, 40.0, 6000, 6000, -6, -30, 1}, {1, 0.36, 20000, 78, 0, 0, 1},
                            {1, 0.6, 1250, 20000, -30, 30, 1},  {2, 0.37, 78, 20000, 0, 0, 1},     {3, 0.1, 20000, 78, 0, 0, 1},
                            {4, 1.4, 20000, 1250, 0, 0, 1},     {5, 0.1, 20000, 78, 0, 0, 1},      {6, 0.1, 20000, 78, 0, 0, 1}};
    // The worst of the zigzags, 48 kHz here.
    for (const std::uint32_t lanes : {1u, 2u, 4u, 8u})
        for (const Case& c : std::vector<Case>{{0, 0.11, 20000, 339, 30, 30, 1}, {1, 0.39, 20000, 77, -30, -30, 1}, {2, 0.36, 20000, 34, 30, 30, 1},
                                               {3, 0.1, 20000, 20, 0, 0, 1}, {4, 1.26, 20000, 2945, 0, 0, 1}, {5, 0.2, 20000, 48, 0, 0, 1},
                                               {6, 0.82, 20000, 4608, 0, 0, 1}, {6, 0.17, 20000, 20, 0, 0, 1}}) {
            cases.push_back(c);
            cases.back().lanes = lanes;
        }
    std::mt19937 rng(0xBE11);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    for (std::size_t i = 0; i < 70; ++i) {
        const bool gain = i % 7 < 3;
        cases.push_back({i % 7, 0.1 * std::pow(400.0, unit(rng)), 300.0 * std::pow(66.0, unit(rng)), 300.0 * std::pow(66.0, unit(rng)),
                         gain ? 60.0 * unit(rng) - 30.0 : 0.0, gain ? 60.0 * unit(rng) - 30.0 : 0.0,
                         1 + static_cast<std::size_t>(300.0 * unit(rng) * unit(rng))});
    }
    double closest = 0.0, most = 0.0;
    for (const Case& c : cases) {
        constexpr std::size_t n = 900, kJump = 700;
        Way way = hold(n, c.hzA, c.dbA);
        const double a = std::log2(c.hzA), b = std::log2(c.hzB);
        for (std::size_t i = kJump; i < n; ++i) {
            const double p = c.lanes > 0 ? (i - kJump < 4 * c.lanes && (i - kJump) % 2 == 0 ? 1.0 : 0.0)
                                       : std::min(1.0, static_cast<double>(i - kJump + 1) / static_cast<double>(c.over));
            way.octaves[i] = static_cast<float>(a + p * (b - a));
            way.db[i] = static_cast<float>(c.dbA + p * (c.dbB - c.dbA));
        }
        const Type type = kBellTypes[c.type];
        std::vector<double> sum(n, 0.0);
        for (std::size_t k = 0; k < n; ++k) {
            std::vector<float> x(n, 0.0f);
            x[k] = 1.0f;
            const auto y = way.through(type, c.q, x);
            for (std::size_t i = 0; i < n; ++i) sum[i] += std::abs(static_cast<double>(y[i]));
        }
        double still = 1.0;
        for (const double hz : {c.hzA, c.hzB})
            for (const double db : {c.dbA, c.dbB}) {
                std::vector<float> x(48000, 0.0f);
                x[0] = 1.0f;
                double l1 = 0.0;
                for (const float y : hold(x.size(), hz, db).through(type, c.q, x)) l1 += std::abs(static_cast<double>(y));
                still = std::max(still, l1);
            }
        const double growth = *std::max_element(sum.begin(), sum.end()) / still;
        const double bound = km::dsp::MovingBell::peakGrowth(type, std::abs(b - a), std::abs(c.dbB - c.dbA), std::max(1u, c.lanes));
        INFO("type " << c.type << ", Q " << c.q << ", " << c.hzA << " to " << c.hzB << " Hz, " << c.dbA << " to " << c.dbB << " dB in "
                     << c.over << ", zigzag of " << c.lanes << " lanes" << ": " << growth << " times the still bell, bound " << bound);
        CHECK(growth < bound);
        closest = std::max(closest, growth / bound);
        most = std::max(most, growth);
    }
    INFO("largest growth " << most << ", closest to its bound " << closest);
    CHECK(most > 2.0);    // the cases do test something
    CHECK(closest > 0.5); // and the bound is not idle
}

TEST_CASE("lanes that jump back and forth on one bell stay under its bound", "[p4-eng-003][lanes][effect-lanes]") {
    // Every lane adds four jumps, on consecutive samples: the worst rhythm of the search behind peakGrowth(). The peak
    // for the worst input bounded by 1, through the graph, against the bound its level walk uses.
    struct Case {
        int type; ///< of the parameter: peak, low cut, high cut, low shelf, high shelf, notch, band-pass
        float q, db;
        double low;
    };
    const std::vector<Case> cases{{0, 0.11f, 30.0f, 339.0},  {1, 0.1f, 0.0f, 20.0},    {1, 0.19f, 0.0f, 76.0}, {2, 1.26f, 0.0f, 2945.0},
                                  {3, 0.39f, -30.0f, 77.0}, {4, 0.36f, 30.0f, 34.0}, {5, 0.61f, 0.0f, 535.0}, {6, 0.82f, 0.0f, 4608.0},
                                  {6, 0.17f, 0.0f, 20.0},   {6, 0.63f, 0.0f, 339.0}};
    constexpr std::size_t n = 400, kFrom = 300;
    constexpr double sr = 44100.0; // the lowest rate has the largest growth
    auto graph = std::make_unique<LayerGraph>();
    graph->prepare(sr, 32, RenderQuality::Live);
    double closest = 0.0;
    for (const Case& c : cases)
        for (const std::uint32_t count : {1u, 2u, 4u, 8u}) {
            ParamValues v = carrier();
            addBell(v, 0, 0, c.type, 20000.0, c.db, c.q);
            const auto depth = static_cast<float>(std::log2(c.low / 20000.0) / std::log2(1000.0));
            for (std::uint32_t i = 0; i < count; ++i) {
                std::vector<Point> jumps;
                for (std::uint32_t p = 0; p < 5; ++p)
                    jumps.push_back({0.001f * static_cast<float>(kFrom + 4 * i + p), p % 2 == 1 ? 1.0f : 0.0f, 0.0f});
                setLane(v, i, bellFreq(0), depth, static_cast<float>(1.0e6 / sr), jumps); // 1000 samples
            }
            v = v.quantised();
            const GraphDesc d = describeGraph(v, CurveSet{});
            const auto& chain = d.blocks[static_cast<std::size_t>(Route::Tail)];
            REQUIRE(chain[0].kind == BlockKind::EqBell);
            LevelLanes lanes;
            lanes.prepare(sr);
            std::vector<double> sum(n, 0.0);
            std::vector<float> x(n), y(n);
            for (std::size_t k = 0; k < n; ++k) {
                std::fill(x.begin(), x.end(), 0.0f);
                x[k] = 1.0f;
                lanes.start(v, 150.0);
                graph->configure(v, CurveSet{}, d, 40, &lanes);
                graph->processChain(Route::Tail, x.data(), y.data(), n);
                for (std::size_t i = 0; i < n; ++i) sum[i] += std::abs(static_cast<double>(y[i]));
            }
            const double peak = *std::max_element(sum.begin(), sum.end()), bound = static_cast<double>(chain[0].bound);
            INFO("type " << c.type << ", Q " << c.q << ", down to " << c.low << " Hz, " << count << " lanes: " << peak << ", bound " << bound);
            CHECK(peak <= bound);
            closest = std::max(closest, peak / bound);
        }
    CHECK(closest > 0.6); // the bound is not idle
}

TEST_CASE("a bell that had a lane lets its chain rest in the next note without one", "[p4-eng-003][lanes][effect-lanes]") {
    for (const bool insideRun : {false, true}) {
        ParamValues still = carrier();
        addBell(still, 0, 1, 0, 1000.0, 0.0f, 2.0f);
        still.set(bellGain(0), 6.0f);
        if (insideRun) {
            addShaper(still, 0, 0);
            addShaper(still, 1, 2);
        }
        ParamValues moving = still;
        setLane(moving, 0, bellGain(0), 0.25f, 500.0f, kFive);
        std::array<std::uint64_t, 2> skipped{};
        for (const bool before : {false, true}) {
            auto graph = std::make_unique<LayerGraph>();
            graph->prepare(kSr, 32, RenderQuality::Live);
            LevelLanes lanes;
            lanes.prepare(kSr);
            std::vector<float> x(3200), y(3200);
            std::array<const float*, kNumSources> src{};
            src[static_cast<std::size_t>(Route::Tail)] = x.data();
            std::mt19937 rng(5);
            for (float& s : x) s = std::uniform_real_distribution<float>(-0.5f, 0.5f)(rng);
            const ParamValues first = (before ? moving : still).quantised(), second = still.quantised();
            lanes.start(first, 150.0);
            graph->configure(first, CurveSet{}, describeGraph(first, CurveSet{}), 40, &lanes);
            graph->process(src, y.data(), y.size());
            const std::uint64_t until = graph->restSkippedSamples();
            lanes.start(second, 150.0);
            graph->configure(second, CurveSet{}, describeGraph(second, CurveSet{}), 40, &lanes);
            std::fill(x.begin(), x.end(), 0.0f);
            for (int i = 0; i < 30; ++i) graph->process(src, y.data(), y.size());
            skipped[before ? 1 : 0] = graph->restSkippedSamples() - until;
        }
        INFO((insideRun ? "between two shapers" : "at the base rate"));
        CHECK(skipped[0] > 1000);
        CHECK(skipped[1] == skipped[0]);
    }
}

TEST_CASE("a moving bell gives the same bits for every block split and comes to rest", "[p4-eng-003][lanes][effect-lanes][moving-bell]") {
    for (const Type type : kBellTypes) {
        constexpr std::size_t n = 960, factor = 4;
        Way way = hold(n, 1000.0, 0.0);
        for (std::size_t i = 100; i < n; ++i) {
            const double t = static_cast<double>(std::min<std::size_t>(i, 700));
            way.octaves[i] = static_cast<float>(10.0 + 2.0 * std::sin(0.02 * t));
            way.db[i] = static_cast<float>(24.0 * std::sin(0.05 * t));
        }
        const auto x = sine(997.0, kSr * 4.0, n * factor);
        const auto whole = way.through(type, 3.0, x, factor);
        for (const std::size_t block : {1u, 7u, 31u}) CHECK(firstDifference(way.through(type, 3.0, x, factor, block), whole) == -1);
        km::dsp::MovingBell bell;
        bell.start(kSr, type, 3.0);
        std::vector<float> y(32, 1.0f);
        bell.process(y.data(), way.octaves.data(), way.db.data(), 32, 1);
        CHECK_FALSE(bell.atRest());
        for (int i = 0; i < 3000 && !bell.atRest(); ++i) {
            std::fill(y.begin(), y.end(), 0.0f);
            bell.process(y.data(), way.octaves.data(), way.db.data(), 32, 1);
        }
        CHECK(bell.atRest());
    }
}

TEST_CASE("a moving bell at a higher rate joins its values by lines", "[p4-eng-003][lanes][effect-lanes][moving-bell]") {
    // Against the same bell given a value for every sample. A staircase of base-rate values is far more off.
    constexpr std::size_t n = 960, factor = 4;
    for (const Type type : {Type::Peak, Type::LowShelf, Type::HighCut}) {
        Way coarse = hold(n, 800.0, 0.0), fine = hold(n * factor, 800.0, 0.0), stairs = fine;
        for (std::size_t i = 0; i < n; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(n);
            coarse.db[i] = static_cast<float>(12.0 * std::sin(12.0 * t));
            coarse.octaves[i] = static_cast<float>(9.6 + 1.5 * std::sin(9.0 * t));
        }
        for (std::size_t i = 0; i < n * factor; ++i) {
            const std::size_t to = i / factor, from = to == 0 ? 0 : to - 1;
            const float x = static_cast<float>(i % factor) / static_cast<float>(factor);
            fine.db[i] = coarse.db[from] + x * (coarse.db[to] - coarse.db[from]);
            fine.octaves[i] = coarse.octaves[from] + x * (coarse.octaves[to] - coarse.octaves[from]);
            stairs.db[i] = coarse.db[from];
            stairs.octaves[i] = coarse.octaves[from];
        }
        const auto x = sine(900.0, kSr * 4.0, n * factor);
        const auto got = coarse.through(type, 2.0, x, factor);
        const auto off = [&](const Way& way) {
            km::dsp::MovingBell bell;
            bell.start(kSr * 4.0, type, 2.0);
            auto y = x;
            for (std::size_t i = 0; i < y.size(); i += 32) bell.process(y.data() + i, way.octaves.data() + i, way.db.data() + i, 32, 1);
            return worstDifference(got, y);
        };
        const double lines = off(fine), steps = off(stairs);
        INFO("type " << static_cast<int>(type) << ": " << lines << " off, a staircase " << steps);
        CHECK(lines < 0.1 * steps);
    }
}

TEST_CASE("a peak whose gain falls at once is not loud for a moment", "[p4-eng-003][lanes][effect-lanes][moving-bell]") {
    // From +30 to -30 dB between two samples: what the band still rings with must not come out at the old gain. Only the
    // next sample is judged: a narrow band goes on ringing, and may, from the filter's other state.
    for (const double q : {0.1, 1.0, 8.0}) {
        constexpr std::size_t n = 9600, kJump = 4812; // at a crest of the tone
        Way way = hold(n, 1000.0, 30.0);
        std::fill(way.db.begin() + kJump, way.db.end(), -30.0f);
        const auto y = way.through(Type::Peak, q, sine(1000.0, kSr, n));
        double before = 0.0;
        for (std::size_t i = kJump - 480; i < kJump; ++i) before = std::max(before, std::abs(static_cast<double>(y[i])));
        const double after = std::abs(static_cast<double>(y[kJump]));
        INFO("Q " << q << ": " << before << " before, " << after << " after");
        CHECK(after < 0.1 * before);
    }
}

TEST_CASE("a lane on a bell's gain follows its breakpoints", "[p4-eng-003][lanes][effect-lanes]") {
    for (const RenderQuality q : kAll)
        for (const int type : {0, 3, 4}) {
            ParamValues v = carrier();
            addBell(v, 0, 0, type, type == 0 ? kHz : type == 3 ? 12000.0 : 300.0, -3.0f);
            setLane(v, 0, bellGain(0), 0.25f, 500.0f, kFive);
            INFO("type " << type << " at " << qualityName(q));
            CHECK(bellError(v, q, kSr, kSr) < 0.1);
        }
}

TEST_CASE("a lane on a bell between two shapers follows its breakpoints", "[p4-eng-003][lanes][effect-lanes]") {
    for (const RenderQuality q : kAll)
        for (const int type : {0, 3, 4}) {
            ParamValues v = carrier(-30.0f);
            addShaper(v, 0, 0);
            addBell(v, 0, 1, type, type == 0 ? kHz : type == 3 ? 12000.0 : 300.0, -3.0f);
            addShaper(v, 1, 2);
            setLane(v, 0, bellGain(0), 0.25f, 500.0f, kFive);
            INFO("type " << type << " at " << qualityName(q));
            CHECK(bellError(v, q, kSr, 4.0 * kSr) < 0.1);
        }
}

TEST_CASE("a lane on a bell is right at every rate and adds no step", "[p4-eng-003][lanes][effect-lanes]") {
    for (const double sr : {44100.0, 88200.0, 192000.0}) {
        ParamValues v = carrier();
        addBell(v, 0, 0, 0, kHz, 0.0f);
        setLane(v, 0, bellGain(0), -0.3f, 500.0f, kFive);
        INFO(sr << " Hz");
        CHECK(bellError(v, RenderQuality::Live, sr, sr) < 0.1);
    }
    ParamValues v = carrier();
    addBell(v, 0, 0, 0, kHz, 0.0f);
    setLane(v, 0, bellGain(0), -0.4f, 60.0f, kFive);
    const auto moved = render(v), still = render(lanesOff(v));
    double before = 0.0, step = 0.0;
    bool had = false;
    for (std::size_t i = 100; i < 28000; ++i) {
        const bool loud = std::abs(still[i]) > 0.5f * peakAbs(still);
        const double gain = loud ? static_cast<double>(moved[i]) / static_cast<double>(still[i]) : 0.0;
        if (loud && had) step = std::max(step, std::abs(gain - before));
        before = gain;
        had = loud;
    }
    INFO("largest step of the gain " << step);
    CHECK(step < 0.01);
}

TEST_CASE("the knock: a band falls by 24 dB from 5 to 40 ms and comes back", "[p4-eng-003][lanes][effect-lanes]") {
    ParamValues v = carrier();
    addBell(v, 0, 0, 0, kHz, 0.0f);
    setLane(v, 0, bellGain(0), -0.4f, 100.0f, {{0.05f, 0.0f, 0.0f}, {0.05f, 1.0f, 0.0f}, {0.4f, 1.0f, 0.0f}, {0.4f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}});
    const auto moved = render(v), still = render(lanesOff(v));
    auto db = [&](double ms) {
        const auto at = static_cast<std::size_t>(ms * 48.0);
        return 20.0 * std::log10(toneAt(moved, at, kHz, kSr) / toneAt(still, at, kHz, kSr));
    };
    CHECK(std::abs(db(20.0) + 24.0) < 0.2);
    CHECK(std::abs(db(60.0)) < 0.1);
    double down = 0.0, up = 0.0;
    for (double ms = 2.0; ms < 60.0; ms += 0.05) {
        if (down <= 0.0 && db(ms) < -6.0) down = ms;
        if (down > 0.0 && ms > 20.0 && up <= 0.0 && db(ms) > -6.0) up = ms;
    }
    INFO("falls at " << down << " ms, comes back at " << up << " ms");
    CHECK(std::abs(down - 5.0) < 1.0);
    CHECK(std::abs(up - 40.0) < 1.0);
}

TEST_CASE("a lane on a bell's frequency gives the still response of every moment, all types", "[p4-eng-003][lanes][effect-lanes]") {
    for (int type = 0; type < 7; ++type)
        for (const bool inside : {false, true}) {
            ParamValues v = carrier(-30.0f);
            addBell(v, 0, 1, type, 1100.0, 9.0f);
            if (inside) {
                addShaper(v, 0, 0);
                addShaper(v, 1, 2);
            }
            setLane(v, 0, bellFreq(0), 0.2f, 600.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 0.5f, 0.0f}, {1.0f, 1.0f, 0.0f}}); // two octaves up
            INFO("type " << type << (inside ? " between shapers" : " alone"));
            CHECK(bellError(v, RenderQuality::Live, kSr, inside ? 4.0 * kSr : kSr) < 0.2);
        }
}

TEST_CASE("a bell that glides from 200 to 900 Hz in 50 ms adds no step", "[p4-eng-003][lanes][effect-lanes]") {
    for (const int type : {0, 2, 6}) {
        ParamValues v = carrier();
        addBell(v, 0, 0, type, 200.0, 12.0f, 2.0f);
        setLane(v, 0, bellFreq(0), 0.2177f, 50.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 0.5f, 0.0f}, {1.0f, 1.0f, 0.0f}});
        const auto moved = render(v, RenderQuality::Live, 57);
        double still = 0.0;
        for (const double hz : {200.0, 220.0, 300.0, 500.0, 900.0}) {
            ParamValues w = lanesOff(v);
            w.set(bellFreq(0), static_cast<float>(hz));
            still = std::max(still, steepest(render(w, RenderQuality::Live, 57)));
        }
        INFO("type " << type << ": " << steepest(moved) << " moving, at most " << still << " still");
        CHECK(steepest(moved) < still + 0.02);
        CHECK(worstDifference(moved, render(lanesOff(v), RenderQuality::Live, 57), 4800) > 0.01); // it did move
    }
}

// ------------------------------------------------------------------------------------- row 4: drive

TEST_CASE("a small signal follows a lane on the drive", "[p4-eng-003][lanes][effect-lanes]") {
    for (const RenderQuality q : kAll) {
        ParamValues v = carrier(-55.0f);
        addShaper(v, 0, 0, 0, 0.0f);
        setLane(v, 0, drive(0), 0.8f, 500.0f, kFive); // up to 35 dB: 0.1 of full scale, the hard clip stays linear
        const ParamValues used = v.quantised();
        const auto moved = render(v, q), still = render(lanesOff(v), q);
        double worst = 0.0;
        for (double t = 0.02; t < 0.58; t += 0.0031) {
            const auto at = static_cast<std::size_t>(t * kSr);
            const double db = 20.0 * std::log10(toneAt(moved, at, kHz, kSr) / toneAt(still, at, kHz, kSr));
            worst = std::max(worst, std::abs(db - expected(used, drive(0), t)));
        }
        INFO(qualityName(q) << ": " << worst << " dB off");
        CHECK(worst < 0.1);
    }
}

TEST_CASE("a drive that a lane holds is that drive, for every shaper", "[p4-eng-003][lanes][effect-lanes]") {
    for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference})
        for (int type = 0; type < 11; ++type)
            for (const bool set : {false, true}) {
                ParamValues v = carrier(-6.0f);
                addShaper(v, 0, 0, type, 6.0f, 0.8f);
                v.set(pid::shaper(0, ShaperSlot::Passes), 2.0f);
                if (set) {
                    v.set(pid::shaper(0, ShaperSlot::Shape), 0.8f);
                    v.set(pid::shaper(0, ShaperSlot::Bias), 0.4f);
                }
                ParamValues still = v;
                still.set(drive(0), 18.0f);
                INFO("type " << type << (set ? " with Bias and Character" : "") << " at " << qualityName(q));
                const auto want = render(still, q, 45);
                setLane(v, 0, drive(0), 0.25f, 200.0f, kHold);
                CHECK(worstDifference(render(v, q, 45), want) < 1e-5);
                // Arrived there: only what the filters remember of the way is left.
                setLane(v, 0, drive(0), 0.25f, 100.0f, {{0.0f, 1.0f, 0.0f}, {0.5f, 0.6f, 0.0f}, {1.0f, 1.0f, 0.0f}});
                CHECK(worstDifference(render(v, q, 45), want, 24000) < 1e-4);
            }
}

namespace {

/// The loudest thing under 20 kHz beside the tone and its harmonics: aliasing. The guard around them takes in the sides
/// that a slow lane gives them.
struct Loudest {
    double db = -200.0, hz = 0.0;
};
Loudest aliasing(const std::vector<float>& x) {
    constexpr std::size_t n = 16384;
    std::vector<std::complex<double>> a(n);
    double weight = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double t = 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n);
        const double w = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2.0 * t) - 0.01168 * std::cos(3.0 * t);
        weight += w;
        a[i] = w * static_cast<double>(x[6000 + i]);
    }
    fftInPlace(a);
    Loudest worst;
    for (std::size_t k = 60; k < n / 2; ++k) {
        const double hz = static_cast<double>(k) * kSr / static_cast<double>(n);
        if (hz > 20000.0) break;
        if (std::abs(hz - kHz * std::round(hz / kHz)) < 120.0) continue;
        const double db = 20.0 * std::log10(2.0 * std::abs(a[k]) / weight + 1e-12);
        if (db > worst.db) worst = {db, hz};
    }
    return worst;
}

} // namespace

TEST_CASE("a lane on the drive aliases no more than its limits", "[p4-eng-003][lanes][effect-lanes]") {
    for (const float base : {0.0f, 30.0f}) // up to 18 and to 48 dB
        for (const auto& [q, limit] : {std::pair{RenderQuality::Live, -60.0}, std::pair{RenderQuality::Reference, -80.0}})
            for (int type = 0; type < 11; ++type) {
                if (type == 10) continue; // the bitcrusher's steps are its sound (D-190)
                ParamValues v = carrier(0.0f);
                addShaper(v, 0, 0, type, base);
                ParamValues top = v;
                top.set(drive(0), base + 18.0f);
                setLane(v, 0, drive(0), 0.375f, 600.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 0.5f, 0.0f}, {1.0f, 1.0f, 0.0f}});
                const Loudest moving = aliasing(render(v, q)), held = aliasing(render(top, q));
                INFO("type " << type << " from " << base << " dB at " << qualityName(q) << ": " << moving.db << " dBFS at " << moving.hz
                             << " Hz, held at the top " << held.db);
                CHECK(moving.db < limit);
            }
}

// ------------------------------------------------------------------------------------- row 5: reverb Mix

TEST_CASE("a lane on the Mix of a reverb blends dry and wet", "[p4-eng-003][lanes][effect-lanes]") {
    for (const Fx f : {Fx::ReverbA, Fx::ReverbB})
        for (const bool plate : {false, true})
            for (const float base : {0.0f, 0.3f}) {
                ParamValues v = carrier();
                addReverb(v, f, plate, base);
                ParamValues dry = v, wet = v;
                dry.set(reverbMix(f), 0.0f);
                wet.set(reverbMix(f), 1.0f);
                setLane(v, 0, reverbMix(f), 0.6f, 500.0f, kFive);
                const ParamValues used = v.quantised();
                const auto in = sine(110.0, kSr, 28800, 0.5);
                const auto x = throughGraph(v, in, RenderQuality::Live), d = throughGraph(dry, in, RenderQuality::Live),
                           w = throughGraph(wet, in, RenderQuality::Live);
                double worst = 0.0;
                for (std::size_t i = 0; i < x.size(); ++i) {
                    const double m = expected(used, reverbMix(f), static_cast<double>(i) / kSr);
                    worst = std::max(worst, std::abs(static_cast<double>(x[i]) - ((1.0 - m) * static_cast<double>(d[i]) + m * static_cast<double>(w[i]))));
                }
                INFO((plate ? "plate" : "FDN") << ", Mix " << base << ": " << worst);
                CHECK(worst < 1e-5);
            }
}

TEST_CASE("lanes behind a run of shapers count its latency", "[p4-eng-003][lanes][effect-lanes]") {
    // A bell and a reverb at the base rate, behind a shaper: their lanes start when the note's first sample arrives.
    std::vector<float> x(9600);
    std::mt19937 rng(77);
    for (float& s : x) s = std::uniform_real_distribution<float>(-0.01f, 0.01f)(rng);
    const std::vector<Point> jumps{{0.0f, 0.0f, 0.0f}, {0.3f, 1.0f, 0.0f}, {0.3005f, 0.0f, 0.0f}, {0.7f, 0.6f, 0.0f}, {1.0f, 0.2f, 0.0f}};
    ParamValues shaped = carrier();
    addShaper(shaped, 0, 0);
    const auto behind = throughGraph(shaped, x, RenderQuality::Live);
    auto graph = std::make_unique<LayerGraph>();
    graph->prepare(kSr, 32, RenderQuality::Live);
    const ParamValues sq = shaped.quantised();
    graph->configure(sq, CurveSet{}, describeGraph(sq, CurveSet{}), 40);
    const double latency = graph->latency();
    REQUIRE(latency > 2.0);
    auto valuesOf = [&](const ParamValues& v, ParamId target) {
        LevelLanes lanes;
        lanes.prepare(kSr);
        lanes.start(v.quantised(), 150.0);
        REQUIRE(lanes.use(target, latency));
        std::vector<float> values(x.size());
        for (std::size_t i = 0; i < x.size(); i += 32) lanes.values(target, values.data() + i, 32);
        return values;
    };
    {
        ParamValues v = shaped;
        addBell(v, 0, 1, 0, 1000.0, 0.0f, 1.0f);
        setLane(v, 0, bellGain(0), 0.3f, 100.0f, jumps);
        Way way = hold(x.size(), static_cast<double>(v.quantised().get(bellFreq(0))), 0.0);
        way.db = valuesOf(v, bellGain(0));
        CHECK(worstDifference(throughGraph(v, x, RenderQuality::Live), way.through(Type::Peak, static_cast<double>(v.quantised().get(pid::bell(0, BellSlot::Q))), behind)) < 1e-7);
    }
    for (const Fx f : {Fx::ReverbA, Fx::ReverbB}) {
        ParamValues v = shaped, wet = shaped;
        addReverb(v, f, false, 0.0f);
        addReverb(wet, f, false, 1.0f);
        setLane(v, 0, reverbMix(f), 0.9f, 100.0f, jumps);
        const auto mix = valuesOf(v, reverbMix(f));
        auto want = throughGraph(wet, x, RenderQuality::Live);
        for (std::size_t i = 0; i < x.size(); ++i) want[i] = (1.0f - mix[i]) * behind[i] + mix[i] * want[i];
        CHECK(worstDifference(throughGraph(v, x, RenderQuality::Live), want) < 1e-7);
    }
}

TEST_CASE("a shaper after a lane on its drive is the one without a lane", "[p4-eng-003][lanes][effect-lanes]") {
    // The shaper runs at the highest drive all the note and its input is turned down: at rest under that top it has to be
    // the lower drive, for the folders too, whose drive is bent.
    for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference})
        for (int type = 0; type < 11; ++type) {
            ParamValues v = carrier(-6.0f);
            addShaper(v, 0, 0, type, 10.0f);
            const auto want = render(v, q, 45);
            setLane(v, 0, drive(0), 0.25f, 100.0f, {{0.0f, 0.0f, 0.0f}, {0.4f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}});
            INFO("type " << type << " at " << qualityName(q));
            CHECK(worstDifference(render(v, q, 45), want, 24000) < 1e-5);
        }
}

// ------------------------------------------------------------------------------------- row 7: what does nothing

TEST_CASE("effect lanes without a sounding target change no bit", "[p4-eng-003][lanes][effect-lanes]") {
    ParamValues v = carrier();
    addBell(v, 0, 0, 5, 700.0, 6.0f);  // a notch has no gain
    addBell(v, 1, 1, 0, 700.0, 6.0f);  // on a layer that is off
    v.set(pid::bell(1, BellSlot::Route), static_cast<float>(Route::Punch));
    addShaper(v, 0, 2, 1, 6.0f, 0.0f); // Mix 0
    addShaper(v, 1, 3, 1, 6.0f);
    addReverb(v, Fx::ReverbA, false, 0.4f);
    setLane(v, 0, bellGain(0), 0.5f, 400.0f, kFive);
    setLane(v, 1, bellGain(1), 0.5f, 400.0f, kFive);
    setLane(v, 2, bellFreq(7), 0.5f, 400.0f, kFive); // off
    setLane(v, 3, drive(0), 0.5f, 400.0f, kFive);
    setLane(v, 4, drive(3), 0.5f, 400.0f, kFive); // off
    setLane(v, 5, reverbMix(Fx::ReverbB), 0.5f, 400.0f, kFive); // off
    setLane(v, 6, drive(1), 0.0f, 400.0f, kFive); // never leaves the base value
    setLane(v, 7, bellFreq(0), 1.0f, 400.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.3f}, {1.0f, 0.0f, 0.0f}});
    ParamValues w = v;
    setLane(w, 0, reverbMix(Fx::ReverbA), 0.0f, 400.0f, kFive);
    setLane(w, 1, bellFreq(0), 0.0f, 400.0f, kFive);
    for (const RenderQuality q : kAll) {
        INFO(qualityName(q));
        const auto still = render(lanesOff(v), q);
        CHECK(sameBytes(render(v, q), still));
        CHECK(sameBytes(render(w, q), still));
    }
}

TEST_CASE("a gain lane on a cut and a lane on a layer that is off change no bit and no length", "[p4-eng-003][lanes][effect-lanes]") {
    std::mt19937 rng(0x0FF);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    constexpr std::array<int, 4> kNoGain{1, 2, 5, 6}; // low cut, high cut, notch, band-pass
    const auto play = [](const ParamValues& v, int note) {
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(kSr, 64, RenderQuality::Live);
        voice->setParams(v);
        voice->setTempo(150.0);
        voice->noteOn(note, 127);
        std::vector<float> x;
        while (voice->isActive() && x.size() < 192000) {
            x.resize(x.size() + 64);
            voice->processTimbre(x.data() + x.size() - 64, 64);
        }
        return x;
    };
    for (const bool layerOff : {false, true})
        for (int round = 0; round < 40; ++round) {
            ParamValues v;
            v.set(pid::kVoiceLengthSec, 0.2f + 0.3f * unit(rng));
            const Route route = layerOff ? Route::Tail : static_cast<Route>(static_cast<int>(6.99f * unit(rng)));
            addShaper(v, 0, 3);
            v.set(pid::shaper(0, ShaperSlot::Route), static_cast<float>(route));
            for (std::uint32_t b = 0; b < 4; ++b) {
                const int type = layerOff && b < 2 ? 0 : kNoGain[static_cast<std::size_t>(3.99f * unit(rng))];
                addBell(v, b, static_cast<int>(7.99f * unit(rng)), type, 20.0 * std::pow(1000.0, static_cast<double>(unit(rng))), 0.0f, 0.3f + 7.0f * unit(rng));
                v.set(pid::bell(b, BellSlot::Route), static_cast<float>(route));
                std::vector<Point> points;
                for (int p = 0; p < 5; ++p) points.push_back({0.25f * static_cast<float>(p), unit(rng), 2.0f * unit(rng) - 1.0f});
                setLane(v, b, layerOff && b % 2 == 0 ? bellFreq(b) : bellGain(b), 2.0f * unit(rng) - 1.0f, 200.0f + 1800.0f * unit(rng), points);
            }
            if (round % 2 == 1) addReverb(v, Fx::ReverbA, false, 0.4f);
            if (round % 2 == 1) v.set(pid::fx(Fx::ReverbA, pid::kFxRoute), static_cast<float>(Route::Bus));
            v.set(pid::layer(Layer::Tail, LayerSlot::Enabled), layerOff ? 0.0f : 1.0f);
            const int note = 26 + round % 24;
            const auto still = play(lanesOff(v), note), moved = play(v, note);
            INFO((layerOff ? "layer off" : "gain on a cut") << ", round " << round);
            REQUIRE_FALSE(still.empty());
            CHECK(moved.size() == still.size());
            CHECK(firstDifference(moved, still) == -1);
        }
}

TEST_CASE("a lane on a parameter that no lane can move is reported", "[p4-eng-003][lanes][effect-lanes]") {
    auto reported = [](ParamId target, bool on = true) {
        ParamValues v = carrier();
        setLane(v, 2, target, 0.5f, 400.0f, kFive);
        if (!on) v.set(pid::lane(2, LaneSlot::Enabled), 0.0f);
        return (describeGraph(v.quantised(), CurveSet{}).issues & kIssueLaneTarget) != 0u;
    };
    for (const ParamId other : {pid::bell(3, BellSlot::Q), pid::shaper(1, ShaperSlot::Mix), pid::shaper(1, ShaperSlot::Bias), pid::kMasterGain,
                                pid::fx(Fx::BusClip, pid::kBusClipDrive), pid::fx(Fx::Phaser, 6), ParamId{16383u}}) {
        INFO("ID " << other);
        CHECK(reported(other));
        CHECK_FALSE(reported(other, false));
    }
    for (const ParamId known : {ParamId{0u}, pid::layer(Layer::Tok, LayerSlot::Level), pid::layer(Layer::Noise, LayerSlot::Level),
                                pid::shaper(3, ShaperSlot::OutGain), bellGain(0), bellGain(19), bellFreq(0), bellFreq(19), drive(0), drive(3),
                                reverbMix(Fx::ReverbA), reverbMix(Fx::ReverbB)}) {
        INFO("ID " << known);
        CHECK_FALSE(reported(known));
    }
}

// ------------------------------------------------------------------------------------- row 8: judged at the top

TEST_CASE("the graph is judged at the highest drive, bell and Mix a lane reaches", "[p4-eng-003][lanes][effect-lanes][walk]") {
    std::mt19937 rng(0xE1A4);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    std::size_t rejected = 0, high = 0;
    auto graph = [](const ParamValues& q, const GraphDesc& d) {
        auto g = std::make_unique<LayerGraph>();
        g->prepare(kSr, 32, RenderQuality::Live);
        g->configure(q, CurveSet{}, d, 40);
        return g;
    };
    for (int round = 0; round < 200; ++round) {
        ParamValues v = carrier(-6.0f * unit(rng));
        for (std::uint32_t g = 0; g < 3; ++g) {
            addShaper(v, g, 2 * static_cast<int>(g), static_cast<int>(11.0f * unit(rng)), 6.0f * unit(rng));
            v.set(pid::shaper(g, ShaperSlot::Bias), round % 3 == 0 ? unit(rng) : 0.0f);
            v.set(pid::shaper(g, ShaperSlot::Shape), unit(rng));
        }
        addBell(v, 0, 1, 0, 100.0 + 3000.0 * static_cast<double>(unit(rng)), 6.0f * unit(rng));
        const ParamId target = round % 2 ? drive(static_cast<std::uint32_t>(round / 2 % 3)) : bellGain(0);
        const std::vector<Point> points{{0.0f, unit(rng), 0.7f}, {0.4f, unit(rng), -1.0f}, {0.4f, unit(rng), 1.0f}, {1.0f, unit(rng), 0.0f}};
        setLane(v, 5, target, (round % 5 == 0 ? -0.5f : 0.5f) * unit(rng), 1000.0f, points);
        const ParamValues q = v.quantised();
        double top = -1000.0;
        for (std::uint32_t p = 0; p < 4; ++p) top = std::max(top, expected(q, target, static_cast<double>(q.get(pid::lanePoint(5, p, 0)))));
        // Two points share a time: the first of them is a value the lane reaches too.
        const ParamSpec& spec = *ParamRegistry::instance().find(target);
        top = std::max(top, std::clamp(static_cast<double>(q.get(target)) + static_cast<double>(q.get(pid::lane(5, LaneSlot::Depth))) *
                                                                                 static_cast<double>(spec.max - spec.min) *
                                                                                 static_cast<double>(q.get(pid::lanePoint(5, 1, 1))),
                                       static_cast<double>(spec.min), static_cast<double>(spec.max)));
        ParamValues still = lanesOff(q);
        still.set(target, static_cast<float>(top));
        const GraphDesc a = describeGraph(q, CurveSet{}), b = describeGraph(still, CurveSet{});
        INFO("round " << round << ", highest " << top);
        const auto moved = graph(q, a), fixed = graph(still, b);
        if (round % 2) { // a drive: exactly the judgement of its top
            CHECK(a.issues == b.issues);
            CHECK(a.warnings == b.warnings);
            CHECK(a.activeCount(Route::Tail) == b.activeCount(Route::Tail));
            CHECK(moved->segmentFactor(Route::Tail) == fixed->segmentFactor(Route::Tail));
            CHECK(std::abs(moved->outputBound() - fixed->outputBound()) <= 1e-4 * fixed->outputBound());
        } else { // a bell: at least that of its top (a deep cut can have the larger bound)
            CHECK(a.activeCount(Route::Tail) <= b.activeCount(Route::Tail));
            if (a.activeCount(Route::Tail) == b.activeCount(Route::Tail)) {
                CHECK(moved->segmentFactor(Route::Tail) >= fixed->segmentFactor(Route::Tail));
                CHECK(moved->outputBound() >= (1.0 - 1e-4) * fixed->outputBound());
            }
        }
        rejected += (a.issues & kIssueLayoutRejected) != 0 ? 1u : 0u;
        high += moved->segmentFactor(Route::Tail) == 8 ? 1u : 0u;
    }
    CHECK(rejected > 10);
    CHECK(high > 10);
    // A reverb that only a lane opens is as unbounded as an open one.
    for (const Fx f : {Fx::ReverbA, Fx::ReverbB}) {
        ParamValues v = carrier();
        addReverb(v, f, false, 0.0f);
        ParamValues open = v;
        open.set(reverbMix(f), 0.5f);
        const double shut = graph(v, describeGraph(v, CurveSet{}))->outputBound(), wide = graph(open, describeGraph(open, CurveSet{}))->outputBound();
        setLane(v, 0, reverbMix(f), 0.5f, 300.0f, kFive);
        REQUIRE(wide > shut);
        CHECK(graph(v, describeGraph(v, CurveSet{}))->outputBound() >= 0.999 * wide);
    }
}

TEST_CASE("the reach of lanes is the sum of their extremes inside the range", "[p4-eng-003][lanes][effect-lanes][walk]") {
    std::mt19937 rng(0x4EAC);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    std::size_t clamped = 0, late = 0;
    for (int round = 0; round < 400; ++round) {
        ParamValues v = carrier();
        const ParamId target = std::array{bellFreq(0), bellGain(0), drive(0), reverbMix(Fx::ReverbB)}[static_cast<std::size_t>(round) % 4];
        const ParamSpec& spec = *ParamRegistry::instance().find(target);
        const auto lanes = 1 + static_cast<std::uint32_t>(3.0f * unit(rng));
        for (std::uint32_t i = 0; i < lanes; ++i) {
            std::vector<Point> points;
            const auto count = 3 + static_cast<std::size_t>(2.99f * unit(rng));
            for (std::size_t p = 0; p < count; ++p)
                points.push_back({static_cast<float>(p) / static_cast<float>(count - 1), unit(rng), 0.0f});
            setLane(v, i, target, 1.6f * unit(rng) - 0.8f, 300.0f, points);
        }
        const ParamValues q = v.quantised();
        const auto of = [&](float x) { return spec.scale == ParamScale::Log ? std::log2(static_cast<double>(x)) : static_cast<double>(x); };
        const double min = of(spec.min), max = of(spec.max);
        double low = of(q.get(target)), high = low;
        for (std::uint32_t i = 0; i < lanes; ++i) {
            std::vector<double> way;
            for (std::uint32_t p = 0; p < static_cast<std::uint32_t>(q.getInt(pid::lane(i, LaneSlot::PointCount))); ++p)
                way.push_back(static_cast<double>(q.get(pid::lane(i, LaneSlot::Depth))) * (max - min) * static_cast<double>(q.get(pid::lanePoint(i, p, 1))));
            low += *std::min_element(way.begin(), way.end());
            high += *std::max_element(way.begin(), way.end());
            late += std::max_element(way.begin(), way.end()) - way.begin() > 1 ? 1u : 0u;
        }
        clamped += low < min || high > max ? 1u : 0u;
        const LaneReach got = laneReach(q, target);
        INFO("round " << round << ", ID " << target << ": " << got.lowest << " to " << got.highest);
        CHECK(std::abs(static_cast<double>(got.lowest) - std::clamp(low, min, max)) < 1e-4 * (max - min));
        CHECK(std::abs(static_cast<double>(got.highest) - std::clamp(high, min, max)) < 1e-4 * (max - min));
    }
    CHECK(clamped > 20);
    CHECK(late > 20);
}

TEST_CASE("the bound of a moving bell is the largest still one at its corners times the growth", "[p4-eng-003][lanes][effect-lanes][walk]") {
    std::mt19937 rng(0xB0D);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    constexpr std::array<Type, 7> kTypes{Type::Peak, Type::LowCut, Type::HighCut, Type::LowShelf, Type::HighShelf, Type::Notch, Type::BandPass};
    const auto boundOf = [](const ParamValues& v) {
        return static_cast<double>(describeGraph(v, CurveSet{}).blocks[static_cast<std::size_t>(Route::Tail)][0].bound);
    };
    for (int round = 0; round < 210; ++round) {
        const int type = round % 7;
        const bool hasGain = type == 0 || type == 3 || type == 4;
        ParamValues v = carrier();
        addBell(v, 0, 0, type, 30.0 * std::pow(500.0, static_cast<double>(unit(rng))), 40.0f * unit(rng) - 20.0f, 0.2f + 4.0f * unit(rng));
        const std::uint32_t freqs = static_cast<std::uint32_t>(round / 7 % 3), gains = static_cast<std::uint32_t>(round / 21 % 3);
        for (std::uint32_t i = 0; i < freqs + gains; ++i)
            setLane(v, i, i < freqs ? bellFreq(0) : bellGain(0), 0.8f * unit(rng) - 0.4f, 200.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, unit(rng), 0.0f}, {1.0f, 1.0f, 0.0f}});
        const ParamValues q = v.quantised(), still = lanesOff(q);
        const LaneReach f = laneReach(q, bellFreq(0)), g = laneReach(q, bellGain(0));
        double worst = boundOf(still);
        for (const float hz : {f.lowest, f.highest})
            for (const float db : {g.lowest, g.highest}) {
                ParamValues corner = still;
                corner.set(bellFreq(0), std::exp2(hz));
                if (hasGain) corner.set(bellGain(0), db);
                worst = std::max(worst, boundOf(corner));
            }
        std::uint32_t lanes = 0; // one whose depth is rounded to 0 moves nothing
        for (std::uint32_t i = 0; i < freqs + (hasGain ? gains : 0u); ++i) lanes += q.get(pid::lane(i, LaneSlot::Depth)) != 0.0f ? 1u : 0u;
        if (lanes > 0) worst *= km::dsp::MovingBell::peakGrowth(kTypes[static_cast<std::size_t>(type)], static_cast<double>(f.highest - f.lowest),
                                                                hasGain ? static_cast<double>(g.highest - g.lowest) : 0.0, lanes);
        INFO("round " << round << ", type " << type << ", " << freqs << " and " << gains << " lanes: " << boundOf(q) << ", wanted " << worst);
        CHECK(std::abs(boundOf(q) / worst - 1.0) < 1e-3);
    }
}

TEST_CASE("the bounds of moving bells come out of the cache as they went in", "[p4-eng-003][lanes][effect-lanes][walk]") {
    ParamValues v = carrier();
    addBell(v, 0, 0, 0, 500.0, 3.0f, 3.0f);
    BellBoundCache cache;
    auto same = [&] {
        const GraphDesc a = describeGraph(v, CurveSet{}, cache), b = describeGraph(v, CurveSet{});
        return a.blocks[static_cast<std::size_t>(Route::Tail)][0].bound == b.blocks[static_cast<std::size_t>(Route::Tail)][0].bound;
    };
    CHECK(same());
    for (const float depth : {0.3f, 0.1f, -0.5f, 0.3f}) {
        setLane(v, 0, bellGain(0), depth, 300.0f, kFive);
        CHECK(same());
        CHECK(cache.lastEvaluated == 1u);
        CHECK(same());
        CHECK(cache.lastEvaluated == 0u); // nothing changed
    }
    // Two lanes with the reach of one: more jumps, another bound.
    v = lanesOff(v);
    v.set(bellGain(0), 0.0f);
    setLane(v, 0, bellGain(0), 0.25f, 300.0f, kHold);
    CHECK(same());
    for (const std::uint32_t i : {0u, 1u}) setLane(v, i, bellGain(0), 0.125f, 300.0f, kHold);
    CHECK(same());
    CHECK(cache.lastEvaluated == 1u);
    v = lanesOff(v);
    CHECK(same());
}

// ------------------------------------------------------------------------------------- row 9

TEST_CASE("moving effect lanes give the same render at every block size", "[p4-eng-003][lanes][effect-lanes][blocksize]") {
    const ParamValues v = busyKick();
    REQUIRE_FALSE(sameBytes(render(v, RenderQuality::Live, 33), render(lanesOff(v), RenderQuality::Live, 33)));
    for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
        const auto whole = render(v, q, 33, kSr, 1024);
        REQUIRE(allFinite(whole));
        for (const std::size_t block : {1u, 17u, 64u, 333u}) {
            INFO(qualityName(q) << ", blocks of " << block);
            CHECK(firstDifference(render(v, q, 33, kSr, block), whole) == -1);
        }
    }
}

TEST_CASE("a voice plays effect lanes note after note as a new one does", "[p4-eng-003][lanes][effect-lanes][retrigger]") {
    const ParamValues v = busyKick(), still = lanesOff(v);
    const auto first = render(v, RenderQuality::Live, 33), plain = render(still, RenderQuality::Live, 33);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, RenderQuality::Live);
    voice->setTempo(150.0);
    for (const bool lanes : {true, false, true, true, false}) {
        const auto& want = lanes ? first : plain;
        voice->reset();
        voice->setParams(lanes ? v : still);
        voice->noteOn(33, 127);
        std::vector<float> x(want.size());
        voice->process(x.data(), 7000); // stopped in the middle once, then whole
        voice->reset();
        voice->noteOn(33, 127);
        voice->process(x.data(), x.size());
        CHECK(firstDifference(x, want) == -1);
    }
}

TEST_CASE("effect lanes go on while their chain sleeps", "[p4-eng-003][lanes][effect-lanes]") {
    // Silence between two hits of the punch, long enough for its chain to rest; the graph with and without the
    // shortcut for resting chains has to agree.
    ParamValues v = carrier();
    addShaper(v, 0, 0, 0, 0.0f);
    addBell(v, 0, 1, 0, 900.0, 3.0f);
    addShaper(v, 1, 2, 0, 0.0f);
    addBell(v, 1, 4, 3, 300.0, 3.0f);
    const std::array<ParamId, 4> targets{drive(0), bellGain(0), bellFreq(0), bellGain(1)};
    for (std::uint32_t i = 0; i < 4; ++i) setLane(v, i, targets[i], 0.2f, 900.0f, kFive);
    const ParamValues q = v.quantised();
    const GraphDesc d = describeGraph(q, CurveSet{});
    std::array<std::vector<float>, 2> out;
    std::array<std::uint64_t, 2> skipped{};
    for (const bool skip : {false, true}) {
        auto graph = std::make_unique<LayerGraph>();
        LevelLanes lanes;
        lanes.prepare(kSr);
        lanes.start(q, 150.0);
        graph->prepare(kSr, 32, RenderQuality::Live);
        graph->setRestSkip(skip);
        graph->configure(q, CurveSet{}, d, 40, &lanes);
        auto& x = out[skip ? 1 : 0];
        x.resize(48000);
        std::array<float, 32> in{};
        for (std::size_t i = 0; i < x.size(); i += 32) {
            for (std::size_t k = 0; k < 32; ++k) {
                const std::size_t t = i + k;
                in[k] = t < 400 || (t >= 30000 && t < 34000) ? 0.05f * static_cast<float>(std::sin(0.1 * static_cast<double>(t))) : 0.0f;
            }
            std::array<const float*, kNumSources> src{};
            src[static_cast<std::size_t>(Route::Tail)] = in.data();
            graph->process(src, x.data() + i, 32);
        }
        skipped[skip ? 1 : 0] = graph->restSkippedSamples();
    }
    CHECK(skipped[1] > 1000);
    CHECK(firstDifference(out[0], out[1]) == -1);
}

TEST_CASE("a chain does not sleep while its moving bell rings, and the lane goes on while it does", "[p4-eng-003][lanes][effect-lanes]") {
    // The last way: at exactly 0 dB the bell hands on what comes in, so the shapers behind it are at rest while its band
    // still rings, and the ring is heard again when the gain goes up.
    const std::vector<Point> through0{{0.0f, 1.0f, 0.0f}, {0.02f, 1.0f, 0.0f}, {0.021f, 0.0f, 0.0f}, {0.15f, 0.0f, 0.0f}, {0.151f, 1.0f, 0.0f}};
    for (const bool insideRun : {false, true})
        for (const int way : {0, 1, 2}) { // one that is at rest long before the second hit, one that rings, one at 0 dB
            const float sharp = way == 0 ? 0.7f : 20.0f;
            ParamValues v = carrier();
            addBell(v, 0, 1, 0, 150.0, way == 2 ? 0.0f : 6.0f, sharp);
            if (insideRun) {
                addShaper(v, 0, 0, 0, -6.0f);
                addShaper(v, 1, 2, 0, -6.0f);
            }
            setLane(v, 0, bellGain(0), 0.2f, 900.0f, way == 2 ? through0 : kFive);
            if (way != 2) setLane(v, 1, bellFreq(0), 0.3f, 900.0f, kFive);
            const ParamValues q = v.quantised();
            std::array<std::vector<float>, 2> out;
            std::array<std::uint64_t, 2> skipped{};
            for (const bool skip : {false, true}) {
                auto graph = std::make_unique<LayerGraph>();
                LevelLanes lanes;
                lanes.prepare(kSr);
                lanes.start(q, 150.0);
                graph->prepare(kSr, 32, RenderQuality::Live);
                graph->setRestSkip(skip);
                graph->configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 40, &lanes);
                std::vector<float> x(48000, 0.0f);
                for (std::size_t i = 0; i < 640; ++i) x[i] = x[(way == 2 ? 40800 : 28800) + i] = 0.3f * static_cast<float>(std::cos(0.02 * static_cast<double>(i)));
                std::array<const float*, kNumSources> src{};
                src[static_cast<std::size_t>(Route::Tail)] = x.data();
                out[skip ? 1 : 0].resize(x.size());
                graph->process(src, out[skip ? 1 : 0].data(), x.size());
                skipped[skip ? 1 : 0] = graph->restSkippedSamples();
            }
            INFO((insideRun ? "inside a run" : "at the base rate") << ", way " << way);
            if (way == 0) CHECK(skipped[1] > 1000);
            if (way == 2) { // the case is only worth something if the ring comes back
                double lifted = 0.0;
                for (std::size_t i = 7000; i < 12000; ++i) lifted = std::max(lifted, std::abs(static_cast<double>(out[0][i])));
                CHECK(lifted > 1e-3);
            }
            CHECK(firstDifference(out[0], out[1]) == -1);
        }
}

// ------------------------------------------------------------------------------------- row 12

TEST_CASE("effect lanes allocate nothing on the audio thread", "[p4-eng-003][lanes][effect-lanes][realtime]") {
    if (!allocCounterActive()) SKIP("the allocation counter is compiled out");
    const ParamValues v = busyKick(), other = lanesOff(v);
    for (const RenderQuality q : kAll) {
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(kSr, 512, q);
        std::vector<float> x(512);
        const long before = audioThreadAllocations(), freed = audioThreadDeallocations();
        {
            const AudioThreadScope scope;
            for (int note = 0; note < 6; ++note) {
                voice->setParams(note % 2 ? v : other);
                voice->noteOn(30 + note, 100);
                for (int i = 0; i < 8; ++i) voice->process(x.data(), x.size());
            }
            voice->reset();
        }
        CHECK(audioThreadAllocations() == before);
        CHECK(audioThreadDeallocations() == freed);
    }
}
