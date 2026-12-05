#include "dsp/WavetableOscillator.h"

#include <algorithm>

// Stub for the test-first commit of P1-DSP-005: silence.

namespace km::dsp {

double WavetableOscillator::stopFrequencyFor(double sampleRate) noexcept {
    return std::max(0.5 * sampleRate, std::min(sampleRate - 20000.0, 28000.0));
}

void WavetableOscillator::prepare(double sampleRate, int) noexcept {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    stopNorm_ = stopFrequencyFor(sampleRate_) / sampleRate_;
    reset();
}

void WavetableOscillator::reset() noexcept { phase_ = startPhase_; }
void WavetableOscillator::setTable(const Wavetable* table) noexcept { table_ = table; }
void WavetableOscillator::setStartPhase(double cycles) noexcept { startPhase_ = cycles; }
void WavetableOscillator::setPosition(float position) noexcept { positionTarget_ = position; }

void WavetableOscillator::process(const float*, float* out, std::size_t n) noexcept KM_REALTIME {
    std::fill(out, out + n, 0.0f);
}
void WavetableOscillator::process(double, float* out, std::size_t n) noexcept KM_REALTIME {
    std::fill(out, out + n, 0.0f);
}
void WavetableOscillator::process(const float*, const float*, float* out, std::size_t n) noexcept KM_REALTIME {
    std::fill(out, out + n, 0.0f);
}

float WavetableOscillator::renderSample(double, float) noexcept { return 0.0f; }
float WavetableOscillator::advancePosition() noexcept { return position_; }

} // namespace km::dsp
