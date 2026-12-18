#pragma once
// GatedReverb: 100% wet reverb -> gate gain -> distortion (feature P3-DSP-016). BRIEF 6.1 (gated
// reverb, "gain-automated gate, feeds distortion"), DECISIONS D-077. Used by: gated, kloenk.
//
//   x -> Reverb (FDN or plate, wet only) -> * gate(t) -> NonlinearStage (tanh, ADAA per render
//     quality, oversampled: the shaper is outside any feedback loop) -> DC blocker -> * outGain
// The gate gain is a plain input that an automation lane (P3-DSP-001) drives: either a per-sample
// curve (process(data, gain, n)) or one value per engine sub-block (setGateGain, ramped linearly
// over 32 samples, which turns per-sub-block values into a continuous piecewise-linear curve).
// Both pass a critically damped two-pole smoother (two one-poles, time constant 1 ms by default)
// so even a stepped lane cannot zipper. Typical lane: held low during the punch, opened after.
// The drive glides to a new value per sample at the oversampled rate inside the shaper stage: a
// linear ramp over kDriveRampSeconds (10 ms, as the reverb loops in D-087) through two one-poles
// of kDriveSmoothingSeconds, which round the ramp's corners (DECISIONS D-130); reset() and
// prepare() land on the latest value.

#include "dsp/DcBlocker.h"
#include "dsp/NonlinearStage.h"
#include "dsp/ParamRamp.h"
#include "dsp/Realtime.h"
#include "dsp/Reverb.h"
#include "dsp/Shapers.h"

#include <cstddef>
#include <vector>

namespace km::dsp {

class GatedReverb {
public:
    static constexpr float kDefaultSmoothingMs = 1.0f;
    /// Top of the drive range (linear, +20 dB). The distortion is prepared for it with the
    /// drive-aware policy (qualitySettingsFor), so Live runs 8x (D-018, D-089); at 8x the sweep
    /// stays under the gates up to this drive and misses them above about 12 (D-231).
    static constexpr float kMaxDrive = 10.0f;
    static constexpr double kDriveRampSeconds = 0.010;       // drive glide: linear part (D-130)
    static constexpr double kDriveSmoothingSeconds = 0.0005; // then two one-poles of 0.5 ms each

    /// Allocates; call off the audio thread.
    void prepare(double sampleRate, int maxBlock, RenderQuality quality = RenderQuality::Live);
    /// Clears all state; the smoother starts at the first gate value processed after it.
    void reset() noexcept;

    /// The reverb module (type, decay, damping, modulation, pre-delay). Its mix stays at 1.
    Reverb& reverb() noexcept { return reverb_; }

    /// Gate gain for process(data, n): one value per call (per engine sub-block), linear gain >= 0.
    void setGateGain(float gain) noexcept;
    /// Smoothing time constant of each of the two one-poles; 0 turns smoothing off.
    void setGateSmoothingMs(float ms) noexcept;
    /// Drive into the tanh (linear gain > 0, glides as described above) and gain after the
    /// distortion.
    void setDrive(float drive) noexcept;
    void setOutputGain(float gain) noexcept;
    /// The drive the distortion is heading for (clamped to 1e-3 .. kMaxDrive).
    float drive() const noexcept { return drive_; }
    /// Oversampling factor of the distortion, chosen by prepare() for the quality and kMaxDrive.
    int oversamplingFactor() const noexcept { return dist_.oversampler().factor(); }

    /// In place, mono, any n; the gate follows setGateGain() (ramped).
    void process(float* data, std::size_t n) noexcept KM_REALTIME;
    /// In place, mono, any n; gateGain[i] is the gate for sample i (an automation lane).
    void process(float* data, const float* gateGain, std::size_t n) noexcept KM_REALTIME;

    /// Delay from the distortion's oversampling round trip, in base-rate samples.
    int latencySamples() const noexcept { return dist_.latencySamples(); }

private:
    float smooth(float target) noexcept {
        if (!primed_) { // the first gate value after reset (note-on) is taken as is
            s1_ = s2_ = target;
            primed_ = true;
        }
        s1_ = simd::flushDenormal(s1_ + k_ * (target - s1_));
        s2_ = simd::flushDenormal(s2_ + k_ * (s1_ - s2_));
        return s2_;
    }
    void finish(float* data, std::size_t m) noexcept;

    Reverb reverb_;
    NonlinearStage<ShaperStage<shape::Tanh>> dist_;
    DcBlocker dc_;
    ParamRamp gate_{1.0f};
    ParamRamp out_{1.0f};
    double sr_ = 48000.0;
    float smoothingMs_ = kDefaultSmoothingMs;
    float k_ = 1.0f, s1_ = 1.0f, s2_ = 1.0f;
    float drive_ = 1.0f;
    bool primed_ = false;
    std::size_t maxBlock_ = 1;
};

} // namespace km::dsp
