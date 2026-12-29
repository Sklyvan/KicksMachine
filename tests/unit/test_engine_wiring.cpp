// P4-ENG-003, slice 1: saved parameters that did not reach the sound. Contract docs/contracts/P4-ENG-003.md,
// decisions D-644 to D-649. Each part checks that the parameter now sounds as documented, that its
// default leaves every sample as it was, and that the host block size does not matter.
#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"
#include "ReverbUtils.h"
#include "dsp/FdnReverb.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Phaser.h"
#include "dsp/PlateReverb.h"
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
#include <tuple>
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
        const bool reads = type == 5 || type == 6 || type == 7 || type == 9;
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

TEST_CASE("turning Bias up changes no chain, whatever the shapers, drives and gains", "[p4-eng-003][fast][wiring]") {
    // Every ordered pair of types at unequal drives and output gains, in one segment, over two segments of a route
    // and from a layer into the bus: every block, its passes and its place are those without bias.
    std::size_t accepted = 0, refused = 0;
    for (int first = 0; first < 11; ++first)
        for (int second = 0; second < 11; ++second)
            for (const auto& [a, b, out] : {std::tuple{0.0f, 0.0f, 0.0f}, std::tuple{12.0f, 0.0f, 0.0f}, std::tuple{0.0f, 12.0f, 0.0f},
                                            std::tuple{6.0f, 3.0f, 0.0f}, std::tuple{30.0f, 0.0f, 0.0f}, std::tuple{12.0f, 12.0f, -12.0f},
                                            std::tuple{12.0f, 24.0f, -24.0f}, std::tuple{12.0f, 6.0f, -12.0f}})
                for (const int shape : {0, 1, 2, 3}) {
                    ParamValues v;
                    group(v, 0, Route::Tail, 0, first, a);
                    v.set(pid::shaper(0, pid::ShaperSlot::OutGain), out);
                    group(v, 1, shape == 2 ? Route::Bus : Route::Tail, 2, second, b);
                    if (shape != 3) group(v, 2, shape == 2 ? Route::Bus : Route::Tail, 3, 1, 3.0f);
                    if (shape == 3) v.set(pid::shaper(1, pid::ShaperSlot::Passes), 3.0f);
                    if (shape == 1) { // the flanger ends the first segment
                        v.set(pid::fx(pid::Fx::Flanger, pid::kFxEnabled), 1.0f);
                        v.set(pid::fx(pid::Fx::Flanger, pid::kFxRoute), static_cast<float>(Route::Tail));
                        v.set(pid::fx(pid::Fx::Flanger, pid::kFxPosition), 1.0f);
                    }
                    const GraphDesc plain = describeGraph(v.quantised(), CurveSet{});
                    accepted += plain.issues == 0u ? 1u : 0u;
                    for (const float bias : {-1.0f, 0.001f, 1.0f}) {
                        for (std::uint32_t g = 0; g < 3; ++g) v.set(pid::shaper(g, pid::ShaperSlot::Bias), bias);
                        INFO("types " << first << " +" << a << " dB, output " << out << " dB, " << second << " +" << b << " dB, shape " << shape
                                      << ", bias " << bias);
                        const GraphDesc d = describeGraph(v.quantised(), CurveSet{});
                        CHECK(d.blocks == plain.blocks);
                        CHECK(d.count == plain.count);
                        CHECK((d.issues & ~static_cast<std::uint32_t>(kIssueBiasRejected)) == plain.issues);
                        if ((d.issues & kIssueBiasRejected) == 0u) continue;
                        ++refused; // only a hard clip has a range in which it does nothing
                        CHECK((first == 0 || second == 0));
                    }
                }
    CHECK(accepted > 200);
    CHECK(refused > 0);
}

TEST_CASE("a kick whose bias the layout rule refuses is the kick without bias, bit for bit", "[p4-eng-003][fast][wiring]") {
    // The clipper does nothing, or is only a gain, until a bias makes it clip (DSP review of D-646, rounds 1 to 3).
    struct Case {
        float drive, out, clipDrive, clipOut, mix;
        int passes;
    };
    for (const Case& c : {Case{12, 0, 0, 0, 1, 1}, Case{12, 0, 0, -12, 1, 1}, Case{12, 0, 0, 6, 0.5f, 1}, Case{12, -12, 12, 0, 1, 1},
                          Case{12, -24, 24, 0, 1, 1}, Case{12, -12, 6, 0, 1, 1}, Case{12, 0, 0, 0, 1, 3}})
        for (const bool clipLast : {true, false}) {
            if (!clipLast && c.out != 0.0f) continue; // the level is turned down in front of the clipper
            ParamValues v;
            const std::uint32_t clip = clipLast ? 1u : 0u, other = 1u - clip;
            group(v, other, Route::Tail, static_cast<int>(other), 1, c.drive);
            v.set(pid::shaper(other, pid::ShaperSlot::OutGain), c.out);
            group(v, clip, Route::Tail, static_cast<int>(clip), 0, c.clipDrive);
            v.set(pid::shaper(clip, pid::ShaperSlot::OutGain), c.clipOut);
            v.set(pid::shaper(clip, pid::ShaperSlot::Mix), c.mix);
            v.set(pid::shaper(clip, pid::ShaperSlot::Passes), static_cast<float>(c.passes));
            REQUIRE(describeGraph(v.quantised(), CurveSet{}).issues == 0u);
            const auto live = liveInBlocks(v, 48000.0, 512);
            const auto stored = renderReference(v, 33, 127, 150.0, 48000.0, false);
            for (const float bias : {0.001f, 1.0f}) {
                ParamValues b = v;
                b.set(pid::shaper(0, pid::ShaperSlot::Bias), bias);
                INFO("tanh +" << c.drive << " dB, output " << c.out << ", clipper +" << c.clipDrive << " dB, output " << c.clipOut << ", mix "
                              << c.mix << ", " << c.passes << " passes, " << (clipLast ? "last" : "first") << ", bias " << bias);
                REQUIRE((describeGraph(b.quantised(), CurveSet{}).issues & kIssueBiasRejected) != 0u);
                CHECK(sameBytes(live, liveInBlocks(b, 48000.0, 512)));
                CHECK(sameBytes(stored.x, renderReference(b, 33, 127, 150.0, 48000.0, false).x));
            }
        }
    // The next note is judged anew, and a layer that is off takes no bias from the others.
    ParamValues v;
    group(v, 0, Route::Tail, 0, 1, 12.0f);
    group(v, 1, Route::Tail, 1, 0, 0.0f);
    v.set(pid::shaper(0, pid::ShaperSlot::Bias), 0.3f);
    CHECK((describeGraph(v.quantised(), CurveSet{}).issues & kIssueBiasRejected) != 0u);
    v.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::Enabled), 0.0f);
    CHECK((describeGraph(v.quantised(), CurveSet{}).issues & kIssueBiasRejected) == 0u);
}

TEST_CASE("the bias is refused exactly where the kick equals the one without bias", "[p4-eng-003][fast][wiring]") {
    // A tanh and a hard clip that is only a gain without bias, over the point where a bias on the clipper wakes it.
    // Below it the bias must sound, from it on the kick is the one at Bias 0; and the refusal starts once.
    for (const auto& [out, drive] : {std::pair{-12.0f, 6.0f}, std::pair{-18.0f, 6.0f}, std::pair{-12.0f, 3.0f}}) {
        ParamValues v;
        group(v, 0, Route::Tail, 0, 1, 12.0f);
        v.set(pid::shaper(0, pid::ShaperSlot::OutGain), out);
        group(v, 1, Route::Tail, 1, 0, drive);
        // A second bias that always sounds as long as nothing is refused: on another layer, away from the pair.
        group(v, 2, Route::Punch, 0, 1, 9.0f);
        v.set(pid::shaper(2, pid::ShaperSlot::Bias), 0.0f);
        const auto plain = liveInBlocks(v, 48000.0, 512);
        const auto stored = renderReference(v, 33, 127, 150.0, 48000.0, false);
        v.set(pid::shaper(2, pid::ShaperSlot::Bias), 0.2f);
        bool before = false;
        std::size_t acts = 0, refused = 0;
        for (int i = 0; i <= 20; ++i) {
            const float bias = 0.05f * static_cast<float>(i);
            v.set(pid::shaper(1, pid::ShaperSlot::Bias), bias);
            const bool flag = (describeGraph(v.quantised(), CurveSet{}).issues & kIssueBiasRejected) != 0u;
            INFO("tanh output " << out << " dB, clipper +" << drive << " dB, bias " << bias << (flag ? ", refused" : ", taken"));
            CHECK(sameBytes(plain, liveInBlocks(v, 48000.0, 512)) == flag);
            CHECK(sameBytes(stored.x, renderReference(v, 33, 127, 150.0, 48000.0, false).x) == flag);
            CHECK((flag || !before)); // refused once, refused for every larger bias
            before = flag;
            ++(flag ? refused : acts);
        }
        CHECK(acts > 0);
        CHECK(refused > 0);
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
    std::size_t biased = 0, presets = 0;
    for (const CorpusEntry& e : corpus()) {
        if (e.fixture) continue;
        ++presets;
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
    CHECK(presets >= 8u);
    CHECK(biased == presets * 2u * 2u * 2u); // Bias sounds in each of them
}

// Reverb Damping: one pass through the loop takes from the highs what a decay time of Decay x Damping / 8000 Hz would,
// through a first-order shelf at Damping. From 8 kHz up it takes nothing extra (D-674).

namespace {

/// Reverb A (0) or B (1) alone on a route, fully wet, 2 s of decay.
ParamValues reverbOn(std::uint32_t which, int type, float dampingHz, Route r = Route::Tail) {
    const pid::Fx f = which == 0 ? pid::Fx::ReverbA : pid::Fx::ReverbB;
    ParamValues v;
    v.set(pid::fx(f, 0), 1.0f);
    v.set(pid::fx(f, 1), static_cast<float>(r));
    v.set(pid::fx(f, 2), static_cast<float>(type));
    v.set(pid::fx(f, 3), 2.0f);
    v.set(pid::fx(f, 4), dampingHz);
    v.set(pid::fx(f, 8), 1.0f);
    return v;
}

std::vector<float> impulse(double seconds, double sr) {
    std::vector<float> x(static_cast<std::size_t>(seconds * sr), 0.0f);
    x[0] = 1.0f;
    return x;
}

/// Decay time at hz of a loop of `loopSec` that loses 60 dB in t60 at the lows and in ratio x t60 at the highs,
/// with a first-order shelf in between, from the formula and not from the engine's coefficients. The plate's long loop
/// makes the shelf the limit: its highs die later than ratio x t60.
double dampedT60(double t60, double ratio, double dampingHz, double hz, double sr, double loopSec) {
    const double w = std::tan(std::numbers::pi * hz / sr) / std::tan(std::numbers::pi * dampingHz / sr);
    const double low = std::pow(10.0, -3.0 * loopSec / t60), high = std::pow(10.0, -3.0 * loopSec / (t60 * ratio));
    return -3.0 * loopSec / std::log10(std::sqrt((high * high * w * w + low * low) / (w * w + 1.0)));
}

} // namespace

TEST_CASE("reverb Damping shortens the highs as its shelf says and the lows by less than 15 percent", "[p4-eng-003][fast][wiring]") {
    for (const double sr : {44100.0, 48000.0, 96000.0})
        for (const std::uint32_t which : {0u, 1u})
            for (const int type : {0, 1})
                for (const float damping : {8000.0f, 4000.0f, 2000.0f, 500.0f}) {
                    const auto h = chain(reverbOn(which, type, damping), Route::Tail, impulse(3.0, sr), sr, RenderQuality::Live);
                    const double low = fitDecay(bandPass(h, sr, 100.0, 1.4), sr).t60;
                    const double high = fitDecay(bandPass(h, sr, 6000.0, 3.0), sr).t60;
                    // Mean delay of an FDN line, half the plate's loop.
                    const double want = dampedT60(2.0, static_cast<double>(damping) / 8000.0, static_cast<double>(damping), 6000.0, sr, type == 0 ? 0.019 : 0.38);
                    INFO(sr << " Hz, reverb " << which << ", type " << type << ", Damping " << damping << ": 100 Hz " << low
                            << " s, 6 kHz " << high << " s, wanted " << want);
                    CHECK(std::abs(low / 2.0 - 1.0) < 0.15);
                    CHECK(std::abs(high / want - 1.0) < 0.2);
                }
}

TEST_CASE("reverb Damping at its default and above is the reverb every kick had before, bit for bit", "[p4-eng-003][fast][wiring]") {
    // The blocks set as the graph set them before D-674: no high-frequency damping.
    const auto before = [](auto reverb, float decay, float damping, std::vector<float> x, double sr) {
        reverb->prepare(sr, 32);
        reverb->setDecay(decay);
        reverb->setDampingFrequency(damping);
        reverb->setPreDelayMs(0.0f);
        reverb->setMix(1.0f);
        reverb->reset();
        for (std::size_t i = 0; i < x.size(); i += 32) reverb->process(x.data() + i, std::min<std::size_t>(32, x.size() - i));
        return x;
    };
    for (const double sr : {44100.0, 48000.0, 192000.0})
        for (const float decay : {0.1f, 2.0f, 10.0f})
            for (const float damping : {8000.0f, 8000.5f, 12000.0f, 20000.0f}) {
                INFO(sr << " Hz, decay " << decay << " s, Damping " << damping);
                const auto x = impulse(0.5, sr);
                ParamValues a = reverbOn(0, 0, damping), b = reverbOn(1, 1, damping);
                a.set(pid::fx(pid::Fx::ReverbA, 3), decay);
                b.set(pid::fx(pid::Fx::ReverbB, 3), decay);
                CHECK(sameBytes(chain(a, Route::Tail, x, sr, RenderQuality::Live),
                                before(std::make_unique<km::dsp::FdnReverb>(), decay, damping, x, sr)));
                CHECK(sameBytes(chain(b, Route::Tail, x, sr, RenderQuality::Live),
                                before(std::make_unique<km::dsp::PlateReverb>(), decay, damping, x, sr)));
            }
}

TEST_CASE("damped reverbs before a clipper render the same bits for every host block and after another kick",
          "[p4-eng-003][fast][wiring]") {
    // The use it is for: a dark reverb in front of the distortion.
    ParamValues v = reverbOn(0, 0, 1200.0f);
    v.set(pid::fx(pid::Fx::ReverbB, 0), 1.0f);
    v.set(pid::fx(pid::Fx::ReverbB, 2), 1.0f);
    v.set(pid::fx(pid::Fx::ReverbB, 4), 700.0f);
    group(v, 0, Route::Tail, 7, 1, 18.0f);
    ParamValues bright = v;
    bright.set(pid::fx(pid::Fx::ReverbA, 4), 8000.0f);
    bright.set(pid::fx(pid::Fx::ReverbB, 4), 8000.0f);
    for (const double sr : {44100.0, 48000.0, 192000.0}) {
        const auto whole = liveInBlocks(v, sr, 512);
        CHECK_FALSE(sameBytes(whole, liveInBlocks(bright, sr, 512)));
        for (const std::size_t block : {std::size_t{1}, std::size_t{509}, std::size_t{4096}}) {
            INFO(sr << " Hz, blocks of " << block);
            CHECK(sameBytes(whole, liveInBlocks(v, sr, block)));
        }
    }
    // A graph that held the bright kick, and then a dark one, starts each like a fresh graph.
    const auto x = impulse(0.5, 48000.0);
    auto g = std::make_unique<LayerGraph>();
    g->prepare(48000.0, 32, RenderQuality::Live);
    for (const ParamValues* p : {&bright, &v, &bright}) {
        const ParamValues q = p->quantised();
        g->configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
        std::vector<float> y(x.size());
        g->processChain(Route::Tail, x.data(), y.data(), x.size());
        CHECK(sameBytes(y, chain(*p, Route::Tail, x, 48000.0, RenderQuality::Live)));
    }
}

// Reverb modulation: how far the reverb's delays move; 0.2, the default, as before (D-675).

namespace {

/// Energy around, not at, a steady 100 Hz tone after the reverb, in dB of the tone: what moving delays add.
double smearDb(const ParamValues& v, double sr, RenderQuality quality) {
    const auto n = static_cast<std::size_t>(sr); // 1 s, whole periods
    std::vector<float> x(4 * n);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = 0.5f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 100.0 * static_cast<double>(i % n) / sr));
    const auto y = chain(v, Route::Tail, x, sr, quality);
    std::vector<float> end(y.end() - static_cast<std::ptrdiff_t>(n), y.end());
    double around = 0.0;
    for (int hz = 1; hz <= 40; ++hz)
        around += std::pow(magnitude(end, sr, 100.0 - hz), 2.0) + std::pow(magnitude(end, sr, 100.0 + hz), 2.0);
    return 10.0 * std::log10(std::max(around, 1e-30) / std::pow(magnitude(end, sr, 100.0), 2.0));
}

ParamValues modulated(std::uint32_t which, int type, float mod) {
    ParamValues v = reverbOn(which, type, 8000.0f);
    v.set(pid::fx(which == 0 ? pid::Fx::ReverbA : pid::Fx::ReverbB, 7), mod);
    return v;
}

} // namespace

TEST_CASE("reverb modulation smears a steady tone more the higher it is", "[p4-eng-003][fast][wiring]") {
    for (const double sr : {44100.0, 96000.0})
        for (const std::uint32_t which : {0u, 1u})
            for (const int type : {0, 1}) {
                std::vector<double> smear;
                for (const float mod : {0.0f, 0.2f, 0.4f, 1.0f}) smear.push_back(smearDb(modulated(which, type, mod), sr, RenderQuality::Live));
                INFO(sr << " Hz, reverb " << which << ", type " << type << ": " << smear[0] << ", " << smear[1] << ", " << smear[2] << ", " << smear[3]);
                CHECK(smear[0] < -60.0); // at 0 nothing moves
                if (type == 0) CHECK(smear[1] < -60.0); // the FDN never moved before
                else CHECK(smear[1] > -40.0);           // the plate always did
                CHECK(smear[2] > smear[1] + 1.0);
                CHECK(smear[2] > -40.0);
            }
}

TEST_CASE("reverb modulation moves the delays as far as documented, at the default as before", "[p4-eng-003][fast][wiring]") {
    // The bare blocks; `ms` below 0 leaves the block's own setting, as the graph did before D-675.
    const auto bare = [](auto reverb, float ms, float rateHz, std::vector<float> x, double sr) {
        reverb->prepare(sr, 32);
        reverb->setDecay(2.0f);
        reverb->setDampingFrequency(8000.0f);
        if (ms >= 0.0f) reverb->setModulation(ms, rateHz);
        reverb->setMix(1.0f);
        reverb->reset();
        for (std::size_t i = 0; i < x.size(); i += 32) reverb->process(x.data() + i, std::min<std::size_t>(32, x.size() - i));
        return x;
    };
    struct Row {
        float mod, fdnMs, plateMs;
    };
    for (const double sr : {44100.0, 48000.0, 192000.0})
        for (const Row row : {Row{0.0f, 0.0f, 0.0f}, Row{0.2f, -1.0f, -1.0f}, Row{1.0f, 2.0f, 1.5f}}) {
            INFO(sr << " Hz, modulation " << row.mod);
            const auto x = impulse(0.5, sr);
            CHECK(sameBytes(chain(modulated(0, 0, row.mod), Route::Tail, x, sr, RenderQuality::Live),
                            bare(std::make_unique<km::dsp::FdnReverb>(), row.fdnMs, 0.7f, x, sr)));
            CHECK(sameBytes(chain(modulated(1, 1, row.mod), Route::Tail, x, sr, RenderQuality::Live),
                            bare(std::make_unique<km::dsp::PlateReverb>(), row.plateMs, 1.0f, x, sr)));
        }
}

TEST_CASE("modulated reverbs render the same bits for every host block and note after note", "[p4-eng-003][fast][wiring]") {
    ParamValues v = modulated(0, 0, 0.9f);
    v.set(pid::fx(pid::Fx::ReverbB, 0), 1.0f);
    v.set(pid::fx(pid::Fx::ReverbB, 2), 1.0f);
    v.set(pid::fx(pid::Fx::ReverbB, 7), 0.6f);
    group(v, 0, Route::Tail, 7, 1, 18.0f);
    for (const double sr : {44100.0, 192000.0}) {
        const auto whole = liveInBlocks(v, sr, 512);
        for (const std::size_t block : {std::size_t{1}, std::size_t{509}, std::size_t{4096}}) {
            INFO(sr << " Hz, blocks of " << block);
            CHECK(sameBytes(whole, liveInBlocks(v, sr, block)));
        }
    }
    const auto x = impulse(0.5, 48000.0);
    const ParamValues still = modulated(0, 0, 0.2f);
    auto g = std::make_unique<LayerGraph>();
    g->prepare(48000.0, 32, RenderQuality::Live);
    for (const ParamValues& p : {v, still, v, v}) {
        const ParamValues q = p.quantised();
        g->configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
        std::vector<float> y(x.size());
        g->processChain(Route::Tail, x.data(), y.data(), x.size());
        CHECK(sameBytes(y, chain(p, Route::Tail, x, 48000.0, RenderQuality::Live)));
    }
}

// Reverb Size: one factor on every delay of the reverb, 0.5 at 0, 1 at the default, 1.8 at 1 (D-678).

namespace {

ParamValues sized(std::uint32_t which, int type, float size, float decay = 2.0f) {
    ParamValues v = reverbOn(which, type, 8000.0f);
    const pid::Fx f = which == 0 ? pid::Fx::ReverbA : pid::Fx::ReverbB;
    v.set(pid::fx(f, 3), decay);
    v.set(pid::fx(f, 6), size);
    return v;
}

double sizeFactor(double size) { return 0.5 + 0.7 * size + 0.6 * size * size; }

} // namespace

TEST_CASE("reverb Size moves the first echo as documented", "[p4-eng-003][fast][wiring]") {
    for (const double sr : {44100.0, 48000.0, 192000.0})
        for (const std::uint32_t which : {0u, 1u})
            for (const int type : {0, 1})
                for (const float size : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
                    const auto h = chain(sized(which, type, size), Route::Tail, impulse(0.1, sr), sr, RenderQuality::Live);
                    // The shortest line of the FDN; the plate's nearest output tap.
                    const double want = (type == 0 ? 7.1e-3 : 266.0 / 29761.0) * sizeFactor(static_cast<double>(size));
                    std::size_t first = 0;
                    while (first < h.size() && std::abs(h[first]) < 1e-5f) ++first;
                    INFO(sr << " Hz, reverb " << which << ", type " << type << ", Size " << size << ": first echo at "
                            << static_cast<double>(first) / sr * 1e3 << " ms, wanted " << want * 1e3);
                    CHECK(std::abs(static_cast<double>(first) / sr / want - 1.0) < 0.03);
                }
}

TEST_CASE("reverb Size leaves the decay time at what Decay says", "[p4-eng-003][fast][wiring]") {
    for (const double sr : {44100.0, 96000.0})
        for (const int type : {0, 1})
            for (const float decay : {1.5f, 3.0f})
                for (const float size : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
                    const auto h = chain(sized(0, type, size, decay), Route::Tail, impulse(1.5 * static_cast<double>(decay) + 0.3, sr), sr, RenderQuality::Live);
                    const double t60 = fitDecay(h, sr).t60;
                    INFO(sr << " Hz, type " << type << ", Decay " << decay << " s, Size " << size << ": " << t60 << " s");
                    CHECK(std::abs(t60 / static_cast<double>(decay) - 1.0) < 0.10);
                }
}

TEST_CASE("a small reverb can fade faster than the shortest decay of the default", "[p4-eng-003][fast][wiring]") {
    struct Row {
        int type;
        float decay;
    };
    for (const double sr : {44100.0, 96000.0})
        for (const Row row : {Row{0, 0.12f}, Row{1, 0.3f}}) { // the default's shortest are 0.2 s and 0.55 s
            const auto t60 = [&](float size) {
                return fitDecay(chain(sized(0, row.type, size, row.decay), Route::Tail, impulse(1.5, sr), sr, RenderQuality::Live), sr).t60;
            };
            const double small = t60(0.0f), normal = t60(0.5f);
            INFO(sr << " Hz, type " << row.type << ", Decay " << row.decay << " s: " << small << " s at Size 0, " << normal << " s at 0.5");
            CHECK(std::abs(small / static_cast<double>(row.decay) - 1.0) < 0.10);
            CHECK(normal > 1.4 * static_cast<double>(row.decay));
        }
}

TEST_CASE("two reverbs in one chain play as one after the other, each with its own memory", "[p4-eng-003][fast][wiring]") {
    for (const int type : {0, 1}) {
        const ParamValues a = sized(0, type, 0.8f), b = sized(1, type, 0.3f);
        ParamValues both = a;
        for (std::uint32_t slot = 0; slot < 9; ++slot) both.set(pid::fx(pid::Fx::ReverbB, slot), b.get(pid::fx(pid::Fx::ReverbB, slot)));
        const auto x = impulse(0.5, 48000.0);
        INFO("type " << type);
        CHECK(sameBytes(chain(both, Route::Tail, x, 48000.0, RenderQuality::Live),
                        chain(b, Route::Tail, chain(a, Route::Tail, x, 48000.0, RenderQuality::Live), 48000.0, RenderQuality::Live)));
    }
}

TEST_CASE("reverb types and sizes share their memory without a trace from kick to kick", "[p4-eng-003][fast][wiring]") {
    for (const double sr : {44100.0, 48000.0, 192000.0}) {
        // Loud to the end, so that whatever a kick leaves behind would be heard in the next one.
        std::vector<float> x(static_cast<std::size_t>(0.3 * sr));
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = std::sin(0.05f * static_cast<float>(i));
        auto g = std::make_unique<LayerGraph>();
        g->prepare(sr, 32, RenderQuality::Live);
        int n = 0;
        for (const auto& [type, size] : {std::pair{1, 1.0f}, {0, 0.5f}, {1, 0.5f}, {0, 1.0f}, {1, 0.0f}, {0, 0.0f}, {1, 1.0f}, {1, 0.7f}, {0, 1.0f}}) {
            ParamValues v = sized(0, type, size, 5.0f);
            v.set(pid::fx(pid::Fx::ReverbB, 0), 1.0f);
            v.set(pid::fx(pid::Fx::ReverbB, 2), static_cast<float>(1 - type));
            v.set(pid::fx(pid::Fx::ReverbB, 6), 1.0f - size);
            v.set(pid::fx(pid::Fx::ReverbB, 7), 1.0f); // the largest modulation reads the furthest back
            const ParamValues q = v.quantised();
            g->configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
            std::vector<float> y(x.size());
            g->processChain(Route::Tail, x.data(), y.data(), x.size());
            INFO(sr << " Hz, kick " << n++ << ", type " << type << ", Size " << size);
            CHECK(sameBytes(y, chain(v, Route::Tail, x, sr, RenderQuality::Live)));
            // A broken kick in between leaves NaN in all the memory that sounded.
            std::vector<float> bad(x.size(), std::nanf(""));
            g->processChain(Route::Tail, bad.data(), y.data(), bad.size());
        }
    }
}

TEST_CASE("sized reverbs render the same bits for every host block", "[p4-eng-003][fast][wiring]") {
    ParamValues v = sized(0, 0, 1.0f);
    v.set(pid::fx(pid::Fx::ReverbB, 0), 1.0f);
    v.set(pid::fx(pid::Fx::ReverbB, 2), 1.0f);
    v.set(pid::fx(pid::Fx::ReverbB, 6), 0.1f);
    group(v, 0, Route::Tail, 7, 1, 18.0f);
    for (const double sr : {44100.0, 192000.0}) {
        const auto whole = liveInBlocks(v, sr, 512);
        for (const std::size_t block : {std::size_t{1}, std::size_t{509}, std::size_t{4096}}) {
            INFO(sr << " Hz, blocks of " << block);
            CHECK(sameBytes(whole, liveInBlocks(v, sr, block)));
        }
    }
}

TEST_CASE("a Size moved while the reverb sounds waits for the next reset", "[p4-eng-003][fast][wiring]") {
    const auto check = [](auto make) {
        const double sr = 48000.0;
        std::vector<float> in(9600);
        for (std::size_t i = 0; i < in.size(); ++i) in[i] = std::sin(0.03f * static_cast<float>(i));
        const auto run = [&](auto& r) {
            std::vector<float> y = in;
            for (std::size_t i = 0; i < y.size(); i += 64) r.process(y.data() + i, std::min<std::size_t>(64, y.size() - i));
            return y;
        };
        const auto fresh = [&](float size) {
            auto r = make();
            r->prepare(sr, 64, 1.8);
            r->setSize(size);
            r->reset();
            return run(*r);
        };
        auto r = make();
        r->prepare(sr, 64, 1.8);
        r->reset();
        r->setSize(1.8f);
        CHECK(sameBytes(run(*r), fresh(1.0f)));
        r->reset();
        CHECK(sameBytes(run(*r), fresh(1.8f)));
        r->setSize(std::nanf("")); // ignored
        r->reset();
        CHECK(sameBytes(run(*r), fresh(1.8f)));
        r->setSize(50.0f);
        r->reset();
        CHECK(sameBytes(run(*r), fresh(1.8f)));
        r->setSize(-1.0f);
        r->reset();
        CHECK(sameBytes(run(*r), fresh(0.5f)));
        CHECK_FALSE(sameBytes(fresh(0.5f), fresh(1.0f)));
        // Without a largest size in prepare there is no room to grow.
        auto plain = make();
        plain->prepare(sr, 64);
        plain->setSize(1.8f);
        plain->reset();
        CHECK(sameBytes(run(*plain), fresh(1.0f)));
        // A copy with its own memory is independent of the original.
        auto copy = make();
        *copy = *r;
        r->reset();
        copy->reset();
        (void)run(*copy);
        CHECK(sameBytes(run(*r), fresh(0.5f)));
    };
    check([] { return std::make_unique<km::dsp::FdnReverb>(); });
    check([] { return std::make_unique<km::dsp::PlateReverb>(); });
}

// The waveshaper's Character picks its curve (D-676); the phaser's Spread fans its stages out (D-677).

TEST_CASE("Character picks the waveshaper's curve, from the softest knee to the hardest", "[p4-eng-003][fast][wiring]") {
    using W = km::dsp::shape::Waveshaper;
    struct Row {
        float character;
        W::Curve curve;
    };
    constexpr std::array<Row, 11> rows{{{0.0f, W::Curve::Atan}, {0.12f, W::Curve::Atan}, {0.13f, W::Curve::Algebraic},
                                        {0.37f, W::Curve::Algebraic}, {0.38f, W::Curve::Tanh}, {0.5f, W::Curve::Tanh},
                                        {0.62f, W::Curve::Tanh}, {0.63f, W::Curve::Cubic}, {0.87f, W::Curve::Cubic},
                                        {0.88f, W::Curve::HardClip}, {1.0f, W::Curve::HardClip}}};
    for (const double sr : kRates)
        for (const RenderQuality quality : {RenderQuality::Live, RenderQuality::Reference}) {
            double before = -1.0;
            for (const Row& row : rows) {
                W w;
                w.setCurve(row.curve);
                const auto want = harmonicsOfShape(w, 12.0);
                ParamValues v;
                group(v, 0, Route::Tail, 0, 6, 12.0f);
                v.set(pid::shaper(0, pid::ShaperSlot::Shape), row.character);
                const auto got = harmonicsOf(v, sr, quality);
                for (std::size_t k = 0; k < got.size(); ++k) {
                    INFO("Character " << row.character << ", " << sr << " Hz, harmonic " << k + 1 << ": " << got[k] << " wanted " << want[k]);
                    CHECK(std::abs(got[k] - want[k]) < 0.004);
                }
                // Up to tanh. The cubic's slope of 1.5 at 0 gives it more overtones than the hard clip at the same drive.
                if (row.character > 0.5f) continue;
                INFO("third harmonic, Character " << row.character << ": " << got[2] / got[0] << " after " << before);
                CHECK(got[2] / got[0] > before - 0.004);
                before = got[2] / got[0];
            }
        }
}

TEST_CASE("a waveshaper with another curve plays like the shaper type of that curve", "[p4-eng-003][fast][wiring]") {
    // Same curve, so the same anti-aliasing and layout decisions: hard clip and cubic exist as types of their own.
    for (const RenderQuality quality : {RenderQuality::Live, RenderQuality::Reference})
        for (const auto& [character, type] : {std::pair{0.5f, 1}, {0.75f, 2}, {1.0f, 0}})
            for (const float drive : {3.0f, 12.0f, 30.0f}) {
                const auto play = [&](int t, float c) {
                    ParamValues v;
                    group(v, 0, Route::Tail, 0, t, drive);
                    v.set(pid::shaper(0, pid::ShaperSlot::Shape), c);
                    group(v, 1, Route::Tail, 1, 1, 6.0f);
                    return renderLive(v, quality, 33, 127, 150.0, 48000.0, 512);
                };
                const auto a = play(6, character), b = play(type, 0.5f);
                REQUIRE(a.size() == b.size());
                float worst = 0.0f;
                for (std::size_t i = 0; i < a.size(); ++i) worst = std::max(worst, std::abs(a[i] - b[i]));
                INFO("Character " << character << ", type " << type << ", +" << drive << " dB: " << worst);
                CHECK(worst < 1e-3f);
            }
}

/// The notches of a phaser on the tail (1 kHz, resonance 0.6) between 10 Hz and 20 kHz, in Hz.
std::vector<double> notchesOf(float spread, int stages, double sr, RenderQuality quality, std::vector<float>* response = nullptr) {
    ParamValues v;
    v.set(pid::fx(pid::Fx::Phaser, 0), 1.0f);
    v.set(pid::fx(pid::Fx::Phaser, 1), static_cast<float>(Route::Tail));
    v.set(pid::fx(pid::Fx::Phaser, 2), 1000.0f);
    v.set(pid::fx(pid::Fx::Phaser, 3), 0.6f);
    v.set(pid::fx(pid::Fx::Phaser, 4), static_cast<float>(stages));
    v.set(pid::fx(pid::Fx::Phaser, 5), spread);
    v.set(pid::fx(pid::Fx::Phaser, 6), 0.5f);
    const auto h = chain(v, Route::Tail, impulse(0.3, sr), sr, quality);
    if (response) *response = h;
    std::vector<double> hz, mag, notches;
    for (double f = 10.0; f < 20000.0; f *= 1.004) {
        hz.push_back(f);
        mag.push_back(magnitude(h, sr, f));
    }
    for (std::size_t i = 1; i + 1 < hz.size(); ++i)
        if (mag[i] < mag[i - 1] && mag[i] <= mag[i + 1] && mag[i] < 0.1) notches.push_back(hz[i]);
    return notches;
}

TEST_CASE("phaser Spread pulls the notches apart on both sides of Frequency, from the middle of the knob up",
          "[p4-eng-003][fast][wiring]") {
    for (const double sr : {44100.0, 96000.0})
        for (const int stages : {4, 6, 9}) {
            std::vector<float> plain, other;
            auto before = notchesOf(0.5f, stages, sr, RenderQuality::Live, &plain);
            REQUIRE(before.size() == static_cast<std::size_t>(stages / 2));
            const double octaves = std::log2(before.back() / before.front());
            for (const float spread : {0.6f, 0.75f, 0.9f, 1.0f}) {
                const auto now = notchesOf(spread, stages, sr, RenderQuality::Live);
                INFO(sr << " Hz, " << stages << " stages, Spread " << spread);
                REQUIRE(now.size() == before.size());
                INFO("lowest " << before.front() << " to " << now.front() << ", highest " << before.back() << " to " << now.back());
                CHECK(now.front() < 0.99 * before.front());
                CHECK(now.back() > 1.01 * before.back());
                before = now;
            }
            CHECK(std::log2(before.back() / before.front()) > octaves + 1.0); // clearly wider, not just different
            for (const float spread : {0.0f, 0.2f, 0.499f}) { // identical stages already have the closest notches
                notchesOf(spread, stages, sr, RenderQuality::Live, &other);
                CHECK(sameBytes(plain, other));
            }
        }
}

TEST_CASE("the phaser of the graph is the bare block at Spread's octaves, and at 0.5 the one without Spread", "[p4-eng-003][fast][wiring]") {
    for (const double sr : {44100.0, 96000.0})
        for (const auto& [spread, octaves] : {std::pair{0.5f, -1.0f}, {0.75f, 3.0f}, {1.0f, 6.0f}}) {
            std::vector<float> got;
            notchesOf(spread, 8, sr, RenderQuality::Live, &got);
            auto bare = std::make_unique<km::dsp::Phaser>();
            bare->prepare(sr, 32);
            bare->setFrequency(1000.0f);
            bare->setResonance(0.6f);
            bare->setStages(8);
            if (octaves >= 0.0f) bare->setSpread(octaves);
            bare->setMix(0.5f);
            bare->reset();
            auto want = impulse(0.3, sr);
            bare->process(want.data(), want.size());
            INFO(sr << " Hz, Spread " << spread);
            CHECK(sameBytes(got, want));
        }
}

TEST_CASE("a waveshaper alone runs at the oversampling of its curve's own type", "[p4-eng-003][fast][wiring]") {
    // The corner of the hard clip needs 8x from where it starts to clip, well before a tanh does.
    auto g = std::make_unique<LayerGraph>();
    g->prepare(48000.0, 32, RenderQuality::Live);
    const auto factor = [&](int type, float character, float drive) {
        ParamValues v;
        group(v, 0, Route::Tail, 0, type, drive);
        v.set(pid::shaper(0, pid::ShaperSlot::Shape), character);
        const ParamValues q = v.quantised();
        g->configure(q, CurveSet{}, describeGraph(q, CurveSet{}), 41);
        return g->segmentFactor(Route::Tail);
    };
    for (const float drive : {-3.0f, 0.0f, 2.0f, 6.0f, 24.0f}) {
        INFO("drive " << drive << " dB");
        CHECK(factor(6, 1.0f, drive) == factor(0, 0.5f, drive));
        CHECK(factor(6, 0.75f, drive) == factor(2, 0.5f, drive));
        CHECK(factor(6, 0.5f, drive) == factor(1, 0.5f, drive));
    }
    CHECK(factor(6, 1.0f, 2.0f) == 8);
    CHECK(factor(6, 0.5f, 2.0f) == 4);
}

TEST_CASE("the graph's level bound of the phaser grows with Spread and is the old one up to the middle", "[p4-eng-003][fast][wiring]") {
    // Measured peaks of a unit input: 9.78 / (1 - r) without spread, 11.26 / (1 - r) at 6 octaves (D-677).
    const auto bound = [](float spread, float r) {
        ParamValues v;
        v.set(pid::fx(pid::Fx::Phaser, 0), 1.0f);
        v.set(pid::fx(pid::Fx::Phaser, 1), static_cast<float>(Route::Tail));
        v.set(pid::fx(pid::Fx::Phaser, 3), r);
        v.set(pid::fx(pid::Fx::Phaser, 5), spread);
        v.set(pid::fx(pid::Fx::Phaser, 6), 1.0f);
        const GraphDesc d = describeGraph(v.quantised(), CurveSet{});
        REQUIRE(d.size(Route::Tail) == 1);
        return static_cast<double>(d.at(Route::Tail, 0).bound);
    };
    for (const float r : {0.0f, 0.5f, 0.95f}) {
        INFO("resonance " << r);
        const double loop = 1.0 - static_cast<double>(r);
        CHECK(std::abs(bound(0.5f, r) * loop - 10.8) < 1e-4);
        CHECK(bound(0.0f, r) == bound(0.5f, r));
        CHECK(bound(0.2f, r) == bound(0.5f, r));
        CHECK(bound(0.75f, r) * loop >= 11.69);
        CHECK(bound(1.0f, r) * loop >= 12.59);
    }
}
