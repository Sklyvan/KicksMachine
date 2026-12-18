#pragma once
// DistortedReverb: FDN reverb with a shaper inside the feedback loop (feature P3-DSP-015).
// BRIEF 6.1 and 6.2, DECISIONS D-075, D-076, D-085 to D-087. Used by: industrial, rumble and raw
// tails.
//
//   x -> pre-delay -> band-limit (below 48 kHz only, D-086) -> up (Oversampler) -> FdnCore at the
//     high rate with a FeedbackShaper on every line -> down -> DC blocker -> mix with dry
// Distortion inside a feedback loop gets oversampling only, never ADAA (BRIEF 6.2): the loop
// shaper is a FeedbackShaper, which refuses stateful (ADAA) shapers at compile time. The whole
// network runs at the oversampled rate (the linear parts between the shapers stay inside the one
// up/down pair, as the grouping rule asks). The loop shaper is passive (apply(d x) / d), so every
// drive keeps the loop stable and the tail decays. Output = wet only at mix 1.
// The render quality sets the factor and filter (loopQuality: Reference 16x FIR; Live and LiveHq
// 8x IIR; Eco 2x); ADAA never applies here. The loop recirculates every harmonic, so it needs more
// oversampling than a shaper group, and the longest decay (the highest loop gain) is its worst
// case, not a 1 s decay: Live 4x fails the -60 dBFS gate there even at drive 1 (D-076).
// The loop matrix is FdnCore's Hadamard, fixed: Householder (diagonal 3/4, little mixing per pass)
// read -57.7 dBFS Live and -76.0 dBFS Reference at 48 kHz, so the block does not offer it (D-085).
// Drive, shape, decay, damping and modulation depth ramp over 10 ms inside FdnCore (D-087).

#include "dsp/BandLimit.h"
#include "dsp/DcBlocker.h"
#include "dsp/FdnReverb.h"
#include "dsp/FeedbackShaper.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oversampler.h"
#include "dsp/ParamRamp.h"
#include "dsp/PreDelay.h"
#include "dsp/Realtime.h"

#include <cstddef>
#include <vector>

namespace km::dsp {

class DistortedReverb {
public:
    static constexpr float kMaxDrive = 31.6227766f; // +30 dB into the loop shaper
    static constexpr float kMaxPreDelayMs = 100.0f;
    /// Loop oversampling for a render quality (D-076): Reference 16x FIR; Live and LiveHq 8x IIR;
    /// Eco 2x. With the Hadamard loop, the 1 to 20 kHz sweep at 0 dBFS stays below -80 dBFS
    /// (Reference) and -60 dBFS (Live, LiveHq) at drives 1 to 31.6 and decays of 1 s and 20 s, at
    /// 44.1 kHz (with the band-limit, D-086) and 48 kHz: the rates the gate runs
    /// (tests/unit/test_distorted_reverb_aliasing.cpp). Eco is not gated (D-017).
    static constexpr QualitySettings loopQuality(RenderQuality q) noexcept {
        switch (q) {
        case RenderQuality::Eco: return {2, OversamplingFilter::LiveIir, AdaaOrder::None};
        case RenderQuality::Live:
        case RenderQuality::LiveHq: return {8, OversamplingFilter::LiveIir, AdaaOrder::None};
        case RenderQuality::Reference: return {16, OversamplingFilter::ReferenceFir, AdaaOrder::None};
        }
        return {8, OversamplingFilter::ReferenceFir, AdaaOrder::None};
    }

    /// Allocates; call off the audio thread. The loop factor depends on the quality only (loopQuality).
    void prepare(double sampleRate, int maxBlock, RenderQuality quality = RenderQuality::Live);
    /// Explicit loop oversampling: factor 1 to 16, either filter family.
    void prepare(double sampleRate, int maxBlock, int factor, OversamplingFilter filter);
    void reset() noexcept;

    void setDecay(float t60Seconds) noexcept { core_.setDecay(t60Seconds); }
    void setHfDamping(float ratio) noexcept { core_.setHfDamping(ratio); }
    void setDampingFrequency(float hz) noexcept { core_.setDampingFrequency(hz); }
    void setModulation(float depthMs, float rateHz) noexcept { core_.setModulation(depthMs, rateHz); }
    void setPreDelayMs(float ms) noexcept { pre_.setDelayMs(ms); }
    void setSimdPath(simd::Path p) noexcept { core_.setSimdPath(p); }
    void setMix(float wet) noexcept;
    /// Drive into the loop shaper, 1 (0 dB) to kMaxDrive. Ramps over 10 ms from the next sample.
    void setDrive(float drive) noexcept;
    /// Tanh (default) or HardClip; Linear makes the plain FDN at the oversampled rate. Crossfades
    /// over 10 ms inside the loop (D-087).
    void setShape(LoopShape s) noexcept;

    /// In place, mono, any n.
    void process(float* data, std::size_t n) noexcept KM_REALTIME;

    int oversamplingFactor() const noexcept { return os_.factor(); }
    double coreRate() const noexcept { return core_.rate(); }
    /// Delay of the wet path from the oversampling round trip, in base-rate samples.
    int latencySamples() const noexcept { return os_.latencySamples(); }
    /// True when the loop input is band-limited (below 48 kHz, D-086).
    bool bandLimited() const noexcept { return band_.active(); }

private:
    PreDelay pre_;
    BandLimit band_;
    Oversampler os_;
    FdnCore core_;
    DcBlocker dc_;
    ParamRamp mix_{1.0f};
    LoopShape shape_ = LoopShape::Tanh;
    float drive_ = 1.0f;
    std::vector<float> wet_;
    std::size_t maxBlock_ = 1;
};

} // namespace km::dsp
