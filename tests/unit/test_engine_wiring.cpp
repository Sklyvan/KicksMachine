// P4-ENG-003, slice 1: saved parameters that did not reach the sound. Contract docs/contracts/P4-ENG-003.md,
// decisions D-644 to D-649. Each part checks that the parameter now sounds as documented, that its
// default leaves every sample as it was, and that the host block size does not matter.
#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test;

namespace {

constexpr std::array<double, 5> kRates{44100.0, 48000.0, 88200.0, 96000.0, 192000.0};
constexpr int kNotch = 5, kBandPass = 6;

void bell(ParamValues& v, std::uint32_t b, Route r, int position, int type, float hz, float gain, float q) {
    v.set(pid::bell(b, pid::BellSlot::Enabled), 1.0f);
    v.set(pid::bell(b, pid::BellSlot::Route), static_cast<float>(r));
    v.set(pid::bell(b, pid::BellSlot::Position), static_cast<float>(position));
    v.set(pid::bell(b, pid::BellSlot::Type), static_cast<float>(type));
    v.set(pid::bell(b, pid::BellSlot::Freq), hz);
    v.set(pid::bell(b, pid::BellSlot::Gain), gain);
    v.set(pid::bell(b, pid::BellSlot::Q), q);
}

void group(ParamValues& v, std::uint32_t g, Route r, int position, int type, float driveDb) {
    v.set(pid::shaper(g, pid::ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(g, pid::ShaperSlot::Route), static_cast<float>(r));
    v.set(pid::shaper(g, pid::ShaperSlot::Position), static_cast<float>(position));
    v.set(pid::shaper(g, pid::ShaperSlot::Type), static_cast<float>(type));
    v.set(pid::shaper(g, pid::ShaperSlot::Drive), driveDb);
}

/// One route's chain run on `x` from rest.
std::vector<float> chain(const ParamValues& v, Route r, const std::vector<float>& x, double sr, RenderQuality q) {
    auto g = std::make_unique<LayerGraph>();
    g->prepare(sr, 32, q);
    const ParamValues p = v.quantised();
    g->configure(p, CurveSet{}, describeGraph(p, CurveSet{}), 41);
    std::vector<float> y(x.size());
    g->processChain(r, x.data(), y.data(), x.size());
    return y;
}

double magnitude(const std::vector<float>& h, double sr, double hz) {
    std::complex<double> z{};
    for (std::size_t i = 0; i < h.size(); ++i)
        z += static_cast<double>(h[i]) * std::polar(1.0, -2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr);
    return std::abs(z);
}

/// The analog prototype with the bilinear substitution, prewarped at f0.
double prototype(int type, double sr, double f0, double q, double hz) {
    const std::complex<double> s(0.0, std::tan(std::numbers::pi * hz / sr) / std::tan(std::numbers::pi * f0 / sr));
    const auto den = s * s + s / q + 1.0;
    return std::abs((type == kNotch ? s * s + 1.0 : s / q) / den);
}

/// Harmonics 1 to 6 of a full-scale 100 Hz sine through shaper group A at +12 dB on the tail, 1 s after its start.
std::array<double, 6> harmonicsOf(const ParamValues& v, double sr, RenderQuality quality) {
    std::vector<float> x(static_cast<std::size_t>(1.2 * sr));
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * 100.0 * static_cast<double>(i) / sr));
    const auto y = chain(v, Route::Tail, x, sr, quality);
    const std::vector<float> end(y.end() - static_cast<std::ptrdiff_t>(0.1 * sr + 0.5), y.end()); // ten whole periods
    std::array<double, 6> h{};
    for (std::size_t k = 0; k < h.size(); ++k)
        h[k] = 2.0 * magnitude(end, sr, 100.0 * static_cast<double>(k + 1)) / static_cast<double>(end.size());
    return h;
}

/// The same from the shape's formula: no oversampling, no ADAA. A lopsided shape has its 7 Hz blocker.
template <typename Fn>
std::array<double, 6> harmonicsOfShape(const Fn& fn, double driveDb, double bias = 0.0) {
    constexpr int n = 48000;
    const double drive = km::dsp::effectiveDrive<Fn>(std::pow(10.0, driveDb / 20.0));
    std::array<double, 6> h{};
    for (std::size_t k = 0; k < h.size(); ++k) {
        std::complex<double> z{};
        for (int i = 0; i < n; ++i) {
            const double w = 2.0 * std::numbers::pi * i / n;
            z += fn.f(drive * std::sin(w) + bias) * std::polar(1.0, -w * static_cast<double>(k + 1));
        }
        h[k] = 2.0 * std::abs(z) / n;
        if (km::dsp::ShaperStage<Fn>::kAsymmetric || bias != 0.0) h[k] /= std::hypot(1.0, 0.07 / static_cast<double>(k + 1));
    }
    return h;
}

std::vector<float> liveInBlocks(const ParamValues& v, double sr, std::size_t block) {
    return renderLive(v, RenderQuality::Live, 33, 127, 150.0, sr, block);
}

} // namespace

TEST_CASE("notch and band-pass bells filter the layer as their prototypes say", "[p4-eng-003][fast][wiring]") {
    for (const double sr : kRates)
        for (const RenderQuality quality : {RenderQuality::Live, RenderQuality::Reference})
            for (const int type : {kNotch, kBandPass})
                for (const float q : {0.5f, 2.0f, 12.0f}) {
                    ParamValues v;
                    bell(v, 0, Route::Tail, 0, type, 700.0f, 9.0f, q);
                    const GraphDesc d = describeGraph(v.quantised(), CurveSet{});
                    CHECK(d.issues == kIssueNone);
                    CHECK(d.activeCount(Route::Tail) == 1);
                    std::vector<float> x(static_cast<std::size_t>(0.5 * sr), 0.0f);
                    x[0] = 1.0f;
                    const auto h = chain(v, Route::Tail, x, sr, quality);
                    INFO(sr << " Hz, type " << type << ", Q " << q);
                    for (const double hz : {50.0, 350.0, 650.0, 1400.0, 9000.0})
                        CHECK(std::abs(magnitude(h, sr, hz) - prototype(type, sr, 700.0, static_cast<double>(q), hz)) < 1e-3);
                    CHECK(std::abs(magnitude(h, sr, 700.0) - (type == kNotch ? 0.0 : 1.0)) < 1e-3); // the centre
                }
}

TEST_CASE("the gain of a notch or band-pass bell does nothing and the bell sounds inside a shaper segment too",
          "[p4-eng-003][fast][wiring]") {
    for (const int type : {kNotch, kBandPass}) {
        INFO("type " << type);
        ParamValues v;
        group(v, 0, Route::Tail, 0, 1, 9.0f);
        group(v, 1, Route::Tail, 2, 1, 6.0f);
        const auto without = liveInBlocks(v, 48000.0, 512);
        bell(v, 0, Route::Tail, 1, type, 300.0f, -12.0f, 1.0f); // between the two groups: runs oversampled
        const auto a = liveInBlocks(v, 48000.0, 512);
        v.set(pid::bell(0, pid::BellSlot::Gain), 12.0f);
        CHECK(sameBytes(a, liveInBlocks(v, 48000.0, 512)));
        CHECK_FALSE(sameBytes(a, without));
    }
}

TEST_CASE("notch and band-pass bells render the same bits for every host block", "[p4-eng-003][fast][wiring]") {
    ParamValues v;
    group(v, 0, Route::Tail, 0, 1, 12.0f);
    group(v, 1, Route::Tail, 2, 4, 6.0f);
    bell(v, 0, Route::Tail, 1, kNotch, 420.0f, 0.0f, 3.0f);
    bell(v, 1, Route::Punch, 0, kBandPass, 900.0f, 0.0f, 0.4f);
    bell(v, 2, Route::Bus, 0, kNotch, 3000.0f, 0.0f, 8.0f);
    for (const double sr : {44100.0, 48000.0, 192000.0}) {
        const auto whole = liveInBlocks(v, sr, 512);
        CHECK(std::any_of(whole.begin(), whole.end(), [](float s) { return std::abs(s) > 0.1f; }));
        for (const std::size_t block : {std::size_t{1}, std::size_t{32}, std::size_t{509}, std::size_t{4096}}) {
            INFO(sr << " Hz, blocks of " << block);
            CHECK(sameBytes(whole, liveInBlocks(v, sr, block)));
        }
    }
}

// Character: higher is more overtones, 0.5 is the fixed shape every kick had before (D-645).
TEST_CASE("Character sets the diode's asymmetry, the inflator's curve and the wavefolder's corners",
          "[p4-eng-003][fast][wiring]") {
    namespace sh = km::dsp::shape;
    for (const double sr : kRates)
        for (const RenderQuality quality : {RenderQuality::Live, RenderQuality::Reference})
            for (const double c : {0.0, 0.25, 0.5, 0.75, 1.0}) {
                sh::Diode diode;
                diode.setAsymmetry(c);
                sh::Inflator inflator;
                inflator.setCurve(c - 0.5);
                sh::Wavefolder folder;
                folder.setSoftness(c <= 0.5 ? 1.0 - c : 0.75 - 0.5 * c);
                const std::array<std::array<double, 6>, 3> want{harmonicsOfShape(diode, 12.0), harmonicsOfShape(inflator, 12.0),
                                                                harmonicsOfShape(folder, 12.0)};
                const std::array<int, 3> types{5, 7, 9};
                for (std::size_t t = 0; t < types.size(); ++t) {
                    ParamValues v;
                    group(v, 0, Route::Tail, 0, types[t], 12.0f);
                    v.set(pid::shaper(0, pid::ShaperSlot::Shape), static_cast<float>(c));
                    const auto got = harmonicsOf(v, sr, quality);
                    for (std::size_t k = 0; k < got.size(); ++k) {
                        INFO("type " << types[t] << ", Character " << c << ", " << sr << " Hz, harmonic " << k + 1 << ": "
                                     << got[k] << " wanted " << want[t][k]);
                        CHECK(std::abs(got[k] - want[t][k]) < 0.004);
                    }
                }
            }
}

TEST_CASE("Character changes nothing in the shapers that do not read it, and a used one goes back to the default",
          "[p4-eng-003][fast][wiring]") {
    for (int type = 0; type < 11; ++type) {
        INFO("shaper type " << type);
        ParamValues v;
        group(v, 0, Route::Tail, 0, type, 12.0f);
        const auto before = liveInBlocks(v, 48000.0, 512);
        ParamValues w = v;
        w.set(pid::shaper(0, pid::ShaperSlot::Shape), 0.9f);
        const bool reads = type == 5 || type == 7 || type == 9;
        CHECK(sameBytes(before, liveInBlocks(w, 48000.0, 512)) == !reads);
        // The same voice, first with the moved Character, then with the default: no trace of the first.
        auto voice = makeVoice(w, RenderQuality::Live, 33, 127, 150.0, 48000.0);
        std::vector<float> x(before.size());
        voice->process(x.data(), 4096);
        voice->setParams(v);
        voice->reset();
        voice->noteOn(33, 127);
        for (std::size_t i = 0; i < x.size(); i += 512) voice->process(x.data() + i, std::min<std::size_t>(512, x.size() - i));
        CHECK(sameBytes(before, x));
    }
}

TEST_CASE("moving Character, Bias, drive or a bell type under a sounding note changes no sample of it", "[p4-eng-003][fast][wiring]") {
    ParamValues v;
    group(v, 0, Route::Tail, 0, 5, 40.0f);
    v.set(pid::shaper(0, pid::ShaperSlot::Shape), 0.6f);
    v.set(pid::shaper(0, pid::ShaperSlot::Bias), 0.1f);
    bell(v, 0, Route::Tail, 1, kNotch, 300.0f, 0.0f, 2.0f);
    ParamValues moved = v;
    moved.set(pid::shaper(0, pid::ShaperSlot::Shape), 0.95f);
    moved.set(pid::shaper(0, pid::ShaperSlot::Drive), 37.0f);
    moved.set(pid::shaper(0, pid::ShaperSlot::Bias), -0.3f);
    moved.set(pid::bell(0, pid::BellSlot::Type), static_cast<float>(kBandPass));
    const auto still = liveInBlocks(v, 48000.0, 512), after = liveInBlocks(moved, 48000.0, 512);
    CHECK_FALSE(sameBytes(still, after));
    auto voice = makeVoice(v, RenderQuality::Live, 33, 127, 150.0, 48000.0);
    std::vector<float> x(still.size());
    for (std::size_t i = 0; i < x.size(); i += 512) {
        if (i == 512 * 8) voice->setParams(moved);
        voice->process(x.data() + i, std::min<std::size_t>(512, x.size() - i));
    }
    CHECK(sameBytes(still, x));
    voice->noteOn(33, 127); // the next note has them
    std::vector<float> y(after.size());
    for (std::size_t i = 0; i < y.size(); i += 512) voice->process(y.data() + i, std::min<std::size_t>(512, y.size() - i));
    CHECK_FALSE(sameBytes(still, y));
}

TEST_CASE("the diode's upper Character half closes without a step between +36 and +44 dB drive", "[p4-eng-003][fast][wiring]") {
    // 0.1 dB of drive moves the second harmonic by at most a little everywhere, across both ends of the closing.
    double last = 0.0, largest = 0.0;
    for (int i = 0; i <= 140; ++i) {
        ParamValues v;
        group(v, 0, Route::Tail, 0, 5, 34.0f + 0.1f * static_cast<float>(i));
        v.set(pid::shaper(0, pid::ShaperSlot::Shape), 1.0f);
        const double h2 = harmonicsOf(v, 48000.0, RenderQuality::Live)[1];
        if (i > 0) largest = std::max(largest, std::abs(h2 - last));
        last = h2;
    }
    INFO("largest move of the second harmonic " << largest);
    CHECK(largest < 0.03);
}

// Bias (D-646): the shape works around another point. f(drive x + bias) - f(bias), then the 7 Hz blocker.
TEST_CASE("Bias shifts the working point of every shaper type as its formula says", "[p4-eng-003][fast][wiring]") {
    namespace sh = km::dsp::shape;
    const auto check = [](int type, const auto& fn) {
        for (const double sr : {44100.0, 48000.0, 192000.0})
            for (const RenderQuality quality : {RenderQuality::Live, RenderQuality::Reference})
                for (const float bias : {-0.7f, 0.1f, 0.3f, 1.0f}) {
                    ParamValues v;
                    group(v, 0, Route::Tail, 0, type, 12.0f);
                    v.set(pid::shaper(0, pid::ShaperSlot::Bias), bias);
                    const auto want = harmonicsOfShape(fn, 12.0, static_cast<double>(bias)), got = harmonicsOf(v, sr, quality);
                    for (std::size_t k = 0; k < got.size(); ++k) {
                        INFO("type " << type << ", bias " << bias << ", " << sr << " Hz, harmonic " << k + 1 << ": " << got[k]
                                     << " wanted " << want[k]);
                        CHECK(std::abs(got[k] - want[k]) < 0.004);
                    }
                }
    };
    check(0, sh::HardClip{});
    check(1, sh::Tanh{});
    check(2, sh::Cubic{});
    check(3, sh::SineFold{});
    check(4, sh::Overdrive{});
    check(5, sh::Diode{});
    check(6, sh::Waveshaper{});
    check(7, sh::Inflator{});
    check(8, sh::HalfSine{});
    check(9, sh::Wavefolder{});
    check(10, sh::Bitcrusher{});
}

TEST_CASE("a biased shaper is silent on silence, starts without a step and lets its layer sleep", "[p4-eng-003][fast][wiring]") {
    for (int type = 0; type < 11; ++type)
        for (const RenderQuality quality : {RenderQuality::Live, RenderQuality::Reference}) {
            INFO("type " << type);
            ParamValues v;
            group(v, 0, Route::Tail, 0, type, 0.0f);
            v.set(pid::shaper(0, pid::ShaperSlot::Bias), -0.7f);
            v.set(pid::shaper(0, pid::ShaperSlot::Passes), 2.0f);
            const auto y = chain(v, Route::Tail, std::vector<float>(4096, 0.0f), 48000.0, quality);
            CHECK(std::all_of(y.begin(), y.end(), [](float s) { return std::abs(s) < 1e-9f; }));
        }
    ParamValues v;
    group(v, 0, Route::Tail, 0, 1, 6.0f);
    v.set(pid::shaper(0, pid::ShaperSlot::Bias), 0.4f);
    LayerGraph g;
    g.prepare(48000.0, 32, RenderQuality::Live);
    const ParamValues p = v.quantised();
    g.configure(p, CurveSet{}, describeGraph(p, CurveSet{}), 41);
    const std::vector<float> zeros(4096, 0.0f);
    std::vector<float> out(zeros.size());
    std::array<const float*, 6> sources{};
    sources.fill(zeros.data());
    g.process(sources, out.data(), out.size());
    const auto first = g.restSkippedSamples();
    CHECK(first == zeros.size()); // the biased layer, the only one with a chain
    g.reset();
    g.process(sources, out.data(), out.size());
    CHECK(g.restSkippedSamples() == 2 * first);
}

TEST_CASE("biased and re-characterised shapers render the same bits for every host block and stay inside the bound",
          "[p4-eng-003][fast][wiring]") {
    for (int type = 0; type < 11; ++type) {
        ParamValues v;
        group(v, 0, Route::Tail, 0, type, 9.0f);
        v.set(pid::shaper(0, pid::ShaperSlot::Bias), type % 2 == 0 ? 0.35f : -0.9f);
        v.set(pid::shaper(0, pid::ShaperSlot::Shape), 0.8f);
        v.set(pid::shaper(0, pid::ShaperSlot::Mix), 0.7f);
        const auto whole = liveInBlocks(v, 48000.0, 512);
        for (const std::size_t block : {std::size_t{1}, std::size_t{333}, std::size_t{4096}}) {
            INFO("type " << type << ", blocks of " << block);
            CHECK(sameBytes(whole, liveInBlocks(v, 48000.0, block)));
        }
        // The level walk's bound against full-scale sines, squares and steps.
        for (std::uint32_t l = 0; l < 6; ++l)
            v.set(pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Enabled), l == 3 ? 1.0f : 0.0f);
        v.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level), 0.0f);
        v.set(pid::shaper(0, pid::ShaperSlot::Mix), 1.0f);
        double ringing = 1.0; // the unbiased shaper's own excess: the half-bands ring behind a square's edge
        for (const float bias : {0.0f, -1.0f, -0.3f, 0.6f, 1.0f}) {
            v.set(pid::shaper(0, pid::ShaperSlot::Bias), bias);
            auto g = std::make_unique<LayerGraph>();
            g->prepare(48000.0, 32, RenderQuality::Live);
            const ParamValues p = v.quantised();
            g->configure(p, CurveSet{}, describeGraph(p, CurveSet{}), 41);
            const double bound = g->outputBound();
            double peak = 0.0;
            for (const double hz : {3.0, 40.0, 900.0})
                for (const bool square : {false, true}) {
                    std::vector<float> x(48000);
                    for (std::size_t i = 0; i < x.size(); ++i) {
                        const double s = std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / 48000.0);
                        x[i] = static_cast<float>(square ? (s >= 0.0 ? 1.0 : -1.0) : s);
                    }
                    for (const float s : chain(v, Route::Tail, x, 48000.0, RenderQuality::Live)) peak = std::max(peak, std::abs(static_cast<double>(s)));
                }
            INFO("type " << type << ", bias " << bias << ": peak " << peak << ", bound " << bound);
            if (bias == 0.0f) ringing = std::max(1.0, peak / bound);
            else CHECK(peak <= 1.02 * ringing * bound);
        }
    }
}

TEST_CASE("turning Bias up does not drop a shaper from a chain that runs without it", "[p4-eng-003][fast][wiring]") {
    // Every ordered pair of types at unequal drives, in one segment, over two segments of a route and from a layer
    // into the bus: the layout is the one without bias, whatever it is. One exception: a hard clip at +0 dB,
    // which does nothing without bias, may lose its pass when a bias would make it one shaper too many.
    const auto layout = [](const ParamValues& v) {
        const GraphDesc d = describeGraph(v.quantised(), CurveSet{});
        std::vector<int> active{static_cast<int>(d.issues)};
        for (std::size_t r = 0; r < d.blocks.size(); ++r)
            for (std::size_t i = 0; i < d.count[r]; ++i) active.push_back(d.blocks[r][i].active ? d.blocks[r][i].passes : 0);
        return active;
    };
    std::size_t accepted = 0, idleClippersOff = 0;
    for (int first = 0; first < 11; ++first)
        for (int second = 0; second < 11; ++second)
            for (const auto& [a, b] : {std::pair{0.0f, 0.0f}, std::pair{12.0f, 0.0f}, std::pair{0.0f, 12.0f}, std::pair{6.0f, 3.0f}, std::pair{30.0f, 0.0f}})
                for (const int shape : {0, 1, 2}) {
                    ParamValues v;
                    group(v, 0, Route::Tail, 0, first, a);
                    group(v, 1, shape == 2 ? Route::Bus : Route::Tail, 2, second, b);
                    group(v, 2, shape == 2 ? Route::Bus : Route::Tail, 3, 1, 3.0f);
                    if (shape == 1) { // the flanger ends the first segment
                        v.set(pid::fx(pid::Fx::Flanger, pid::kFxEnabled), 1.0f);
                        v.set(pid::fx(pid::Fx::Flanger, pid::kFxRoute), static_cast<float>(Route::Tail));
                        v.set(pid::fx(pid::Fx::Flanger, pid::kFxPosition), 1.0f);
                    }
                    const auto before = layout(v);
                    const GraphDesc without = describeGraph(v.quantised(), CurveSet{});
                    accepted += (before[0] & static_cast<int>(kIssueLayoutRejected)) == 0 ? 1u : 0u;
                    for (const float bias : {-1.0f, 0.001f, 1.0f}) {
                        for (std::uint32_t g = 0; g < 3; ++g) v.set(pid::shaper(g, pid::ShaperSlot::Bias), bias);
                        INFO("types " << first << " +" << a << " dB, " << second << " +" << b << " dB, shape " << shape << ", bias " << bias);
                        if (first != 0 && second != 0) {
                            CHECK(layout(v) == before);
                            continue;
                        }
                        const GraphDesc d = describeGraph(v.quantised(), CurveSet{});
                        for (std::size_t r = 0; r < d.blocks.size(); ++r)
                            for (std::size_t i = 0; i < d.count[r]; ++i) {
                                const auto &x = d.blocks[r][i], &y = without.blocks[r][i];
                                CHECK(x.active == y.active);
                                if (x.passes == y.passes) continue;
                                ++idleClippersOff;
                                CHECK(x.kind == BlockKind::ShaperGroup);
                                CHECK(x.passes == 0);
                                CHECK(v.getInt(pid::shaper(x.index, pid::ShaperSlot::Type)) == 0);
                                CHECK(v.get(pid::shaper(x.index, pid::ShaperSlot::Drive)) == 0.0f);
                                CHECK((d.issues & kIssueLayoutRejected) != 0);
                            }
                    }
                }
    CHECK(accepted > 200);
    CHECK(idleClippersOff > 0);
}

TEST_CASE("a clipper that a bias would wake keeps its output gain, its mix and the level bound", "[p4-eng-003][fast][wiring]") {
    std::vector<float> x(9600);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * 55.0 * static_cast<double>(i) / 48000.0));
    const auto peakOf = [](const std::vector<float>& y) {
        float p = 0.0f;
        for (float s : y) p = std::max(p, std::abs(s));
        return static_cast<double>(p);
    };
    for (const float gainDb : {-12.0f, 0.0f, 6.0f})
        for (const float mix : {1.0f, 0.5f})
            for (const bool clipLast : {true, false}) {
                INFO("output " << gainDb << " dB, mix " << mix << ", clipper " << (clipLast ? "last" : "first"));
                ParamValues v;
                const std::uint32_t clip = clipLast ? 1u : 0u;
                group(v, 1u - clip, Route::Tail, clipLast ? 0 : 1, 1, 12.0f);
                group(v, clip, Route::Tail, clipLast ? 1 : 0, 0, 0.0f);
                v.set(pid::shaper(clip, pid::ShaperSlot::OutGain), gainDb);
                v.set(pid::shaper(clip, pid::ShaperSlot::Mix), mix);
                const double plain = peakOf(chain(v, Route::Tail, x, 48000.0, RenderQuality::Live));
                for (const float bias : {0.001f, 0.3f}) {
                    v.set(pid::shaper(0, pid::ShaperSlot::Bias), bias);
                    const ParamValues q = v.quantised();
                    LayerGraph g;
                    g.prepare(48000.0, 512, RenderQuality::Live);
                    g.configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
                    const double biased = peakOf(chain(v, Route::Tail, x, 48000.0, RenderQuality::Live));
                    INFO("bias " << bias << ": peak " << biased << ", without " << plain << ", bound " << g.outputBound());
                    CHECK(biased <= 1.02 * g.outputBound());
                    CHECK(biased < 1.5 * plain); // the lows tilt (D-646), the level does not jump by the gain
                    CHECK(biased > 0.7 * plain);
                }
            }
}

TEST_CASE("a biased layer sleeps soon after its signal ends", "[p4-eng-003][fast][wiring]") {
    // The blocker behind the bias falls with 23 ms per factor e and then becomes exactly 0. The diode is left out:
    // its own blocker, as on main, needs 16 s with or without a bias.
    constexpr std::size_t kBlock = 64, kSignal = 4800, kSecond = 48000;
    for (const int type : {0, 1, 3, 4, 7, 10}) {
        ParamValues v;
        group(v, 0, Route::Tail, 0, type, 6.0f);
        v.set(pid::shaper(0, pid::ShaperSlot::Bias), 0.4f);
        const ParamValues q = v.quantised();
        auto g = std::make_unique<LayerGraph>();
        g->prepare(48000.0, 512, RenderQuality::Live);
        g->configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
        std::vector<float> x(kSecond + kSignal), y(x.size());
        for (std::size_t i = 0; i < kSignal; ++i)
            x[i] = 0.8f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 60.0 * static_cast<double>(i) / 48000.0));
        // Through process(), which is where a layer sleeps; the other layers have no chain.
        const std::vector<float> zeros(x.size(), 0.0f);
        const auto run = [&](LayerGraph& graph, std::vector<float>& to, auto&& next, std::uint64_t* late) {
            for (std::size_t i = 0; i < x.size();) {
                const std::size_t n = std::min<std::size_t>(next(i), x.size() - i);
                std::array<const float*, 6> from{};
                from.fill(zeros.data());
                from[static_cast<std::size_t>(Route::Tail)] = x.data() + i;
                if (late && i <= kSignal + kSecond * 7 / 10) *late = graph.restSkippedSamples();
                graph.process(from, to.data() + i, n);
                i += n;
            }
        };
        std::uint64_t before = 0;
        run(*g, y, [](std::size_t) { return kBlock; }, &before);
        INFO("type " << type);
        CHECK(g->restSkippedSamples() > before + kSecond / 5);
        CHECK(y.back() == 0.0f);
        // Sleeping changes no bit: the same through odd blocks.
        auto h = std::make_unique<LayerGraph>();
        h->prepare(48000.0, 512, RenderQuality::Live);
        h->configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
        std::vector<float> z(x.size());
        run(*h, z, [](std::size_t i) { return i % 2 == 0 ? 37 : 512; }, nullptr);
        CHECK(z == y);
    }
}

TEST_CASE("a stored kick of a bundled preset keeps the DC limit with Bias at both ends", "[p4-eng-003][fast][wiring]") {
    // The live voice does not (D-646): mostly its bus clipper makes DC of the lopsided wave. The stored kick takes it out.
    std::size_t biased = 0;
    for (const CorpusEntry& e : corpus()) {
        if (e.fixture) continue;
        for (const float bias : {-1.0f, 1.0f}) {
            ParamValues v = e.effective;
            for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g) v.set(pid::shaper(g, pid::ShaperSlot::Bias), bias);
            for (const int note : {29, 36})
                for (const bool playback : {false, true}) {
                    const auto d = renderReference(v, note, 127, 150.0, 48000.0, playback);
                    const double dc = inv::dcAfter100ms(d.x, 48000.0);
                    INFO(e.name << ", bias " << bias << ", note " << note << ", playback gain " << playback << ": " << dc);
                    REQUIRE(d.ok);
                    CHECK(dc < inv::kDcLimit);
                    biased += sameBytes(d.x, renderReference(e.effective, note, 127, 150.0, 48000.0, playback).x) ? 0u : 1u;
                }
        }
    }
    CHECK(biased == 8u * 2u * 2u * 2u); // Bias sounds in each of them
}
