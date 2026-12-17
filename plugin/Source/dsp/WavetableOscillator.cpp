#include "dsp/WavetableOscillator.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace km::dsp {

namespace {

// ---- level crossfade (DECISIONS D-200, D-228) --------------------------------------------------
//
// A sweep walks through the Wavetable levels, richest first. Each sample plays the richest level j
// whose top harmonic K_j f0 stays below fStop, crossfaded with the next poorer level j + 1:
//   w = clamp((1 - K_j u) / (1 - r_j), 0, 1),  u = f0 / fStop,
//   r_j = max(K_j / K_{j-1}, 1 / sqrt(2)), r_0 = 1 / sqrt(2),
// so w is 1 where level j becomes the richest (the sweep is continuous) and 0 where its top harmonic
// reaches fStop. The 1 / sqrt(2) floor matters at K = 2 and 1, where the level ratio is smaller: no
// harmonic below fPass = fStop / sqrt(2) fades (harmonics above 861 at f0 < fStop / 1024 excepted).
// This does not bound the output by 1.2: a square plays h1 + h3 / 3 (peak 1.2004) from fStop / 5 to
// fStop / 4 and its fundamental alone (peak 4 / pi) above fStop / 3, as any band-limited square does.
constexpr std::size_t kSilent = Wavetable::kLevelCount - 1; ///< index of the silent level

/// K_j as double (0: silent).
constexpr std::array<double, Wavetable::kLevelCount> makeHarmonics() {
    std::array<double, Wavetable::kLevelCount> k{};
    for (std::size_t j = 0; j < k.size(); ++j) k[j] = static_cast<double>(Wavetable::kLevelHarmonics[j]);
    return k;
}
constexpr std::array<double, Wavetable::kLevelCount> kHarmonics = makeHarmonics();
static_assert(kHarmonics[kSilent] == 0.0 && kHarmonics[kSilent - 1] == 1.0);

/// 1 / (1 - r_j).
constexpr std::array<double, Wavetable::kLevelCount> makeFadeScale() {
    constexpr double kInvSqrt2 = 0.70710678118654752440;
    std::array<double, Wavetable::kLevelCount> scale{};
    for (std::size_t j = 0; j < scale.size(); ++j) {
        const double r = j == 0 ? kInvSqrt2 : std::max(kHarmonics[j] / kHarmonics[j - 1], kInvSqrt2);
        scale[j] = 1.0 / (1.0 - r);
    }
    return scale;
}
constexpr std::array<double, Wavetable::kLevelCount> kFadeScale = makeFadeScale();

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
    sampleRate_ = std::isfinite(sampleRate) && sampleRate > 0.0 ? sampleRate : 48000.0;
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
    // u = f0 / fStop. The richest playable level is the first with K u < 1; the walk from the
    // cached level reaches the same one from any start (K is strictly decreasing). Both loops are
    // bounded by the index, so they end for any u: a NaN selects the silent level.
    const double u = dt * invStopNorm_;
    std::size_t j = level_;
    while (j > 0 && kHarmonics[j - 1] * u < 1.0) --j;
    while (j < kSilent && !(kHarmonics[j] * u < 1.0)) ++j;
    level_ = j;

    Mix mix;
    if (j == kSilent) {
        mix.silent = true;
        return mix;
    }
    mix.rich = j;
    mix.poor = j + 1;
    if (j + 1 == kSilent) return mix; // the fundamental is never faded
    const double w = std::clamp((1.0 - kHarmonics[j] * u) * kFadeScale[j], 0.0, 1.0);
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
