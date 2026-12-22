// STUB, NOT IMPLEMENTED (P3-DSP-013): pass-through, latency 0, no formants. See LiveFormant.h.
#include "dsp/LiveFormant.h"

namespace km::dsp {

void LiveFormant::prepare(double /*sampleRate*/, int /*maxBlock*/) {}
void LiveFormant::reset() noexcept {}
void LiveFormant::setShift(float /*semitones*/) noexcept {}
void LiveFormant::setMix(float /*wet*/) noexcept {}
int LiveFormant::latency() const noexcept { return 0; }
int LiveFormant::formantCount() const noexcept { return 0; }
float LiveFormant::formantHz(int /*index*/) const noexcept { return 0.0f; }
void LiveFormant::process(float* /*data*/, std::size_t /*n*/) noexcept {}

} // namespace km::dsp
