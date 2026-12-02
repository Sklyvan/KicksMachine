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

/// In-place iterative radix-2 FFT (power-of-two length).
inline void fftInPlace(std::vector<std::complex<double>>& a) {
    const std::size_t n = a.size();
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
    fftInPlace(a);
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

/// Sine-referenced power per bin of a coherently sampled signal (rectangular window, no leakage):
/// a full-scale sine exactly on bin k reads 1.0 (0 dBFS) at k. Power-of-two length.
inline std::vector<double> coherentPowerDbfsLinear(const float* x, std::size_t n) {
    std::vector<std::complex<double>> a(n);
    for (std::size_t i = 0; i < n; ++i) a[i] = x[i];
    fftInPlace(a);
    std::vector<double> p(n / 2 + 1);
    const double norm = 2.0 / static_cast<double>(n);
    for (std::size_t i = 0; i < p.size(); ++i) p[i] = std::norm(a[i] * norm);
    return p;
}

/// Aliased (non-harmonic) energy in dBFS of a periodic signal whose fundamental sits exactly on
/// bin `fundamentalBin` of an n-point analysis frame (coherent sampling). Sums the power of every
/// bin from 1 up to maxHz that is not a multiple of the fundamental bin. With an odd fundamental
/// bin and a power-of-two frame, aliases of the harmonics never land on harmonic bins, so the
/// sum is exactly the aliased energy plus numerical noise (DECISIONS D-012).
inline double aliasedEnergyDbfs(const float* x, std::size_t n, std::size_t fundamentalBin, double sr,
                                double maxHz = 20000.0) {
    const auto p = coherentPowerDbfsLinear(x, n);
    const auto top = std::min(p.size() - 1, static_cast<std::size_t>(maxHz * static_cast<double>(n) / sr));
    double e = 0.0;
    for (std::size_t i = 1; i <= top; ++i)
        if (i % fundamentalBin != 0) e += p[i];
    return 10.0 * std::log10(std::max(e, 1e-30));
}

/// Mean-square level in dBFS (sine referenced: a full-scale sine reads 0 dBFS).
inline double levelDbfs(const float* x, std::size_t n) {
    double s = 0.0;
    for (std::size_t i = 0; i < n; ++i) s += static_cast<double>(x[i]) * x[i];
    return 10.0 * std::log10(std::max(2.0 * s / static_cast<double>(n), 1e-30));
}

/// Odd analysis bins for a stepped sine sweep from 1 kHz to 20 kHz in sixth-octave steps (27 tones).
inline std::vector<std::size_t> sweepBins(double sr, std::size_t n) {
    std::vector<std::size_t> bins;
    const double binHz = sr / static_cast<double>(n);
    for (int i = 0; i <= 26; ++i) {
        const double f = i < 26 ? 1000.0 * std::pow(2.0, i / 6.0) : 20000.0;
        auto b = static_cast<std::size_t>(f / binHz);
        if (b % 2 == 0) --b; // odd bin: aliases never coincide with harmonic bins
        bins.push_back(b);
    }
    return bins;
}

} // namespace km::test
