// AVX2 filters of the width stage, selected at runtime only (D-050, D-625). Built with AVX2 flags
// (plugin/Source/dsp/CMakeLists.txt). No inline function from a header may be used here (D-058).
//
// Each sample goes through nine sections one after the other. Here the sections run at the same time on
// neighbouring samples: in step t the four lanes of the first group hold sections 0 to 3 on samples t to t - 3,
// sections 4 and 5 take sample t - 3, and the three lanes of the last group sections 6 to 8 on t - 3 to t - 5.
// Before the first and after the last whole step the missing sections run one by one.
#include "dsp/StereoWidthKernels.h"

#include <immintrin.h>

#if !defined(__AVX2__)
#error "StereoWidthAvx2.cpp must be compiled with AVX2 enabled (see plugin/Source/dsp/CMakeLists.txt)"
#endif

namespace km::dsp::width {

namespace {

constexpr std::size_t kSkew[9] = {0, 1, 2, 3, 3, 3, 3, 4, 5};

struct Coef {
    __m256d c[6];
};

/// StereoWidth::setEdge() for four edges at once.
inline Coef coefOf(const Filters& f, __m256d edge) noexcept KM_REALTIME {
    const __m256d one = _mm256_set1_pd(1.0), two = _mm256_set1_pd(2.0);
    const __m256d damping = _mm256_loadu_pd(f.damping), notch = _mm256_loadu_pd(f.notch);
    const __m256d g = _mm256_mul_pd(_mm256_loadu_pd(f.freq), edge);
    const __m256d a1 = _mm256_div_pd(one, _mm256_add_pd(one, _mm256_mul_pd(g, _mm256_add_pd(g, damping))));
    const __m256d a2 = _mm256_mul_pd(g, a1), a3 = _mm256_mul_pd(g, a2);
    return {{_mm256_sub_pd(_mm256_add_pd(one, _mm256_mul_pd(notch, a3)), _mm256_mul_pd(damping, a2)),
             _mm256_sub_pd(_mm256_mul_pd(notch, a2), _mm256_mul_pd(damping, a1)),
             _mm256_add_pd(_mm256_mul_pd(notch, _mm256_sub_pd(one, a3)), _mm256_mul_pd(damping, a2)),
             _mm256_sub_pd(_mm256_mul_pd(two, a1), one), _mm256_mul_pd(two, a2), _mm256_mul_pd(two, a3)}};
}

/// Section `which` alone on one sample.
inline double one(Filters& f, std::size_t which, double v, double corner, const double* edge) noexcept KM_REALTIME {
    if (which < 5) {
        const double y = f.apEnd[which] * v + f.z1[which];
        f.z1[which] = f.apBand[which] * (v - y) + f.z2[which];
        f.z2[which] = v - f.apEnd[which] * y;
        return y;
    }
    if (which == 5) {
        const double d = (v - f.hp) * corner;
        const double low = d + f.hp;
        f.hp = low + d;
        return v - low;
    }
    const std::size_t q = which - 6;
    double c[6];
    if (edge != nullptr) {
        const Coef all = coefOf(f, _mm256_set1_pd(*edge));
        for (std::size_t n = 0; n < 6; ++n) {
            alignas(32) double lane[4];
            _mm256_store_pd(lane, all.c[n]);
            c[n] = lane[q];
        }
    } else {
        for (std::size_t n = 0; n < 6; ++n) c[n] = f.coef[n][q];
    }
    const double b = f.ic1[q], l = f.ic2[q], y = c[0] * v + (c[1] * b + c[2] * l);
    const double d = v - l;
    f.ic1[q] = c[3] * b + c[4] * d;
    f.ic2[q] = l + c[4] * b + c[5] * d;
    return y;
}

/// a's lanes moved up by one, v in the lowest.
inline __m256d shiftIn(__m256d a, __m128d v) noexcept KM_REALTIME {
    return _mm256_blend_pd(_mm256_permute4x64_pd(a, _MM_SHUFFLE(2, 1, 0, 0)), _mm256_castpd128_pd256(v), 1);
}

template <bool Moving>
void run(Filters& f, const float* x, const double* corner, const double* edge, double* out, std::size_t k) noexcept KM_REALTIME {
    const auto edgeAt = [&](std::size_t i) noexcept KM_REALTIME { return Moving ? edge + i : nullptr; };
    double last[10] = {}; // the newest output of each section; one more for the unused lane
    for (std::size_t i = 0; i < kMinRun; ++i) {
        double v = static_cast<double>(x[i]);
        for (std::size_t s = 0; s < 9 && i + kSkew[s] < kMinRun; ++s) last[s] = v = one(f, s, v, corner[i], edgeAt(i));
    }

    const __m256d apBand = _mm256_loadu_pd(f.apBand), apEnd = _mm256_loadu_pd(f.apEnd);
    __m256d z1 = _mm256_loadu_pd(f.z1), z2 = _mm256_loadu_pd(f.z2), ic1 = _mm256_loadu_pd(f.ic1), ic2 = _mm256_loadu_pd(f.ic2);
    __m256d before = _mm256_loadu_pd(last), after = _mm256_loadu_pd(last + 6);
    const __m128d band4 = _mm_load_sd(f.apBand + 4), end4 = _mm_load_sd(f.apEnd + 4);
    __m128d z14 = _mm_load_sd(f.z1 + 4), z24 = _mm_load_sd(f.z2 + 4), hp = _mm_load_sd(&f.hp);
    Coef c;
    for (std::size_t n = 0; n < 6; ++n) c.c[n] = _mm256_loadu_pd(f.coef[n]);
    for (std::size_t t = kMinRun; t < k; ++t) {
        const __m256d in = shiftIn(before, _mm_cvtss_sd(_mm_setzero_pd(), _mm_load_ss(x + t)));
        before = _mm256_add_pd(_mm256_mul_pd(apEnd, in), z1);
        z1 = _mm256_add_pd(_mm256_mul_pd(apBand, _mm256_sub_pd(in, before)), z2);
        z2 = _mm256_sub_pd(in, _mm256_mul_pd(apEnd, before));

        const __m128d high = _mm256_extractf128_pd(before, 1);
        const __m128d v = _mm_unpackhi_pd(high, high);
        const __m128d y = _mm_add_sd(_mm_mul_sd(end4, v), z14);
        z14 = _mm_add_sd(_mm_mul_sd(band4, _mm_sub_sd(v, y)), z24);
        z24 = _mm_sub_sd(v, _mm_mul_sd(end4, y));
        const __m128d d = _mm_mul_sd(_mm_sub_sd(y, hp), _mm_load_sd(corner + t - 3));
        const __m128d low = _mm_add_sd(d, hp);
        hp = _mm_add_sd(low, d);

        if constexpr (Moving) c = coefOf(f, _mm256_permute4x64_pd(_mm256_loadu_pd(edge + t - 5), _MM_SHUFFLE(3, 0, 1, 2)));
        const __m256d w = shiftIn(after, _mm_sub_sd(y, low));
        after = _mm256_add_pd(_mm256_mul_pd(c.c[0], w), _mm256_add_pd(_mm256_mul_pd(c.c[1], ic1), _mm256_mul_pd(c.c[2], ic2)));
        const __m256d d2 = _mm256_sub_pd(w, ic2);
        ic2 = _mm256_add_pd(_mm256_add_pd(ic2, _mm256_mul_pd(c.c[4], ic1)), _mm256_mul_pd(c.c[5], d2));
        ic1 = _mm256_add_pd(_mm256_mul_pd(c.c[3], ic1), _mm256_mul_pd(c.c[4], d2));
        _mm_store_sd(out + t - 5, _mm256_extractf128_pd(after, 1));
    }
    _mm256_storeu_pd(f.z1, z1);
    _mm256_storeu_pd(f.z2, z2);
    _mm256_storeu_pd(f.ic1, ic1);
    _mm256_storeu_pd(f.ic2, ic2);
    _mm_store_sd(f.z1 + 4, z14);
    _mm_store_sd(f.z2 + 4, z24);
    _mm_store_sd(&f.hp, hp);
    _mm256_storeu_pd(last, before);
    alignas(32) double tail[4];
    _mm256_store_pd(tail, after);
    last[6] = tail[0];
    last[7] = tail[1];

    for (std::size_t i = k - kMinRun; i < k; ++i) {
        std::size_t s = 0;
        while (i + kSkew[s] < k) ++s;
        for (double v = last[s - 1]; s < 9; ++s) {
            v = one(f, s, v, corner[i], edgeAt(i));
            out[i] = v;
        }
    }
}

} // namespace

void filtersAvx2(Filters& f, const float* x, const double* corner, const double* edge, double* out, std::size_t k) noexcept KM_REALTIME {
    if (edge != nullptr) run<true>(f, x, corner, edge, out, k);
    else run<false>(f, x, corner, nullptr, out, k);
}

bool avx2UnitHasAvx2() noexcept { return true; }

} // namespace km::dsp::width
