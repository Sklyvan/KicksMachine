// STUB (P1-DSP-020, test-first): pass-through bodies, see TruePeak.h. To be replaced by the
// dsp-engineer.
#include "dsp/TruePeak.h"

#include <algorithm>
#include <cmath>

namespace km::dsp {

void TruePeakMeter::prepare(double, int) { reset(); }
void TruePeakMeter::reset() noexcept { peak_ = 0.0; }
void TruePeakMeter::process(const float* data, std::size_t n) noexcept {
    for (std::size_t i = 0; i < n; ++i)
        if (std::isfinite(data[i])) peak_ = std::max(peak_, static_cast<double>(std::fabs(data[i])));
}
double TruePeakMeter::peakDb() const noexcept {
    return peak_ > 1e-30 ? std::max(20.0 * std::log10(peak_), kFloorDb) : kFloorDb;
}

void TruePeakLimiter::prepare(double, int) { reset(); }
void TruePeakLimiter::reset() noexcept {}
void TruePeakLimiter::setCeilingDb(double dbtp) noexcept {
    if (std::isnan(dbtp)) return;
    ceilingDb_ = std::clamp(dbtp, kMinCeilingDb, kMaxCeilingDb);
}
void TruePeakLimiter::process(float*, std::size_t) noexcept {}
void TruePeakLimiter::processStereo(float*, float*, std::size_t) noexcept {}

} // namespace km::dsp
