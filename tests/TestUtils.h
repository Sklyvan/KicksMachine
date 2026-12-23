#pragma once
// Shared helpers for DSP tests: spectra, aliasing measurement, signal checks.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <set>
#include <string>
#include <system_error>
#include <vector>

namespace km::test {

inline bool allFinite(const std::vector<float>& x) {
    return std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v); });
}

/// Largest magnitude; NaN when any sample is NaN, so that every bound checked against it fails.
inline float peakAbs(const std::vector<float>& x) {
    float p = 0.0f;
    for (float v : x) {
        if (std::isnan(v)) return v;
        p = std::max(p, std::abs(v));
    }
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
/// sum is exactly the aliased energy plus numerical noise (DECISIONS D-017).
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

// ---- Signal generators, spectral distance and synthetic fixtures (P0-HAR-013) ----

/// `n` samples of amplitude * sin(2 pi f t + phase) at sample rate `sr`.
inline std::vector<float> sine(double freqHz, double sr, std::size_t n, double amplitude = 1.0,
                               double phase = 0.0) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = static_cast<float>(amplitude * std::sin(2.0 * std::numbers::pi * freqHz * static_cast<double>(i) / sr + phase));
    return x;
}

/// Exponential (log) sine sweep from f0 to f1 over `n` samples (phase accumulated analytically,
/// so the instantaneous frequency is exactly f0 * (f1 / f0)^(i / (n - 1))).
inline std::vector<float> logSweep(double f0, double f1, double sr, std::size_t n, double amplitude = 1.0) {
    std::vector<float> x(n);
    const double dur = static_cast<double>(n > 1 ? n - 1 : 1) / sr;
    const double k = std::log(f1 / f0);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / sr;
        const double phase = 2.0 * std::numbers::pi * f0 * dur / k * (std::exp(k * t / dur) - 1.0);
        x[i] = static_cast<float>(amplitude * std::sin(phase));
    }
    return x;
}

/// Linear sine sweep from f0 to f1 over `n` samples.
inline std::vector<float> linSweep(double f0, double f1, double sr, std::size_t n, double amplitude = 1.0) {
    std::vector<float> x(n);
    const double dur = static_cast<double>(n > 1 ? n - 1 : 1) / sr;
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / sr;
        const double phase = 2.0 * std::numbers::pi * (f0 * t + 0.5 * (f1 - f0) * t * t / dur);
        x[i] = static_cast<float>(amplitude * std::sin(phase));
    }
    return x;
}

/// True when the signal contains a NaN or an infinity.
inline bool hasNanOrInf(const std::vector<float>& x) { return !allFinite(x); }

/// DC offset (mean) of the signal.
inline double dcOffset(const std::vector<float>& x) { return mean(x); }

/// Multi-resolution spectral distance of two signals (the usual multi-resolution STFT loss, as a
/// plain number): for each frame size the mean over Hann-windowed frames (hop = size / 2) of the
/// spectral convergence ||A - B|| / ||A|| plus the mean absolute log10 magnitude difference over the
/// bins; the result is the mean over the sizes. Zero for identical signals, grows with any
/// spectral difference. Signals of different length are compared over the shorter one.
inline double multiResSpectralDistance(const std::vector<float>& a, const std::vector<float>& b,
                                       const std::vector<std::size_t>& sizes = {256, 1024, 4096}) {
    const std::size_t len = std::min(a.size(), b.size());
    double total = 0.0;
    std::size_t used = 0;
    for (const std::size_t n : sizes) {
        if (len < n) continue;
        double conv = 0.0, logDiff = 0.0;
        std::size_t frames = 0;
        for (std::size_t start = 0; start + n <= len; start += n / 2) {
            std::vector<std::complex<double>> fa(n), fb(n);
            for (std::size_t i = 0; i < n; ++i) {
                const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n));
                fa[i] = a[start + i] * w;
                fb[i] = b[start + i] * w;
            }
            fftInPlace(fa);
            fftInPlace(fb);
            double num = 0.0, den = 0.0, ld = 0.0;
            for (std::size_t k = 0; k <= n / 2; ++k) {
                const double ma = std::abs(fa[k]), mb = std::abs(fb[k]);
                num += (ma - mb) * (ma - mb);
                den += ma * ma;
                ld += std::abs(std::log10(ma + 1e-9) - std::log10(mb + 1e-9));
            }
            conv += std::sqrt(num) / std::max(std::sqrt(den), 1e-12);
            logDiff += ld / static_cast<double>(n / 2 + 1);
            ++frames;
        }
        total += (conv + logDiff) / static_cast<double>(frames);
        ++used;
    }
    return used > 0 ? total / static_cast<double>(used) : 0.0;
}

/// Deterministic synthetic fixture: a kick-like signal (exponential pitch drop from `startHz` to
/// `endHz`, exponential amplitude decay, optional short noise click from a fixed-seed generator).
/// Built from formulas only, so it never depends on any recorded audio.
inline std::vector<float> syntheticKickFixture(double sr, double seconds, double startHz = 180.0,
                                               double endHz = 50.0, double decaySeconds = 0.25,
                                               double clickAmount = 0.2) {
    const auto n = static_cast<std::size_t>(sr * seconds);
    std::vector<float> x(n);
    double phase = 0.0;
    std::uint32_t seed = 0x1234ABCDu;
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / sr;
        const double f = endHz + (startHz - endHz) * std::exp(-t / 0.03);
        phase += 2.0 * std::numbers::pi * f / sr;
        seed = seed * 1664525u + 1013904223u;
        const double noise = static_cast<double>(seed >> 8) / static_cast<double>(1u << 24) * 2.0 - 1.0;
        const double click = clickAmount * noise * std::exp(-t / 0.002);
        x[i] = static_cast<float>(std::exp(-t / decaySeconds) * std::sin(phase) + click);
    }
    return x;
}

// ---- Aliasing gate report for the CI job summary (P3-DSP-026, D-311) ----

/// Value of an environment variable, empty when unset.
inline std::string envValue(const char* name) {
#if defined(_MSC_VER)
    char* p = nullptr;
    std::size_t n = 0;
    std::string v;
    if (_dupenv_s(&p, &n, name) == 0 && p != nullptr) v = p;
    std::free(p);
    return v;
#else
    const char* p = std::getenv(name);
    return p != nullptr ? std::string(p) : std::string();
#endif
}

/// Records one measured reading of an aliasing gate: prints it, and when KM_AA_SUMMARY_DIR is set
/// appends a markdown table row "| block | mode | drive dB | worst dBFS | limit dBFS | result |"
/// to <dir>/<block>_<mode>.md (ctest runs the cases in separate processes, and several of them share
/// a block name, so the mode, which carries the rate, is part of the name; the CI step concatenates
/// the files into the job summary). The first row a process writes for a file replaces it. A reading
/// above the limit is marked "over"; the caller still asserts it.
inline void reportAliasing(const std::string& block, const std::string& mode, double driveDb, double worstDbfs,
                           double limitDbfs) {
    char row[512];
    std::snprintf(row, sizeof row, "| %s | %s | %+.1f | %.1f | %.1f | %s |", block.c_str(), mode.c_str(), driveDb, worstDbfs,
                  limitDbfs, worstDbfs < limitDbfs ? "pass" : "over");
    std::printf("aliasing %s\n", row);
    const std::string dir = envValue("KM_AA_SUMMARY_DIR");
    if (dir.empty()) return;
    std::string slug;
    for (const char c : block + " " + mode) slug += std::isalnum(static_cast<unsigned char>(c)) ? c : '_';
    static std::set<std::string> started;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    std::ofstream out(std::filesystem::path(dir) / (slug + ".md"),
                      started.insert(slug).second ? std::ios::trunc : std::ios::app);
    out << row << '\n';
}

} // namespace km::test
