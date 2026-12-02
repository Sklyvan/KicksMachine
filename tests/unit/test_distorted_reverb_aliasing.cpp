// Aliasing of the in-loop distortion (feature P3-DSP-015, BRIEF 6.2): the D-017 stepped sweep
// (27 tones, 1 kHz to 20 kHz at 0 dBFS and 48 kHz, coherent 16384-point frame, every non-harmonic
// bin up to 20 kHz counts) through DistortedReverb at loop drives 1, 4 and 31.6 (+30 dB).
// Reference must stay below -80 dBFS and Live below -60 dBFS, with the loop oversampling that
// prepare() picks for the quality and the largest drive (DECISIONS D-076).
//
// Reverb settings are the worst case for a loop shaper: 1 s decay, no high-frequency damping (the
// harmonics recirculate at full loop gain), no modulation (its sidebands are not aliasing). A
// steady sine through the loop settles to a periodic output; the frame is analysed after 2^17
// samples (2.7 s, the onset transient is then 160 dB down).
#include "dsp/DistortedReverb.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <numbers>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384;
constexpr std::size_t kSettle = 131072;
constexpr std::size_t kBlock = 4096;

const char* shapeName(LoopShape s) { return s == LoopShape::HardClip ? "HardClip" : "Tanh"; }

template <class Prepare>
double sweep(LoopShape shape, float drive, Prepare prepare, const char* label, double limitDbfs = HUGE_VAL) {
    double worst = -400.0;
    std::vector<float> x(kSettle + kFrame);
    for (std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
        DistortedReverb r;
        prepare(r);
        r.setShape(shape);
        r.setDrive(drive);
        r.setDecay(1.0f);
        r.setHfDamping(1.0f);
        r.setModulation(0.0f, 0.0f);
        r.setMix(1.0f);
        r.reset();
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                               static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
        for (std::size_t i = 0; i < x.size(); i += kBlock) r.process(x.data() + i, std::min(kBlock, x.size() - i));
        const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
        INFO(shapeName(shape) << ", " << label << " (" << r.oversamplingFactor() << "x), drive " << drive << ", tone "
                              << static_cast<double>(bin) * kSr / static_cast<double>(kFrame) << " Hz: " << a << " dBFS aliased");
        if (std::isfinite(limitDbfs)) CHECK(a < limitDbfs);
        worst = std::max(worst, a);
    }
    return worst;
}

void gate(RenderQuality q, const char* label, double limitDbfs, std::initializer_list<float> drives) {
    for (LoopShape shape : {LoopShape::Tanh, LoopShape::HardClip}) {
        for (float drive : drives) {
            const double worst = sweep(shape, drive, [&](DistortedReverb& r) { r.prepare(kSr, static_cast<int>(kBlock), q, drive); },
                                       label, limitDbfs);
            INFO(shapeName(shape) << ", " << label << ", drive " << drive << ": worst " << worst << " dBFS");
            CHECK(worst < limitDbfs);
        }
    }
}

} // namespace

TEST_CASE("DistortedReverb aliasing sweep: reference below -80 dBFS at drives 1, 4 and 31.6", "[aliasing][sweep][distorted]") {
    gate(RenderQuality::Reference, "reference", -80.0, {1.0f, 4.0f, DistortedReverb::kMaxDrive});
}

TEST_CASE("DistortedReverb aliasing sweep: live below -60 dBFS at drives 1, 4 and 31.6", "[aliasing][sweep][distorted]") {
    // Plus the largest drive Live still runs at 4x (+3 dB, D-018), its worst case.
    gate(RenderQuality::Live, "live", -60.0, {1.0f, DistortedReverb::kLive8xDrive, 4.0f, DistortedReverb::kMaxDrive});
}

TEST_CASE("DistortedReverb aliasing sweep: the metric sees the loop alias at too low a factor", "[aliasing][sweep][distorted]") {
    // Harness sanity: the loop at 4x and maximum drive (what Live ran before D-076's drive rule).
    const double worst = sweep(LoopShape::HardClip, DistortedReverb::kMaxDrive,
                               [](DistortedReverb& r) { r.prepare(kSr, static_cast<int>(kBlock), 4, OversamplingFilter::LiveIir); },
                               "forced 4x");
    INFO("HardClip, 4x, drive 31.6: worst " << worst << " dBFS");
    CHECK(worst > -60.0);
}
