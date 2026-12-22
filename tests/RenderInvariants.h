#pragma once
// The meters behind the render invariants of P1-ENG-008 (definitions: D-260). Header only, plain
// doubles, no engine dependency, so the controls in test_render_invariants.cpp can drive them with
// synthetic buffers and show each one can fail.
//
//   finite      every sample finite
//   bounded     max |x| below a bound (1.0 for the delivered and cached products)
//   DC          |sum(w x) / sum(w)| over [round(0.1 sr), n) with w the 4-term Blackman-Harris window.
//               A plain mean is wrong for a kick: a 43.65 Hz tail of amplitude 0.9 over 150 ms has a
//               plain mean near 0.04 and no DC at all. Blind spot: content below 4 / T Hz (26.7 Hz at
//               the shortest kick, T = 0.15 s) cannot be told from DC.
//   silence     the RMS of the final 100 ms of a continuation and the largest sample of the whole
//               continuation, both in dBFS; plus the magnitude of the buffer's last sample.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>

namespace km::test::inv {

inline constexpr double kBoundedBelow = 1.0;       ///< delivered products: max |x| < 1.0
inline constexpr double kDcLimit = 1.0e-3;         ///< DC after 100 ms
inline constexpr double kDcStartSeconds = 0.1;
inline constexpr double kSilenceRmsDb = -90.0;     ///< final 100 ms of the continuation
inline constexpr double kSilencePeakDb = -80.0;    ///< no sample of the continuation above this
inline constexpr double kContinuationSeconds = 0.3;
inline constexpr double kFinalWindowSeconds = 0.1;
inline constexpr double kEndSampleLimit = 1.0e-3;  ///< the last sample of the buffer (no cut-off click)
inline constexpr double kFloorDb = -200.0;

inline bool allFinite(std::span<const float> x) {
    for (const float v : x)
        if (!std::isfinite(v)) return false;
    return true;
}

/// max |x| (NaN samples are skipped here, allFinite reports them; an all-NaN buffer gives 0).
inline double maxAbs(std::span<const float> x) {
    double m = 0.0;
    for (const float v : x) {
        const double a = std::abs(static_cast<double>(v));
        if (a > m) m = a;
    }
    return m;
}

inline double toDb(double linear) { return linear > 0.0 ? 20.0 * std::log10(linear) : kFloorDb; }

/// First sample of the DC window: round(0.1 sr).
inline std::size_t dcStartIndex(double sr) { return static_cast<std::size_t>(std::llround(kDcStartSeconds * sr)); }

/// Blackman-Harris weighted mean of x[start, n), start = round(0.1 sr). 0 when the window is shorter
/// than 8 samples (a buffer that short has no "after 100 ms").
inline double dcAfter100ms(std::span<const float> x, double sr) {
    const std::size_t start = dcStartIndex(sr);
    if (x.size() < start + 8) return 0.0;
    const std::size_t n = x.size() - start;
    const double a0 = 0.35875, a1 = 0.48829, a2 = 0.14128, a3 = 0.01168;
    double sw = 0.0, swx = 0.0;
    for (std::size_t k = 0; k < n; ++k) {
        const double t = 2.0 * std::numbers::pi * static_cast<double>(k) / static_cast<double>(n - 1);
        const double w = a0 - a1 * std::cos(t) + a2 * std::cos(2.0 * t) - a3 * std::cos(3.0 * t);
        sw += w;
        swx += w * static_cast<double>(x[start + k]);
    }
    return std::abs(swx / sw);
}

/// RMS of x in dBFS (sine of amplitude 1 reads -3.01 dBFS). An empty span reads the floor.
inline double rmsDb(std::span<const float> x) {
    if (x.empty()) return kFloorDb;
    double s = 0.0;
    for (const float v : x) s += static_cast<double>(v) * static_cast<double>(v);
    return toDb(std::sqrt(s / static_cast<double>(x.size())));
}

/// Number of samples of the final window and of the continuation at a rate.
inline std::size_t finalWindowSamples(double sr) { return static_cast<std::size_t>(std::llround(kFinalWindowSeconds * sr)); }
inline std::size_t continuationSamples(double sr) { return static_cast<std::size_t>(std::llround(kContinuationSeconds * sr)); }

struct SilenceReading {
    double finalWindowRmsDb = kFloorDb; ///< RMS of the last 100 ms of the continuation
    double peakDb = kFloorDb;           ///< largest sample of the whole continuation
    [[nodiscard]] bool ok() const { return finalWindowRmsDb < kSilenceRmsDb && peakDb <= kSilencePeakDb; }
};

/// `tail` is the continuation after the kick's end: its last 100 ms and all of it are measured.
inline SilenceReading silenceAfterEnd(std::span<const float> tail, double sr) {
    SilenceReading r;
    const std::size_t w = std::min(finalWindowSamples(sr), tail.size());
    r.finalWindowRmsDb = rmsDb(tail.subspan(tail.size() - w));
    r.peakDb = toDb(maxAbs(tail));
    return r;
}

/// The last sample of a delivered buffer: the voice fades into voice.length, so it must be near zero.
inline double endSample(std::span<const float> x) { return x.empty() ? 0.0 : std::abs(static_cast<double>(x.back())); }

/// RMS in dBFS of the 100 ms that precede the final 5 ms fade of a kick of length n: [n - 105 ms, n - 5 ms).
/// At 48 kHz that is [n - 5040, n - 240), the window of the decay_* rule.
inline double preFadeRmsDb(std::span<const float> x, double sr) {
    const auto lo = static_cast<std::size_t>(std::llround(0.105 * sr));
    const auto hi = static_cast<std::size_t>(std::llround(0.005 * sr));
    if (x.size() < lo || lo <= hi) return kFloorDb;
    return rmsDb(x.subspan(x.size() - lo, lo - hi));
}

/// Everything measured on one delivered kick (product A or B) and its continuation, for the messages.
struct Reading {
    bool finite = true;
    double peak = 0.0;
    double dc = 0.0;
    SilenceReading silence;
    double endAbs = 0.0;
    double preFadeDb = kFloorDb;
};

} // namespace km::test::inv
