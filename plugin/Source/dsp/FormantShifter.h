#pragma once
// FormantShifter: reference formant shifter (P3-DSP-012, docs/contracts/P3-DSP-012.md).
//
// STUB, NOT IMPLEMENTED: pass-through with latency 0, only so that the acceptance tests build and
// fail for the right reason. Replace it with the LPC envelope warp of D-501 and D-502.

#include <cstddef>

namespace km::dsp {

class FormantShifter {
public:
    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;

    void setShift(float semitones) noexcept; // -24 to 24; non-finite values are ignored
    void setMix(float wet) noexcept;         // 0 to 1; non-finite values are ignored

    int latency() const noexcept;

    void process(float* data, std::size_t n) noexcept; // in place, any n
};

} // namespace km::dsp
