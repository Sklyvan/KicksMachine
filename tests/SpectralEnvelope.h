#pragma once
// Spectral-envelope measurements for the formant tests (features P3-DSP-012, P3-DSP-013),
// DECISIONS D-093, D-094. Independent of the code under test: own framing, own smoothing.
//
// envelopeDistanceDb: RMS difference in dB between the 1/6-octave band energies of two signals
// (long-term average Hann spectrum, 80 Hz to 10 kHz), after removing the mean difference.
// Bands more than 50 dB below the reference's loudest band are ignored. Why this metric:
//  - it compares spectral envelopes, not fine structure: 1/6-octave bands are wider than the
//    harmonic spacing above about 600 Hz for a 110 Hz source and close to critical bands, so
//    harmonics and phase do not count, the formant shape does;
//  - removing the mean difference makes it level independent (gain is a separate control);
//  - the -50 dB floor keeps empty bands (noise floor, above the source's bandwidth) out.
// envelopePeakHz: frequency of the maximum of a cepstrally smoothed long-term log spectrum.

#include "TestUtils.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <vector>

namespace km::test {

/// Long-term average power spectrum (bins 0 to n/2) over Hann frames of length n, hop n / 4.
inline std::vector<double> averagePowerSpectrum(const std::vector<float>& x, std::size_t n) {
    std::vector<double> p(n / 2 + 1, 0.0);
    std::vector<std::complex<double>> buf(n);
    std::size_t frames = 0;
    for (std::size_t s = 0; s + n <= x.size(); s += n / 4) {
        for (std::size_t j = 0; j < n; ++j) {
            const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(j) / static_cast<double>(n));
            buf[j] = static_cast<double>(x[s + j]) * w;
        }
        fftInPlace(buf);
        for (std::size_t k = 0; k < p.size(); ++k) p[k] += std::norm(buf[k]);
        ++frames;
    }
    for (auto& v : p) v /= static_cast<double>(std::max<std::size_t>(frames, 1));
    return p;
}

/// 1/6-octave band energies in dB from lo to hi (bands [lo 2^(b/6), lo 2^((b+1)/6))).
inline std::vector<double> sixthOctaveBandsDb(const std::vector<float>& x, double sr, double lo = 80.0, double hi = 10000.0,
                                              std::size_t n = 8192) {
    const auto p = averagePowerSpectrum(x, n);
    const int bands = static_cast<int>(std::floor(std::log2(hi / lo) * 6.0));
    std::vector<double> out;
    for (int b = 0; b < bands; ++b) {
        const double f0 = lo * std::exp2(b / 6.0), f1 = lo * std::exp2((b + 1) / 6.0);
        double e = 0.0;
        for (std::size_t k = 0; k < p.size(); ++k) {
            const double f = static_cast<double>(k) * sr / static_cast<double>(n);
            if (f >= f0 && f < f1) e += p[k];
        }
        out.push_back(10.0 * std::log10(e + 1e-30));
    }
    return out;
}

/// Spectral-envelope distance in dB of `a` from the reference `ref` (see the header comment).
inline double envelopeDistanceDb(const std::vector<float>& a, const std::vector<float>& ref, double sr) {
    const auto da = sixthOctaveBandsDb(a, sr);
    const auto dr = sixthOctaveBandsDb(ref, sr);
    const double top = *std::max_element(dr.begin(), dr.end());
    std::vector<double> d;
    for (std::size_t b = 0; b < dr.size(); ++b)
        if (dr[b] > top - 50.0) d.push_back(da[b] - dr[b]);
    double m = 0.0;
    for (double v : d) m += v;
    m /= static_cast<double>(d.size());
    double s = 0.0;
    for (double v : d) s += (v - m) * (v - m);
    return std::sqrt(s / static_cast<double>(d.size()));
}

/// Peak of the spectral envelope between lo and hi Hz: long-term log spectrum (Hann, n = 4096),
/// real cepstrum liftered to quefrencies below `lifter` samples, parabolic peak refinement.
inline double envelopePeakHz(const std::vector<float>& x, double sr, double lo, double hi, std::size_t lifter = 200,
                             std::size_t n = 4096) {
    const auto p = averagePowerSpectrum(x, n);
    std::vector<std::complex<double>> c(n);
    for (std::size_t k = 0; k <= n / 2; ++k) c[k] = std::log(p[k] + 1e-30);
    for (std::size_t k = 1; k < n / 2; ++k) c[n - k] = c[k];
    fftInPlace(c); // real and even: forward and inverse agree up to 1 / n
    for (std::size_t q = lifter; q <= n - lifter; ++q) c[q] = 0.0;
    fftInPlace(c);
    std::size_t best = 0;
    double bestV = -1e300;
    for (std::size_t k = 1; k < n / 2; ++k) {
        const double f = static_cast<double>(k) * sr / static_cast<double>(n);
        if (f < lo || f > hi) continue;
        if (c[k].real() > bestV) {
            bestV = c[k].real();
            best = k;
        }
    }
    const double a = c[best - 1].real(), b = c[best].real(), d = c[best + 1].real();
    const double den = a - 2.0 * b + d;
    const double off = den != 0.0 ? 0.5 * (a - d) / den : 0.0;
    return (static_cast<double>(best) + off) * sr / static_cast<double>(n);
}

/// Klatt two-pole resonators in series (unity gain at DC), in double: {frequency Hz, Q} pairs.
inline std::vector<float> klattFormants(const std::vector<double>& x, double sr, const std::vector<std::pair<double, double>>& fq) {
    std::vector<double> y = x;
    for (const auto& [f, q] : fq) {
        const double r = std::exp(-std::numbers::pi * (f / q) / sr);
        const double a1 = -2.0 * r * std::cos(2.0 * std::numbers::pi * f / sr), a2 = r * r;
        const double b0 = 1.0 + a1 + a2;
        double y1 = 0.0, y2 = 0.0;
        for (auto& v : y) {
            const double o = b0 * v - a1 * y1 - a2 * y2;
            y2 = y1;
            y1 = o;
            v = o;
        }
    }
    double peak = 0.0;
    for (double v : y) peak = std::max(peak, std::abs(v));
    std::vector<float> out(y.size());
    for (std::size_t i = 0; i < y.size(); ++i) out[i] = static_cast<float>(0.5 * y[i] / std::max(peak, 1e-30));
    return out; // normalised to 0.5 peak
}

/// Band-limited sawtooth by additive synthesis (harmonics below 0.45 sr), in double.
inline std::vector<double> additiveSaw(double f0, double sr, std::size_t n) {
    std::vector<double> x(n, 0.0);
    const int harmonics = static_cast<int>(0.45 * sr / f0);
    for (int h = 1; h <= harmonics; ++h) {
        const double w = 2.0 * std::numbers::pi * f0 * h / sr;
        // Rotating phasor, renormalised every block, so long signals stay accurate and fast.
        std::complex<double> z(1.0, 0.0);
        const std::complex<double> step(std::cos(w), std::sin(w));
        for (std::size_t i = 0; i < n; ++i) {
            x[i] += z.imag() / h;
            z *= step;
            if ((i & 1023u) == 1023u) z /= std::abs(z);
        }
    }
    return x;
}

/// Deterministic Gaussian-ish noise (sum of 4 uniforms from an LCG), in double.
inline std::vector<double> gaussNoise(std::size_t n, unsigned seed) {
    std::vector<double> x(n);
    unsigned s = seed;
    for (auto& v : x) {
        double acc = 0.0;
        for (int k = 0; k < 4; ++k) {
            s = s * 1664525u + 1013904223u;
            acc += static_cast<double>(s >> 8) / 8388608.0 - 1.0;
        }
        v = acc * 0.866; // unit variance
    }
    return x;
}

} // namespace km::test
