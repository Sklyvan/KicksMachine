// Aliasing of the gated reverb's distortion (feature P3-DSP-016, BRIEF 6.2, DECISIONS D-019, D-089):
// the D-017 stepped sweep (27 tones, 1 kHz to 20 kHz at 0 dBFS, coherent 16384-point frame, every
// non-harmonic bin up to 20 kHz counts) through GatedReverb with the reverb at mix 0 (so the tone
// reaches the tanh unchanged), an open gate and unity output gain, at 48 kHz. The shaper sits
// outside any loop, so the live and reference renderers follow the drive-aware policy of
// NonlinearStage: Live and LiveHq below -60 dBFS, Reference below -80 dBFS, at drive 1, 4 and the
// top of the range GatedReverb::kMaxDrive. Review round 1 of PR #8: the block used to prepare the
// plain form, which runs Live at 4x for any drive.
#include "dsp/GatedReverb.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <numbers>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384;
constexpr std::size_t kSettle = 8192;
constexpr std::size_t kBlock = 4096;

/// Worst aliased energy (dBFS) over the sweep for one quality and drive; gate on `limitDbfs`.
double sweep(RenderQuality quality, float drive, double limitDbfs) {
    GatedReverb g;
    g.prepare(kSr, static_cast<int>(kBlock), quality);
    g.reverb().setMix(0.0f);
    g.setGateSmoothingMs(0.0f);
    g.setDrive(drive);
    g.setGateGain(1.0f);
    double worst = -400.0;
    std::vector<float> x(kSettle + kFrame);
    for (std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                               static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
        g.reset();
        g.setGateGain(1.0f);
        g.setDrive(drive); // reset() lands the glide; set again for a clean state
        for (std::size_t i = 0; i < x.size(); i += kBlock) g.process(x.data() + i, std::min(kBlock, x.size() - i));
        const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
        const double hz = static_cast<double>(bin) * kSr / static_cast<double>(kFrame);
        INFO("quality " << static_cast<int>(quality) << ", drive " << drive << ", tone " << hz << " Hz: " << a << " dBFS aliased");
        CHECK(a < limitDbfs);
        worst = std::max(worst, a);
    }
    std::printf("gated reverb aliasing: quality %d drive %g factor %d worst %.1f dBFS\n", static_cast<int>(quality),
                static_cast<double>(drive), g.oversamplingFactor(), worst);
    return worst;
}

} // namespace

TEST_CASE("GatedReverb aliasing sweep: Live and LiveHq below -60 dBFS up to the maximum drive", "[aliasing][sweep][gated]") {
    for (float drive : {1.0f, 4.0f, GatedReverb::kMaxDrive}) {
        sweep(RenderQuality::Live, drive, -60.0);
        sweep(RenderQuality::LiveHq, drive, -60.0);
    }
}

TEST_CASE("GatedReverb aliasing sweep: Reference below -80 dBFS up to the maximum drive", "[aliasing][sweep][gated]") {
    for (float drive : {1.0f, 4.0f, GatedReverb::kMaxDrive}) sweep(RenderQuality::Reference, drive, -80.0);
}

TEST_CASE("GatedReverb: the drive is clamped to kMaxDrive and Live runs above 4x at the top of the range", "[gated]") {
    GatedReverb g;
    g.prepare(kSr, 128, RenderQuality::Live);
    CHECK(g.oversamplingFactor() >= 8); // kMaxDrive is far above +3 dB (D-018, D-019)
    GatedReverb::kMaxDrive; // the constant exists
    g.setDrive(1e6f);
    CHECK(g.drive() == GatedReverb::kMaxDrive);
}
