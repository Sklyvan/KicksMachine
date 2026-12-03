// Aliasing of the gain-modulating dynamics blocks (features P3-DSP-018, 019; gates D-017, D-019):
// the D-017 stepped sweep (27 tones, 1 kHz to 20 kHz at 48 kHz, coherent 16384-point frame,
// every non-harmonic bin up to 20 kHz counts) through MultibandDynamics and TransientShaper at
// aggressive settings. They run at the base rate with no oversampling, so they must meet the
// Reference gate, -80 dBFS (DECISIONS D-106). A gain that follows a steady sine's level moves
// at 2f (detector ripple), which puts sidebands on f +- 2f: harmonics below 8 kHz, aliases above.
#include "dsp/MultibandDynamics.h"
#include "dsp/TransientShaper.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384;
constexpr std::size_t kSettle = 48000;
constexpr double kGateDbfs = -80.0;

template <class Process>
double sweep(Process process, const char* label) {
    double worst = -400.0;
    for (std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
        std::vector<float> x(kSettle + kFrame);
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) * static_cast<double>(i) / static_cast<double>(kFrame)));
        process(x);
        const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
        INFO(label << ", tone " << static_cast<double>(bin) * kSr / static_cast<double>(kFrame) << " Hz: " << a << " dBFS aliased");
        CHECK(a < kGateDbfs);
        worst = std::max(worst, a);
    }
    return worst;
}

} // namespace

TEST_CASE("MultibandDynamics: aliasing sweep below -80 dBFS", "[sweep][dynamics]") {
    for (DynamicsMode mode : {DynamicsMode::Both, DynamicsMode::UpwardOnly, DynamicsMode::DownwardOnly}) {
        const double worst = sweep(
            [mode](std::vector<float>& x) {
                MultibandDynamics d;
                d.prepare(kSr, 128);
                d.setMode(mode);
                d.setTimes(0.1f, 5.0f); // fastest ballistics: the gain follows the detector ripple
                d.setMaxUpwardDb(36.0f);
                // A 0 dBFS sine reads -3 dB: 21 dB over the downward threshold at 20:1, and the
                // upward threshold above it boosts by 9 dB at 4:1.
                for (int b = 0; b < 3; ++b) d.setBand(b, {-24.0f, 20.0f, 9.0f, 4.0f});
                d.setOutputGainDb(-12.0f);
                d.reset();
                for (std::size_t i = 0; i < x.size(); i += 128) d.process(x.data() + i, nullptr, std::min<std::size_t>(128, x.size() - i));
            },
            "multiband");
        INFO("mode " << static_cast<int>(mode) << ": worst " << worst << " dBFS");
        CHECK(worst < kGateDbfs);
    }
}

TEST_CASE("TransientShaper: aliasing sweep below -80 dBFS", "[sweep][transient]") {
    const double worst = sweep(
        [](std::vector<float>& x) {
            TransientShaper t;
            t.prepare(kSr, 128);
            t.setAttack(1.0f);
            t.setSustain(1.0f);
            t.reset();
            for (std::size_t i = 0; i < x.size(); i += 128) t.process(x.data() + i, nullptr, std::min<std::size_t>(128, x.size() - i));
        },
        "transient");
    INFO("worst " << worst << " dBFS");
    CHECK(worst < kGateDbfs);
}
