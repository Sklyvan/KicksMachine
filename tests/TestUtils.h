#pragma once
// Shared helpers for DSP tests: spectra, aliasing measurement, signal checks.

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <vector>

namespace km::test {

inline bool allFinite(const std::vector<float>& x) {
    return std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v); });
}

inline float peakAbs(const std::vector<float>& x) {
    float p = 0.0f;
    for (float v : x) p = std::max(p, std::abs(v));
    return p;
}

inline double mean(const std::vector<float>& x, std::size_t from = 0) {
    double s = 0.0;
    for (std::size_t i = from; i < x.size(); ++i) s += x[i];
    return x.size() > from ? s / static_cast<double>(x.size() - from) : 0.0;
}

/// Plain DFT magnitude-squared spectrum of a Blackman-Harris windowed signal (power-of-two length, radix-2 FFT).
inline std::vector<double> powerSpectrum(const std::vector<float>& x) {
    const std::size_t n = x.size();
    std::vector<std::complex<double>> a(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n - 1);
        const double w = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t);
        a[i] = x[i] * w;
    }
    // iterative radix-2 FFT
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * std::numbers::pi / static_cast<double>(len);
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (std::size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0);
            for (std::size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k];
                const auto v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
    std::vector<double> p(n / 2 + 1);
    for (std::size_t i = 0; i < p.size(); ++i) p[i] = std::norm(a[i]);
    return p;
}

/// Ratio (dB) of non-harmonic to harmonic energy for a periodic signal with fundamental f0.
inline double aliasingDb(const std::vector<float>& x, double f0, double sr, int guardBins = 4) {
    const auto p = powerSpectrum(x);
    const double binHz = sr / static_cast<double>(x.size());
    std::vector<bool> harm(p.size(), false);
    for (int k = 1; k * f0 < sr / 2; ++k) {
        const auto c = static_cast<long>(std::lround(k * f0 / binHz));
        for (long b = c - guardBins; b <= c + guardBins; ++b)
            if (b >= 0 && b < static_cast<long>(p.size())) harm[static_cast<std::size_t>(b)] = true;
    }
    double h = 0.0, nh = 0.0;
    for (std::size_t i = 2; i < p.size(); ++i) (harm[i] ? h : nh) += p[i];
    return 10.0 * std::log10(nh / std::max(h, 1e-30));
}

} // namespace km::test
