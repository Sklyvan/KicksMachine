#pragma once
// Frequency-response helpers for tests of linear DSP blocks: DTFT at one frequency, refined
// extrema, magnitude and group delay on a zero-padded grid, impulse responses.

#include "TestUtils.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <limits>
#include <numbers>
#include <vector>

namespace km::test {

/// H(f) of a finite impulse response, direct DTFT in double.
inline std::complex<double> dtft(const std::vector<float>& h, double f, double sr) {
    const std::complex<double> rot = std::polar(1.0, -2.0 * std::numbers::pi * f / sr);
    std::complex<double> acc(0.0), z(1.0);
    for (std::size_t n = 0; n < h.size(); ++n) {
        acc += static_cast<double>(h[n]) * z;
        z *= rot;
        if ((n & 1023) == 1023) z /= std::abs(z); // keep the rotation on the unit circle
    }
    return acc;
}

inline double dtftMag(const std::vector<float>& h, double f, double sr) { return std::abs(dtft(h, f, sr)); }

inline double toDb(double mag) { return 20.0 * std::log10(std::max(mag, 1e-300)); }

/// Golden-section search for the argument minimising fn on [lo, hi] (fn unimodal there).
template <class Fn>
double goldenMin(Fn fn, double lo, double hi, int iters = 48) {
    const double r = (std::sqrt(5.0) - 1.0) / 2.0;
    double a = lo, b = hi;
    double c = b - r * (b - a), d = a + r * (b - a);
    double fc = fn(c), fd = fn(d);
    for (int i = 0; i < iters; ++i) {
        if (fc < fd) {
            b = d; d = c; fd = fc;
            c = b - r * (b - a); fc = fn(c);
        } else {
            a = c; c = d; fc = fd;
            d = a + r * (b - a); fd = fn(d);
        }
    }
    return 0.5 * (a + b);
}

inline double refineNotchHz(const std::vector<float>& h, double sr, double lo, double hi) {
    return goldenMin([&](double f) { return dtftMag(h, f, sr); }, lo, hi);
}

inline double refinePeakHz(const std::vector<float>& h, double sr, double lo, double hi) {
    return goldenMin([&](double f) { return -dtftMag(h, f, sr); }, lo, hi);
}

/// Zero-padded DFT of h on nfft points (power of two, nfft >= h.size()).
inline std::vector<std::complex<double>> dft(const std::vector<float>& h, std::size_t nfft) {
    std::vector<std::complex<double>> a(nfft);
    for (std::size_t i = 0; i < h.size() && i < nfft; ++i) a[i] = h[i];
    fftInPlace(a);
    return a;
}

/// |H| on bins 0 to nfft / 2.
inline std::vector<double> magnitude(const std::vector<float>& h, std::size_t nfft) {
    const auto a = dft(h, nfft);
    std::vector<double> m(nfft / 2 + 1);
    for (std::size_t k = 0; k < m.size(); ++k) m[k] = std::abs(a[k]);
    return m;
}

/// Group delay in samples on bins 0 to nfft / 2: Re{ DFT(n h) / DFT(h) }.
inline std::vector<double> groupDelay(const std::vector<float>& h, std::size_t nfft) {
    std::vector<std::complex<double>> a(nfft), b(nfft);
    for (std::size_t i = 0; i < h.size() && i < nfft; ++i) {
        a[i] = h[i];
        b[i] = static_cast<double>(i) * h[i];
    }
    fftInPlace(a);
    fftInPlace(b);
    std::vector<double> g(nfft / 2 + 1);
    for (std::size_t k = 0; k < g.size(); ++k) g[k] = (b[k] * std::conj(a[k])).real() / std::max(std::norm(a[k]), 1e-300);
    return g;
}

/// Impulse response of length n from a block with process(float*, size_t), in chunks of `block`.
template <class Block>
std::vector<float> impulseResponse(Block& b, std::size_t n, std::size_t block = 64) {
    std::vector<float> h(n, 0.0f);
    h[0] = 1.0f;
    for (std::size_t i = 0; i < n; i += block) b.process(h.data() + i, std::min(block, n - i));
    return h;
}

/// Deterministic uniform noise in [-amp, amp] (LCG, seeded).
inline std::vector<float> noise(std::size_t n, float amp = 1.0f, unsigned seed = 12345u) {
    std::vector<float> x(n);
    unsigned s = seed;
    for (auto& v : x) {
        s = s * 1664525u + 1013904223u;
        v = amp * (static_cast<float>(s >> 8) / 8388608.0f - 1.0f);
    }
    return x;
}

inline float maxAbsDiff(const std::vector<float>& a, const std::vector<float>& b) {
    float d = 0.0f;
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) d = std::max(d, std::abs(a[i] - b[i]));
    return d;
}

/// True if any sample is subnormal (nonzero and below the smallest normal float).
inline bool anySubnormal(const std::vector<float>& x) {
    return std::any_of(x.begin(), x.end(), [](float v) { return std::fpclassify(v) == FP_SUBNORMAL; });
}

/// Processes x through b in chunks of `block` and returns the output.
template <class Block>
std::vector<float> processChunked(Block& b, std::vector<float> x, std::size_t block) {
    for (std::size_t i = 0; i < x.size(); i += block) b.process(x.data() + i, std::min(block, x.size() - i));
    return x;
}

/// Non-finite values for the robustness tests (D-058).
inline constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
inline constexpr float kInf = std::numeric_limits<float>::infinity();

/// Noise with a NaN, a +Inf and a -Inf sample in it (at 100, 200 and 300).
inline std::vector<float> poisonedNoise(std::size_t n, unsigned seed = 77u) {
    auto x = noise(n, 0.5f, seed);
    x[100] = kNaN;
    x[200] = kInf;
    x[300] = -kInf;
    return x;
}

inline double midiHz(int note) { return 440.0 * std::pow(2.0, (note - 69) / 12.0); }

} // namespace km::test
