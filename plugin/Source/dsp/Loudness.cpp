// STUB (P1-DSP-020, test-first): pass-through bodies, see Loudness.h. To be replaced by the
// dsp-engineer.
#include "dsp/Loudness.h"

#include <algorithm>
#include <cmath>

namespace km::dsp {

void LoudnessMeter::prepare(double, int) {}
void LoudnessMeter::reset() noexcept {}
void LoudnessMeter::process(const float*, std::size_t) noexcept {}
void LoudnessMeter::processStereo(const float*, const float*, std::size_t) noexcept {}

void LoudnessNormaliser::prepare(double, int) {}
void LoudnessNormaliser::reset() noexcept {}
void LoudnessNormaliser::setTargetLufs(double lufs) noexcept {
    if (std::isnan(lufs)) return;
    target_ = std::clamp(lufs, kMinTargetLufs, kMaxTargetLufs);
}
void LoudnessNormaliser::analyse(const float*, std::size_t) noexcept {}
void LoudnessNormaliser::analyseStereo(const float*, const float*, std::size_t) noexcept {}
void LoudnessNormaliser::process(float*, std::size_t) noexcept {}

} // namespace km::dsp
