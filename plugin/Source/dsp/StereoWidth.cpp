#include "dsp/StereoWidth.h"

#include <algorithm>

namespace km::dsp {

void StereoWidth::prepare(double, int, float) {}
void StereoWidth::reset() noexcept KM_REALTIME {}
void StereoWidth::begin(const Settings&) noexcept KM_REALTIME {}
void StereoWidth::schedule(const Settings&, std::size_t, std::size_t) noexcept KM_REALTIME {}

void StereoWidth::process(const float*, const float* mid, float* left, float* right, std::size_t n) noexcept KM_REALTIME {
    std::copy_n(mid, n, right);
    if (left != mid) std::copy_n(mid, n, left);
}

} // namespace km::dsp
