#include "dsp/Oscillator.h"

#include "dsp/BlepTables.h"
#include "dsp/Denormals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace km::dsp {

namespace {

constexpr double kHalfWidth = blep::kHalfWidth;
constexpr double kTableScale = blep::kOversample;

/// Linear interpolation in a half table at a >= 0 samples; zero at and beyond the half width.
inline double lookup(const std::array<float, blep::kTableSize>& table, double a) noexcept {
    const double pos = a * kTableScale;
    if (!(pos < static_cast<double>(blep::kTableSize - 1))) return 0.0;
    const auto i = static_cast<std::size_t>(pos);
    const double frac = pos - static_cast<double>(i);
    const double y0 = table[i];
    return y0 + frac * (static_cast<double>(table[i + 1]) - y0);
}

/// Band-limited step minus the ideal unit step, x samples after an upward unit step (odd in x;
/// x = 0 belongs to the post-step side, where the naive waveform has already jumped).
inline double blepResidual(double x) noexcept {
    return x >= 0.0 ? lookup(blep::kBlepResidual, x) : -lookup(blep::kBlepResidual, -x);
}

/// Band-limited ramp corner minus the ideal corner, per unit slope change (even in x).
inline double blampResidual(double x) noexcept { return lookup(blep::kBlampResidual, std::abs(x)); }

/// Phase increment dt (cycles per sample) and the residual reach W dt (cycles).
struct Increment {
    double dt;
    double reach;
};

inline Increment makeIncrement(double dt) noexcept { return {dt, kHalfWidth * dt}; }

/// Sum of residual((s - j) / dt) over every integer j with |s - j| < W dt, where s is the phase
/// minus the discontinuity's phase, in (-1, 1). Stateless: past and upcoming discontinuities are
/// both placed from the current phase and increment, so the result is a smooth function of
/// (phase, increment), needs no history and adds no latency (DECISIONS D-195). Below fs / 32
/// (reach < 0.5) most samples have no discontinuity in reach and skip the division.
template <double (*Residual)(double)>
inline double residualSum(double s, const Increment& inc) noexcept {
    if (inc.reach < 0.5) {
        // At most one discontinuity is within reach: the integer nearest to s. For the near one,
        // s - j is exact (Sterbenz), so its side agrees with the naive waveform's comparison.
        const double j = s >= 0.5 ? 1.0 : (s < -0.5 ? -1.0 : 0.0);
        const double d = s - j;
        return std::abs(d) < inc.reach ? Residual(d / inc.dt) : 0.0;
    }
    const double inv = 1.0 / inc.dt; // dt >= 1/32 here
    double sum = 0.0;
    for (double j = std::ceil(s - inc.reach); j <= s + inc.reach; j += 1.0) {
        const double d = s - j;
        if (std::abs(d) < inc.reach) sum += Residual(d * inv);
    }
    return sum;
}

inline double wrap(double p) noexcept { return p - std::floor(p); }

/// wrap() for p >= 0 (every per-sample phase step): truncation is floor there, and on the SSE2
/// baseline it avoids a libm call per sample. Same value as wrap(p).
inline double wrapNonNegative(double p) noexcept {
    return p - static_cast<double>(static_cast<std::int64_t>(p));
}

/// Phase increment in cycles per sample, limited to [0, 0.5]. NaN and negative values give 0 (the
/// phase holds): std::clamp passes NaN through, and one NaN increment left the phase NaN for good.
inline double phaseIncrement(double cyclesPerSample) noexcept {
    return cyclesPerSample >= 0.0 ? std::min(cyclesPerSample, 0.5) : 0.0;
}

} // namespace

void Oscillator::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    reset();
}

void Oscillator::setStartPhase(double cycles) noexcept { startPhase_ = wrap(cycles); }

void Oscillator::reset() noexcept {
    phase_ = startPhase_;
}

float Oscillator::renderSample(double dt) noexcept {
    const double t = phase_;
    double y = 0.0;
    switch (waveform_) {
        case Waveform::Sine:
            y = std::sin(2.0 * std::numbers::pi * t);
            break;
        case Waveform::Saw: {
            // Step of -2 at phase 0.
            const Increment inc = makeIncrement(dt);
            y = 2.0 * t - 1.0;
            y -= 2.0 * residualSum<blepResidual>(t, inc);
            break;
        }
        case Waveform::Square: {
            // Step of +2 at phase 0 and -2 at phase 0.5.
            const Increment inc = makeIncrement(dt);
            y = t < 0.5 ? 1.0 : -1.0;
            y += 2.0 * (residualSum<blepResidual>(t, inc) - residualSum<blepResidual>(t - 0.5, inc));
            break;
        }
        case Waveform::Triangle: {
            // In phase with the sine (0 at t = 0, +1 at t = 0.25). The slope (4 dt per sample) changes
            // by -8 dt at phase 0.25 and by +8 dt at phase 0.75.
            const Increment inc = makeIncrement(dt);
            y = t < 0.25 ? 4.0 * t : (t < 0.75 ? 2.0 - 4.0 * t : 4.0 * t - 4.0);
            y += 8.0 * dt * (residualSum<blampResidual>(t - 0.75, inc) - residualSum<blampResidual>(t - 0.25, inc));
            break;
        }
    }
    phase_ = wrapNonNegative(t + dt); // t in [0, 1), dt in [0, 0.5]
    return static_cast<float>(y);
}

void Oscillator::process(const float* freqHz, float* out, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
    const double invSr = 1.0 / sampleRate_;
    for (std::size_t i = 0; i < n; ++i) {
        const double dt = phaseIncrement(static_cast<double>(freqHz[i]) * invSr);
        out[i] = renderSample(dt);
    }
}

void Oscillator::process(float freqHz, float* out, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    const double dt = phaseIncrement(static_cast<double>(freqHz) / sampleRate_);
    for (std::size_t i = 0; i < n; ++i) out[i] = renderSample(dt);
}

} // namespace km::dsp
