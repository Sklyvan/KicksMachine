// STUB, NOT IMPLEMENTED (P3-DSP-012): pass-through, latency 0. See FormantShifter.h.
#include "dsp/FormantShifter.h"

namespace km::dsp {

void FormantShifter::prepare(double /*sampleRate*/, int /*maxBlock*/) {}
void FormantShifter::reset() noexcept {}
void FormantShifter::setShift(float /*semitones*/) noexcept {}
void FormantShifter::setMix(float /*wet*/) noexcept {}
int FormantShifter::latency() const noexcept { return 0; }
void FormantShifter::process(float* /*data*/, std::size_t /*n*/) noexcept {}

} // namespace km::dsp
