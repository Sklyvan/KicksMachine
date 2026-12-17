// STUB (P1-DSP-009, tests-first commit). See StaticEq.h.
#include "dsp/StaticEq.h"

namespace km::dsp {

void StaticEq::prepare(double /*sampleRate*/, int /*maxBlock*/) noexcept {}
void StaticEq::reset() noexcept {}
void StaticEq::setBand(std::size_t /*index*/, const BandSettings& /*settings*/) noexcept {}
void StaticEq::process(float* /*data*/, std::size_t /*n*/) noexcept KM_REALTIME {}

} // namespace km::dsp
