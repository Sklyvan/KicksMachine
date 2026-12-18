// Short-term loudness meter and normaliser (P1-DSP-020), see Loudness.h and DECISIONS D-252.
#include "dsp/Loudness.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace km::dsp {

namespace {
inline double finiteOrZero(float v) noexcept { return std::isfinite(v) ? static_cast<double>(v) : 0.0; }
} // namespace

// ---------------------------------------------------------------------------------------------
// LoudnessMeter
// ---------------------------------------------------------------------------------------------

void LoudnessMeter::prepare(double rate, int) {
    // NaN, infinite or non-positive rates fall back to 48 kHz; others are clamped to 8 .. 768 kHz.
    const double sampleRate = (rate > 0.0 && std::isfinite(rate)) ? std::clamp(rate, 8000.0, 768000.0) : 48000.0;
    const double pi = std::numbers::pi;
    { // pyloudnorm "high_shelf": G 4 dB, Q 1/sqrt 2, 1500 Hz (RBJ cookbook)
        const double A = std::pow(10.0, 4.0 / 40.0), w0 = 2.0 * pi * 1500.0 / sampleRate, Q = 1.0 / std::numbers::sqrt2;
        const double alpha = std::sin(w0) / (2.0 * Q), c = std::cos(w0), sA = 2.0 * std::sqrt(A) * alpha;
        const double b0 = A * ((A + 1) + (A - 1) * c + sA), b1 = -2 * A * ((A - 1) + (A + 1) * c),
                     b2 = A * ((A + 1) + (A - 1) * c - sA);
        const double a0 = (A + 1) - (A - 1) * c + sA, a1 = 2 * ((A - 1) - (A + 1) * c), a2 = (A + 1) - (A - 1) * c - sA;
        filt_[0] = {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
    }
    { // pyloudnorm "high_pass": Q 0.5, 38 Hz
        const double w0 = 2.0 * pi * 38.0 / sampleRate, Q = 0.5, alpha = std::sin(w0) / (2.0 * Q), c = std::cos(w0);
        const double b0 = (1 + c) / 2, b1 = -(1 + c), b2 = (1 + c) / 2;
        const double a0 = 1 + alpha, a1 = -2 * c, a2 = 1 - alpha;
        filt_[1] = {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
    }
    // kicklab: win = round(3 s), hop = round(0.1 s), and the signal is zero padded to int(0.4 s) + 1
    // samples before the K-weighting (so a short render keeps the filters' ringing up to 0.4 s).
    hop_ = static_cast<std::uint64_t>(std::max<long long>(1, std::llround(0.1 * sampleRate)));
    win_ = static_cast<std::uint64_t>(std::llround(3.0 * sampleRate));
    blocks_ = std::clamp<std::size_t>(static_cast<std::size_t>(win_ / hop_), 1, kMaxBlocks);
    minLen_ = static_cast<std::uint64_t>(0.4 * sampleRate) + 1;
    reset();
}

void LoudnessMeter::reset() noexcept {
    st_ = State{};
    channels_ = 0;
}

void LoudnessMeter::closeHop(State& s, std::size_t blocks) noexcept KM_REALTIME {
    s.ring[s.ringPos] = s.acc;
    s.ringPos = (s.ringPos + 1) % kMaxBlocks;
    double sum = 0.0; // the window ending with this hop: it and the blocks - 1 before it
    for (std::size_t k = 0; k < blocks; ++k) sum += s.ring[(s.ringPos + kMaxBlocks - 1 - k) % kMaxBlocks];
    s.best = std::max(s.best, sum);
    s.acc = 0.0;
    s.accFill = 0;
}

template <int Channels>
void LoudnessMeter::feed(State& s, const std::array<Biquad, 2>& f, std::uint64_t hop, std::size_t blocks,
                         const double* x) noexcept KM_REALTIME {
    double power = 0.0;
    for (int ch = 0; ch < Channels; ++ch) {
        double v = x[ch];
        for (std::size_t k = 0; k < 2; ++k) {
            double* z = s.z.data() + 4 * ch + 2 * k;
            const Biquad& b = f[k];
            const double y = b.b0 * v + z[0];
            z[0] = b.b1 * v - b.a1 * y + z[1];
            z[1] = b.b2 * v - b.a2 * y;
            v = y;
        }
        power += v * v;
    }
    s.acc += power;
    ++s.total;
    if (++s.accFill == hop) closeHop(s, blocks);
}

void LoudnessMeter::process(const float* data, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    if (channels_ == 0) channels_ = 1;
    for (std::size_t i = 0; i < n; ++i) {
        const double x = finiteOrZero(data[i]);
        feed<1>(st_, filt_, hop_, blocks_, &x);
    }
}

void LoudnessMeter::processStereo(const float* left, const float* right, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    if (channels_ == 0) channels_ = 2;
    for (std::size_t i = 0; i < n; ++i) {
        const double x[2] = {finiteOrZero(left[i]), finiteOrZero(right[i])};
        feed<2>(st_, filt_, hop_, blocks_, x);
    }
}

double LoudnessMeter::shortTermMaxLufs() const noexcept KM_REALTIME {
    if (st_.total == 0) return kFloorLufs;
    const ScopedNoDenormals noDenormals;
    State s = st_; // finish on a copy: the meter can keep measuring afterwards
    const double zeros[2] = {0.0, 0.0};
    for (std::uint64_t i = s.total; i < minLen_; ++i) {
        if (channels_ == 2) feed<2>(s, filt_, hop_, blocks_, zeros);
        else feed<1>(s, filt_, hop_, blocks_, zeros);
    }
    if (s.accFill > 0) { // the window that ends with the partial last hop
        double sum = s.acc;
        for (std::size_t k = 0; k + 1 < blocks_; ++k) sum += s.ring[(s.ringPos + kMaxBlocks - 1 - k) % kMaxBlocks];
        s.best = std::max(s.best, sum);
    }
    const double meanSquare = s.best / static_cast<double>(win_);
    const double db = std::max(10.0 * std::log10(std::max(meanSquare, 1e-30)), kFloorLufs);
    return std::max(-0.691 + db, kFloorLufs);
}

// ---------------------------------------------------------------------------------------------
// LoudnessNormaliser
// ---------------------------------------------------------------------------------------------

void LoudnessNormaliser::prepare(double sampleRate, int maxBlock) {
    meter_.prepare(sampleRate, maxBlock);
    reset();
}

void LoudnessNormaliser::reset() noexcept {
    meter_.reset();
    valid_ = false;
}

void LoudnessNormaliser::setTargetLufs(double lufs) noexcept {
    if (std::isnan(lufs)) return;
    target_ = std::clamp(lufs, kMinTargetLufs, kMaxTargetLufs);
    valid_ = false;
}

void LoudnessNormaliser::analyse(const float* data, std::size_t n) noexcept KM_REALTIME {
    meter_.process(data, n);
    valid_ = false;
}

void LoudnessNormaliser::analyseStereo(const float* left, const float* right, std::size_t n) noexcept KM_REALTIME {
    meter_.processStereo(left, right, n);
    valid_ = false;
}

void LoudnessNormaliser::refresh() const noexcept KM_REALTIME {
    if (valid_) return;
    measured_ = meter_.shortTermMaxLufs();
    gainDb_ = gainDbFor(measured_, target_);
    gainLin_ = gainDb_ == 0.0 ? 1.0 : std::pow(10.0, gainDb_ / 20.0);
    valid_ = true;
}

double LoudnessNormaliser::measuredLufs() const noexcept KM_REALTIME {
    refresh();
    return measured_;
}

double LoudnessNormaliser::gainDb() const noexcept KM_REALTIME {
    refresh();
    return gainDb_;
}

double LoudnessNormaliser::gainDbFor(double measuredLufs, double targetLufs) noexcept {
    if (std::isnan(measuredLufs) || std::isnan(targetLufs)) return 0.0;
    if (measuredLufs <= kSilenceFloorLufs) return 0.0; // silence, a tick or hiss: never boosted
    const double target = std::clamp(targetLufs, kMinTargetLufs, kMaxTargetLufs);
    return std::max(target - measuredLufs, kMaxCutDb);
}

void LoudnessNormaliser::process(float* data, std::size_t n) noexcept KM_REALTIME {
    refresh(); // once per analysis: the gain is cached with the measurement
    if (gainDb_ == 0.0) return; // unity: bit-identical
    const double lin = gainLin_;
    for (std::size_t i = 0; i < n; ++i) data[i] = static_cast<float>(static_cast<double>(data[i]) * lin);
}

} // namespace km::dsp
