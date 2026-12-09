#include "dsp/WavetableOscillator.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace km::dsp {

namespace {

// ---- playback chain (DECISIONS D-200) ----------------------------------------------------------
//
// The levels a sweep walks through, richest first. Each sample plays the richest chain entry c
// whose top harmonic K_c f0 stays below fStop, crossfaded with the next entry c + 1:
//   w = clamp((1 - K_c u) / (1 - r_c), 0, 1),  u = f0 / fStop,
//   r_c = K_c / K_{c-1} (the previous chain entry), r_0 = 1 / sqrt(2),
// so w is 1 exactly where entry c becomes the richest (the sweep is continuous) and 0 where its top
// harmonic reaches fStop. The chain skips the stored K = 4 level: with it, only harmonic 4 fades
// over fStop / 5 < f0 < fStop / 4, so a table without even harmonics (a square) would play exactly
// h1 + h3 / 3 there, whose Gibbs peak 1.2004 exceeds the oscillator's 1.2 output bound. Without
// it harmonics 3 and 4 fade together from 0.6 fStop.
constexpr std::size_t kSkippedLevel = 31;
static_assert(Wavetable::kLevelHarmonics[kSkippedLevel] == 4);
constexpr std::size_t kChainLength = Wavetable::kLevelCount - 1;
constexpr std::size_t kSilent = kChainLength - 1; ///< chain index of the silent level

struct ChainEntry {
    std::uint8_t level;   ///< Wavetable level index
    double harmonics;     ///< K_c (0: silent)
    double fadeScale;     ///< 1 / (1 - r_c)
};

constexpr std::array<ChainEntry, kChainLength> makeChain() {
    std::array<ChainEntry, kChainLength> chain{};
    std::size_t c = 0;
    for (std::size_t j = 0; j < Wavetable::kLevelCount; ++j) {
        if (j == kSkippedLevel) continue;
        chain[c].level = static_cast<std::uint8_t>(j);
        chain[c].harmonics = static_cast<double>(Wavetable::kLevelHarmonics[j]);
        ++c;
    }
    constexpr double kInvSqrt2 = 0.70710678118654752440;
    for (std::size_t i = 0; i < kChainLength; ++i) {
        const double r = i == 0 ? kInvSqrt2 : chain[i].harmonics / chain[i - 1].harmonics;
        chain[i].fadeScale = 1.0 / (1.0 - r);
    }
    return chain;
}

constexpr std::array<ChainEntry, kChainLength> kChain = makeChain();
static_assert(kChain[kSilent].harmonics == 0.0 && kChain[kSilent - 1].harmonics == 1.0);

// ---- degree-7 B-spline read --------------------------------------------------------------------

/// Weight of tap m (m = 0..7, coefficient i - 3 + m) at fraction t in [0, 1): beta7(t + 3 - m) =
/// sum over p of kSpline[p][m] t^p / 5040 (the 1 / 5040 is applied in dot8). Exact integers from the truncated-power form of the
/// cardinal B-spline (DECISIONS D-200); the eight weights sum to 1 at every t.
constexpr float kSpline[8][8] = {
    {1.0f, 120.0f, 1191.0f, 2416.0f, 1191.0f, 120.0f, 1.0f, 0.0f},
    {-7.0f, -392.0f, -1715.0f, 0.0f, 1715.0f, 392.0f, 7.0f, 0.0f},
    {21.0f, 504.0f, 315.0f, -1680.0f, 315.0f, 504.0f, 21.0f, 0.0f},
    {-35.0f, -280.0f, 665.0f, 0.0f, -665.0f, 280.0f, 35.0f, 0.0f},
    {35.0f, 0.0f, -315.0f, 560.0f, -315.0f, 0.0f, 35.0f, 0.0f},
    {-21.0f, 84.0f, -105.0f, 0.0f, 105.0f, -84.0f, 21.0f, 0.0f},
    {7.0f, -42.0f, 105.0f, -140.0f, 105.0f, -42.0f, 7.0f, 0.0f},
    {-1.0f, 7.0f, -21.0f, 35.0f, -35.0f, 21.0f, -7.0f, 1.0f},
};

struct SplineWeights {
    float w[8];
};

/// The eight tap weights at t: Horner in t, eight lanes at a time (vectorises).
inline SplineWeights splineWeights(float t) noexcept {
    SplineWeights s{};
    for (std::size_t m = 0; m < 8; ++m) s.w[m] = kSpline[7][m];
    for (std::size_t p = 7; p-- > 0;)
        for (std::size_t m = 0; m < 8; ++m) s.w[m] = s.w[m] * t + kSpline[p][m];
    return s;
}

/// sum c[m] w[m] / 5040 as a fixed pairwise tree (four lanes, then two, then one), so it
/// vectorises without reassociation and every build gives the same bits.
inline float dot8(const float* c, const SplineWeights& s) noexcept {
    float a[4];
    for (std::size_t m = 0; m < 4; ++m) a[m] = c[m] * s.w[m] + c[m + 4] * s.w[m + 4];
    return ((a[0] + a[2]) + (a[1] + a[3])) * (1.0f / 5040.0f);
}

/// Coefficient index (taps start there) and spline weights for one level at a phase in [0, 1).
struct Tap {
    std::size_t index;
    SplineWeights weights;
};

inline Tap tapFor(double phase, std::size_t length) noexcept {
    const double x = phase * static_cast<double>(length);
    const auto i = static_cast<std::size_t>(x);
    const auto t = static_cast<float>(x - static_cast<double>(i));
    return {i & (length - 1), splineWeights(t)};
}

/// The eight coefficients under the taps of one level, frames morphed linearly (frac in [0, 1);
/// 0 reads one frame). Mixing coefficients before the spline sum is exact: the read is linear.
struct Taps8 {
    float c[8];
};

inline Taps8 gather(const Wavetable::Level& l, const float* data, std::size_t index, std::size_t frame,
                    float frac) noexcept {
    Taps8 out{};
    const float* p = data + l.offset + frame * l.stride + index;
    if (frac == 0.0f) {
        for (std::size_t m = 0; m < 8; ++m) out.c[m] = p[m];
    } else {
        const float* q = p + l.stride;
        for (std::size_t m = 0; m < 8; ++m) out.c[m] = p[m] + frac * (q[m] - p[m]);
    }
    return out;
}

/// Phase increment in cycles per sample, limited to [0, 0.5]; NaN and negative values hold the
/// phase (as Oscillator, D-157).
inline double phaseIncrement(double cyclesPerSample) noexcept {
    return cyclesPerSample >= 0.0 ? std::min(cyclesPerSample, 0.5) : 0.0;
}

/// Table position limited to [0, 1]; NaN gives 0.
inline float clampPosition(float p) noexcept { return p >= 0.0f ? std::min(p, 1.0f) : 0.0f; }

} // namespace

double WavetableOscillator::stopFrequencyFor(double sampleRate) noexcept {
    return std::max(0.5 * sampleRate, std::min(sampleRate - 20000.0, 28000.0));
}

void WavetableOscillator::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    stopNorm_ = stopFrequencyFor(sampleRate_) / sampleRate_;
    invStopNorm_ = 1.0 / stopNorm_;
    positionStep_ = static_cast<float>(1.0 / (kPositionSlewSeconds * sampleRate_));
    reset();
}

void WavetableOscillator::reset() noexcept {
    phase_ = startPhase_;
    position_ = positionTarget_;
    level_ = 0;
}

void WavetableOscillator::setTable(const Wavetable* table) noexcept { table_ = table; }

void WavetableOscillator::setStartPhase(double cycles) noexcept {
    startPhase_ = std::isfinite(cycles) ? cycles - std::floor(cycles) : 0.0;
    if (startPhase_ >= 1.0) startPhase_ = 0.0;
}

void WavetableOscillator::setPosition(float position) noexcept {
    if (std::isnan(position)) return;
    positionTarget_ = clampPosition(position);
}

float WavetableOscillator::advancePosition() noexcept {
    if (position_ < positionTarget_)
        position_ = std::min(position_ + positionStep_, positionTarget_);
    else if (position_ > positionTarget_)
        position_ = std::max(position_ - positionStep_, positionTarget_);
    return position_;
}

WavetableOscillator::Mix WavetableOscillator::selectLevels(double dt) noexcept {
    // u = f0 / fStop. The richest playable entry is the first with K u < 1; the walk from the
    // cached entry reaches the same one from any start (K is strictly decreasing along the chain).
    const double u = dt * invStopNorm_;
    std::size_t c = level_;
    while (c > 0 && kChain[c - 1].harmonics * u < 1.0) --c;
    while (!(kChain[c].harmonics * u < 1.0)) ++c; // ends at the silent entry (0 < 1)
    level_ = c;

    Mix mix;
    if (c == kSilent) {
        mix.silent = true;
        return mix;
    }
    mix.rich = kChain[c].level;
    mix.poor = kChain[c + 1].level;
    if (c + 1 == kSilent) return mix; // the fundamental is never faded
    const double w = std::clamp((1.0 - kChain[c].harmonics * u) * kChain[c].fadeScale, 0.0, 1.0);
    mix.weight = static_cast<float>(w);
    mix.single = mix.weight >= 1.0f;
    return mix;
}

float WavetableOscillator::renderSample(double dt, const Mix& mix, float position) noexcept {
    float y = 0.0f;
    if (!mix.silent) {
        // Frame morph: linear between adjacent frames.
        const std::size_t frames = table_->frameCount();
        const float fp = position * static_cast<float>(frames - 1);
        auto frame = static_cast<std::size_t>(fp);
        float frac = fp - static_cast<float>(frame);
        if (frame + 1 >= frames) {
            frame = frames - 1;
            frac = 0.0f;
        }
        const float* data = table_->data();
        const Wavetable::Level& rich = table_->level(mix.rich);
        const Tap tap = tapFor(phase_, rich.length);
        const Taps8 a = gather(rich, data, tap.index, frame, frac);
        if (mix.single) {
            y = dot8(a.c, tap.weights);
        } else {
            const Wavetable::Level& poor = table_->level(mix.poor);
            const float w = mix.weight;
            if (poor.length == rich.length) {
                // Same coefficient grid: crossfade the coefficients, then one spline sum.
                const Taps8 b = gather(poor, data, tap.index, frame, frac);
                Taps8 c{};
                for (std::size_t m = 0; m < 8; ++m) c.c[m] = b.c[m] + w * (a.c[m] - b.c[m]);
                y = dot8(c.c, tap.weights);
            } else {
                const Tap tapPoor = tapFor(phase_, poor.length);
                const Taps8 b = gather(poor, data, tapPoor.index, frame, frac);
                const float ya = dot8(a.c, tap.weights);
                const float yb = dot8(b.c, tapPoor.weights);
                y = yb + w * (ya - yb);
            }
        }
    }
    phase_ += dt;
    if (phase_ >= 1.0) phase_ -= 1.0;
    return y;
}

void WavetableOscillator::process(const float* freqHz, float* out, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals; // D-154
    const bool playable = table_ != nullptr && !table_->empty();
    for (std::size_t i = 0; i < n; ++i) {
        const double dt = phaseIncrement(static_cast<double>(freqHz[i]) / sampleRate_);
        const float position = advancePosition();
        Mix mix;
        mix.silent = true;
        if (playable) mix = selectLevels(dt);
        out[i] = renderSample(dt, mix, position);
    }
}

void WavetableOscillator::process(double freqHz, float* out, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    const double dt = phaseIncrement(freqHz / sampleRate_);
    Mix mix;
    mix.silent = true;
    if (table_ != nullptr && !table_->empty()) mix = selectLevels(dt);
    for (std::size_t i = 0; i < n; ++i) out[i] = renderSample(dt, mix, advancePosition());
}

void WavetableOscillator::process(const float* freqHz, const float* position, float* out,
                                  std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    const bool playable = table_ != nullptr && !table_->empty();
    for (std::size_t i = 0; i < n; ++i) {
        const double dt = phaseIncrement(static_cast<double>(freqHz[i]) / sampleRate_);
        Mix mix;
        mix.silent = true;
        if (playable) mix = selectLevels(dt);
        out[i] = renderSample(dt, mix, clampPosition(position[i]));
    }
}

} // namespace km::dsp
