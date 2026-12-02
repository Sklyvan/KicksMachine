#pragma once
// DistortedReverb: FDN reverb with a shaper inside the feedback loop (feature P3-DSP-015).
// BRIEF 6.1 and 6.2, DECISIONS D-075 and D-076. Used by: industrial, rumble and raw tails.
//
//   x -> pre-delay -> up (Oversampler) -> FdnCore at the high rate with a FeedbackShaper on every
//     line -> down -> DC blocker -> mix with dry
// Distortion inside a feedback loop gets oversampling only, never ADAA (BRIEF 6.2): the loop
// shaper is a FeedbackShaper, which refuses stateful (ADAA) shapers at compile time. The whole
// network runs at the oversampled rate (the linear parts between the shapers stay inside the one
// up/down pair, as the grouping rule asks). The loop shaper is passive (apply(d x) / d), so every
// drive keeps the loop stable and the tail decays. Output = wet only at mix 1.
// Render quality sets the factor and filter (Eco 2x, Live 4x, LiveHq 8x IIR; Reference 8x FIR);
// the ADAA order of the quality does not apply here.

#include "dsp/DcBlocker.h"
#include "dsp/FdnReverb.h"
#include "dsp/FeedbackShaper.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oversampler.h"
#include "dsp/ParamRamp.h"
#include "dsp/PreDelay.h"

#include <cstddef>
#include <vector>

namespace km::dsp {

class DistortedReverb {
public:
    static constexpr float kMaxDrive = 31.6227766f; // +30 dB into the loop shaper
    static constexpr float kMaxPreDelayMs = 100.0f;

    /// Allocates; call off the audio thread.
    void prepare(double sampleRate, int maxBlock, RenderQuality quality = RenderQuality::Live);
    void reset() noexcept;

    void setDecay(float t60Seconds) noexcept { core_.setDecay(t60Seconds); }
    void setHfDamping(float ratio) noexcept { core_.setHfDamping(ratio); }
    void setDampingFrequency(float hz) noexcept { core_.setDampingFrequency(hz); }
    void setModulation(float depthMs, float rateHz) noexcept { core_.setModulation(depthMs, rateHz); }
    void setPreDelayMs(float ms) noexcept { pre_.setDelayMs(ms); }
    void setMatrix(FdnMatrix m) noexcept { core_.setMatrix(m); }
    void setSimdPath(simd::Path p) noexcept { core_.setSimdPath(p); }
    void setMix(float wet) noexcept;
    /// Drive into the loop shaper, 1 (0 dB) to kMaxDrive. Applies from the next process() call.
    void setDrive(float drive) noexcept;
    /// Tanh (default) or HardClip; Linear makes the plain FDN at the oversampled rate.
    void setShape(LoopShape s) noexcept;

    /// In place, mono, any n.
    void process(float* data, std::size_t n) noexcept;

    int oversamplingFactor() const noexcept { return os_.factor(); }
    double coreRate() const noexcept { return core_.rate(); }
    /// Delay of the wet path from the oversampling round trip, in base-rate samples.
    int latencySamples() const noexcept { return os_.latencySamples(); }

private:
    PreDelay pre_;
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
