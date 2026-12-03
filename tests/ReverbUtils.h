#pragma once
// Measurement helpers for reverb tests (features P3-DSP-014 to 017): Schroeder energy decay
// curve and RT60 fit, echo density, band filtering of impulse responses, windowed levels and a
// synthetic kick. Double precision throughout.

#include "ResponseUtils.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <memory>
#include <numbers>
#include <type_traits>
#include <vector>

namespace km::test {

/// Result of a straight-line fit to the energy decay curve (EDC, dB) between two levels.
struct DecayFit {
    double t60 = 0.0;      // seconds, extrapolated from the fitted slope
    double maxDevDb = 0.0; // largest |EDC - line| inside the fit range (curvature, double slopes)
    std::size_t points = 0;
};

/// Schroeder backward integration of h^2, in dB relative to the total energy.
inline std::vector<double> energyDecayDb(const std::vector<float>& h) {
    std::vector<double> e(h.size() + 1, 0.0);
    for (std::size_t i = h.size(); i-- > 0;) e[i] = e[i + 1] + static_cast<double>(h[i]) * h[i];
    std::vector<double> db(h.size());
    const double total = std::max(e[0], 1e-300);
    for (std::size_t i = 0; i < h.size(); ++i) db[i] = 10.0 * std::log10(std::max(e[i] / total, 1e-300));
    return db;
}

/// RT60 from the EDC slope between hiDb and loDb (T30 by default: -5 to -35 dB), least squares.
inline DecayFit fitDecay(const std::vector<float>& h, double sr, double hiDb = -5.0, double loDb = -35.0) {
    const auto edc = energyDecayDb(h);
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    std::size_t n = 0, first = 0, last = 0;
    for (std::size_t i = 0; i < edc.size(); ++i) {
        if (edc[i] > hiDb || edc[i] < loDb) continue;
        if (n == 0) first = i;
        last = i;
        const double t = static_cast<double>(i) / sr;
        sx += t;
        sy += edc[i];
        sxx += t * t;
        sxy += t * edc[i];
        ++n;
    }
    DecayFit f;
    f.points = n;
    if (n < 2) return f;
    const double dn = static_cast<double>(n);
    const double slope = (dn * sxy - sx * sy) / (dn * sxx - sx * sx);
    const double icpt = (sy - slope * sx) / dn;
    f.t60 = -60.0 / slope;
    for (std::size_t i = first; i <= last; ++i) {
        const double t = static_cast<double>(i) / sr;
        f.maxDevDb = std::max(f.maxDevDb, std::abs(edc[i] - (icpt + slope * t)));
    }
    return f;
}

/// Index of the first sample whose magnitude exceeds `relDb` below the peak.
inline std::size_t onsetIndex(const std::vector<float>& h, double relDb = -60.0) {
    const double thr = peakAbs(h) * std::pow(10.0, relDb / 20.0);
    for (std::size_t i = 0; i < h.size(); ++i)
        if (std::abs(h[i]) > thr) return i;
    return h.size();
}

/// Echoes per second in the first `windowS` seconds after the onset: local maxima of |h| above
/// `relDb` below the peak. With integer delays every arrival time is one maximum; interpolated
/// (modulated) arrivals spread over a few samples but still give one maximum each.
inline double echoDensityPerSecond(const std::vector<float>& h, double sr, double windowS = 0.05,
                                   double relDb = -60.0) {
    const double thr = peakAbs(h) * std::pow(10.0, relDb / 20.0);
    const std::size_t on = onsetIndex(h, relDb);
    const std::size_t end = std::min(h.size() - 1, on + static_cast<std::size_t>(windowS * sr));
    std::size_t count = 0;
    for (std::size_t i = std::max<std::size_t>(on, 1); i < end; ++i) {
        const double a = std::abs(h[i]);
        if (a > thr && a > std::abs(h[i - 1]) && a >= std::abs(h[i + 1])) ++count;
    }
    return static_cast<double>(count) / windowS;
}

/// RBJ band-pass (constant 0 dB peak gain), run twice (4th order), in double.
inline std::vector<float> bandPass(const std::vector<float>& x, double sr, double fc, double q) {
    const double w = 2.0 * std::numbers::pi * fc / sr;
    const double alpha = std::sin(w) / (2.0 * q);
    const double a0 = 1.0 + alpha;
    const double b0 = alpha / a0, b2 = -alpha / a0, a1 = -2.0 * std::cos(w) / a0, a2 = (1.0 - alpha) / a0;
    std::vector<double> y(x.begin(), x.end());
    for (int pass = 0; pass < 2; ++pass) {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (auto& v : y) {
            const double in = v;
            const double out = b0 * in + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = in;
            y2 = y1;
            y1 = out;
            v = out;
        }
    }
    return {y.begin(), y.end()};
}

/// RMS level in dB of x[from, to).
inline double rmsDb(const std::vector<float>& x, std::size_t from, std::size_t to) {
    double e = 0.0;
    to = std::min(to, x.size());
    for (std::size_t i = from; i < to; ++i) e += static_cast<double>(x[i]) * x[i];
    return 10.0 * std::log10(std::max(e / std::max<double>(1.0, static_cast<double>(to - from)), 1e-300));
}

/// Synthetic hard-dance style kick: pitch drop 200 to 50 Hz, exponential decay. Not library audio.
inline std::vector<float> syntheticKick(double sr, double seconds = 0.4) {
    std::vector<float> x(static_cast<std::size_t>(seconds * sr));
    double ph = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double t = static_cast<double>(i) / sr;
        const double f = 50.0 + 150.0 * std::exp(-t / 0.03);
        ph += 2.0 * std::numbers::pi * f / sr;
        x[i] = static_cast<float>(0.9 * std::exp(-t / 0.25) * std::sin(ph));
    }
    return x;
}

/// Largest |second difference| of x[from, to): a step or kink (click) shows up here first.
inline double maxSecondDiff(const std::vector<float>& x, std::size_t from, std::size_t to) {
    double m = 0.0;
    to = std::min(to, x.size());
    for (std::size_t i = std::max<std::size_t>(from, 2); i < to; ++i)
        m = std::max(m, std::abs(static_cast<double>(x[i]) - 2.0 * x[i - 1] + x[i - 2]));
    return m;
}

/// Energy (dB re the window's total) above fLo in a Hann-windowed segment of x starting at `from`.
inline double highBandEnergyDb(const std::vector<float>& x, std::size_t from, std::size_t len, double sr, double fLo) {
    std::vector<std::complex<double>> a(len);
    for (std::size_t i = 0; i < len; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(len));
        a[i] = w * x[from + i];
    }
    fftInPlace(a);
    double hi = 0.0, all = 0.0;
    for (std::size_t k = 1; k < len / 2; ++k) {
        const double p = std::norm(a[k]);
        all += p;
        if (static_cast<double>(k) * sr / static_cast<double>(len) >= fLo) hi += p;
    }
    return 10.0 * std::log10(std::max(hi, 1e-300) / std::max(all, 1e-300));
}

/// A copy of a running block is an independent block. `make()` returns a prepared block (any
/// smart pointer), `proc(block, data)` processes a vector in place. Three blocks warm up on the
/// same noise; a copy of the first then processes one signal and the original another (in that
/// order, so a copy that still wrote into the original's memory would corrupt it), and each must
/// match an untouched block fed the same signal, bit for bit.
template <class Make, class Proc>
bool copyIsIndependent(Make make, Proc proc, std::size_t warm, std::size_t n) {
    auto a = make();
    auto refA = make();
    auto refB = make();
    for (auto* blk : {a.get(), refA.get(), refB.get()}) {
        auto w = noise(warm, 0.5f, 101u);
        proc(*blk, w);
    }
    auto b = std::make_unique<std::remove_reference_t<decltype(*a)>>(*a);
    const auto xa = noise(n, 0.5f, 102u);
    const auto xb = noise(n, 0.5f, 103u);
    auto yb = xb;
    proc(*b, yb);
    auto ya = xa;
    proc(*a, ya);
    auto ra = xa;
    proc(*refA, ra);
    auto rb = xb;
    proc(*refB, rb);
    return ya == ra && yb == rb;
}

} // namespace km::test
