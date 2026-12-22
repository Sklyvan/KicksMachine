#pragma once
// LiveFormant: zero-latency formant shift for the live renderer (P3-DSP-013,
// docs/contracts/P3-DSP-013.md).
//
// STUB, NOT IMPLEMENTED: pass-through with latency 0 and no tracked formants, only so that the
// acceptance tests build and fail for the right reason. Replace it with the tracked resonances of
// D-504.

#include <cstddef>

namespace km::dsp {

class LiveFormant {
public:
    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;

    void setShift(float semitones) noexcept; // -24 to 24; non-finite values are ignored
    void setMix(float wet) noexcept;         // 0 to 1; non-finite values are ignored

    int latency() const noexcept;              // always 0
    int formantCount() const noexcept;         // tracked input formants, 0 to 3
    float formantHz(int index) const noexcept; // ascending, 0 for an index out of range

    void process(float* data, std::size_t n) noexcept; // in place, any n
};

} // namespace km::dsp
