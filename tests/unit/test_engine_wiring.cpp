// P4-ENG-003, slice 1: saved parameters that did not reach the sound. Contract docs/contracts/P4-ENG-003.md,
// decisions D-644 to D-649. Each part checks that the parameter now sounds as documented, that its
// default leaves every sample as it was, and that the host block size does not matter.
#include "PresetCorpus.h"
#include "RenderHelpers.h"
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
