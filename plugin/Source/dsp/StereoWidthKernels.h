#pragma once
// The filters of the width stage side by side (D-625), for the AVX2 unit (StereoWidthAvx2.cpp). Plain data and
// a declaration only, so nothing here can be emitted with AVX2 code (D-058).
#include "dsp/Realtime.h"

#include <cstddef>

namespace km::dsp::width {

/// Coefficients and states of the nine sections, in the order they run: five allpasses, the first-order
/// high-pass, three sections of the low bypass. The fourth lane of the last group is unused, all zeros.
struct Filters {
    double apBand[5], apEnd[5], z1[5], z2[5];
    double hp;
    double freq[4], damping[4], notch[4]; ///< of the prototype; notch: (zero / pole)^2 - 1
    double coef[6][4];                    ///< StereoWidth::Section by coefficient, for an edge that stands
    double ic1[4], ic2[4];
};

/// The least samples the AVX2 filters take: the last section runs five samples behind the first.
inline constexpr std::size_t kMinRun = 5;

/// out[i]: x[i] through all sections. corner: the coefficient of the high-pass per sample. edge: null, or the edge
/// per sample, which then replaces coef. The same operations in the same order per sample as the scalar loop of
/// StereoWidth::makeSide(), so the same bits. k is at least kMinRun and the buffers do not overlap.
void filtersAvx2(Filters& f, const float* x, const double* corner, const double* edge, double* out, std::size_t k) noexcept KM_REALTIME;
bool avx2UnitHasAvx2() noexcept;

} // namespace km::dsp::width
