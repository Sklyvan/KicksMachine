#include "dsp/LiveFormant.h"

#include "dsp/Denormals.h"
#include "dsp/FastMath.h"

#include <xsimd/xsimd.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace km::dsp {

namespace {

constexpr double kAnalysisHz = 8500.0;
constexpr int kTapsPerPhase = 16;
constexpr double kCutoff = 0.46, kGridTop = 0.44; // of the decimated rate
constexpr double kWindowSeconds = 0.040, kWindowFallSeconds = 0.005;
constexpr double kLagWindowHz = 20.0;
constexpr double kNoiseFloor = 1e-4;        // white-noise correction, -40 dB
constexpr float kTonalDb = 30.0f, kTonalFadeDb = 6.0f; // prediction gain above which formants fade out
constexpr double kDampPitch = 40.0; // bell fit, in units of one grid point's weight
constexpr double kPriorGain = 0.03;
constexpr double kPriorQ = 15.0;
constexpr float kTypicalGain = 12.0f;
constexpr float kTypicalLogQ = 2.5f;
constexpr float kEmphasis = 0.9f;
constexpr float kSilence = 1e-9f;           // frame peak below this: no formants (-180 dBFS)
constexpr float kMaxInput = 1e12f;          // keeps every product and power finite
constexpr double kGridLowHz = 100.0;
constexpr float kFadeInPitch = 7.4f, kFadeInOctaves = 0.6f; // no formant at 169 Hz, full from 256 Hz
constexpr float kMinGainDb = 2.0f, kDropGainDb = 1.0f, kMaxGainDb = 24.0f;
constexpr float kMinLogQ = 0.0f, kMaxLogQ = 3.6f;
constexpr float kMatchOctaves = 0.42f, kApartOctaves = 0.25f; // follow a peak; least distance of a new track
constexpr float kFadeOut = 0.4f;            // per hop, for a formant that is gone
// Gain bound (balance): the most a restore bell adds relative to what its cancel bell takes out, as
// an average and as held peaks.
constexpr float kMaxReturn = 1.1f, kMaxJump = 1.3f;
constexpr double kSlowSeconds = 0.012, kRemovedSeconds = 0.015, kAddedSeconds = 0.004;
constexpr double kShiftGlideSeconds = 0.008, kMixGlideSeconds = 0.004, kFadeSeconds = 0.015;

/// tan(x) on [0, 1.45]: sine over cosine polynomials, no libm call.
inline float tangent(float x) noexcept {
    const float z = x * x;
    const float s = x * (1.0f + z * (-1.6666667e-1f + z * (8.3333333e-3f + z * (-1.9841270e-4f + z * 2.7557319e-6f))));
    const float c =
        1.0f + z * (-0.5f + z * (4.1666667e-2f + z * (-1.3888889e-3f + z * (2.4801587e-5f + z * -2.7557319e-7f))));
    return s / c;
}

/// Four lanes on every target (SSE2 and NEON), so the order of the additions never changes.
using Lanes = xsimd::make_sized_batch_t<float, 4>;

/// Dot product in 8 fixed lanes, added up in a fixed order on every target.
inline float dot(const float* a, const float* b, int n) noexcept {
    Lanes lo(0.0f), hi(0.0f);
    int i = 0;
    for (; i + 8 <= n; i += 8) {
        lo = lo + Lanes::load_unaligned(a + i) * Lanes::load_unaligned(b + i);
        hi = hi + Lanes::load_unaligned(a + i + 4) * Lanes::load_unaligned(b + i + 4);
    }
    std::array<float, 4> lane;
    (lo + hi).store_unaligned(lane.data());
    float sum = (lane[0] + lane[2]) + (lane[1] + lane[3]);
    for (; i < n; ++i) sum += a[i] * b[i];
    return sum;
}

} // namespace

void LiveFormant::prepare(double sampleRate, int /*maxBlock*/) {
    sr_ = std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000.0, 768000.0) : 48000.0;
    factor_ = std::max(1, static_cast<int>(std::lround(sr_ / kAnalysisHz)));
    tickSamples_ = 2 * factor_;
    const double rate = sr_ / factor_;
    const double pi = std::numbers::pi;

    const int taps = kTapsPerPhase * factor_;
    taps_.assign(static_cast<std::size_t>(taps), 0.0f);
    double sum = 0.0;
    std::vector<double> h(taps_.size());
    for (int i = 0; i < taps; ++i) {
        const double t = i - 0.5 * (taps - 1), u = (i + 0.5) / taps;
        const double w = 2.0 * pi * kCutoff / factor_;
        h[static_cast<std::size_t>(i)] =
            (std::abs(t) < 1e-9 ? w : std::sin(w * t) / t) * (0.42 - 0.5 * std::cos(2.0 * pi * u) + 0.08 * std::cos(4.0 * pi * u));
        sum += h[static_cast<std::size_t>(i)];
    }
    for (std::size_t i = 0; i < h.size(); ++i) taps_[i] = static_cast<float>(h[i] / sum);
    input_.assign(2 * static_cast<std::size_t>(taps + tickSamples_), 0.0f);

    const int length = 4 * static_cast<int>(std::lround(kWindowSeconds * rate / 4.0));
    const int fall = std::max(4, static_cast<int>(std::lround(kWindowFallSeconds * rate)));
    window_.assign(static_cast<std::size_t>(length), 0.0f);
    for (int i = 0; i < length; ++i) {
        const int rise = length - fall;
        const double p = i < rise ? 0.5 * pi * (i + 0.5) / rise : 0.5 * pi * (length - i - 0.5) / fall;
        window_[static_cast<std::size_t>(i)] = static_cast<float>(std::sin(p) * std::sin(p));
    }
    history_.assign(2 * static_cast<std::size_t>(length + 1), 0.0f);
    frame_.assign(static_cast<std::size_t>(length + kOrder + 4), 0.0f);

    for (int k = 0; k <= kOrder; ++k) {
        const double a = 2.0 * pi * kLagWindowHz * k / rate;
        lagWindow_[static_cast<std::size_t>(k)] = std::exp(-0.5 * a * a);
    }
    lagWindow_[0] = 1.0 + kNoiseFloor;

    const double top = kGridTop * rate;
    gridStart_ = static_cast<float>(std::log2(kGridLowHz));
    gridStep_ = static_cast<float>(std::log2(top / kGridLowHz) / (kGrid - 1));
    cosines_.assign(static_cast<std::size_t>(kGrid * kOrder), 0.0f);
    for (int k = 1; k <= kOrder; ++k)
        for (int j = 0; j < kGrid; ++j) {
            const double hz = kGridLowHz * std::pow(top / kGridLowHz, static_cast<double>(j) / (kGrid - 1));
            cosines_[static_cast<std::size_t>((k - 1) * kGrid + j)] = static_cast<float>(std::cos(2.0 * pi * hz * k / rate));
        }
    maxHz_ = static_cast<float>(0.45 * sr_);
    piOverSr_ = static_cast<float>(pi / sr_);

    const double tickSeconds = tickSamples_ / sr_;
    shiftGlide_ = static_cast<float>(1.0 - std::exp(-tickSeconds / kShiftGlideSeconds));
    mixGlide_ = static_cast<float>(1.0 - std::exp(-tickSeconds / kMixGlideSeconds));
    slowGlide_ = static_cast<float>(1.0 - std::exp(-tickSeconds / kSlowSeconds));
    removedHold_ = static_cast<float>(std::exp(-1.0 / (sr_ * kRemovedSeconds)));
    addedHold_ = static_cast<float>(std::exp(-1.0 / (sr_ * kAddedSeconds)));
    fadeStep_ = static_cast<float>(std::min(1.0, tickSeconds / kFadeSeconds));
    reset();
}

std::size_t LiveFormant::heapBytes() const noexcept {
    return sizeof(float) * (taps_.capacity() + input_.capacity() + window_.capacity() + history_.capacity() + frame_.capacity() +
                            cosines_.capacity());
}

void LiveFormant::reset() noexcept {
    std::fill(input_.begin(), input_.end(), 0.0f);
    std::fill(history_.begin(), history_.end(), 0.0f);
    std::fill(frame_.begin(), frame_.end(), 0.0f);
    inputAt_ = historyAt_ = inTick_ = tick_ = 0;
    frameLive_ = false;
    formantLike_ = 0.0f;
    corr_.fill(0.0);
    polyCorr_.fill(0.0f);
    level_.fill(0.0f);
    peaks_.fill(Bell{});
    peakCount_ = 0;
    tracks_.fill(Track{});
    cancel_.fill(Svf{});
    restore_.fill(Svf{});
    clearSections();
    shift_ = shiftTarget_;
    mix_ = mixTarget_;
    fade_ = shift_ == 0.0f ? 0.0f : 1.0f;
    wet_ = mix_ * fade_;
    wetStep_ = 0.0f;
    bypassed_ = wet_ == 0.0f;
}

void LiveFormant::setShift(float semitones) noexcept {
    if (std::isfinite(semitones)) shiftTarget_ = std::clamp(semitones, -24.0f, 24.0f);
}

void LiveFormant::setMix(float wet) noexcept {
    if (std::isfinite(wet)) mixTarget_ = std::clamp(wet, 0.0f, 1.0f);
}

int LiveFormant::formantCount() const noexcept {
    int count = 0;
    for (const Track& t : tracks_) count += t.matched ? 1 : 0;
    return count;
}

float LiveFormant::formantHz(int index) const noexcept {
    if (index < 0 || index >= formantCount()) return 0.0f;
    // The index-th lowest: the matched track with exactly `index` matched tracks below it (ties by slot).
    for (std::size_t i = 0; i < tracks_.size(); ++i) {
        if (!tracks_[i].matched) continue;
        int below = 0;
        for (std::size_t j = 0; j < tracks_.size(); ++j) {
            const float a = tracks_[j].goal.pitch, b = tracks_[i].goal.pitch;
            if (tracks_[j].matched && (a < b || (a == b && j < i))) ++below;
        }
        if (below == index) return fastmath::exp2(tracks_[i].goal.pitch);
    }
    return 0.0f;
}

// ---- audio path ----

void LiveFormant::process(float* data, std::size_t n) noexcept {
    if (input_.empty()) return; // before prepare(): the input stays as it is
    const ScopedNoDenormals noDenormals;
    while (n > 0) {
        if (inTick_ == 0) beginTick();
        const std::size_t part = std::min(n, static_cast<std::size_t>(tickSamples_ - inTick_));
        push(data, part);
        if (!bypassed_) render(data, part);
        inTick_ += static_cast<int>(part);
        data += part;
        n -= part;
        if (inTick_ == tickSamples_) {
            inTick_ = 0;
            decimate();
            analyse(tick_);
            tick_ = (tick_ + 1) % kTicksPerHop;
        }
    }
}

void LiveFormant::push(const float* data, std::size_t n) noexcept {
    const int size = static_cast<int>(input_.size() / 2);
    for (std::size_t i = 0; i < n; ++i) {
        const float x = data[i];
        const float v = std::abs(x) <= kMaxInput ? x : 0.0f; // false for NaN too
        input_[static_cast<std::size_t>(inputAt_)] = v;
        input_[static_cast<std::size_t>(inputAt_ + size)] = v;
        if (++inputAt_ == size) inputAt_ = 0;
    }
}

void LiveFormant::render(float* data, std::size_t n) noexcept {
    std::array<Svf, kMaxFormants> cancel = cancel_, restore = restore_;
    std::array<float, kMaxFormants> removed = removed_, added = added_, trim = trim_;
    std::array<float, kMaxFormants> removedPeak = removedPeak_, addedPeak = addedPeak_;
    const float removedHold = removedHold_, addedHold = addedHold_;
    float wet = wet_;
    const auto band = [](Svf& s, float in) {
        const float v3 = in - s.s2;
        const float v1 = s.a1 * s.s1 + s.a2 * v3;
        const float v2 = s.s2 + s.a2 * s.s1 + s.a3 * v3;
        s.s1 = 2.0f * v1 - s.s1;
        s.s2 = 2.0f * v2 - s.s2;
        return s.m * v1;
    };
    for (std::size_t i = 0; i < n; ++i) {
        const float x = std::abs(data[i]) <= kMaxInput ? data[i] : 0.0f;
        float y = x;
        for (std::size_t k = 0; k < kMaxFormants; ++k) {
            const float d = band(cancel[k], y);
            removed[k] += d * d;
            removedPeak[k] = std::max(std::abs(d), removedPeak[k] * removedHold);
            y += d;
        }
        for (std::size_t k = kMaxFormants; k-- > 0;) { // reverse order: each undoes its own cancel first
            const float d = band(restore[k], y);
            added[k] += d * d;
            trim[k] += trimStep_[k];
            addedPeak[k] = std::max(std::abs(d), addedPeak[k] * addedHold);
            const float limit = kMaxJump * removedPeak[k];
            const float gain = addedPeak[k] > limit ? limit / addedPeak[k] : 1.0f;
            y += std::min(gain, trim[k]) * d;
        }
        wet += wetStep_;
        data[i] = x + wet * (y - x);
    }
    wet_ = wet;
    cancel_ = cancel;
    restore_ = restore;
    removed_ = removed;
    removedPeak_ = removedPeak;
    addedPeak_ = addedPeak;
    added_ = added;
    trim_ = trim;
}

void LiveFormant::clearSections() noexcept {
    for (std::size_t k = 0; k < kMaxFormants; ++k) {
        cancel_[k].s1 = cancel_[k].s2 = restore_[k].s1 = restore_[k].s2 = 0.0f;
        removed_[k] = added_[k] = removedPower_[k] = addedPower_[k] = removedPeak_[k] = addedPeak_[k] = 0.0f;
        trimStep_[k] = 0.0f;
        trim_[k] = 1.0f;
    }
}

void LiveFormant::balance() noexcept {
    // A restore bell may add at most kMaxReturn times the RMS level its cancel bell takes out. A
    // formant comes back at about the level it left with. A line that moves into a restore bell, or
    // that a late track points at, has no such source and would only be boosted. That average runs
    // over a pitch period: a faster one would follow the pulses of a voice and turn them into
    // sidebands. An average reacts late, so render() also compares held peaks on every sample: a
    // tone that crosses the cancel bell and then meets the restore bell is stopped there. Both are
    // ratios of two levels of the same signal, so the input level does not matter.
    const float perSample = 1.0f / static_cast<float>(tickSamples_);
    for (std::size_t k = 0; k < kMaxFormants; ++k) {
        const float out = removed_[k] * perSample, in = added_[k] * perSample;
        removed_[k] = added_[k] = 0.0f;
        removedPower_[k] += slowGlide_ * (out - removedPower_[k]);
        addedPower_[k] += slowGlide_ * (in - addedPower_[k]);
        const float allowed = kMaxReturn * kMaxReturn * removedPower_[k];
        const float goal = addedPower_[k] > allowed ? std::sqrt(allowed / addedPower_[k]) : 1.0f;
        trimStep_[k] = (goal - trim_[k]) * perSample;
        if (goal == 1.0f && std::abs(goal - trim_[k]) < 1e-6f) {
            trim_[k] = 1.0f;
            trimStep_[k] = 0.0f;
        }
    }
}

void LiveFormant::updateSections() noexcept {
    // Plain loops over fixed arrays, so that the compiler vectorises them: entries 0 to 2 are the
    // cancel bells, 4 to 6 the restore bells, 3 and 7 are idle.
    constexpr std::size_t kHalf = 4, kAll = 2 * kHalf;
    static_assert(kMaxFormants < kHalf);
    std::array<float, 4 * kHalf> power{}; // exponents, then 2^them: centres, A, 1 / Q, r
    for (std::size_t i = 0; i < kMaxFormants; ++i) {
        const Bell& b = tracks_[i].now;
        power[i] = b.pitch;
        power[kHalf + i] = b.gain * (3.32192809f / 40.0f); // A = 10^(gain / 40)
        power[2 * kHalf + i] = -b.logQ;
    }
    power[3 * kHalf] = shift_ * (1.0f / 12.0f);
    fastmath::exp2(power.data(), power.data(), power.size());

    std::array<float, kAll> g, k, m, a1;
    const float ratio = power[3 * kHalf];
    for (std::size_t i = 0; i < kHalf; ++i) {
        const float hz = power[i], a = power[kHalf + i], width = power[2 * kHalf + i], inverse = 1.0f / a;
        g[i] = std::min(hz, maxHz_) * piOverSr_;
        g[kHalf + i] = std::min(hz * ratio, maxHz_) * piOverSr_;
        k[i] = width * a;
        k[kHalf + i] = width * inverse;
        m[i] = width * (inverse - a);
        m[kHalf + i] = width * (a - inverse);
    }
    for (std::size_t i = 0; i < kAll; ++i) {
        g[i] = tangent(g[i]);
        a1[i] = 1.0f / (1.0f + g[i] * (g[i] + k[i]));
    }
    for (std::size_t i = 0; i < kMaxFormants; ++i) {
        for (const std::size_t at : {i, kHalf + i}) {
            Svf& s = at < kHalf ? cancel_[i] : restore_[i];
            s.a1 = a1[at];
            s.a2 = g[at] * s.a1;
            s.a3 = g[at] * s.a2;
            s.m = m[at];
            s.s1 = flushTiny(s.s1);
            s.s2 = flushTiny(s.s2);
        }
    }
    balance();
}

void LiveFormant::beginTick() noexcept {
    for (Track& t : tracks_) {
        t.now.pitch += t.step.pitch;
        t.now.gain += t.step.gain;
        t.now.logQ += t.step.logQ;
    }
    const bool wanted = shiftTarget_ != 0.0f && mixTarget_ != 0.0f;
    if (bypassed_) {
        mix_ = mixTarget_;
        if (!wanted) return;
        // Leave the bypass at shift 0, where the sections are transparent from cleared states, and
        // glide from there. The full mix can then come at once.
        clearSections();
        shift_ = 0.0f;
        fade_ = 1.0f;
        wet_ = mix_;
        wetStep_ = 0.0f;
        bypassed_ = false;
    }
    const float left = shiftTarget_ - shift_;
    shift_ = std::abs(left) < 1e-3f ? shiftTarget_ : shift_ + shiftGlide_ * left;
    const float mixLeft = mixTarget_ - mix_;
    mix_ = std::abs(mixLeft) < 1e-5f ? mixTarget_ : mix_ + mixGlide_ * mixLeft;
    fade_ = shift_ == 0.0f && shiftTarget_ == 0.0f ? std::max(0.0f, fade_ - fadeStep_) : std::min(1.0f, fade_ + fadeStep_);

    const float goal = mix_ * fade_;
    if (goal == 0.0f && wetStep_ == 0.0f && wet_ <= 1e-6f) {
        bypassed_ = true;
        wet_ = 0.0f;
        return;
    }
    wetStep_ = goal == wet_ ? 0.0f : (goal - wet_) / static_cast<float>(tickSamples_);
    if (std::abs(goal - wet_) < 1e-6f) {
        wet_ = goal;
        wetStep_ = 0.0f;
    }
    updateSections();
}

// ---- analysis ----

void LiveFormant::decimate() noexcept {
    // Two decimated samples per tick, factor_ input samples apart. The window at inputAt_ is the
    // oldest sample first.
    const int size = static_cast<int>(input_.size() / 2), taps = static_cast<int>(taps_.size());
    const float* oldest = input_.data() + inputAt_;
    const int length = static_cast<int>(history_.size() / 2);
    for (int j = 1; j <= 2; ++j) {
        const float v = flushTiny(dot(oldest + (size - taps - (2 - j) * factor_), taps_.data(), taps));
        history_[static_cast<std::size_t>(historyAt_)] = v;
        history_[static_cast<std::size_t>(historyAt_ + length)] = v;
        if (++historyAt_ == length) historyAt_ = 0;
    }
}

void LiveFormant::analyse(int tick) noexcept {
    if (tick == 0) windowFrame();
    else if (tick < kLpcTick) correlate(2 * (tick - 1));
    else if (tick == kLpcTick) solveLpc();
    else if (tick == kLpcTick + 1) envelope();
    else if (tick == kLpcTick + 2) findPeaks();
    else if (tick == kFitTick || tick == kFitTick + kFitSpacing) fitBells();
    else if (tick == kFitTick + kFitSpacing + 1) track();
}

void LiveFormant::correlate(int lag) noexcept {
    const int length = static_cast<int>(window_.size());
    for (int k = lag; k < lag + 2 && k <= kOrder; ++k)
        corr_[static_cast<std::size_t>(k)] = frameLive_ ? static_cast<double>(dot(frame_.data(), frame_.data() + k, length)) : 0.0;
}

void LiveFormant::windowFrame() noexcept {
    const std::size_t length = window_.size();
    const float* x = history_.data() + historyAt_; // length + 1 samples, oldest first
    float peak = 0.0f;
    for (std::size_t i = 0; i < length; ++i) {
        const float d = x[i + 1] - kEmphasis * x[i];
        frame_[i] = d * window_[i];
        peak = std::max(peak, std::abs(frame_[i]));
    }
    frameLive_ = peak > kSilence;
    if (!frameLive_) return;
    const float scale = 1.0f / peak;
    for (std::size_t i = 0; i < length; ++i) frame_[i] *= scale;
}

void LiveFormant::solveLpc() noexcept {
    if (!frameLive_) return;
    std::array<double, kOrder + 1> r{}, a{}, next{};
    for (std::size_t k = 0; k < r.size(); ++k) r[k] = corr_[k] * lagWindow_[k];
    a[0] = 1.0;
    double error = r[0];
    for (std::size_t m = 1; m <= kOrder; ++m) {
        double acc = r[m];
        for (std::size_t i = 1; i < m; ++i) acc += a[i] * r[m - i];
        const double k = -acc / error;
        next = a;
        for (std::size_t i = 1; i < m; ++i) next[i] = a[i] + k * a[m - i];
        next[m] = k;
        a = next;
        error *= 1.0 - k * k;
    }
    // Speech-like and noise envelopes predict by up to about 21 dB; a few spectral lines (a sine, the
    // tail of a kick) by 30 dB and more. Lines are not formants: moving bells fitted to them would
    // only change their level.
    const float predictionDb = 3.01029996f * fastmath::log2(static_cast<float>(r[0] / error));
    formantLike_ = std::clamp((kTonalDb - predictionDb) / kTonalFadeDb, 0.0f, 1.0f);
    for (std::size_t k = 0; k <= kOrder; ++k) {
        double sum = 0.0;
        for (std::size_t i = 0; i + k <= kOrder; ++i) sum += a[i] * a[i + k];
        polyCorr_[k] = static_cast<float>(k == 0 ? sum : 2.0 * sum);
    }
}

void LiveFormant::envelope() noexcept {
    if (!frameLive_) return;
    std::array<float, kGrid> p;
    p.fill(polyCorr_[0]);
    for (std::size_t k = 1; k <= kOrder; ++k) {
        const float* c = cosines_.data() + (k - 1) * kGrid;
        const float w = polyCorr_[k];
        for (std::size_t j = 0; j < kGrid; ++j) p[j] += w * c[j];
    }
    for (float& v : p) v = std::max(v, 1e-6f);
    fastmath::log2(p.data(), level_.data(), kGrid);
    for (float& v : level_) v *= -3.01029996f;
}

void LiveFormant::findPeaks() noexcept {
    peakCount_ = 0;
    if (!frameLive_) return;
    const int reach = static_cast<int>(1.1f / gridStep_) + 1;
    for (int j = 1; j + 1 < kGrid; ++j) {
        const auto at = [this](int i) { return level_[static_cast<std::size_t>(i)]; };
        if (!(at(j) > at(j - 1) && at(j) >= at(j + 1))) continue;
        int lo = j, hi = j;
        while (lo > 0 && j - lo < reach && at(lo - 1) <= at(lo)) --lo;
        while (hi + 1 < kGrid && hi - j < reach && at(hi + 1) <= at(hi)) ++hi;
        const float slope = (at(hi) - at(lo)) / static_cast<float>(hi - lo);
        const auto above = [&](int i) { return at(i) - at(lo) - slope * static_cast<float>(i - lo); };
        const float a = at(j - 1), b = at(j), c = at(j + 1);
        const float d = 0.5f * (a - c) / std::min(a - 2.0f * b + c, -1e-6f);
        const float gain = above(j) - 0.25f * (a - c) * d;
        if (gain < 1.0f) continue;
        // Width between the half-gain points: 1 / Q of the bell.
        float left = static_cast<float>(lo), right = static_cast<float>(hi);
        for (int i = j; i > lo; --i)
            if (above(i - 1) < 0.5f * gain) {
                left = static_cast<float>(i) - (above(i) - 0.5f * gain) / std::max(above(i) - above(i - 1), 1e-6f);
                break;
            }
        for (int i = j; i < hi; ++i)
            if (above(i + 1) < 0.5f * gain) {
                right = static_cast<float>(i) + (above(i) - 0.5f * gain) / std::max(above(i) - above(i + 1), 1e-6f);
                break;
            }
        std::size_t slot = static_cast<std::size_t>(peakCount_);
        if (peakCount_ < kMaxPeaks) {
            ++peakCount_;
        } else {
            slot = 0;
            for (std::size_t i = 1; i < kMaxPeaks; ++i)
                if (peaks_[i].gain < peaks_[slot].gain) slot = i;
            if (peaks_[slot].gain >= gain) continue;
        }
        Bell& p = peaks_[slot];
        p.pitch = gridStart_ + gridStep_ * (static_cast<float>(j) + d);
        p.gain = std::min(gain, kMaxGainDb);
        const float octaves = std::max(gridStep_ * (right - left), 0.02f);
        // u - 1/u = 1/Q at the edges: 1/Q = 2 sinh(ln2 octaves / 2)
        const float half = fastmath::exp2(0.5f * octaves);
        p.logQ = std::clamp(-fastmath::log2(half - 1.0f / half), kMinLogQ, kMaxLogQ);
    }
}

void LiveFormant::fitBells() noexcept {
    // One damped Gauss-Newton step of level = c0 + c1 x + sum of bells over the grid. In dB and with
    // d = (u - 1/u)^2, u = f / f0, a bell is 10 log10((d + p) / (d + q)), p = A^2 / Q^2, q = 1 / (A^2 Q^2).
    if (!frameLive_ || peakCount_ == 0) return;
    constexpr float kDb = 4.34294482f, kLn2 = 0.693147181f;
    const std::size_t bells = static_cast<std::size_t>(peakCount_), unknowns = 2 + 3 * bells;
    std::array<std::array<float, kGrid>, 2 + 3 * kMaxPeaks> column;
    std::array<float, kGrid> rest = level_, up, down, num, den, ratio;
    for (std::size_t j = 0; j < kGrid; ++j) {
        column[0][j] = 1.0f;
        column[1][j] = static_cast<float>(j) * (2.0f / (kGrid - 1)) - 1.0f;
    }
    for (std::size_t b = 0; b < bells; ++b) {
        const Bell& bell = peaks_[b];
        const float a2 = fastmath::exp2(bell.gain * (3.32192809f / 20.0f)), q2 = fastmath::exp2(-2.0f * bell.logQ);
        const float p = a2 * q2, q = q2 / a2;
        for (std::size_t j = 0; j < kGrid; ++j) up[j] = gridStart_ + gridStep_ * static_cast<float>(j) - bell.pitch;
        fastmath::exp2(up.data(), up.data(), kGrid);
        for (std::size_t j = 0; j < kGrid; ++j) {
            down[j] = 1.0f / up[j];
            const float e = up[j] - down[j], d = e * e;
            num[j] = 1.0f / (d + p);
            den[j] = 1.0f / (d + q);
            ratio[j] = (d + p) * den[j];
            const float slope = -2.0f * kLn2 * e * (up[j] + down[j]);
            column[2 + 3 * b][j] = kDb * (num[j] - den[j]) * slope;
            column[3 + 3 * b][j] = 0.5f * (p * num[j] + q * den[j]);
            column[4 + 3 * b][j] = -2.0f * kLn2 * kDb * (p * num[j] - q * den[j]);
        }
        fastmath::log2(ratio.data(), ratio.data(), kGrid);
        for (std::size_t j = 0; j < kGrid; ++j) rest[j] -= 3.01029996f * ratio[j];
    }
    // Normal equations with damping (in units of one grid point's weight), LDL^T in place.
    std::array<std::array<double, 2 + 3 * kMaxPeaks>, 2 + 3 * kMaxPeaks> m;
    std::array<double, 2 + 3 * kMaxPeaks> x;
    for (std::size_t r = 0; r < unknowns; ++r) {
        for (std::size_t c = 0; c <= r; ++c) m[r][c] = static_cast<double>(dot(column[r].data(), column[c].data(), kGrid));
        x[r] = static_cast<double>(dot(column[r].data(), rest.data(), kGrid));
        m[r][r] += r < 2 ? 1e-3 : (r % 3 == 2 ? kDampPitch : r % 3 == 0 ? kPriorGain : kPriorQ);
        if (r >= 2 && r % 3 == 0) x[r] += kPriorGain * static_cast<double>(kTypicalGain - peaks_[r / 3 - 1].gain);
        if (r >= 2 && r % 3 == 1) x[r] += kPriorQ * static_cast<double>(kTypicalLogQ - peaks_[r / 3 - 1].logQ);
    }
    for (std::size_t c = 0; c < unknowns; ++c) {
        for (std::size_t k = 0; k < c; ++k) m[c][c] -= m[c][k] * m[c][k] * m[k][k];
        for (std::size_t r = c + 1; r < unknowns; ++r) {
            for (std::size_t k = 0; k < c; ++k) m[r][c] -= m[r][k] * m[c][k] * m[k][k];
            m[r][c] /= m[c][c];
        }
    }
    for (std::size_t r = 0; r < unknowns; ++r)
        for (std::size_t k = 0; k < r; ++k) x[r] -= m[r][k] * x[k];
    for (std::size_t r = unknowns; r-- > 0;) {
        x[r] /= m[r][r];
        for (std::size_t k = r + 1; k < unknowns; ++k) x[r] -= m[k][r] * x[k];
    }
    for (std::size_t b = 0; b < bells; ++b) {
        Bell& bell = peaks_[b];
        bell.pitch += std::clamp(static_cast<float>(x[2 + 3 * b]), -0.1f, 0.1f);
        bell.gain = std::clamp(bell.gain + std::clamp(static_cast<float>(x[3 + 3 * b]), -6.0f, 6.0f), 0.0f, kMaxGainDb);
        bell.logQ = std::clamp(bell.logQ + std::clamp(static_cast<float>(x[4 + 3 * b]), -0.7f, 0.7f), kMinLogQ, kMaxLogQ);
    }
}

void LiveFormant::track() noexcept {
    std::array<bool, kMaxPeaks> taken{};
    for (Track& t : tracks_) {
        t.now = t.goal;
        t.matched = false;
    }
    // A peak near the fundamental of a kick is its fundamental, not a formant: fade it out smoothly.
    const std::size_t count = frameLive_ ? static_cast<std::size_t>(peakCount_) : 0;
    for (std::size_t p = 0; p < count; ++p) {
        peaks_[p].gain *= formantLike_ * std::clamp((peaks_[p].pitch - kFadeInPitch) / kFadeInOctaves, 0.0f, 1.0f);
        taken[p] = peaks_[p].gain < kDropGainDb;
    }
    // Nearest pairs first.
    for (int round = 0; round < kMaxFormants; ++round) {
        float best = kMatchOctaves;
        Track* hit = nullptr;
        std::size_t with = 0;
        for (Track& t : tracks_) {
            if (!t.used || t.matched) continue;
            for (std::size_t p = 0; p < count; ++p) {
                const float d = std::abs(peaks_[p].pitch - t.goal.pitch);
                if (!taken[p] && d < best) {
                    best = d;
                    hit = &t;
                    with = p;
                }
            }
        }
        if (hit == nullptr) break;
        hit->matched = true;
        taken[with] = true;
        const Bell& p = peaks_[with];
        hit->goal.pitch += 0.35f * (p.pitch - hit->goal.pitch);
        hit->goal.gain += 0.35f * (p.gain - hit->goal.gain);
        hit->goal.logQ += 0.35f * (p.logQ - hit->goal.logQ);
    }
    for (Track& t : tracks_) {
        if (t.matched) continue;
        t.goal.gain *= kFadeOut;
        if (t.goal.gain < 0.25f) {
            t.goal.gain = 0.0f;
            t.used = false;
        }
    }
    // A second track on the same peak would stack its bells on the first.
    for (std::size_t p = 0; p < count; ++p)
        for (const Track& t : tracks_)
            if (t.used && std::abs(peaks_[p].pitch - t.goal.pitch) < kApartOctaves) taken[p] = true;
    for (int round = 0; round < kMaxFormants; ++round) {
        std::size_t strongest = kMaxPeaks;
        for (std::size_t p = 0; p < count; ++p)
            if (!taken[p] && peaks_[p].gain >= kMinGainDb && (strongest == kMaxPeaks || peaks_[p].gain > peaks_[strongest].gain))
                strongest = p;
        if (strongest == kMaxPeaks) break;
        Track* slot = nullptr;
        for (Track& t : tracks_)
            if (!t.used && t.now.gain == 0.0f) slot = &t;
        if (slot == nullptr) break;
        taken[strongest] = true;
        slot->used = slot->matched = true;
        slot->now = peaks_[strongest];
        slot->now.gain = 0.0f;
        slot->goal = peaks_[strongest];
        slot->goal.gain *= 0.5f;
    }
    constexpr float kPerTick = 1.0f / static_cast<float>(kTicksPerHop);
    for (Track& t : tracks_) {
        t.step.pitch = (t.goal.pitch - t.now.pitch) * kPerTick;
        t.step.gain = (t.goal.gain - t.now.gain) * kPerTick;
        t.step.logQ = (t.goal.logQ - t.now.logQ) * kPerTick;
    }
}

} // namespace km::dsp
