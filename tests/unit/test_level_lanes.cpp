// P4-ENG-003, first slice (docs/contracts/P4-ENG-003-level-lanes.md, D-563): automation lanes move the six
// layer levels and shpA..D.outGain during a kick. The row numbers below are those of the contract's table.
//
// The expected curve is worked out here from the parameters and the contract (offsets in dB, summed, then
// clamped to the range of the target), never with engine code. A gain is read as the ratio of a render with
// lanes to the same render without them, where the carrier is loud enough.
//
// Row 4 against the base commit is a hash comparison of two render_cli binaries, outside this file; here
// lanes without an acting target are compared with lanes off.
#include "AllocCounter.h"
#include "BundledDcExceptions.h"
#include "CacheHost.h"
#include "CaseParts.h"
#include "EngineHost.h"
#include "Equivalence.h"
#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"
#include "TestUtils.h"

#include "engine/KickVoice.h"
#include "engine/LayerGraph.h"
#include "engine/LevelLanes.h"
#include "engine/Macros.h"
#include "engine/RenderKey.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <limits>
#include <numbers>
#include <random>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

using namespace km::engine;
using namespace km::test;
using pid::LaneSlot;
using pid::Layer;
using pid::LayerSlot;
using pid::ShaperSlot;

namespace {

constexpr double kSr = 48000.0;
constexpr std::array<RenderQuality, 4> kAll{RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq,
                                            RenderQuality::Reference};

struct Point {
    float time, value, tension;
};

constexpr ParamId level(Layer l) { return pid::layer(l, LayerSlot::Level); }
constexpr ParamId outGain(std::uint32_t g) { return pid::shaper(g, ShaperSlot::OutGain); }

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

void setBeats(ParamValues& v, std::uint32_t i, float beats) {
    v.set(pid::lane(i, LaneSlot::SyncMode), 1.0f);
    v.set(pid::lane(i, LaneSlot::LengthBeats), beats);
}

ParamValues lanesOff(ParamValues v) {
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) v.set(pid::lane(i, LaneSlot::Enabled), 0.0f);
    return v;
}

/// Value of lane i `seconds` after the note-on, 0 to 1.
double laneValue(const ParamValues& v, std::uint32_t i, double seconds, double bpm) {
    const double length = v.getInt(pid::lane(i, LaneSlot::SyncMode)) == 1
                              ? static_cast<double>(v.get(pid::lane(i, LaneSlot::LengthBeats))) * 60.0 / bpm
                              : 0.001 * static_cast<double>(v.get(pid::lane(i, LaneSlot::LengthMs)));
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

/// What the lanes add to the target in dB, against its base value.
double expectedDb(const ParamValues& q, ParamId target, double seconds, double bpm = 150.0) {
    const ParamSpec& spec = *ParamRegistry::instance().find(target);
    const double lo = spec.min, hi = spec.max, base = q.get(target);
    double db = base;
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i)
        if (q.getBool(pid::lane(i, LaneSlot::Enabled)) && q.getInt(pid::lane(i, LaneSlot::Target)) == static_cast<int>(target))
            db += static_cast<double>(q.get(pid::lane(i, LaneSlot::Depth))) * (hi - lo) * laneValue(q, i, seconds, bpm);
    return std::clamp(db, lo, hi) - base;
}

/// One layer alone on a high steady note, bus clipper off, nothing else on.
ParamValues carrier(Layer layer, float db = -20.0f) {
    ParamValues v;
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l) v.set(pid::layer(static_cast<Layer>(l), LayerSlot::Enabled), 0.0f);
    v.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 0.0f);
    v.set(pid::kVoiceLengthSec, 0.6f);
    v.set(pid::layer(layer, LayerSlot::Enabled), 1.0f);
    v.set(level(layer), db);
    v.set(pid::layer(layer, LayerSlot::Waveform), 0.0f);
    v.set(pid::layer(layer, LayerSlot::KeyTrack), 1.0f);
    v.set(pid::layer(layer, LayerSlot::PitchStart), 0.0f);
    v.set(pid::layer(layer, LayerSlot::AmpAttack), 0.0f);
    v.set(pid::layer(layer, LayerSlot::AmpHold), 1000.0f);
    v.set(pid::layer(layer, LayerSlot::LengthMode), 0.0f);
    v.set(pid::layer(layer, LayerSlot::Repitch), 0.0f);
    v.set(pid::layer(Layer::Noise, LayerSlot::NoiseLowCut), 2000.0f);
    return v;
}
constexpr int kNote = 96; // 2093 Hz: the DC blocker leaves the ratio alone

/// A shaper group that is linear for the carrier: a hard clip at 0 dB drive.
void addShaper(ParamValues& v, std::uint32_t g, Layer route, int position, float mix = 1.0f, float drive = 0.0f) {
    v.set(pid::shaper(g, ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(g, ShaperSlot::Route), static_cast<float>(route));
    v.set(pid::shaper(g, ShaperSlot::Position), static_cast<float>(position));
    v.set(pid::shaper(g, ShaperSlot::Type), 0.0f);
    v.set(pid::shaper(g, ShaperSlot::Drive), drive);
    v.set(pid::shaper(g, ShaperSlot::Mix), mix);
}

std::vector<float> render(const ParamValues& v, RenderQuality q = RenderQuality::Live, int note = kNote, double sr = kSr,
                          double bpm = 150.0, std::size_t block = 64) {
    return renderLive(v, q, note, 127, bpm, sr, block);
}

/// A prepared voice, on the heap: it is too large for a Windows stack.
std::unique_ptr<KickVoice> emptyVoice(RenderQuality q) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, q);
    return voice;
}

struct CurveError {
    double db = 0.0;   ///< largest distance from the expected curve
    double step = 0.0; ///< largest change of the linear gain between neighbouring samples
    std::size_t read = 0;
};

/// Compares the gain the lanes gave with the expected one, away from the carrier's zero crossings and
/// the kick's end fade.
CurveError compareCurve(const ParamValues& v, ParamId target, RenderQuality q, int note = kNote, double sr = kSr) {
    const ParamValues used = v.quantised();
    const auto moved = render(v, q, note, sr), still = render(lanesOff(v), q, note, sr);
    REQUIRE(moved.size() == still.size());
    REQUIRE(allFinite(moved));
    CurveError e;
    double before = 0.0;
    bool had = false;
    const std::size_t end = moved.size() - static_cast<std::size_t>(0.006 * sr);
    const float floor = 0.4f * peakAbs(still);
    for (std::size_t i = static_cast<std::size_t>(0.002 * sr); i < end; ++i) {
        if (std::abs(still[i]) < floor) {
            had = false;
            continue;
        }
        const double gain = static_cast<double>(moved[i]) / static_cast<double>(still[i]);
        const double db = 20.0 * std::log10(std::max(gain, 1e-9));
        e.db = std::max(e.db, std::abs(db - expectedDb(used, target, static_cast<double>(i) / sr)));
        if (had) e.step = std::max(e.step, std::abs(gain - before));
        before = gain;
        had = true;
        ++e.read;
    }
    return e;
}

/// The same reading over one period at a time, without its mean: what the DC blocker still lets out of a
/// loud start does not count, so the reading holds 50 dB down as well.
double worstByPeriod(const ParamValues& v, ParamId target) {
    const ParamValues used = v.quantised();
    const auto moved = render(v), still = render(lanesOff(v));
    constexpr std::size_t kPeriod = 23;
    double worst = 0.0;
    for (std::size_t from = 480; from + kPeriod < 28000; from += kPeriod) {
        double ma = 0.0, mb = 0.0, ab = 0.0, bb = 0.0;
        for (std::size_t i = from; i < from + kPeriod; ++i) {
            ma += static_cast<double>(moved[i]) / kPeriod;
            mb += static_cast<double>(still[i]) / kPeriod;
        }
        for (std::size_t i = from; i < from + kPeriod; ++i) {
            ab += (static_cast<double>(moved[i]) - ma) * (static_cast<double>(still[i]) - mb);
            bb += (static_cast<double>(still[i]) - mb) * (static_cast<double>(still[i]) - mb);
        }
        const double t = (static_cast<double>(from) + 0.5 * (kPeriod - 1)) / kSr;
        worst = std::max(worst, std::abs(20.0 * std::log10(std::max(ab / bb, 1e-9)) - expectedDb(used, target, t)));
    }
    return worst;
}

const std::vector<Point> kFive{{0.0f, 0.3f, 0.4f}, {0.2f, 0.9f, -0.4f}, {0.45f, 0.1f, 0.3f}, {0.8f, 0.7f, -0.2f}, {1.0f, 0.4f, 0.0f}};

void checkCurve(const ParamValues& v, ParamId target, RenderQuality q, int note = kNote, double sr = kSr) {
    const CurveError e = compareCurve(v, target, q, note, sr);
    INFO(ParamRegistry::instance().find(target)->key << " at " << qualityName(q) << ", " << sr << " Hz: " << e.db << " dB off, step " << e.step);
    CHECK(e.read > 4000);
    CHECK(e.db < 0.1);
    CHECK(e.step < 0.01);
}

} // namespace

// ------------------------------------------------------------------------------------- row 1, 1b

TEST_CASE("a lane on each layer level follows its breakpoints", "[p4-eng-003][lanes]") {
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l) {
        ParamValues v = carrier(static_cast<Layer>(l));
        setLane(v, 2, level(static_cast<Layer>(l)), 0.25f, 400.0f, kFive);
        for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) checkCurve(v, level(static_cast<Layer>(l)), q);
    }
}

TEST_CASE("a lane on each shaper output follows its breakpoints", "[p4-eng-003][lanes]") {
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) {
        ParamValues v = carrier(Layer::Tail);
        addShaper(v, g, Layer::Tail, 3);
        setLane(v, 7, outGain(g), -0.4f, 400.0f, kFive);
        for (const RenderQuality q : kAll) checkCurve(v, outGain(g), q);
    }
    // On the bus, behind the longer of two layer chains; and with a mix below 1.
    ParamValues bus = carrier(Layer::Tail);
    addShaper(bus, 0, Layer::Tail, 0);
    addShaper(bus, 1, Layer::Tail, 1, 0.35f);
    addShaper(bus, 3, Layer::Tail, 0);
    bus.set(pid::shaper(3, ShaperSlot::Route), static_cast<float>(Route::Bus));
    setLane(bus, 0, outGain(3), -0.4f, 400.0f, kFive);
    for (const RenderQuality q : kAll) checkCurve(bus, outGain(3), q);
    ParamValues mixed = carrier(Layer::Tail);
    addShaper(mixed, 1, Layer::Tail, 0, 0.35f);
    setLane(mixed, 0, outGain(1), -0.4f, 400.0f, kFive);
    for (const RenderQuality q : kAll) checkCurve(mixed, outGain(1), q);
    // Mix 0: the group is a plain gain at the base rate, here behind a running group.
    ParamValues gain = carrier(Layer::Tail);
    addShaper(gain, 0, Layer::Tail, 0);
    addShaper(gain, 1, Layer::Tail, 1, 0.0f);
    setLane(gain, 0, outGain(1), -0.4f, 400.0f, kFive);
    for (const RenderQuality q : kAll) checkCurve(gain, outGain(1), q);
}

TEST_CASE("the first of two shapers in one segment moves between them", "[p4-eng-003][lanes]") {
    ParamValues v = carrier(Layer::Tail);
    addShaper(v, 0, Layer::Tail, 0);
    addShaper(v, 1, Layer::Tail, 1);
    setLane(v, 0, outGain(0), -0.4f, 400.0f, kFive);
    for (const RenderQuality q : kAll) checkCurve(v, outGain(0), q);
}

TEST_CASE("the lane of a shaper output is within a sample of the note's time", "[p4-eng-003][lanes]") {
    // 36 dB in 20 ms: a sample is 0.0375 dB at 48 kHz, so the mean distance reads the delay.
    for (const double sr : {44100.0, 48000.0, 96000.0})
        for (const RenderQuality q : kAll)
            for (const bool behind : {false, true}) {
                ParamValues v = carrier(Layer::Tail, -30.0f);
                addShaper(v, 0, Layer::Tail, 0);
                if (behind) { // a second segment, after an effect that ends the first
                    v.set(pid::fx(pid::Fx::RingMod, pid::kFxEnabled), 1.0f);
                    v.set(pid::fx(pid::Fx::RingMod, pid::kFxRoute), static_cast<float>(Layer::Tail));
                    v.set(pid::fx(pid::Fx::RingMod, pid::kFxPosition), 1.0f);
                    v.set(pid::fx(pid::Fx::RingMod, 3), 0.0f);
                    addShaper(v, 1, Layer::Tail, 2);
                }
                const std::uint32_t g = behind ? 1 : 0;
                v.set(outGain(g), 12.0f);
                setLane(v, 0, outGain(g), -1.0f, 40.0f, {{0.25f, 0.0f, 0.0f}, {0.75f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}});
                const auto moved = render(v, q, kNote, sr), still = render(lanesOff(v), q, kNote, sr);
                double sum = 0.0;
                std::size_t n = 0;
                for (std::size_t i = static_cast<std::size_t>(0.012 * sr); i < static_cast<std::size_t>(0.028 * sr); ++i) {
                    if (std::abs(still[i]) < 0.4f * peakAbs(still)) continue;
                    const double db = 20.0 * std::log10(static_cast<double>(moved[i]) / static_cast<double>(still[i]));
                    sum += db - expectedDb(v.quantised(), outGain(g), static_cast<double>(i) / sr);
                    ++n;
                }
                REQUIRE(n > 100);
                const double late = sum / static_cast<double>(n) / (36.0 / (0.020 * sr)); // samples
                INFO(sr << " Hz, " << qualityName(q) << (behind ? ", second segment" : ", first segment") << ": " << late);
                CHECK(std::abs(late) < 1.0);
            }
}

TEST_CASE("a repitched layer and punch hits get the lane in output time", "[p4-eng-003][lanes]") {
    for (const int note : {84, 100}) {
        ParamValues v = carrier(Layer::Tail);
        v.set(pid::layer(Layer::Tail, LayerSlot::Repitch), 1.0f);
        v.set(pid::layer(Layer::Tail, LayerSlot::FixedNote), 90.0f);
        setLane(v, 0, level(Layer::Tail), 0.25f, 400.0f, kFive);
        for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) checkCurve(v, level(Layer::Tail), q, note);
    }
    // Hits far apart and hits inside one another, repitched too: one curve from the note-on.
    for (const float beats : {0.0625f, 0.3f})
        for (const bool repitch : {false, true}) {
            ParamValues v = carrier(Layer::Punch, -30.0f);
            v.set(pid::layer(Layer::Punch, LayerSlot::Repitch), repitch ? 1.0f : 0.0f);
            v.set(pid::layer(Layer::Punch, LayerSlot::FixedNote), 90.0f);
            v.set(pid::layer(Layer::Punch, LayerSlot::AmpHold), 60.0f);
            v.set(pid::layer(Layer::Punch, LayerSlot::AmpDecay), 400.0f);
            v.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
            v.set(pid::retrig(pid::RetrigSlot::Count), 4.0f);
            v.set(pid::retrig(pid::RetrigSlot::OffsetBeats), beats);
            setLane(v, 0, level(Layer::Punch), 0.25f, 400.0f, kFive);
            checkCurve(v, level(Layer::Punch), RenderQuality::Live);
            // The history the later hits replay holds no lane: rendering every hit is the same sound.
            const auto shared = makeVoice(v, RenderQuality::Live, kNote, 127, 150.0, kSr);
            const auto every = makeVoice(v, RenderQuality::Live, kNote, 127, 150.0, kSr);
            every->reset();
            every->setSharedHits(false);
            every->noteOn(kNote, 127);
            std::vector<float> a(28000), b(28000);
            shared->process(a.data(), a.size());
            every->process(b.data(), b.size());
            CHECK(sameBytes(a, b));
        }
}

TEST_CASE("offsets add up in dB and end at the range of the parameter", "[p4-eng-003][lanes]") {
    const std::vector<Point> up{{0.0f, 0.0f, 0.0f}, {0.5f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}};
    struct Case {
        float base, a, b; ///< base value and the depth of two lanes
        double endDb;     ///< the value both end on
    };
    auto check = [&](ParamValues v, ParamId target, const Case& c) {
        v.set(target, c.base);
        setLane(v, 1, target, c.a, 200.0f, up);
        if (c.b != 0.0f) setLane(v, 6, target, c.b, 200.0f, up);
        const auto moved = render(v), still = render(lanesOff(v));
        const std::size_t from = 12000, n = 9600; // the lanes ended at 9600
        const double db = levelDbfs(moved.data() + from, n) - levelDbfs(still.data() + from, n);
        INFO(ParamRegistry::instance().find(target)->key << " " << c.base << " with " << c.a << " and " << c.b << ": " << c.base + db);
        CHECK(std::abs(c.base + db - c.endDb) < 0.1);
        CHECK(worstByPeriod(v, target) < 0.1);
    };
    // A sum of +72 and -43.2 is clamped after the sum: clamping each lane alone would end far lower.
    for (const Case& c : {Case{-20.0f, 1.0f, 0.0f, 12.0}, Case{-20.0f, -1.0f, 0.0f, -60.0}, Case{-20.0f, 1.0f, -0.6f, 8.8},
                          Case{-30.0f, 0.2f, 0.1f, -8.4}, Case{-30.0f, -0.5f, 0.5f, -30.0}})
        check(carrier(Layer::Tail), level(Layer::Tail), c);
    ParamValues shaped = carrier(Layer::Tail, -40.0f);
    addShaper(shaped, 2, Layer::Tail, 0);
    for (const Case& c : {Case{-6.0f, 1.0f, 0.0f, 12.0}, Case{-6.0f, -1.0f, 0.0f, -24.0}, Case{-6.0f, 1.0f, -0.8f, 1.2},
                          Case{0.0f, -0.25f, -0.25f, -18.0}})
        check(shaped, outGain(2), c);
}

TEST_CASE("odd breakpoints: short, empty, late, equal and out of order", "[p4-eng-003][lanes]") {
    struct Case {
        const char* name;
        float ms;
        std::vector<Point> points;
    };
    const std::vector<Case> cases{
        {"shorter than a block", 0.3f, {{0.0f, 1.0f, 0.0f}, {0.5f, 0.2f, 0.0f}, {1.0f, 0.5f, 0.0f}}},
        {"length 0 ends at once", 0.0f, {{0.0f, 1.0f, 0.0f}, {0.5f, 0.2f, 0.0f}, {1.0f, 0.5f, 0.0f}}},
        {"first point late", 300.0f, {{0.4f, 1.0f, 1.0f}, {0.6f, 0.2f, -1.0f}, {0.9f, 0.5f, 0.0f}}},
        {"all points late and equal", 300.0f, {{0.5f, 1.0f, 0.0f}, {0.5f, 0.2f, 0.0f}, {0.5f, 0.5f, 0.0f}}},
    };
    for (const bool shaper : {false, true})
        for (const Case& c : cases) {
            ParamValues v = carrier(Layer::Tail);
            if (shaper) addShaper(v, 0, Layer::Tail, 0);
            const ParamId target = shaper ? outGain(0) : level(Layer::Tail);
            setLane(v, 0, target, -0.3f, c.ms, c.points);
            const auto moved = render(v), still = render(lanesOff(v));
            REQUIRE(allFinite(moved));
            double worst = 0.0;
            for (std::size_t i = 1000; i < 28000; ++i) {
                if (std::abs(still[i]) < 0.4f * peakAbs(still)) continue;
                const double t = static_cast<double>(i) / kSr;
                if (std::abs(t - 0.150) < 0.001 && c.points[0].time == c.points[2].time) continue; // the jump itself
                const double db = 20.0 * std::log10(static_cast<double>(moved[i]) / static_cast<double>(still[i]));
                worst = std::max(worst, std::abs(db - expectedDb(v.quantised(), target, t)));
            }
            INFO(c.name << (shaper ? ", shaper output" : ", layer level") << ": " << worst << " dB");
            CHECK(worst < 0.12);
        }
    // Times that go backwards: a breakpoint is never earlier than the one before it (D-564).
    ParamValues wild = carrier(Layer::Tail), sorted = wild;
    setLane(wild, 0, level(Layer::Tail), -0.3f, 300.0f, {{0.1f, 0.0f, 0.0f}, {0.6f, 1.0f, 0.3f}, {0.2f, 0.5f, 0.0f}, {0.9f, 0.0f, 0.0f}});
    setLane(sorted, 0, level(Layer::Tail), -0.3f, 300.0f, {{0.1f, 0.0f, 0.0f}, {0.6f, 1.0f, 0.3f}, {0.6f, 0.5f, 0.0f}, {0.9f, 0.0f, 0.0f}});
    const auto a = render(wild);
    CHECK(sameBytes(a, render(sorted)));
    CHECK_FALSE(sameBytes(a, render(lanesOff(wild))));
}

// ------------------------------------------------------------------------------------- row 2, 2b

TEST_CASE("a swell of 250 ms on the output of the tail's hard shaper lasts 250 ms", "[p4-eng-003][lanes]") {
    ParamValues v = carrier(Layer::Tail, 0.0f);
    addShaper(v, 0, Layer::Tail, 0, 1.0f, 18.0f);
    setLane(v, 0, outGain(0), -0.667f, 250.0f, {{0.0f, 1.0f, 0.0f}, {0.5f, 0.5f, 0.0f}, {1.0f, 0.0f, 0.0f}});
    for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
        const auto x = render(v, q);
        constexpr std::size_t kWindow = 92; // 4 periods of the carrier
        std::vector<double> env;
        for (std::size_t i = 0; i + kWindow < 26000; i += kWindow / 2) env.push_back(levelDbfs(x.data() + i, kWindow));
        const double top = env[static_cast<std::size_t>(0.4 * kSr) / (kWindow / 2)];
        CHECK(std::abs(top - env.front() - 24.0) < 0.5);
        std::size_t end = 0;
        while (end < env.size() && env[end] < top - 0.1) ++end;
        const double ms = 1000.0 * (static_cast<double>(end * (kWindow / 2)) + 0.5 * kWindow) / kSr;
        INFO(qualityName(q) << ": rises for " << ms << " ms");
        CHECK(std::abs(ms - 250.0) <= 5.0);
        for (std::size_t i = 1; i < end; ++i) CHECK(env[i] > env[i - 1] - 0.05);
    }
}

namespace {

/// Saw through two hard shapers (10 dB each) beside a steady sub, as the contract measured it: a silent ring
/// modulator between the shapers gives each its own segment, else the layout rule drops the second.
ParamValues hollowPatch(float busDrive) {
    ParamValues v = carrier(Layer::Tail, 0.0f);
    v.set(pid::kVoiceLengthSec, 0.7f);
    v.set(pid::layer(Layer::Tail, LayerSlot::Waveform), 2.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::KeyTrack), ParamValues{}.get(pid::layer(Layer::Tail, LayerSlot::KeyTrack)));
    v.set(pid::layer(Layer::Tail, LayerSlot::PitchStart), 0.3f); // the crunch drifts against the sub
    v.set(pid::layer(Layer::Tail, LayerSlot::PitchTime), 400.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::PitchTension), 0.0f);
    v.set(pid::layer(Layer::Rumble, LayerSlot::Enabled), 1.0f);
    v.set(level(Layer::Rumble), 0.0f);
    v.set(pid::layer(Layer::Rumble, LayerSlot::Waveform), 0.0f);
    v.set(pid::layer(Layer::Rumble, LayerSlot::PitchStart), 4.0f);
    v.set(pid::layer(Layer::Rumble, LayerSlot::PitchTime), 20.0f);
    v.set(pid::layer(Layer::Rumble, LayerSlot::PitchTension), 0.0f);
    v.set(pid::layer(Layer::Rumble, LayerSlot::AmpAttack), 0.0f);
    v.set(pid::layer(Layer::Rumble, LayerSlot::AmpHold), 1000.0f);
    v.set(pid::layer(Layer::Rumble, LayerSlot::LengthMode), 0.0f);
    addShaper(v, 1, Layer::Tail, 1, 1.0f, 10.0f);
    addShaper(v, 2, Layer::Tail, 2, 1.0f, 10.0f);
    v.set(pid::fx(pid::Fx::RingMod, pid::kFxEnabled), 1.0f);
    v.set(pid::fx(pid::Fx::RingMod, pid::kFxRoute), static_cast<float>(Layer::Tail));
    v.set(pid::fx(pid::Fx::RingMod, pid::kFxPosition), 1.0f);
    v.set(pid::fx(pid::Fx::RingMod, 3), 0.0f);
    auto bell = [&](std::uint32_t i, float type, float position, float hz, float gain, float q) {
        v.set(pid::bell(i, pid::BellSlot::Enabled), 1.0f);
        v.set(pid::bell(i, pid::BellSlot::Type), type);
        v.set(pid::bell(i, pid::BellSlot::Route), static_cast<float>(Layer::Tail));
        v.set(pid::bell(i, pid::BellSlot::Position), position);
        v.set(pid::bell(i, pid::BellSlot::Freq), hz);
        v.set(pid::bell(i, pid::BellSlot::Gain), gain);
        v.set(pid::bell(i, pid::BellSlot::Q), q);
    };
    bell(0, 1.0f, 0.0f, 110.0f, 0.0f, 0.7f);
    bell(1, 0.0f, 2.0f, 700.0f, 5.0f, 1.0f);
    bell(2, 0.0f, 2.0f, 2500.0f, 5.0f, 1.0f);
    bell(3, 0.0f, 0.0f, 450.0f, 6.0f, 1.0f);
    bell(4, 0.0f, 1.0f, 250.0f, 3.0f, 1.0f);
    bell(5, 1.0f, 6.0f, 30.0f, 0.0f, 0.7f);
    bell(6, 2.0f, 6.0f, 18000.0f, 0.0f, 0.7f);
    for (const std::uint32_t i : {5u, 6u}) v.set(pid::bell(i, pid::BellSlot::Route), static_cast<float>(Route::Bus));
    v.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 1.0f);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), busDrive);
    // 12 dB down from 100 ms, 60 ms there, back over 250 ms.
    setLane(v, 0, outGain(2), -0.3333f, 420.0f,
            {{100.0f / 420.0f, 0.0f, 0.0f}, {110.0f / 420.0f, 1.0f, 0.0f}, {170.0f / 420.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}});
    return v;
}

/// 250 Hz to 8 kHz against the band below 90 Hz, in dB, over a Hann window centred on `seconds`.
double midsAgainstSub(const std::vector<float>& x, double seconds) {
    constexpr std::size_t kFft = 8192;
    const auto width = static_cast<std::size_t>(0.060 * kSr);
    const auto from = static_cast<std::size_t>(seconds * kSr) - width / 2;
    std::vector<std::complex<double>> a(kFft);
    for (std::size_t i = 0; i < width; ++i)
        a[i] = static_cast<double>(x[from + i]) * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(width)));
    fftInPlace(a);
    double mids = 0.0, sub = 0.0;
    for (std::size_t k = 1; k < kFft / 2; ++k) {
        const double hz = static_cast<double>(k) * kSr / kFft;
        if (hz < 90.0) sub += std::norm(a[k]);
        if (hz >= 250.0 && hz <= 8000.0) mids += std::norm(a[k]);
    }
    return 10.0 * std::log10(mids / sub);
}

} // namespace

TEST_CASE("the hollow: the mids fall against the sub and come back", "[p4-eng-003][lanes]") {
    struct Row {
        float drive;
        double fall;
    };
    for (const Row& row : {Row{12.0f, 7.5}, Row{0.0f, 9.5}})
        for (const RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
            const ParamValues v = hollowPatch(row.drive);
            REQUIRE(describeGraph(v.quantised(), CurveSet{}).issues == 0u); // both shapers run
            const auto x = render(v, q, 30);
            // The crunch drifts, so the kick without lanes is not constant: each moment against itself.
            const auto still = render(lanesOff(v), q, 30);
            auto change = [&](double seconds) { return midsAgainstSub(x, seconds) - midsAgainstSub(still, seconds); };
            const double before = change(0.060), bottom = change(0.140), end = change(0.550);
            std::printf("hollow, bus drive %4.1f dB, %-9s: %.2f dB before, %.2f dB at the bottom (%.2f within the kick), %+.2f dB "
                        "at the end\n",
                        static_cast<double>(row.drive), qualityName(q), before, bottom, midsAgainstSub(x, 0.140) - midsAgainstSub(x, 0.060),
                        end);
            CHECK(std::abs(before) < 0.1);
            CHECK(bottom <= -row.fall);
            CHECK(std::abs(end) < 1.0);
        }
}

// ------------------------------------------------------------------------------------- row 3

TEST_CASE("four beats last four beats at 100 BPM, over two seconds", "[p4-eng-003][lanes]") {
    ParamValues v = carrier(Layer::Tail);
    v.set(pid::kVoiceLengthSec, 2.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpDecay), 3000.0f);
    setLane(v, 0, level(Layer::Tail), -0.2f, 0.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f}, {0.5f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}});
    setBeats(v, 0, 4.0f);
    auto energyAt = [](const std::vector<float>& x, double seconds) {
        double e = 0.0;
        for (auto i = static_cast<std::size_t>(seconds * kSr), end = i + 480; i < end; ++i) e += static_cast<double>(x[i]) * static_cast<double>(x[i]);
        return e;
    };
    auto play = [](const ParamValues& p) {
        const auto voice = makeVoice(p, RenderQuality::Live, kNote, 127, 100.0, kSr);
        std::vector<float> x(static_cast<std::size_t>(1.5 * kSr));
        voice->process(x.data(), x.size());
        return x;
    };
    const auto moved = play(v), still = play(lanesOff(v));
    auto db = [&](double seconds) { return 10.0 * std::log10(energyAt(moved, seconds) / energyAt(still, seconds)); };
    CHECK(std::abs(db(1.18)) < 0.05); // the jump is at 1.2 s
    CHECK(std::abs(db(1.21) - expectedDb(v.quantised(), level(Layer::Tail), 1.21, 100.0)) < 0.05);
}

TEST_CASE("beat-synced breakpoints land within a sample at 100 and 260 BPM", "[p4-eng-003][lanes]") {
    // Two points at one time make a jump, and noise shows the first sample behind it.
    ParamValues v = carrier(Layer::Noise);
    setLane(v, 0, level(Layer::Noise), -0.2f, 0.0f, {{0.313f, 0.0f, 0.0f}, {0.313f, 1.0f, 0.0f}, {0.7f, 1.0f, 0.0f}, {0.7f, 0.2f, 0.0f}});
    setBeats(v, 0, 0.75f);
    const auto heap = emptyVoice(RenderQuality::Live); // one voice for both tempi: it changes between the notes
    KickVoice& voice = *heap;
    voice.setParams(v);
    const auto still = render(lanesOff(v));
    for (const double bpm : {100.0, 260.0, 100.0}) {
        voice.setTempo(bpm);
        voice.noteOn(kNote, 127);
        voice.setTempo(61.0); // latched at the note-on
        std::vector<float> x(still.size());
        voice.process(x.data(), x.size());
        // Three levels; every loud sample more than one away from a jump already has the right one.
        const double samples = 0.75 * 60.0 / bpm * kSr, first = 0.313 * samples, second = 0.7 * samples;
        const double range = 0.2 * static_cast<double>(ParamRegistry::instance().find(level(Layer::Noise))->max -
                                                       ParamRegistry::instance().find(level(Layer::Noise))->min);
        std::size_t wrong = 0, near = 0;
        for (std::size_t i = 0; i + 300 < x.size(); ++i) {
            const auto t = static_cast<double>(i);
            if (std::abs(still[i]) < 0.02f || std::abs(t - first) < 1.0 || std::abs(t - second) < 1.0) continue;
            const double db = 20.0 * std::log10(std::abs(static_cast<double>(x[i]) / static_cast<double>(still[i])));
            // After the second jump the lane holds 0.2 of its depth.
            const double want = t < first ? 0.0 : t < second ? -range : -0.2 * range;
            wrong += std::abs(db - want) > 2.0 ? 1u : 0u;
            near += std::min(std::abs(t - first), std::abs(t - second)) < 4.0 ? 1u : 0u;
        }
        INFO(bpm << " BPM, " << wrong << " samples at the wrong level, " << near << " read beside the jumps");
        CHECK(wrong == 0);
        CHECK(near >= 4); // loud samples right beside the jumps
        voice.reset();
    }
}

// ------------------------------------------------------------------------------------- row 4, 5

namespace {

/// Lanes on that must do nothing: no target, parameters no lane can move, IDs nobody has, and acting targets
/// behind a lane that is off. The gain of a bell and the drive of a shaper stood here until lanes could move them
/// (D-696); their neighbours Q and Bias, which no lane can, took their place.
std::vector<ParamValues> idleLanes(const ParamValues& base) {
    const std::array<ParamId, 8> others{0u, pid::bell(3, pid::BellSlot::Q), pid::shaper(0, ShaperSlot::Bias),
                                        pid::shaper(1, ShaperSlot::Mix), pid::kMasterGain, pid::fx(pid::Fx::BusClip, pid::kBusClipDrive),
                                        16383u, pid::layer(Layer::Tail, LayerSlot::AmpAttack)};
    std::vector<ParamValues> out(2, base);
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) {
        setLane(out[0], i, others[i], -1.0f, 1900.0f, kFive);
        setLane(out[1], i, i < 6 ? level(static_cast<Layer>(i)) : outGain(i - 6), i % 2 ? 1.0f : -1.0f, 1900.0f, kFive);
        out[1].set(pid::lane(i, LaneSlot::Enabled), 0.0f);
    }
    return out;
}

void checkIdleLanes(RenderQuality q) {
    for (const CorpusEntry& e : corpus()) {
        const ParamValues base = lanesOff(e.effective); // idleLanes() replaces a preset's own lanes
        const auto still = renderLive(base, q, 33, 100, 170.0, kSr, 128);
        for (const ParamValues& v : idleLanes(base)) {
            INFO(e.name << " at " << qualityName(q));
            CHECK(sameBytes(renderLive(v, q, 33, 100, 170.0, kSr, 128), still));
        }
    }
}

} // namespace

TEST_CASE("lanes without an acting target change no bit", "[p4-eng-003][lanes]") { checkIdleLanes(RenderQuality::Live); }

TEST_CASE("lanes without an acting target change no bit: the other qualities", "[p4-eng-003][lanes][slow]") {
    for (const RenderQuality q : {RenderQuality::Eco, RenderQuality::LiveHq, RenderQuality::Reference}) checkIdleLanes(q);
}

TEST_CASE("a lane whose layer or shaper is off changes no bit", "[p4-eng-003][lanes]") {
    ParamValues v = carrier(Layer::Tail);
    v.set(pid::kVoiceLengthSec, 1.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHold), 50.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpDecay), 50.0f);
    addShaper(v, 0, Layer::Tail, 0);
    addShaper(v, 1, Layer::Punch, 0); // its layer is off
    setLane(v, 0, level(Layer::Punch), 1.0f, 900.0f, kFive);
    setLane(v, 1, level(Layer::Noise), 1.0f, 900.0f, kFive);
    setLane(v, 2, outGain(3), 1.0f, 900.0f, kFive); // the group is off
    setLane(v, 3, outGain(1), 1.0f, 900.0f, kFive);
    for (const RenderQuality q : kAll) {
        INFO(qualityName(q));
        CHECK(sameBytes(render(v, q), render(lanesOff(v), q)));
    }
}

TEST_CASE("a lane that never leaves 0 dB is the kick without it", "[p4-eng-003][lanes]") {
    ParamValues v = carrier(Layer::Tail);
    addShaper(v, 0, Layer::Tail, 0);
    addShaper(v, 1, Layer::Tail, 1, 0.5f);
    for (std::uint32_t i = 0; i < 3; ++i) setLane(v, i, i == 0 ? level(Layer::Tail) : outGain(i - 1), 0.0f, 300.0f, kFive);
    for (const RenderQuality q : kAll) CHECK(peakAbs(render(v, q)) == peakAbs(render(lanesOff(v), q)));
}

// ------------------------------------------------------------------------------------- behaviour 5: the level walk

TEST_CASE("the graph description is judged at the largest value a lane reaches", "[p4-eng-003][lanes][walk]") {
    // Moving a level to its largest value and leaving it there gives the same chains, bounds and issues.
    std::mt19937 rng(0x1A4E);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    std::size_t rejected = 0;
    for (int round = 0; round < 300; ++round) {
        ParamValues v = carrier(Layer::Tail, -12.0f + 12.0f * unit(rng));
        for (std::uint32_t g = 0; g < 4; ++g) {
            addShaper(v, g, Layer::Tail, static_cast<int>(g), 1.0f, 6.0f * unit(rng));
            v.set(pid::shaper(g, ShaperSlot::Type), std::floor(11.0f * unit(rng)));
            v.set(outGain(g), -12.0f * unit(rng));
        }
        const ParamId target = round % 2 ? outGain(static_cast<std::uint32_t>(round / 2 % 4)) : level(Layer::Tail);
        const std::vector<Point> points{{0.0f, unit(rng), 0.7f}, {0.4f, unit(rng), -1.0f}, {0.4f, unit(rng), 1.0f}, {1.0f, unit(rng), 0.0f}};
        setLane(v, 5, target, 2.0f * unit(rng) - 1.0f, 1000.0f, points);
        const ParamValues q = v.quantised();
        // The largest value over the breakpoints, 3 of 4 times with a breakpoint beyond the count in the way.
        ParamValues still = lanesOff(q);
        const ParamSpec& spec = *ParamRegistry::instance().find(target);
        float top = -1000.0f;
        for (std::uint32_t p = 0; p < 4; ++p)
            top = std::max(top, q.get(target) + q.get(pid::lane(5, LaneSlot::Depth)) * (spec.max - spec.min) * q.get(pid::lanePoint(5, p, 1)));
        top = std::clamp(top, spec.min, spec.max);
        still.set(target, top);
        const GraphDesc a = describeGraph(q, CurveSet{}), b = describeGraph(still, CurveSet{});
        CHECK(a.issues == b.issues);
        CHECK(a.warnings == b.warnings);
        CHECK(a.activeCount(Route::Tail) == b.activeCount(Route::Tail));
        rejected += (a.issues & kIssueLayoutRejected) != 0 ? 1u : 0u;
        LayerGraph moved, fixed;
        moved.prepare(kSr, 32, RenderQuality::Live);
        fixed.prepare(kSr, 32, RenderQuality::Live);
        moved.configure(q, CurveSet{}, a, 40);
        fixed.configure(still, CurveSet{}, b, 40);
        CHECK(moved.segmentFactor(Route::Tail) == fixed.segmentFactor(Route::Tail));
        CHECK(std::abs(moved.outputBound() - fixed.outputBound()) <= 1e-5 * fixed.outputBound());
    }
    CHECK(rejected > 20); // the rounds do reach the layout rule
}

TEST_CASE("a lane that lifts the punch lifts the bound of its hits", "[p4-eng-003][lanes][walk]") {
    // Three hits as loud as the punch, all at +12 dB: four times that level can reach the chain.
    ParamValues v = carrier(Layer::Punch, 0.0f);
    v.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
    v.set(pid::retrig(pid::RetrigSlot::Count), 3.0f);
    v.set(pid::retrig(pid::RetrigSlot::Level), 0.0f);
    v.set(pid::bell(0, pid::BellSlot::Enabled), 1.0f);
    v.set(pid::bell(0, pid::BellSlot::Route), static_cast<float>(Route::Punch));
    v.set(pid::bell(0, pid::BellSlot::Gain), 0.0f);
    auto bound = [](const ParamValues& q) {
        LayerGraph graph;
        graph.prepare(kSr, 32, RenderQuality::Live);
        graph.configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 40);
        return graph.outputBound();
    };
    const double still = bound(v.quantised());
    CHECK(still >= 4.0);
    setLane(v, 0, level(Layer::Punch), 1.0f, 500.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}});
    const double top = static_cast<double>(ParamRegistry::instance().find(level(Layer::Punch))->max);
    REQUIRE(top > 0.0);
    CHECK(bound(v.quantised()) >= 0.999 * still * std::pow(10.0, top / 20.0));
    v.set(pid::lane(0, LaneSlot::Depth), -1.0f); // only downwards: nothing changes
    CHECK(bound(v.quantised()) == still);
}

TEST_CASE("a lane that lifts a level switches the clippers behind it to 8x", "[p4-eng-003][lanes][walk]") {
    auto clipFactor = [](const ParamValues& v) { return makeVoice(v, RenderQuality::Live, 40, 127, 150.0, kSr)->clipOversampling(); };
    ParamValues v = carrier(Layer::Tail, -12.0f);
    v.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 1.0f);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 0.0f);
    CHECK(clipFactor(v) == 4);
    ParamValues up = v;
    setLane(up, 0, level(Layer::Tail), 0.4f, 500.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}});
    CHECK(clipFactor(up) == 8);
    ParamValues down = up; // only ever quieter
    down.set(pid::lane(0, LaneSlot::Depth), -0.4f);
    CHECK(clipFactor(down) == 4);
    // Three hits at the punch's level times the lane.
    ParamValues hits = carrier(Layer::Punch, -12.0f);
    hits.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 1.0f);
    hits.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 0.0f);
    hits.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
    hits.set(pid::retrig(pid::RetrigSlot::Count), 3.0f);
    hits.set(pid::retrig(pid::RetrigSlot::Level), 0.0f);
    CHECK(clipFactor(hits) == 4);
    setLane(hits, 0, level(Layer::Punch), 0.2f, 500.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}});
    CHECK(clipFactor(hits) == 8);
    // A changed lane reaches the next note-on of a voice that has already described its graph.
    ParamValues chain = carrier(Layer::Tail, 0.0f);
    chain.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 1.0f);
    chain.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 0.0f);
    addShaper(chain, 0, Layer::Tail, 0);
    const auto heap = emptyVoice(RenderQuality::Live);
    KickVoice& voice = *heap;
    for (const bool lifted : {false, true, false}) {
        ParamValues now = chain;
        setLane(now, 0, outGain(0), lifted ? 0.33f : -0.33f, 500.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}});
        voice.setParams(now);
        voice.noteOn(40, 127);
        CHECK(voice.clipOversampling() == (lifted ? 8 : 4));
    }
}

// ------------------------------------------------------------------------------------- row 5b

TEST_CASE("the voice stays until the lane has ended and ends with voice.length", "[p4-eng-003][lanes][lifetime]") {
    for (const RenderQuality q : kAll)
        for (const bool shaper : {false, true}) {
            ParamValues v = carrier(Layer::Tail);
            v.set(pid::kVoiceLengthSec, 1.0f);
            v.set(pid::layer(Layer::Tail, LayerSlot::AmpHold), 20.0f);
            v.set(pid::layer(Layer::Tail, LayerSlot::AmpDecay), 20.0f);
            if (shaper) addShaper(v, 0, Layer::Tail, 0);
            auto endOf = [&](const ParamValues& p) {
                auto voice = makeVoice(p, q, kNote, 127, 150.0, kSr);
                std::vector<float> x(32);
                std::size_t n = 0;
                while (voice->isActive() && n < 96000) {
                    voice->process(x.data(), x.size());
                    n += x.size();
                }
                return n;
            };
            INFO(qualityName(q) << (shaper ? ", shaper output" : ", layer level"));
            CHECK(endOf(v) < 12000); // the envelopes alone
            setLane(v, 0, shaper ? outGain(0) : level(Layer::Tail), -0.5f, 700.0f, kFive);
            const std::size_t end = endOf(v);
            CHECK(end >= 33600);
            CHECK(end < 40000);
            v.set(pid::lane(0, LaneSlot::LengthMs), 2000.0f); // longer than the kick
            const std::size_t cut = endOf(v);
            CHECK(cut >= 48000);
            CHECK(cut <= 48000 + 64);
        }
}

TEST_CASE("without lanes a silent voice goes idle when it did before the lanes", "[p4-eng-003][lanes][lifetime]") {
    // All layers off: samples until isActive() turns false. The numbers are those of commit fd4cf96. Reference
    // with the bus clipper primes more than one sub-block and is idle before the first sample.
    struct Row {
        RenderQuality q;
        double sr;
        bool clip;
        int samples;
    };
    const Row rows[] = {{RenderQuality::Reference, 48000.0, false, 1}, {RenderQuality::Reference, 48000.0, true, 0},
                        {RenderQuality::Reference, 96000.0, false, 1}, {RenderQuality::Reference, 96000.0, true, 0},
                        {RenderQuality::Live, 48000.0, false, 1}, {RenderQuality::Live, 48000.0, true, 1},
                        {RenderQuality::Live, 96000.0, false, 1}, {RenderQuality::Live, 96000.0, true, 1},
                        {RenderQuality::LiveHq, 48000.0, false, 1}, {RenderQuality::LiveHq, 48000.0, true, 1},
                        {RenderQuality::LiveHq, 96000.0, false, 1}, {RenderQuality::LiveHq, 96000.0, true, 1},
                        {RenderQuality::Eco, 48000.0, false, 1}, {RenderQuality::Eco, 48000.0, true, 1},
                        {RenderQuality::Eco, 96000.0, false, 1}, {RenderQuality::Eco, 96000.0, true, 1}};
    for (const Row& row : rows) {
        ParamValues v = carrier(Layer::Tail);
        v.set(pid::layer(Layer::Tail, LayerSlot::Enabled), 0.0f);
        v.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), row.clip ? 1.0f : 0.0f);
        ParamValues target = v; // a lane on a layer that is off is no lane either
        setLane(target, 0, level(Layer::Tail), 0.3f, 400.0f, kFive);
        for (const ParamValues& p : {v, target}) {
            const auto voice = makeVoice(p, row.q, 36, 127, 150.0, row.sr);
            float x = 0.0f;
            int samples = 0;
            while (voice->isActive() && samples < 100000) {
                voice->process(&x, 1);
                ++samples;
            }
            INFO(qualityName(row.q) << " " << row.sr << " Hz, bus clipper " << row.clip);
            CHECK(samples == row.samples);
        }
    }
}

TEST_CASE("a swell that starts far below the idle floor is heard", "[p4-eng-003][lanes][lifetime]") {
    // Two shapers and the layer 24, 24 and 40 dB down: 130 dB under full scale until 500 ms.
    ParamValues v = carrier(Layer::Tail, -20.0f);
    v.set(pid::kVoiceLengthSec, 1.0f);
    addShaper(v, 0, Layer::Tail, 0);
    addShaper(v, 1, Layer::Tail, 1);
    addShaper(v, 2, Layer::Tail, 2);
    const std::vector<Point> late{{0.0f, 1.0f, 0.0f}, {0.625f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};
    setLane(v, 0, level(Layer::Tail), -1.0f, 800.0f, late);
    for (std::uint32_t g = 0; g < 3; ++g) setLane(v, 1 + g, outGain(g), -1.0f, 800.0f, late);
    for (const RenderQuality q : kAll) {
        INFO(qualityName(q));
        const auto x = render(v, q), still = render(lanesOff(v), q);
        CHECK(peakAbs(std::vector<float>(x.begin() + 2000, x.begin() + 20000)) < 1e-6f);
        const std::vector<float> a(x.begin() + 40000, x.begin() + 47000), b(still.begin() + 40000, still.begin() + 47000);
        CHECK(std::abs(levelDbfs(a.data(), a.size()) - levelDbfs(b.data(), b.size())) < 0.1);
        auto voice = makeVoice(v, q, kNote, 127, 150.0, kSr);
        std::vector<float> run(48000);
        voice->process(run.data(), 47000);
        CHECK(voice->isActive());
        voice->process(run.data(), 1064);
        CHECK_FALSE(voice->isActive());
    }
}

// ------------------------------------------------------------------------------------- notes over one another

TEST_CASE("a note-on in the middle of a lane starts its lanes again and leaves the old ones running", "[p4-eng-003][lanes][retrigger]") {
    ParamValues v = carrier(Layer::Tail);
    addShaper(v, 0, Layer::Tail, 0);
    setLane(v, 0, level(Layer::Tail), 0.2f, 300.0f, kFive);
    setLane(v, 1, outGain(0), -0.4f, 200.0f, kFive);
    ParamValues other = v;
    setLane(other, 0, level(Layer::Tail), -0.3f, 100.0f, {{0.0f, 1.0f, 0.5f}, {0.5f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f}});
    const auto first = render(v), second = render(other);
    constexpr std::size_t kAt = 5003, kFade = 144; // 3 ms
    const auto heap = emptyVoice(RenderQuality::Live);
    KickVoice& voice = *heap;
    voice.setParams(v);
    voice.noteOn(kNote, 127);
    std::vector<float> x(kAt + 20000);
    voice.process(x.data(), kAt);
    voice.setParams(other);
    voice.noteOn(kNote, 127);
    voice.process(x.data() + kAt, 20000);
    double worst = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        double want = static_cast<double>(first[i]);
        if (i >= kAt) {
            const double in = std::min(1.0, static_cast<double>(i - kAt + 1) / static_cast<double>(kFade + 1));
            want = (1.0 - in) * want + in * static_cast<double>(second[i - kAt]);
        }
        worst = std::max(worst, std::abs(static_cast<double>(x[i]) - want));
    }
    CHECK(worst < 1e-6);

    // Slots, as the engine uses them: each note keeps the lanes it started with.
    const auto slotHeap = emptyVoice(RenderQuality::Live);
    KickVoice& slots = *slotHeap;
    slots.setParams(v);
    slots.noteOnSlot(0, kNote, 127);
    std::vector<float> a(20000), b(20000);
    slots.processSlot(0, a.data(), 3000, false);
    slots.setParams(other);
    slots.noteOnSlot(1, kNote, 127);
    slots.processSlot(1, b.data(), 20000, false);
    slots.processSlot(0, a.data() + 3000, 17000, false);
    CHECK(std::equal(a.begin(), a.end(), first.begin()));
    CHECK(std::equal(b.begin(), b.end(), second.begin()));
    // The same slot again: nothing of the old lanes is left.
    slots.noteOnSlot(0, kNote, 127);
    slots.processSlot(0, a.data(), 20000, false);
    CHECK(std::equal(a.begin(), a.end(), second.begin()));
}

// ------------------------------------------------------------------------------------- row 6

namespace {

/// Six lanes at once: layers with and without a chain, hits, two shapers in one segment, the bus.
ParamValues busyKick() {
    ParamValues v = hollowPatch(6.0f);
    v.set(pid::kVoiceLengthSec, 0.5f);
    v.set(pid::layer(Layer::Punch, LayerSlot::Enabled), 1.0f);
    v.set(pid::layer(Layer::Noise, LayerSlot::Enabled), 1.0f);
    v.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
    v.set(pid::retrig(pid::RetrigSlot::Count), 2.0f);
    addShaper(v, 3, Layer::Tail, 0, 0.6f, 3.0f);
    v.set(pid::shaper(3, ShaperSlot::Route), static_cast<float>(Route::Bus));
    v.set(pid::shaper(3, ShaperSlot::Type), 1.0f);
    setLane(v, 1, outGain(1), -0.2f, 333.0f, kFive);
    setLane(v, 2, outGain(3), -0.15f, 171.0f, kFive);
    setLane(v, 3, level(Layer::Punch), -0.2f, 90.0f, kFive);
    setLane(v, 4, level(Layer::Noise), 0.2f, 250.0f, kFive);
    setLane(v, 5, level(Layer::Rumble), -0.1f, 400.0f, kFive);
    return v;
}

} // namespace

TEST_CASE("moving lanes give the same render at every block size", "[p4-eng-003][lanes][blocksize]") {
    const ParamValues v = busyKick();
    for (const double sr : {44100.0, 48000.0}) {
        const auto whole = render(v, RenderQuality::Live, 33, sr, 170.0, 1024);
        for (const std::size_t block : {1u, 17u, 64u, 333u}) {
            INFO(sr << " Hz, blocks of " << block);
            CHECK(firstDifference(render(v, RenderQuality::Live, 33, sr, 170.0, block), whole) == -1);
        }
    }
}

TEST_CASE("moving lanes give the same render at every block size: rates and qualities", "[p4-eng-003][lanes][blocksize][slow]") {
    const ParamValues v = busyKick();
    for (const double sr : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0})
        for (const RenderQuality q : kAll) {
            const auto whole = render(v, q, 33, sr, 170.0, 1024);
            for (const std::size_t block : {1u, 2u, 17u, 31u, 32u, 33u, 64u, 128u, 480u, 512u}) {
                INFO(sr << " Hz, " << qualityName(q) << ", blocks of " << block);
                CHECK(firstDifference(render(v, q, 33, sr, 170.0, block), whole) == -1);
            }
        }
}

TEST_CASE("the curve is right at every rate", "[p4-eng-003][lanes][slow]") {
    for (const double sr : {44100.0, 88200.0, 96000.0, 192000.0})
        for (const RenderQuality q : kAll) {
            ParamValues v = carrier(Layer::Tail);
            addShaper(v, 0, Layer::Tail, 0, 0.5f);
            addShaper(v, 1, Layer::Tail, 1);
            ParamValues w = v;
            setLane(v, 0, outGain(0), -0.4f, 400.0f, kFive);
            setLane(w, 0, level(Layer::Tail), 0.2f, 400.0f, kFive);
            checkCurve(v, outGain(0), q, kNote, sr);
            checkCurve(w, level(Layer::Tail), q, kNote, sr);
        }
}

// ------------------------------------------------------------------------------------- row 7, 7b

namespace {

/// A kick with a moving lane on each layer it plays and on each shaper output, `dbLevel` and `dbOutput` at depth 1.
ParamValues withLanes(ParamValues v, double dbLevel = -7.2, double dbOutput = -10.8) {
    auto depth = [](ParamId target, double db) {
        const ParamSpec& spec = *ParamRegistry::instance().find(target);
        return static_cast<float>(db / static_cast<double>(spec.max - spec.min));
    };
    std::uint32_t i = 0;
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l)
        if (v.getBool(pid::layer(static_cast<Layer>(l), LayerSlot::Enabled)))
            setLane(v, i++, level(static_cast<Layer>(l)), depth(level(static_cast<Layer>(l)), dbLevel),
                    130.0f + 70.0f * static_cast<float>(l), kFive);
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups && i < pid::kNumLanes; ++g)
        if (v.getBool(pid::shaper(g, ShaperSlot::Enabled))) setLane(v, i++, outGain(g), depth(outGain(g), dbOutput), 300.0f, kFive);
    return v;
}

/// The caps of row 7 and one kick's readings, in the same order.
enum Cap : std::size_t { kDistance, kCleanPeak, kLiveDc, kReferenceDc, kTruePeak, kNumCaps };
constexpr std::array<const char*, kNumCaps> kCapNames{"distance dB", "clean peak", "live DC", "reference DC", "true peak dB"};
using Readings = std::array<double, kNumCaps>;

bool inside(std::size_t cap, double x) {
    switch (cap) {
    case kDistance: return x <= equivalence::kLsdCapDb;
    case kCleanPeak: return x <= equivalence::kPeakCap;
    case kTruePeak: return x <= -0.1 + 0.001;
    default: return x < inv::kDcLimit;
    }
}

Readings readings(const ParamValues& v, int n) {
    const equivalence::Note note{n, kSr, 150.0, 127};
    const auto reference = equivalence::heardReference(v, note);
    REQUIRE(reference.ok);
    const auto d = equivalence::heardDistance(equivalence::heardLive(v, note), reference.x, kSr);
    REQUIRE(d.ok());
    return {d.lsdDb, equivalence::cleanPeaks(v, note).staged, inv::dcAfter100ms(render(v, RenderQuality::Live, n), kSr),
            inv::dcAfter100ms(reference.x, kSr), truePeakDb4x(reference.x, kSr)};
}

/// Both lists below hold readings, and today's reading may not pass its own by more than this. Clang Release, clang
/// with ASan and GCC 13 give the same four digits; the 5 percent are for other compilers and maths libraries.
constexpr double kReadingMargin = 1.05;

/// The kicks left out of one cap of row 7 (D-576), with the reading without lanes on the day of the entry. An entry
/// excuses this cap only. The list may only shrink: a kick back inside its cap fails until its line is gone.
struct LeftOut {
    const char* name;
    int note;
    Cap cap;
    double reading;
};
const std::vector<LeftOut> kLeftOut{
    {"all_layers_default", 36, kDistance, 1.005},
    {"asym_diode_dc", 29, kDistance, 3.802},
    {"asym_diode_dc", 29, kLiveDc, 0.02877},
    {"asym_diode_dc", 36, kDistance, 3.449},
    {"asym_diode_dc", 36, kLiveDc, 0.02622},
    {"asym_diode_dc as saved", 29, kDistance, 4.599},
    {"asym_diode_dc as saved", 29, kLiveDc, 0.0902},
    {"asym_diode_dc as saved", 36, kDistance, 4.856},
    {"asym_diode_dc as saved", 36, kLiveDc, 0.0916},
    {"decay_short_clipped", 29, kDistance, 5.201},
    {"decay_short_clipped", 36, kDistance, 3.531},
    {"decay_short_sine", 29, kDistance, 1.227},
    {"decay_short_sine", 36, kDistance, 1.179},
    {"effects_all_on", 29, kDistance, 5.139},
    {"effects_all_on", 29, kCleanPeak, 0.2141},
    {"effects_all_on", 29, kLiveDc, 0.003047},
    {"effects_all_on", 36, kDistance, 5.507},
    {"effects_all_on", 36, kCleanPeak, 0.1879},
    {"effects_all_on", 36, kLiveDc, 0.0125},
    {"eq_stack_extreme", 29, kDistance, 18.94},
    {"eq_stack_extreme", 29, kCleanPeak, 1.031e+11},
    {"eq_stack_extreme", 29, kLiveDc, 0.01449},
    {"eq_stack_extreme", 36, kDistance, 5.101},
    {"eq_stack_extreme", 36, kCleanPeak, 1.718e+11},
    {"eq_stack_extreme", 36, kLiveDc, 0.009902},
    {"heavy_drive_chain", 29, kDistance, 3.899},
    {"heavy_drive_chain", 36, kDistance, 2.784},
    {"heavy_drive_chain", 36, kLiveDc, 0.007259},
    {"layer_noise_seeded", 29, kDistance, 1.995},
    {"layer_noise_seeded", 36, kDistance, 1.995},
    {"layer_tick_saw", 29, kDistance, 6.224},
    {"layer_tick_saw", 36, kDistance, 6.244},
    {"layer_tok_square", 29, kDistance, 1.784},
    {"layer_tok_square", 36, kDistance, 1.787},
    {"normalise_boost", 29, kDistance, 31.91},
    {"normalise_boost", 36, kDistance, 29.37},
    {"retrig_hits_repitch", 29, kCleanPeak, 0.0321},
    {"retrig_hits_repitch", 36, kCleanPeak, 0.03276},
    {"reverb_fdn_long", 29, kLiveDc, 0.005956},
    {"reverb_fdn_long", 36, kLiveDc, 0.006028},
    {"euphoric_01", 29, kDistance, 2.137},
    {"euphoric_01", 36, kDistance, 2.877},
    {"frenchcore_01", 29, kDistance, 1.74},
    {"frenchcore_01", 36, kDistance, 2.471},
    {"raw_01", 29, kDistance, 2.364},
    {"raw_01", 36, kDistance, 2.58},
    {"zaag_01", 29, kCleanPeak, 0.01789},
};

/// Fixture kicks where a lane breaks the rule of row 7 (D-577): it takes a kick over a cap that is inside it without
/// lanes, or, lowering, makes the reading of a cap in kLeftOut worse. Same discipline; no bundled preset may be here.
/// Three readings on the day of the entry: without lanes, with them, and with every moved level held at the furthest
/// value its lane reaches.
enum class Cause {
    Constant,        ///< the constant change is as bad or worse: the kick's own mismatch (live against reference
                     ///< P4-ENG-002, live DC P4-ENG-001), checked in every run
    ConstantOnTheWay, ///< clipper at +30 dB: a constant -3 dB, which the lane passes through, reads 5.94 dB
    Disperser,       ///< 32 stages live, 64 in Reference (D-446): 0.48 dB without it; a constant change of the punch
                     ///< alone reads up to 6.02 dB
    Normaliser,      ///< the loudness normaliser runs in Reference only and boosts a lowered kick more there: at most
                     ///< 0.14 dB without it. The constant change is so quiet that the normaliser leaves it alone
    Movement,        ///< the tail lane moves a 43.65 Hz note: its sidebands reach below 13 Hz, which the DC reading over
                     ///< 0.3 s takes in and the 7 Hz DC blocker lets through. See the case with the layers added up by hand
};
struct LaneBreaks {
    const char* name;
    int note;
    Cap cap;
    bool lifts;
    double still, reading, constant;
    Cause cause;
};
const std::vector<LaneBreaks> kLaneBreaks{
    {"decay_short_clipped", 36, kDistance, false, 3.531, 4.308, 3.125, Cause::ConstantOnTheWay},
    {"effects_all_on", 29, kDistance, false, 5.139, 5.298, 4.712, Cause::Disperser},
    {"heavy_drive_chain", 29, kLiveDc, false, 0.000831, 0.001819, 0.01184, Cause::Constant},
    {"layer_tick_saw", 29, kDistance, false, 6.224, 6.245, 6.307, Cause::Constant},
    {"normalise_boost", 29, kDistance, false, 31.91, 33.42, 0.07863, Cause::Normaliser},
    {"normalise_boost", 36, kDistance, false, 29.37, 30.9, 0.0619, Cause::Normaliser},
    {"retrig_hits_repitch", 29, kLiveDc, false, 0.0004518, 0.001032, 0.0001922, Cause::Movement},
    {"reverb_plate_wet", 29, kLiveDc, true, 0.0006799, 0.00105, 0.001322, Cause::Constant},
    {"reverb_plate_wet", 36, kLiveDc, true, 0.0006799, 0.00105, 0.001322, Cause::Constant},
};

/// all_layers_default is borderline (D-577): with lowering lanes at note 29 its live DC is 9.91e-4 against 1e-3, and
/// without lanes at note 36 its distance is 1.005 against 1.0 dB. For these two readings alone either side of the cap
/// passes, up to 2 percent above it. Its lifting lanes at note 36 read 1.056 and have a bound of their own, because the
/// kick may be inside the cap without lanes on another compiler.
enum class With { NoLanes, Lowering, Lifting };
bool borderline(const std::string& name, int note, std::size_t cap, With with) {
    return name == "all_layers_default" && ((note == 29 && cap == kLiveDc && with == With::Lowering) ||
                                            (note == 36 && cap == kDistance && with == With::NoLanes));
}
constexpr double kBorderlineLifting = 1.056;
double borderlineLimit(std::size_t cap) { return 1.02 * (cap == kDistance ? equivalence::kLsdCapDb : inv::kDcLimit); }

/// The kick with every level that a lane moves held at the furthest value the lane reaches.
ParamValues constantChange(const ParamValues& moved, bool lifts) {
    const ParamValues q = moved.quantised();
    ParamValues v = lanesOff(moved);
    auto hold = [&](ParamId target) {
        double furthest = 0.0;
        for (int i = 0; i <= 6000; ++i) {
            const double db = expectedDb(q, target, 1e-4 * i);
            furthest = lifts ? std::max(furthest, db) : std::min(furthest, db);
        }
        v.set(target, v.get(target) + static_cast<float>(furthest));
    };
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l) hold(level(static_cast<Layer>(l)));
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) hold(outGain(g));
    return v;
}

/// The corpus of the row 7 cases. asym_diode_dc stores Bias 0.7, which sounds since D-646: its readings from
/// before keep the kick they were taken from, the fixture at Bias 0, under its name. The fixture as saved is one
/// kick more, with entries of its own.
constexpr const char* kBiasedAsSaved = "asym_diode_dc as saved";
const std::vector<CorpusEntry>& kicks() {
    static const std::vector<CorpusEntry> all = [] {
        std::vector<CorpusEntry> v = corpus();
        const auto diode = std::find_if(v.begin(), v.end(), [](const CorpusEntry& e) { return e.name == "asym_diode_dc"; });
        if (diode == v.end()) return v; // corpusEntry() names it missing
        CorpusEntry saved = *diode;
        saved.name = kBiasedAsSaved;
        diode->effective.set(pid::shaper(0, ShaperSlot::Bias), 0.0f);
        v.push_back(std::move(saved));
        return v;
    }();
    return all;
}

const CorpusEntry& corpusEntry(const std::string& name) {
    for (const CorpusEntry& e : kicks())
        if (e.name == name) return e;
    FAIL("no preset " << name);
    return corpus().front();
}

constexpr double kLiftDb = 6.0; ///< of the lifting lanes, on every layer level and every shaper output

/// Bundled presets with lanes of their own (contract zaag-bundled, D-591). The row 7 cases below play the test's
/// lanes in place of a preset's own, which for these is a kick nobody ships; they are judged as saved instead.
/// `distance` is live against reference on the day of the entry, notes 24 to 47; 0: inside the cap.
struct OwnLanes {
    const char* name;
    std::array<double, 24> distance;
};
const std::vector<OwnLanes> kOwnLanes{
    {"zaag_02", {4.367, 4.225, 4.655, 4.128, 4.101, 4.076, 4.712, 4.165, 4.841, 4.133, 4.969, 4.828,
                 4.832, 5.175, 4.632, 4.596, 5.086, 4.853, 4.767, 5.208, 5.418, 5.166, 4.949, 4.537}},
    {"zaag_03", {3.941, 4.018, 4.051, 3.909, 3.889, 4.201, 4.142, 4.345, 4.477, 3.750, 3.996, 3.793,
                 4.034, 4.466, 4.264, 4.479, 4.196, 4.272, 3.908, 3.874, 3.689, 4.617, 4.806, 5.041}},
    {"uptempo_02", {3.063, 3.159, 3.154, 3.072, 3.434, 3.321, 3.165, 3.017, 3.056, 3.178, 3.235, 3.143,
                    3.142, 3.498, 3.675, 3.611, 3.545, 3.626, 3.600, 3.440, 3.346, 4.561, 4.649, 4.812}},
    {"uptempo_03", {3.103, 3.470, 3.165, 3.735, 3.412, 3.962, 3.851, 3.803, 3.516, 3.868, 3.729, 3.940,
                    3.701, 3.943, 4.490, 3.979, 4.022, 4.056, 4.224, 3.892, 4.357, 3.983, 4.373, 4.508}},
    {"uptempo_04", {4.794, 4.802, 5.102, 4.871, 4.701, 5.099, 5.568, 5.129, 5.808, 5.318, 5.274, 5.144,
                    5.702, 5.453, 5.582, 5.295, 5.210, 5.312, 5.700, 5.387, 5.396, 5.267, 6.122, 6.106}},
    {"uptempo_05", {3.369, 3.357, 3.534, 3.760, 3.471, 3.526, 4.009, 3.931, 4.070, 3.589, 3.489, 4.088,
                    3.910, 3.509, 3.495, 3.682, 3.621, 3.544, 5.377, 3.785, 3.712, 3.853, 4.304, 4.847}},
    {"uptempo_06", {2.353, 2.578, 2.570, 2.703, 2.816, 2.794, 2.552, 2.803, 2.852, 2.740, 2.806, 2.915,
                    2.680, 2.873, 3.211, 2.786, 2.503, 2.858, 3.008, 2.986, 3.232, 3.114, 3.304, 3.087}},
    {"uptempo_07", {3.121, 3.819, 2.672, 3.231, 4.032, 2.672, 3.320, 2.826, 2.721, 3.881, 2.964, 2.890,
                    3.602, 2.616, 2.957, 4.036, 4.128, 2.811, 3.330, 3.110, 3.072, 3.965, 4.002, 2.440}},
    {"uptempo_08", {2.729, 2.469, 2.557, 3.397, 2.387, 2.443, 2.788, 3.775, 3.269, 3.052, 2.823, 3.209,
                    3.873, 4.314, 4.232, 3.940, 4.130, 4.013, 4.363, 3.734, 3.881, 3.929, 3.857, 4.353}},
    {"uptempo_09", {3.521, 3.522, 3.687, 3.798, 3.623, 3.463, 3.207, 3.636, 3.519, 3.574, 3.427, 3.590,
                    3.459, 3.798, 3.537, 3.698, 3.640, 3.374, 3.498, 3.460, 3.990, 3.893, 3.504, 4.393}},
    {"uptempo_10", {3.106, 3.117, 3.447, 3.247, 3.587, 3.295, 3.178, 3.024, 3.226, 3.467, 3.633, 3.432,
                    3.236, 3.405, 3.692, 3.825, 3.822, 3.634, 3.386, 3.502, 3.706, 4.289, 3.780, 4.237}},
    {"uptempo_11", {3.467, 3.744, 3.728, 3.924, 3.858, 4.034, 4.280, 4.020, 4.291, 4.378, 4.200, 4.675,
                    4.393, 4.244, 4.245, 4.101, 4.483, 4.318, 4.198, 4.891, 4.095, 4.051, 3.802, 4.564}},
};

/// Readings over the rule of D-585, for this kick and these notes alone: 3.687 against 3.662 dB on the way, 3.636 against 3.578 (D-666).
struct PinnedOnTheWay {
    std::string_view name;
    int note;
    double distance;
};
constexpr std::array<PinnedOnTheWay, 2> kPinnedOnTheWay{{{"uptempo_09", 26, 3.687}, {"uptempo_09", 31, 3.636}}};

/// Live DC of a kick as saved in times the limit for a shipped kick (P4-ENG-001), 1e-3 x max(1, peak).
double liveDcOfLimit(const ParamValues& v, int note, double sr) {
    const auto x = render(v, RenderQuality::Live, note, sr);
    return inv::dcAfter100ms(x, sr) / (inv::kDcLimit * std::max(1.0, static_cast<double>(inv::maxAbs(x))));
}

/// Bundled presets over that limit away from 48 kHz (D-599), at 44.1, 88.2 and 96 kHz, notes 24 to 47. An entry
/// excuses one note at one rate, up to 5 percent above its reading, and has to go once the kick is as far inside.
struct OverAtRate {
    const char* name;
    double sr;
    int note;
    double ofLimit;
};
const std::vector<OverAtRate> kOverAtRate{
    {"zaag_02", 88200.0, 26, 1.33},
    {"zaag_02", 88200.0, 30, 1.21},
    {"zaag_02", 88200.0, 34, 2.14},
    {"zaag_02", 88200.0, 45, 2.66},
    {"zaag_02", 96000.0, 26, 1.21},
    {"zaag_02", 96000.0, 30, 1.2},
    {"zaag_02", 96000.0, 34, 2.12},
    {"zaag_02", 96000.0, 38, 1.08},
    {"zaag_02", 96000.0, 45, 2.78},
    {"zaag_03", 44100.0, 28, 1.12},
    {"zaag_03", 88200.0, 28, 1.08},
    {"zaag_03", 96000.0, 28, 1.15},
};

/// The same at 48 kHz, since every run of shapers is band-limited (P3-DSP-026B); before that, all notes were inside.
/// Accepted by Joan on 27 December 2026 (D-670).
struct OverAt48 {
    const char* name;
    int note;
    double ofLimit;
};
const std::vector<OverAt48> kOverAt48{
    {"zaag_02", 34, 1.06}, {"zaag_02", 37, 1.47}, {"zaag_02", 44, 1.40}, {"zaag_02", 45, 1.51}, {"zaag_03", 28, 1.08},
};

/// A bundled preset with a lane that acts on a level that sounds, however little or late it moves.
bool hasOwnLanes(const CorpusEntry& e) {
    if (e.fixture) return false;
    const ParamValues q = e.effective.quantised();
    auto acts = [&](ParamId target, ParamId enabled) {
        if (!q.getBool(enabled)) return false;
        for (std::uint32_t i = 0; i < pid::kNumLanes; ++i)
            if (laneMoves(q, i, target) && std::fpclassify(q.get(pid::lane(i, LaneSlot::Depth))) != FP_ZERO) return true;
        return false;
    };
    bool any = false;
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l)
        any = any || acts(level(static_cast<Layer>(l)), pid::layer(static_cast<Layer>(l), LayerSlot::Enabled));
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) any = any || acts(outGain(g), pid::shaper(g, ShaperSlot::Enabled));
    return any;
}

/// Every bundled preset is judged either with the test's lanes or as saved.
void checkAllJudged(std::size_t withTestLanes) {
    std::size_t bundled = 0;
    for (const CorpusEntry& e : corpus()) bundled += e.fixture ? 0u : 1u;
    CHECK(withTestLanes == bundled - kOwnLanes.size());
    // By name, so that none of the presets the cases were written for can leave them.
    for (const char* name : {"euphoric_01", "frenchcore_01", "gabber_01", "raw_01", "uptempo_01", "zaag_01"}) {
        INFO(name);
        CHECK_FALSE(hasOwnLanes(corpusEntry(name)));
    }
}

} // namespace

namespace {

/// Row 7 on every audible corpus kick of one directory at notes 29 and 36: without lanes, lowering and lifting.
void checkRow7(bool fixtures) {
    std::size_t leftOut = 0, breaks = 0, liftedLevels = 0, liftedOutputs = 0, judged = 0;
    for (const CorpusEntry& e : kicks()) {
        if (e.fixture != fixtures || e.silentByDesign() || hasOwnLanes(e)) continue;
        ++judged;
        const ParamValues still = lanesOff(e.effective), lowered = withLanes(still), lifted = withLanes(still, kLiftDb, kLiftDb);
        for (std::uint32_t l = 0; l < pid::kNumLayers; ++l)
            liftedLevels += highestLevelDb(lifted, level(static_cast<Layer>(l))) > still.get(level(static_cast<Layer>(l))) + 5.0f ? 1u : 0u;
        for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g)
            liftedOutputs += highestLevelDb(lifted, outGain(g)) > still.get(outGain(g)) + 5.0f ? 1u : 0u;
        for (const int note : {29, 36}) {
            const Readings base = readings(still, note), low = readings(lowered, note), high = readings(lifted, note);
            for (std::size_t cap = 0; cap < kNumCaps; ++cap) {
                std::printf("row 7 | %s | %d | %s | %.4g | %.4g | %.4g\n", e.name.c_str(), note, kCapNames[cap], base[cap], low[cap], high[cap]);
                INFO(e.name << " note " << note << ", " << kCapNames[cap] << ": " << base[cap] << " without lanes, " << low[cap]
                            << " lowering, " << high[cap] << " lifting");
                const auto entry = std::find_if(kLeftOut.begin(), kLeftOut.end(), [&](const LeftOut& x) {
                    return e.name == x.name && note == x.note && cap == x.cap;
                });
                const bool listed = entry != kLeftOut.end();
                leftOut += listed ? 1u : 0u;
                const bool edge = borderline(e.name, note, cap, With::NoLanes);
                if (edge) CHECK(base[cap] <= borderlineLimit(cap));
                else CHECK(inside(cap, base[cap]) != listed); // over a cap: in the list; inside it: not in the list
                if (listed && !edge) CHECK(base[cap] <= kReadingMargin * entry->reading);
                if (edge) CHECK(high[cap] <= kReadingMargin * kBorderlineLifting);
                for (const bool lifts : {false, true}) {
                    const double x = lifts ? high[cap] : low[cap];
                    // A kick left out of this cap: lowering makes it no worse, lifting is only printed.
                    const bool good = listed ? lifts || x <= base[cap] : inside(cap, x) || (borderline(e.name, note, cap, lifts ? With::Lifting : With::Lowering) &&
                                                                                                          x <= borderlineLimit(cap));
                    const auto known = std::find_if(kLaneBreaks.begin(), kLaneBreaks.end(), [&](const LaneBreaks& b) {
                        return e.name == b.name && note == b.note && cap == b.cap && lifts == b.lifts;
                    });
                    INFO((lifts ? "lifting" : "lowering"));
                    CHECK(good != (known != kLaneBreaks.end()));
                    if (known == kLaneBreaks.end()) continue;
                    ++breaks;
                    const double constant = readings(constantChange(lifts ? lifted : lowered, lifts), note)[cap];
                    std::printf("lane breaks | %s | %d | %s | %s | %.4g | %.4g | %.4g\n", e.name.c_str(), note, kCapNames[cap],
                                lifts ? "lifting" : "lowering", base[cap], x, constant);
                    INFO("constant change of the same size: " << constant);
                    CHECK(x <= kReadingMargin * known->reading);
                    CHECK((constant >= x) == (known->cause == Cause::Constant));
                }
            }
        }
    }
    // Every line of both lists names a kick of the corpus.
    auto isFixture = [](const char* name) { return corpusEntry(name).fixture; };
    CHECK(leftOut == static_cast<std::size_t>(std::count_if(kLeftOut.begin(), kLeftOut.end(), [&](const LeftOut& x) { return isFixture(x.name) == fixtures; })));
    CHECK(breaks == (fixtures ? kLaneBreaks.size() : 0u));
    if (!fixtures) checkAllJudged(judged);
    CHECK(liftedLevels >= 6);
    CHECK(liftedOutputs >= 4);
}

} // namespace

TEST_CASE("row 7: live against reference, DC and true peak while lanes move, bundled presets", "[p4-eng-003][lanes][equivalence]") {
    checkRow7(false);
}

TEST_CASE("row 7: live against reference, DC and true peak while lanes move, fixture presets", "[p4-eng-003][lanes][equivalence]") {
    checkRow7(true);
}

// Row 7 over notes 24 to 47 (D-585): a reading over its cap may be no worse than the worst constant level the lanes
// pass through, at the same note.
namespace {

double reading(const ParamValues& v, int note, std::size_t cap) {
    if (cap == kLiveDc) return inv::dcAfter100ms(render(v, RenderQuality::Live, note), kSr);
    if (cap == kCleanPeak) return equivalence::cleanPeaks(v, equivalence::Note{note, kSr, 150.0, 127}).staged;
    return readings(v, note)[cap];
}

/// The kick with every level that a lane moves held where the lanes are at one moment.
ParamValues heldAt(const ParamValues& moved, double seconds) {
    const ParamValues q = moved.quantised();
    ParamValues v = lanesOff(moved);
    auto hold = [&](ParamId target) { v.set(target, v.get(target) + static_cast<float>(expectedDb(q, target, seconds))); };
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l) hold(level(static_cast<Layer>(l)));
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) hold(outGain(g));
    return v;
}

/// The worst reading over the levels the lanes pass through, and without lanes. Stops at the first one of `enough`.
double worstOnTheWay(const ParamValues& moved, int note, std::size_t cap, double enough) {
    constexpr int kMoments = 96;
    constexpr double kLongestLane = 0.48; // the last lane of withLanes() ends here
    double worst = reading(lanesOff(moved), note, cap);
    for (int i = 0; i <= kMoments && worst < enough; ++i)
        worst = std::max(worst, reading(heldAt(moved, kLongestLane * i / kMoments), note, cap));
    return worst;
}

double capLimit(std::size_t cap) {
    return cap == kDistance ? equivalence::kLsdCapDb : cap == kCleanPeak ? equivalence::kPeakCap : inv::kDcLimit;
}

/// Readings that break the rule because the level moves (45 on the day of the entry), and those less than half a
/// percent under it (11), which another compiler may put on the other side. An entry excuses one kick, note, cap and
/// direction. It fails 5 percent above its figure, and when it is more than 1 percent inside the rule again.
struct MovementBreak {
    const char* name;
    int note;
    Cap cap;
    bool lifts;
    double reading;
};
const std::vector<MovementBreak> kMovementBreaks{
    {"all_layers_default", 25, kLiveDc, false, 0.001637},
    {"all_layers_default", 26, kLiveDc, false, 0.001724},
    {"asym_diode_dc", 24, kLiveDc, true, 0.02998},
    {"asym_diode_dc", 29, kLiveDc, true, 0.03026},
    {"asym_diode_dc", 30, kLiveDc, true, 0.03301},
    {"asym_diode_dc", 31, kLiveDc, true, 0.0324},
    {"asym_diode_dc", 32, kLiveDc, true, 0.02919},
    {"asym_diode_dc", 41, kDistance, true, 4.327},
    {"asym_diode_dc", 42, kDistance, true, 4.201},
    {"asym_diode_dc", 43, kDistance, true, 4.163},
    {"asym_diode_dc", 46, kDistance, true, 4.034},
    {"decay_short_clipped", 25, kDistance, false, 7.126},
    {"decay_short_clipped", 27, kDistance, true, 7.061},
    {"decay_short_clipped", 28, kDistance, true, 8.815},
    {"decay_short_clipped", 30, kDistance, true, 8.802},
    {"decay_short_clipped", 34, kDistance, true, 6.405},
    {"decay_short_clipped", 43, kDistance, true, 6.24},
    {"decay_short_clipped", 46, kDistance, false, 4.481},
    {"decay_short_sine", 24, kDistance, false, 1.257},
    {"decay_short_sine", 25, kDistance, true, 1.539},
    {"decay_short_sine", 26, kDistance, true, 1.495},
    {"effects_all_on", 27, kLiveDc, true, 0.003408},
    {"effects_all_on", 37, kLiveDc, true, 0.01023},
    {"effects_all_on", 38, kLiveDc, false, 0.002369},
    {"eq_stack_extreme", 32, kLiveDc, true, 0.01108},
    {"eq_stack_extreme", 36, kLiveDc, true, 0.01177},
    {"eq_stack_extreme", 40, kLiveDc, true, 0.01375},
    {"eq_stack_extreme", 42, kCleanPeak, true, 1.632e+12},
    {"eq_stack_extreme", 44, kLiveDc, true, 0.0132},
    {"eq_stack_extreme", 45, kLiveDc, true, 0.01443},
    {"heavy_drive_chain", 25, kLiveDc, false, 0.03452},
    {"layer_punch_triangle_repitch", 24, kDistance, false, 1.041},
    {"layer_punch_triangle_repitch", 26, kDistance, true, 1.179},
    {"layer_tick_saw", 30, kDistance, false, 6.305},
    {"layer_tick_saw", 45, kDistance, true, 4.375},
    {"layer_tick_saw", 46, kDistance, false, 2.548},
    {"normalise_boost", 29, kDistance, false, 33.42},
    {"normalise_boost", 31, kDistance, false, 33.85},
    {"normalise_boost", 32, kDistance, false, 32.46},
    {"normalise_boost", 34, kDistance, false, 30.59},
    {"normalise_boost", 36, kDistance, false, 30.9},
    {"normalise_boost", 37, kDistance, false, 30.91},
    {"normalise_boost", 38, kDistance, false, 31.14},
    {"normalise_boost", 39, kDistance, false, 31.72},
    {"retrig_hits_repitch", 25, kLiveDc, true, 0.001531},
    {"retrig_hits_repitch", 25, kLiveDc, false, 0.001405},
    {"retrig_hits_repitch", 26, kLiveDc, false, 0.001804},
    {"retrig_hits_repitch", 29, kLiveDc, false, 0.001032},
    {"reverb_fdn_long", 24, kLiveDc, true, 0.02212},
    {"reverb_fdn_long", 25, kLiveDc, true, 0.02427},
    {"reverb_fdn_long", 27, kLiveDc, true, 0.02526},
    {"reverb_fdn_long", 28, kLiveDc, true, 0.0198},
    {"reverb_fdn_long", 33, kLiveDc, true, 0.02406},
    {"reverb_fdn_long", 46, kLiveDc, true, 0.00873},
    {"uptempo_01", 38, kLiveDc, true, 0.001268},
    {"zaag_01", 24, kCleanPeak, true, 0.06487},
};
constexpr double kTie = 0.995;    ///< printed from here on, for the list
constexpr double kKeepsIt = 0.99; ///< an entry under this share of its limit has to leave the list

void checkRow7Rule(bool fixtures, int firstNote, int lastNote) {
    std::size_t listed = 0, judged = 0;
    for (const CorpusEntry& e : kicks()) {
        if (e.fixture != fixtures || e.silentByDesign() || hasOwnLanes(e)) continue;
        ++judged;
        const ParamValues still = lanesOff(e.effective);
        for (int note = firstNote; note <= lastNote; ++note)
            for (const bool lifts : {false, true}) {
                const ParamValues moved = lifts ? withLanes(still, kLiftDb, kLiftDb) : withLanes(still);
                const Readings r = readings(moved, note);
                for (std::size_t cap = 0; cap < kNumCaps; ++cap) {
                    INFO(e.name << " note " << note << ", " << kCapNames[cap] << (lifts ? ", lifting: " : ", lowering: ") << r[cap]);
                    if (cap == kReferenceDc || cap == kTruePeak) {
                        CHECK(inside(cap, r[cap]));
                        continue;
                    }
                    const auto entry = std::find_if(kMovementBreaks.begin(), kMovementBreaks.end(), [&](const MovementBreak& b) {
                        return e.name == b.name && note == b.note && cap == b.cap && lifts == b.lifts;
                    });
                    const bool known = entry != kMovementBreaks.end();
                    listed += known ? 1u : 0u;
                    if (r[cap] < kKeepsIt * capLimit(cap)) {
                        CHECK_FALSE(known);
                        continue;
                    }
                    const double limit = std::max(capLimit(cap), worstOnTheWay(moved, note, cap, r[cap] / kKeepsIt));
                    if (r[cap] > kTie * limit)
                        std::printf("row 7 rule | %s | %d | %s | %s | %.4g | limit %.4g\n", e.name.c_str(), note, kCapNames[cap],
                                    lifts ? "lifting" : "lowering", r[cap], limit);
                    INFO("cap, or the worst constant level on the way: " << limit);
                    if (known) {
                        CHECK(r[cap] > kKeepsIt * limit);
                        CHECK(r[cap] <= kReadingMargin * entry->reading);
                    } else {
                        CHECK((inside(cap, r[cap]) || r[cap] <= limit));
                    }
                }
            }
    }
    if (!fixtures) checkAllJudged(judged);
    // Every line of the list names a kick of the corpus and a note that is tested.
    CHECK(listed == static_cast<std::size_t>(std::count_if(kMovementBreaks.begin(), kMovementBreaks.end(), [&](const MovementBreak& b) {
              return corpusEntry(b.name).fixture == fixtures && b.note >= firstNote && b.note <= lastNote;
          })));
    for (const MovementBreak& b : kMovementBreaks) CHECK((b.note >= 24 && b.note <= 47));
}

} // namespace

TEST_CASE("row 7: a lane is no worse than the constant levels on its way, bundled presets", "[p4-eng-003][lanes][equivalence]") {
    checkRow7Rule(false, 26, 26);
    checkRow7Rule(false, 38, 38);
}

TEST_CASE("row 7: a lane is no worse than the constant levels on its way, bundled presets, every note", "[p4-eng-003][lanes][equivalence][slow]") {
    checkRow7Rule(false, 24, 47);
}

TEST_CASE("row 7: a lane is no worse than the constant levels on its way, fixture presets, notes 24 to 27", "[p4-eng-003][lanes][equivalence][slow]") {
    checkRow7Rule(true, 24, 27);
}

TEST_CASE("row 7: a lane is no worse than the constant levels on its way, fixture presets, notes 28 to 31", "[p4-eng-003][lanes][equivalence][slow]") {
    checkRow7Rule(true, 28, 31);
}

TEST_CASE("row 7: a lane is no worse than the constant levels on its way, fixture presets, notes 32 to 35", "[p4-eng-003][lanes][equivalence][slow]") {
    checkRow7Rule(true, 32, 35);
}

TEST_CASE("row 7: a lane is no worse than the constant levels on its way, fixture presets, notes 36 to 39", "[p4-eng-003][lanes][equivalence][slow]") {
    checkRow7Rule(true, 36, 39);
}

TEST_CASE("row 7: a lane is no worse than the constant levels on its way, fixture presets, notes 40 to 43", "[p4-eng-003][lanes][equivalence][slow]") {
    checkRow7Rule(true, 40, 43);
}

TEST_CASE("row 7: a lane is no worse than the constant levels on its way, fixture presets, notes 44 to 47", "[p4-eng-003][lanes][equivalence][slow]") {
    checkRow7Rule(true, 44, 47);
}

namespace {

std::vector<std::string> ownLanesNames() {
    std::vector<std::string> names;
    for (const OwnLanes& o : kOwnLanes) names.push_back(o.name);
    return names;
}

void checkAsSaved(const std::string& preset) {
    std::size_t found = 0, over48 = 0;
    std::ptrdiff_t pinned = 0;
    for (const CorpusEntry& e : corpus()) {
        const auto own = std::find_if(kOwnLanes.begin(), kOwnLanes.end(), [&](const OwnLanes& o) { return e.name == o.name; });
        INFO(e.name);
        if (own == kOwnLanes.end() || e.name != preset) continue;
        ++found;
        for (int note = 24; note <= 47; ++note) {
            const Readings r = readings(e.effective, note);
            const double peak = inv::maxAbs(render(e.effective, RenderQuality::Live, note));
            const double listed = own->distance[static_cast<std::size_t>(note - 24)];
            std::printf("row 7 as saved | %s | %d | %.4g dB | live DC %.4g, of its limit %.3f | clean %.3g | reference DC %.3g | true peak %.3f\n",
                        e.name.c_str(), note, r[kDistance], r[kLiveDc], r[kLiveDc] / (inv::kDcLimit * std::max(1.0, peak)), r[kCleanPeak],
                        r[kReferenceDc], r[kTruePeak]);
            INFO("note " << note << ", distance " << r[kDistance] << " dB, listed " << listed << ", live DC " << r[kLiveDc] << " at a peak of " << peak);
            CHECK(inside(kCleanPeak, r[kCleanPeak]));
            CHECK(inside(kReferenceDc, r[kReferenceDc]));
            CHECK(inside(kTruePeak, r[kTruePeak]));
            // The rule for a shipped kick (P4-ENG-001); the plain cap of row 7 belongs to the test's lanes.
            const auto over = std::find_if(kOverAt48.begin(), kOverAt48.end(), [&](const OverAt48& o) { return e.name == o.name && o.note == note; });
            const double ofLimit = r[kLiveDc] / (inv::kDcLimit * std::max(1.0, peak));
            if (over == kOverAt48.end()) {
                CHECK(ofLimit < allowedLiveDc(e, note, kSr));
                if (listedLiveDc(e, note, kSr) > 0.0) {
                    CHECK(ofLimit > 1.0 / kBundledDcMargin); // well inside: 0 in the list
                    CHECK(listedLiveDc(e, note, kSr) < 1.3 * ofLimit); // a row far above its reading: enter it again
                }
            } else {
                ++over48;
                CHECK(ofLimit <= kReadingMargin * over->ofLimit);
                CHECK(ofLimit > 1.0 / kReadingMargin); // well inside: take the entry out
            }
            CHECK(inside(kDistance, r[kDistance]) == (listed == 0.0)); // over the cap: with a figure; inside it: 0
            if (listed == 0.0) continue;
            const bool near = r[kDistance] <= kReadingMargin * listed;
            CHECK(near);
            // The rule of D-585. Up to 97 renders a note, so not for a reading that has failed already.
            if (!near) continue;
            const double onTheWay = worstOnTheWay(e.effective, note, kDistance, r[kDistance]);
            const auto pin = std::find_if(kPinnedOnTheWay.begin(), kPinnedOnTheWay.end(), [&](const PinnedOnTheWay& q) { return e.name == q.name && note == q.note; });
            if (pin == kPinnedOnTheWay.end()) {
                CHECK(r[kDistance] <= onTheWay);
                continue;
            }
            ++pinned;
            CHECK(r[kDistance] <= kReadingMargin * pin->distance);
            CHECK(r[kDistance] > onTheWay); // back inside the rule: take the entry out
        }
    }
    CHECK(found == 1);
    CHECK(pinned == std::count_if(kPinnedOnTheWay.begin(), kPinnedOnTheWay.end(), [&](const PinnedOnTheWay& q) { return preset == q.name; }));
    CHECK(over48 == static_cast<std::size_t>(std::count_if(kOverAt48.begin(), kOverAt48.end(), [&](const OverAt48& o) { return preset == o.name; })));
}

} // namespace

TEST_CASE("row 7: every bundled preset with lanes of its own is listed", "[p4-eng-003][lanes]") {
    std::size_t found = 0;
    for (const CorpusEntry& e : corpus()) {
        const auto own = std::find_if(kOwnLanes.begin(), kOwnLanes.end(), [&](const OwnLanes& o) { return e.name == o.name; });
        INFO(e.name);
        CHECK(hasOwnLanes(e) == (own != kOwnLanes.end())); // a preset with lanes has to be named there
        found += own != kOwnLanes.end() ? 1 : 0;
    }
    CHECK(found == kOwnLanes.size());
    for (const OverAt48& o : kOverAt48) { // else no case reads the entry
        INFO(o.name << ", note " << o.note);
        CHECK(std::any_of(kOwnLanes.begin(), kOwnLanes.end(), [&](const OwnLanes& l) { return std::string_view(o.name) == l.name; }));
        CHECK(std::string_view(o.name).starts_with("zaag_")); // the others are in BundledDcExceptions.h
        CHECK((o.note >= 24 && o.note <= 47));
    }
}

TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, zaag_02", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, zaag_03", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, uptempo_02", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, uptempo_03", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, uptempo_04", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, uptempo_05", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, uptempo_06", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, uptempo_07", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, uptempo_08", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, uptempo_09", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, uptempo_10", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }
TEST_CASE("row 7: a bundled preset with lanes of its own is judged as saved, uptempo_11", "[p4-eng-003][lanes][equivalence]") { checkAsSaved(thisCaseSuffix()); }

TEST_CASE("any acting lane of a bundled preset counts as its own", "[p4-eng-003][lanes]") {
    CorpusEntry e = corpusEntry("zaag_01");
    CHECK_FALSE(hasOwnLanes(e));
    const ParamValues still = e.effective;
    setLane(e.effective, 0, outGain(0), 0.01f, 300.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}); // 0.4 dB
    CHECK(hasOwnLanes(e));
    e.effective = still;
    setLane(e.effective, 0, outGain(0), -0.5f, 4000.0f, {{0.0f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f}}); // after 2 s
    CHECK(hasOwnLanes(e));
    e.effective.set(pid::shaper(0, ShaperSlot::Enabled), 0.0f); // its target does not sound
    CHECK_FALSE(hasOwnLanes(e));
}

namespace {

void checkLiveDcAtRates(const Part& part) {
    std::size_t found = 0, listedHere = 0, index = 0;
    for (const CorpusEntry& e : corpus()) {
        if (e.fixture || !part.has(index++)) continue;
        for (const OverAtRate& o : kOverAtRate) listedHere += e.name == o.name ? 1 : 0;
        for (const double sr : {44100.0, 88200.0, 96000.0}) {
            for (int note = 24; note <= 47; ++note) {
                const double r = liveDcOfLimit(e.effective, note, sr);
                const auto entry = std::find_if(kOverAtRate.begin(), kOverAtRate.end(), [&](const OverAtRate& o) {
                    return e.name == o.name && o.note == note && std::abs(o.sr - sr) < 1.0;
                });
                const bool listed = entry != kOverAtRate.end();
                if (listed || r > 0.95) std::printf("live DC | %s | %.0f Hz | %d | %.4f of the limit%s\n", e.name.c_str(), sr, note, r, listed ? ", listed" : "");
                INFO(e.name << " at " << sr << " Hz, note " << note << ": " << r << " of the limit");
                if (!listed) {
                    CHECK(r < allowedLiveDc(e, note, sr));
                    // A listed reading that is well inside by now has to go.
                    if (listedLiveDc(e, note, sr) > 0.0) {
                        CHECK(r > 1.0 / kBundledDcMargin);
                        CHECK(listedLiveDc(e, note, sr) < 1.3 * r); // nor one far above its reading
                    }
                    continue;
                }
                ++found;
                CHECK(r <= kReadingMargin * entry->ofLimit);
                CHECK(r > 1.0 / kReadingMargin); // well inside: take the entry out
            }
        }
    }
    CHECK(found == listedHere);
}

} // namespace

TEST_CASE("live DC of the bundled presets at 44.1, 88.2 and 96 kHz, as saved, part 1 of 5", "[p4-eng-001][lanes][live-dc]") { checkLiveDcAtRates(thisPart()); }
TEST_CASE("live DC of the bundled presets at 44.1, 88.2 and 96 kHz, as saved, part 2 of 5", "[p4-eng-001][lanes][live-dc]") { checkLiveDcAtRates(thisPart()); }
TEST_CASE("live DC of the bundled presets at 44.1, 88.2 and 96 kHz, as saved, part 3 of 5", "[p4-eng-001][lanes][live-dc]") { checkLiveDcAtRates(thisPart()); }
TEST_CASE("live DC of the bundled presets at 44.1, 88.2 and 96 kHz, as saved, part 4 of 5", "[p4-eng-001][lanes][live-dc]") { checkLiveDcAtRates(thisPart()); }
TEST_CASE("live DC of the bundled presets at 44.1, 88.2 and 96 kHz, as saved, part 5 of 5", "[p4-eng-001][lanes][live-dc]") { checkLiveDcAtRates(thisPart()); }

namespace {

/// Live DC of a preset with its own lanes under its macros (D-600), in times the limit of P4-ENG-001. The highest
/// readings come from a search. A sample of positions cannot prove that no other position reads more.
constexpr double kMacroDcCap = 9.0; ///< 0.9 percent of the peak

using Knobs = std::array<float, 4>; ///< Punch, Crunch, Sub, Length

struct MacroDcWorst {
    double value = 0.0;
    int note = 0;
    Knobs at{};
};

double macroDc(const Preset& p, const Knobs& k, int note, double sr) {
    ParamValues in = p.values, v;
    for (std::uint32_t m = 0; m < k.size(); ++m) in.set(pid::macro(m), k[m]);
    applyMacros(p.macros, in, v);
    return liveDcOfLimit(v, note, sr);
}

/// Checks one position on the given notes and keeps the highest reading.
void checkMacroDc(const CorpusEntry& e, double sr, const Knobs& k, const std::vector<int>& notes, MacroDcWorst& worst) {
    for (const int note : notes) {
        const double r = macroDc(e.preset, k, note, sr);
        INFO(e.name << " at " << sr << " Hz, note " << note << ", knobs " << k[0] << " " << k[1] << " " << k[2] << " " << k[3] << ": " << r << " times the limit");
        CHECK(r <= allowedMacroDc(e, kMacroDcCap)); // false for NaN
        if (r > worst.value) worst = {r, note, k};
    }
}

void printMacroDc(const CorpusEntry& e, double sr, const MacroDcWorst& w) {
    std::printf("macro DC | %s | %.0f Hz | %.3f times the limit | note %d, knobs %.3f %.3f %.3f %.3f\n", e.name.c_str(), sr, w.value, w.note,
                static_cast<double>(w.at[0]), static_cast<double>(w.at[1]), static_cast<double>(w.at[2]), static_cast<double>(w.at[3]));
}

const CorpusEntry& fourKnobPreset(const char* name) {
    const CorpusEntry& e = corpusEntry(name);
    REQUIRE(e.preset.macros.count == Knobs{}.size());
    REQUIRE(e.preset.macros.macros[3].name() == "Length");
    return e;
}

void checkMacroCorners(const CorpusEntry& e, double sr, const std::vector<int>& notes, MacroDcWorst& worst) {
    for (int c = 0; c < 16; ++c) {
        Knobs k{};
        for (std::size_t m = 0; m < k.size(); ++m) k[m] = static_cast<float>((c >> m) & 1);
        checkMacroDc(e, sr, k, notes, worst);
    }
}

/// The highest position a search found per preset and rate: Length in 100 steps on every note, then climbing (D-600).
struct MacroDcPin {
    const char* name;
    double sr;
    int note;
    Knobs at;
};
constexpr std::array<MacroDcPin, 36> kMacroDcPins{{
    {"zaag_03", 48000.0, 38, {0.424f, 1.000f, 0.000f, 0.174f}}, // 6.81
    {"zaag_02", 48000.0, 37, {0.530f, 1.000f, 0.347f, 0.270f}}, // 7.60
    {"zaag_03", 44100.0, 38, {0.180f, 1.000f, 0.000f, 0.067f}}, // 6.46
    {"zaag_02", 44100.0, 37, {0.002f, 1.000f, 0.320f, 0.266f}}, // 7.93
    {"zaag_03", 96000.0, 38, {0.212f, 1.000f, 0.000f, 0.070f}}, // 7.34
    {"zaag_02", 96000.0, 45, {0.954f, 1.000f, 1.000f, 0.053f}}, // 7.80
    {"zaag_03", 88200.0, 38, {0.190f, 1.000f, 0.000f, 0.069f}}, // 7.14
    {"zaag_02", 88200.0, 45, {0.907f, 1.000f, 1.000f, 0.560f}}, // 7.61
    // Uptempo 02 to 11 at 48 and 96 kHz and at one more rate for the kicks that read higher there (D-663)
    {"uptempo_02", 48000.0, 46, {0.794f, 1.000f, 0.252f, 0.082f}}, // 39.8
    {"uptempo_02", 96000.0, 46, {0.716f, 1.000f, 0.269f, 0.082f}}, // 43.1
    {"uptempo_03", 44100.0, 24, {0.548f, 1.000f, 0.121f, 0.000f}}, // 25.1
    {"uptempo_03", 48000.0, 34, {0.192f, 1.000f, 0.000f, 0.800f}}, // 25.3
    {"uptempo_03", 96000.0, 43, {0.813f, 1.000f, 0.000f, 0.875f}}, // 24.4
    {"uptempo_04", 48000.0, 25, {0.749f, 1.000f, 0.000f, 0.903f}}, // 29.0
    {"uptempo_04", 88200.0, 25, {0.015f, 1.000f, 0.000f, 0.173f}}, // 33.5
    {"uptempo_04", 96000.0, 25, {0.582f, 1.000f, 0.000f, 0.173f}}, // 31.6
    {"uptempo_05", 44100.0, 31, {0.765f, 1.000f, 0.901f, 0.037f}}, // 24.1
    {"uptempo_05", 48000.0, 31, {0.871f, 1.000f, 0.887f, 0.038f}}, // 22.8
    {"uptempo_05", 96000.0, 31, {0.000f, 1.000f, 0.961f, 0.038f}}, // 24.1
    {"uptempo_06", 48000.0, 39, {0.795f, 1.000f, 0.226f, 0.528f}}, // 22.4
    {"uptempo_06", 88200.0, 39, {0.192f, 1.000f, 0.126f, 0.000f}}, // 24.2
    {"uptempo_06", 96000.0, 39, {0.259f, 1.000f, 0.154f, 0.382f}}, // 24.2
    {"uptempo_07", 48000.0, 42, {0.354f, 1.000f, 0.921f, 0.289f}}, // 133.1
    {"uptempo_07", 88200.0, 42, {0.214f, 1.000f, 0.930f, 0.793f}}, // 136.8
    {"uptempo_07", 96000.0, 42, {0.397f, 1.000f, 0.933f, 0.816f}}, // 136.9
    {"uptempo_08", 48000.0, 40, {0.115f, 0.892f, 0.984f, 0.780f}}, // 214.1
    {"uptempo_08", 96000.0, 40, {0.185f, 0.956f, 1.000f, 0.458f}}, // 219.7
    {"uptempo_09", 48000.0, 44, {0.283f, 0.718f, 0.544f, 0.004f}}, // 146.9
    {"uptempo_09", 88200.0, 44, {0.079f, 0.693f, 0.547f, 0.846f}}, // 149.1
    {"uptempo_09", 96000.0, 44, {0.094f, 0.772f, 0.594f, 0.575f}}, // 148.5
    {"uptempo_10", 44100.0, 38, {0.103f, 0.774f, 1.000f, 0.124f}}, // 127.6
    {"uptempo_10", 48000.0, 38, {0.767f, 0.789f, 1.000f, 0.124f}}, // 127.4
    {"uptempo_10", 96000.0, 38, {0.289f, 0.787f, 1.000f, 0.379f}}, // 126.6
    {"uptempo_11", 48000.0, 47, {0.092f, 1.000f, 1.000f, 0.003f}}, // 152.3
    {"uptempo_11", 88200.0, 47, {0.068f, 1.000f, 0.995f, 0.003f}}, // 156.0
    {"uptempo_11", 96000.0, 47, {0.052f, 1.000f, 1.000f, 0.002f}}, // 155.7
}};

/// One preset, one rate: the corners and 24 fixed positions in between on every note, then Length in 40 steps on the notes
/// that read highest. This does not catch every spike of a wider range: after a change of a range, search again (D-600).
/// Length moves the point in the cycle where the layers stop, so the reading jumps within 1 ms of hold.
void checkMacroPositions(const char* name, double sr) {
    const CorpusEntry& e = fourKnobPreset(name);
    MacroDcWorst worst;
    std::vector<int> all;
    for (int note = 24; note <= 47; ++note) all.push_back(note);
    checkMacroCorners(e, sr, all, worst);
    std::mt19937 gen(596);
    for (int i = 0; i < 24; ++i) {
        Knobs k{};
        for (float& v : k) v = static_cast<float>(gen() % 1001u) / 1000.0f;
        checkMacroDc(e, sr, k, all, worst);
    }
    for (const float sub : {0.0f, 0.3f, 1.0f})
        for (int i = 0; i <= 40; ++i) checkMacroDc(e, sr, {0.5f, 1.0f, sub, static_cast<float>(i) / 40.0f}, {24, 25, 37, 38, 45}, worst);
    int pins = 0;
    for (const MacroDcPin& pin : kMacroDcPins) {
        if (std::string_view(name) != pin.name || sr != pin.sr) continue;
        checkMacroDc(e, sr, pin.at, {pin.note}, worst);
        ++pins;
    }
    CHECK(pins == 1);
    printMacroDc(e, sr, worst);
    // A cap of its own has to stay near what the preset reads (D-664).
    if (const double cap = allowedMacroDc(e, 0.0); cap > 0.0) CHECK(cap < 1.3 * worst.value);
}

} // namespace

namespace {

void checkCornersOf(const std::string& preset) {
    const CorpusEntry& e = fourKnobPreset(preset.c_str());
    MacroDcWorst worst;
    checkMacroCorners(e, kSr, {24, 27, 30, 33, 36, 39, 42, 45}, worst);
    CHECK(worst.value > 1.0); // the reading is not of a dead meter
    printMacroDc(e, kSr, worst);
}

} // namespace

TEST_CASE("live DC under the macros stays under its cap at the corners, zaag_02", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, zaag_03", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, uptempo_02", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, uptempo_03", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, uptempo_04", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, uptempo_05", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, uptempo_06", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, uptempo_07", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, uptempo_08", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, uptempo_09", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, uptempo_10", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }
TEST_CASE("live DC under the macros stays under its cap at the corners, uptempo_11", "[p4-eng-001][lanes][live-dc][macros]") { checkCornersOf(thisCaseSuffix()); }

TEST_CASE("a preset with lanes of its own has slow cases over the macro positions", "[p4-eng-001][lanes][macros]") {
    const auto cases = registeredCases(true);
    for (const std::string& name : ownLanesNames())
        for (const char* rate : {"48 kHz", "96 kHz"}) {
            INFO(name << ", " << rate);
            CHECK(std::count(cases.begin(), cases.end(), "live DC over the macro positions, " + name + ", " + rate) == 1);
        }
    // One more rate for the kicks that read higher there than at 48 kHz (D-663).
    for (const char* extra : {"uptempo_03, 44.1 kHz", "uptempo_04, 88.2 kHz", "uptempo_05, 44.1 kHz", "uptempo_06, 88.2 kHz", "uptempo_07, 88.2 kHz",
                              "uptempo_09, 88.2 kHz", "uptempo_10, 44.1 kHz", "uptempo_11, 88.2 kHz"}) {
        INFO(extra);
        CHECK(std::count(cases.begin(), cases.end(), std::string("live DC over the macro positions, ") + extra) == 1);
    }
}

TEST_CASE("every row of the exception tables of the bundled presets is read", "[p4-eng-001][lanes][live-dc]") {
    const auto names = ownLanesNames();
    const auto known = [&](const std::string& name) { return std::count(names.begin(), names.end(), name) == 1 && name.starts_with("uptempo_"); };
    for (const BundledDc& r : bundledDcExceptions()) {
        INFO(r.name << ", " << r.sr << " Hz");
        CHECK(known(r.name));
        CHECK((r.sr == 44100.0 || r.sr == 48000.0 || r.sr == 88200.0 || r.sr == 96000.0));
        for (const double v : r.ofLimit) CHECK((v == 0.0 || v > 1.0)); // a note inside the limit keeps it
        CHECK(std::count_if(bundledDcExceptions().begin(), bundledDcExceptions().end(), [&](const BundledDc& o) { return o.name == r.name && o.sr == r.sr; }) == 1);
    }
    for (const BundledMacroDc& r : bundledMacroDcCaps()) {
        INFO(r.name << ", macros");
        CHECK(known(r.name));
        CHECK(std::count_if(bundledMacroDcCaps().begin(), bundledMacroDcCaps().end(), [&](const BundledMacroDc& o) { return o.name == r.name; }) == 1);
    }
    CHECK(bundledDcExceptions().size() <= 4 * names.size()); // a preset and a rate once each
    for (const PinnedOnTheWay& q : kPinnedOnTheWay) {
        INFO(q.name << ", note " << q.note << ", on the way");
        CHECK(known(std::string(q.name)));
        CHECK((q.note >= 24 && q.note <= 47));
    }
}

TEST_CASE("split cases: km_level_lanes_tests covers every preset once", "[parts]") {
    std::size_t bundled = 0;
    for (const CorpusEntry& e : corpus()) bundled += e.fixture ? 0 : 1;
    const std::string rates = "live DC of the bundled presets at 44.1, 88.2 and 96 kHz, as saved";
    const auto cases = registeredCases();
    const std::vector<std::string> none;
    CHECK(partProblems(cases, rates, bundled) == none);
    CHECK(unguardedGroups(cases, {rates}) == none);
    for (const OverAtRate& o : kOverAtRate) { // a row that matches no reading of a bundled preset is in no part
        const CorpusEntry* e = findEntry(o.name);
        INFO(o.name << ", " << o.sr << " Hz, note " << o.note);
        CHECK((e != nullptr && !e->fixture));
        CHECK((o.note >= 24 && o.note <= 47));
        CHECK((std::abs(o.sr - 44100.0) < 1.0 || std::abs(o.sr - 88200.0) < 1.0 || std::abs(o.sr - 96000.0) < 1.0));
    }
    CHECK(suffixProblems(cases, "row 7: a bundled preset with lanes of its own is judged as saved", ownLanesNames()) == none);
    CHECK(suffixProblems(cases, "live DC under the macros stays under its cap at the corners", ownLanesNames()) == none);
}

TEST_CASE("control for the macro cap: a Length that stops the kick early is over it", "[p4-eng-001][lanes][live-dc][macros]") {
    // Zaag 03 with the first ranges of its macros. The corners and random positions had missed this spike.
    Preset p = fourKnobPreset("zaag_03").preset;
    const auto& reg = ParamRegistry::instance();
    const auto widen = [&](const char* key, float from, float to) {
        int found = 0;
        for (std::size_t m = 0; m < p.macros.count; ++m)
            for (std::size_t t = 0; t < p.macros.macros[m].targetCount; ++t) {
                auto& target = p.macros.macros[m].targets[t];
                if (target.param != reg.find(key)->id) continue;
                target.from = from;
                target.to = to;
                ++found;
            }
        REQUIRE(found == 1);
    };
    widen("shpC.outGain", -6.0f, 8.8875f);
    widen("rumble.level", -4.0f, 11.555556f);
    for (const char* key : {"tail.ampHold", "tok.ampHold", "rumble.ampHold"}) widen(key, 140.0f, 420.0f);
    widen("rumble.ampDecay", 120.0f, 20.0f);
    double worst = 0.0;
    for (int i = 0; i <= 10; ++i) worst = std::max(worst, macroDc(p, {0.266f, 1.0f, 0.906f, 0.155f + 0.001f * static_cast<float>(i)}, 24, kSr));
    INFO(worst << " times the limit");
    CHECK(worst > kMacroDcCap);
}

TEST_CASE("live DC over the macro positions, zaag_02, 44.1 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("zaag_02", 44100.0); }
TEST_CASE("live DC over the macro positions, zaag_02, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("zaag_02", 48000.0); }
TEST_CASE("live DC over the macro positions, zaag_02, 88.2 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("zaag_02", 88200.0); }
TEST_CASE("live DC over the macro positions, zaag_02, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("zaag_02", 96000.0); }
TEST_CASE("live DC over the macro positions, zaag_03, 44.1 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("zaag_03", 44100.0); }
TEST_CASE("live DC over the macro positions, zaag_03, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("zaag_03", 48000.0); }
TEST_CASE("live DC over the macro positions, zaag_03, 88.2 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("zaag_03", 88200.0); }
TEST_CASE("live DC over the macro positions, zaag_03, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("zaag_03", 96000.0); }
TEST_CASE("live DC over the macro positions, uptempo_02, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_02", 48000.0); }
TEST_CASE("live DC over the macro positions, uptempo_02, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_02", 96000.0); }
TEST_CASE("live DC over the macro positions, uptempo_03, 44.1 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_03", 44100.0); }
TEST_CASE("live DC over the macro positions, uptempo_03, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_03", 48000.0); }
TEST_CASE("live DC over the macro positions, uptempo_03, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_03", 96000.0); }
TEST_CASE("live DC over the macro positions, uptempo_04, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_04", 48000.0); }
TEST_CASE("live DC over the macro positions, uptempo_04, 88.2 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_04", 88200.0); }
TEST_CASE("live DC over the macro positions, uptempo_04, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_04", 96000.0); }
TEST_CASE("live DC over the macro positions, uptempo_05, 44.1 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_05", 44100.0); }
TEST_CASE("live DC over the macro positions, uptempo_05, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_05", 48000.0); }
TEST_CASE("live DC over the macro positions, uptempo_05, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_05", 96000.0); }
TEST_CASE("live DC over the macro positions, uptempo_06, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_06", 48000.0); }
TEST_CASE("live DC over the macro positions, uptempo_06, 88.2 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_06", 88200.0); }
TEST_CASE("live DC over the macro positions, uptempo_06, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_06", 96000.0); }
TEST_CASE("live DC over the macro positions, uptempo_07, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_07", 48000.0); }
TEST_CASE("live DC over the macro positions, uptempo_07, 88.2 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_07", 88200.0); }
TEST_CASE("live DC over the macro positions, uptempo_07, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_07", 96000.0); }
TEST_CASE("live DC over the macro positions, uptempo_08, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_08", 48000.0); }
TEST_CASE("live DC over the macro positions, uptempo_08, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_08", 96000.0); }
TEST_CASE("live DC over the macro positions, uptempo_09, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_09", 48000.0); }
TEST_CASE("live DC over the macro positions, uptempo_09, 88.2 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_09", 88200.0); }
TEST_CASE("live DC over the macro positions, uptempo_09, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_09", 96000.0); }
TEST_CASE("live DC over the macro positions, uptempo_10, 44.1 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_10", 44100.0); }
TEST_CASE("live DC over the macro positions, uptempo_10, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_10", 48000.0); }
TEST_CASE("live DC over the macro positions, uptempo_10, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_10", 96000.0); }
TEST_CASE("live DC over the macro positions, uptempo_11, 48 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_11", 48000.0); }
TEST_CASE("live DC over the macro positions, uptempo_11, 88.2 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_11", 88200.0); }
TEST_CASE("live DC over the macro positions, uptempo_11, 96 kHz", "[p4-eng-001][lanes][live-dc][macros][slow]") { checkMacroPositions("uptempo_11", 96000.0); }

TEST_CASE("control for row 7: the DC of a moving gain is made by the bus clipper", "[p4-eng-003][lanes][equivalence]") {
    // The kick before its bus clipper, through a tanh outside the engine: the same DC, from a signal that has less than
    // a tenth of it. Shown for this preset; in some fixtures part of the DC is there before the clipper (D-585). The Reference voice makes it as well; the renderer around it takes it out of the whole kick.
    ParamValues v = lanesOff(corpusEntry("zaag_01").effective);
    setLane(v, 0, outGain(0), -6.8f / 36.0f, 300.0f, {{0.0f, 0.1f, 0.0f}, {0.3f, 0.2f, 0.0f}, {0.6f, 1.0f, 0.0f}, {0.8f, 0.0f, 0.0f}, {1.0f, 0.9f, 0.0f}});
    ParamValues open = v;
    open.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 0.0f);
    const auto& reg = ParamRegistry::instance();
    const double drive = std::pow(10.0, v.get(reg.find("busClip.drive")->id) / 20.0), ceiling = std::pow(10.0, v.get(reg.find("busClip.ceiling")->id) / 20.0);
    auto signal = render(open, RenderQuality::Live, 26);
    const double before = inv::dcAfter100ms(signal, kSr);
    for (float& x : signal) x = static_cast<float>(ceiling * std::tanh(static_cast<double>(x) * drive));
    const double outside = inv::dcAfter100ms(signal, kSr), live = reading(v, 26, kLiveDc);
    const double referenceVoice = inv::dcAfter100ms(render(v, RenderQuality::Reference, 26), kSr), still = reading(lanesOff(v), 26, kLiveDc);
    std::printf("DC of a moving gain: still %.4g, before the clipper %.4g, live %.4g, Reference voice %.4g, clipped outside %.4g\n", still, before, live, referenceVoice, outside);
    CHECK(before < 0.1 * live);
    CHECK(still < 0.1 * live);
    CHECK(std::abs(outside - live) < 0.02 * live);
    CHECK(std::abs(referenceVoice - live) < 0.05 * live);
}

TEST_CASE("control for row 7: a constant change makes more live DC than the lane", "[p4-eng-003][lanes][equivalence]") {
    // 6 dB more take the plate reverb over the limit, 6.5 dB less at the layers (9.7 at the shapers) take the heavy
    // chain over it, however they come (P4-ENG-001).
    const std::tuple<const char*, int, bool> kicks[] = {{"reverb_plate_wet", 29, true}, {"reverb_plate_wet", 36, true}, {"heavy_drive_chain", 29, false}};
    for (const auto& [name, note, lifts] : kicks) {
        const ParamValues still = lanesOff(corpusEntry(name).effective);
        const ParamValues moved = lifts ? withLanes(still, kLiftDb, kLiftDb) : withLanes(still);
        const double lane = readings(moved, note)[kLiveDc], constant = readings(constantChange(moved, lifts), note)[kLiveDc];
        INFO(name << " note " << note << ": lane " << lane << ", constant " << constant);
        CHECK(constant >= inv::kDcLimit);
        CHECK(lane <= constant);
    }
}

TEST_CASE("control for row 7: lanes are the layers times their curves, across punch hits and through the DC blocker", "[p4-eng-003][lanes]") {
    // Each layer alone, without lanes and with the DC blocker taken back out, times the formula of its lane; then added
    // up and through the blocker again. A lane that restarted or shifted at a hit, or a correction that assumed
    // the base level, would show. The DC of the kick that kLaneBreaks calls Movement comes out of this sum as well.
    ParamValues still = lanesOff(corpusEntry("retrig_hits_repitch").effective);
    still.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 0.0f);
    const ParamValues moved = withLanes(still), q = moved.quantised();
    const double r = static_cast<double>(
        static_cast<float>(std::exp(-2.0 * std::numbers::pi * static_cast<double>(q.get(pid::fx(pid::Fx::Output, pid::kOutDcHz))) / kSr)));
    for (const int note : {29, 36}) {
        std::vector<float> got = render(moved, RenderQuality::Live, note);
        std::vector<double> sum(got.size(), 0.0);
        for (std::uint32_t l = 0; l < pid::kNumOscLayers; ++l) {
            const auto layer = static_cast<Layer>(l);
            ParamValues solo = still;
            for (std::uint32_t k = 0; k < pid::kNumLayers; ++k)
                if (k != l) solo.set(pid::layer(static_cast<Layer>(k), LayerSlot::Enabled), 0.0f);
            const auto y = render(solo, RenderQuality::Live, note);
            double x = 0.0, before = 0.0;
            for (std::size_t i = 0; i < y.size(); ++i) {
                x += static_cast<double>(y[i]) - r * before;
                before = static_cast<double>(y[i]);
                sum[i] += x * std::pow(10.0, expectedDb(q, level(layer), static_cast<double>(i) / kSr) / 20.0);
            }
        }
        std::vector<float> want(got.size());
        double x1 = 0.0, y1 = 0.0;
        for (std::size_t i = 0; i < sum.size(); ++i) {
            y1 = sum[i] - x1 + r * y1;
            x1 = sum[i];
            want[i] = static_cast<float>(y1);
        }
        got.resize(got.size() - 300); // the end fade
        want.resize(got.size());
        double worst = 0.0;
        for (std::size_t i = 0; i < got.size(); ++i) worst = std::max(worst, std::abs(static_cast<double>(got[i]) - static_cast<double>(want[i])));
        const double dc = inv::dcAfter100ms(got, kSr), sumDc = inv::dcAfter100ms(want, kSr);
        INFO("note " << note << ": largest difference " << worst << ", DC " << dc << " and " << sumDc);
        CHECK(peakAbs(got) > 0.3f);
        CHECK(worst < 1e-5);
        CHECK(std::abs(dc - sumDc) < 1e-5);
        if (note == 29) CHECK(sumDc > 5e-4); // without the lane code: the movement itself
    }
}

TEST_CASE("the render key changes with every lane field", "[p4-eng-003][lanes][cachekey]") {
    const ParamValues v = busyKick();
    const auto& reg = ParamRegistry::instance();
    const RenderKey base = cached::keyOf(v);
    std::size_t fields = 0;
    for (std::size_t i = 0; i < reg.size(); ++i) {
        if (reg[i].key.rfind("lane", 0) != 0) continue;
        ParamValues w = v;
        const float x = v.at(i), step = std::max(reg[i].step, reg[i].type == ParamType::Float ? reg[i].step : 1.0f);
        w.setAt(i, x + step <= reg[i].max ? x + step : x - step);
        INFO(reg[i].key);
        CHECK_FALSE(cached::keyOf(w) == base);
        ++fields;
    }
    CHECK(fields == 8 * 22);
    ParamValues synced = v;
    setBeats(synced, 0, 1.0f);
    CHECK_FALSE(cached::keyOf(synced, 29, 127, kSr, 150.0) == cached::keyOf(synced, 29, 127, kSr, 151.0));
}

TEST_CASE("cached playback of moving lanes is the reference render, and a miss is the live one", "[p4-eng-003][lanes][engine]") {
    Preset preset;
    for (const CorpusEntry* e : equivalence::committedPresets())
        if (e->name == "uptempo_01") preset.values = withLanes(e->effective); // under the cap without lanes
    REQUIRE(preset.values.getBool(pid::lane(0, LaneSlot::Enabled)));
    preset.values.set(pid::fx(pid::Fx::Output, pid::kFxEnabled), 0.0f); // as the engine plays every note (D-537)
    const ParamValues effective = preset.values.quantised();
    cached::ManualExecutor worker;
    EngineHost host(kSr, 512, &worker);
    host.load(preset);
    const auto miss = host.render(40000, {noteOn(0, 33)});
    CHECK(host.engine->cacheHits() == 0);
    REQUIRE(worker.serve());
    const auto hit = host.render(40000, {noteOn(0, 33)});
    CHECK(host.engine->cacheHits() == 1);
    const auto entry = cached::product(effective, 33);
    CHECK(firstDifference(hit, cached::hitOracle(entry, 1.0f, 40000)) == -1);

    // A freeze is the same processBlock in blocks of another size, without a cache: the live kick, bit for bit.
    EngineHost bounce(kSr, 2048);
    bounce.load(preset);
    const auto frozen = bounce.render(40000, {noteOn(0, 33)}, Chunking::of(2048));
    CHECK(firstDifference(frozen, miss) == -1);
    const auto d = equivalence::heardDistance(miss, hit, kSr);
    INFO("miss against hit " << d.lsdDb << " dB");
    CHECK(d.lsdDb <= equivalence::kLsdCapDb);
}

// ------------------------------------------------------------------------------------- row 8

TEST_CASE("a target without a lane has the factor 1", "[p4-eng-003][lanes][realtime]") {
    ParamValues v = carrier(Layer::Tail);
    setLane(v, 3, level(Layer::Tail), -0.5f, 100.0f, kFive);
    LevelLanes lanes;
    lanes.prepare(kSr);
    std::array<float, LevelLanes::kMaxBlock> f;
    auto allOne = [&](ParamId target) {
        f.fill(std::numeric_limits<float>::quiet_NaN());
        lanes.factors(target, f.data(), f.size());
        return std::all_of(f.begin(), f.end(), [](float x) { return x == 1.0f; });
    };
    CHECK(allOne(level(Layer::Tail))); // nothing started
    lanes.start(v, 150.0);
    CHECK(allOne(level(Layer::Punch)));
    CHECK(allOne(outGain(2)));
    CHECK_FALSE(allOne(level(Layer::Tail)));
}

TEST_CASE("lanes allocate nothing on the audio thread", "[p4-eng-003][lanes][realtime]") {
    if (!allocCounterActive()) SKIP("the allocation counter is compiled out");
    const ParamValues v = busyKick(), other = hollowPatch(0.0f);
    for (const RenderQuality q : kAll) {
        const auto heap = emptyVoice(q);
        KickVoice& voice = *heap;
        std::vector<float> x(512);
        const long before = audioThreadAllocations(), freed = audioThreadDeallocations();
        {
            const AudioThreadScope scope;
            for (int note = 0; note < 6; ++note) {
                voice.setParams(note % 2 ? v : other);
                voice.setTempo(100.0 + 20.0 * note);
                voice.noteOn(30 + note, 100);
                for (int i = 0; i < 8; ++i) voice.process(x.data(), x.size());
            }
            voice.reset();
        }
        CHECK(audioThreadAllocations() == before);
        CHECK(audioThreadDeallocations() == freed);
    }
}
