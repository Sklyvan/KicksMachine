#pragma once
// RingModulator: multiplies the input by a sine carrier at ratio x note frequency, with dry/wet.
// BRIEF 6.1, DECISIONS D-056. Used by: kloenk.
// The carrier is a quadrature rotation in double (renormalised every 32 samples), so it is exact in
// frequency, deterministic and cheap. reset() returns the carrier to the stored start phase
// (call it on note-on). Every sample at mix exactly 0 is returned untouched, bit for bit, decided
// per sample so the result never depends on the block size. Non-finite parameter values are
// ignored (D-058).

#include "dsp/ParamRamp.h"

#include <cstddef>

namespace km::dsp {

class RingModulator {
public:
    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    void setNoteHz(float f0) noexcept;
    void setRatio(float ratio) noexcept;           // carrier = ratio x f0
    void setStartPhase(double radians) noexcept;   // applied at reset()
    void setMix(float wet) noexcept;               // 0 to 1, ramped over 32 samples

    float carrierHz() const noexcept { return f0_ * ratio_; }

    void process(float* data, std::size_t n) noexcept; // in place, any n

private:
    void updateRotation() noexcept;

    double sr_ = 48000.0;
    float f0_ = 55.0f, ratio_ = 1.0f;
    double startPhase_ = 0.0;
    double c_ = 1.0, s_ = 0.0;   // carrier phasor: s_ is the carrier sample
    double rc_ = 1.0, rs_ = 0.0; // rotation per sample
    int sinceNorm_ = 0;          // samples since the last renormalisation (every 32, block-size independent)
    ParamRamp mix_{1.0f};
};

} // namespace km::dsp
