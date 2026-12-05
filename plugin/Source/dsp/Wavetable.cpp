#include "dsp/Wavetable.h"

// Stub for the test-first commit of P1-DSP-005: every build fails, so the table stays empty.

namespace km::dsp {

bool Wavetable::buildFromHarmonics(std::span<const double>, std::span<const double>, std::size_t) {
    clear();
    return false;
}

bool Wavetable::buildFromFrames(std::span<const float>, std::size_t) {
    clear();
    return false;
}

void Wavetable::clear() noexcept {
    data_.clear();
    levels_ = {};
    frameCount_ = 0;
}

} // namespace km::dsp
