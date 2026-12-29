// FdnReverb and FdnCore (feature P3-DSP-014). DECISIONS D-070 to D-072.
#include "dsp/FdnReverb.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>

namespace km::dsp {

namespace {

bool isPrime(int m) noexcept {
    if (m < 2) return false;
    for (int d = 2; d * d <= m; ++d)
        if (m % d == 0) return false;
    return true;
}

// Input and output signs: neither is a row of the Sylvester Hadamard matrix, so one pass through
// the matrix already spreads an impulse over all 8 lines.
constexpr float kInSign[8] = {1, -1, 1, 1, -1, 1, -1, -1};
constexpr float kOutSign[8] = {1, 1, -1, 1, -1, -1, 1, -1};
// LFO rate factors and start phases (fractions of a turn): unrelated, so the lines never move together.
constexpr double kRateFactor[8] = {0.83, 1.00, 1.17, 0.91, 1.09, 0.77, 1.23, 0.95};
constexpr double kInvSqrt8 = 0.35355339059327373;

} // namespace

namespace {

/// The prime of a line is at most this far from its nominal length (gaps between primes below 150000 are
/// at most 72, and at most 8 lines compete for one).
constexpr std::size_t kPrimeReach = 64;

} // namespace

std::size_t FdnCore::framesFor(double rate, double maxSize) noexcept {
    const auto longest = static_cast<std::size_t>(std::lround(kLineMs[kLines - 1] * maxSize * 1e-3 * rate));
    const auto maxDepth = static_cast<std::size_t>(std::ceil(kMaxModDepthMs * 1e-3 * rate));
    std::size_t size = 1;
    while (size < longest + kPrimeReach + maxDepth + 4) size <<= 1;
    return size;
}

void FdnCore::prepare(double rate, double maxSize, std::span<simd::FdnFrame> shared) {
    rate_ = rate;
    rampSamples_ = static_cast<std::uint32_t>(std::max(1L, std::lround(kRampSeconds * rate)));
    maxSize_ = static_cast<float>(maxSize);
    size_ = sizeTarget_ = std::clamp(sizeTarget_, kMinSize, maxSize_);
    const std::size_t frames = framesFor(rate, maxSize);
    shared_ = shared.size() >= frames ? shared.first(frames) : std::span<simd::FdnFrame>{};
    if (shared_.empty()) ring_.assign(frames, simd::FdnFrame{});
    else std::vector<simd::FdnFrame>{}.swap(ring_);
    st_.mask = frames - 1;
    for (std::size_t i = 0; i < kLines; ++i) {
        st_.inGain[i] = static_cast<float>(kInSign[i] * kInvSqrt8);
        st_.outGain[i] = static_cast<float>(kOutSign[i] * kInvSqrt8);
    }
    layOutLines();
    setModulation(depthMs_, rateHz_);
    reset();
}

void FdnCore::layOutLines() noexcept {
    for (std::size_t i = 0; i < kLines; ++i) {
        // Nearest prime to the nominal length that no other line uses (searched outwards).
        const int target = static_cast<int>(std::lround(kLineMs[i] * static_cast<double>(size_) * 1e-3 * rate_));
        int m = target;
        for (int k = 0;; ++k) {
            const int c = (k % 2 == 0) ? target + k / 2 : target - (k + 1) / 2;
            const auto taken = len_.begin() + static_cast<std::ptrdiff_t>(i);
            if (isPrime(c) && std::find(len_.begin(), taken, c) == taken) {
                m = c;
                break;
            }
        }
        len_[i] = m;
        st_.delay[i] = static_cast<float>(m);
    }
    updateDamping();
}

void FdnCore::setSize(float factor) noexcept {
    if (std::isfinite(factor)) sizeTarget_ = std::clamp(factor, kMinSize, maxSize_); // D-058
}

void FdnCore::reset() noexcept {
    if (size_ != sizeTarget_) {
        size_ = sizeTarget_;
        layOutLines();
    }
    // Only what the lines can read before they write it again: the end of the ring, behind frame 0.
    if (simd::FdnFrame* const r = ring()) {
        const std::size_t frames = st_.mask + 1;
        const auto depth = static_cast<std::size_t>(std::ceil(kMaxModDepthMs * 1e-3 * rate_));
        const std::size_t reach = std::min(frames, static_cast<std::size_t>(*std::max_element(len_.begin(), len_.end())) + depth + 4);
        std::fill(r + (frames - reach), r + frames, simd::FdnFrame{});
    }
    st_.pos = 0;
    st_.tick = 0;
    for (std::size_t i = 0; i < kLines; ++i) {
        const double ph = 2.0 * std::numbers::pi * std::fmod(0.381966 * static_cast<double>(i), 1.0);
        st_.lfoCos[i] = static_cast<float>(std::cos(ph));
        st_.lfoSin[i] = static_cast<float>(std::sin(ph));
        st_.z[i] = 0.0f;
        st_.ap[i] = 0.0f;
        // Parameters land on their targets (note-on, prepare): no ramp from stale values.
        st_.b0[i] = st_.b0Target[i];
        st_.b1[i] = st_.b1Target[i];
        st_.a1[i] = st_.a1Target[i];
        st_.depth[i] = st_.depthTarget[i];
        st_.b0Step[i] = st_.b1Step[i] = st_.a1Step[i] = st_.depthStep[i] = 0.0f;
    }
    st_.drive = st_.driveTarget;
    st_.invDrive = 1.0f / st_.driveTarget;
    st_.driveStep = 0.0f;
    st_.shape = st_.prevShape = shapeTarget_;
    st_.prevWeight = st_.prevWeightStep = 0.0f;
    st_.rampLeft = 0;
}

void FdnCore::startRamp() noexcept {
    // A shape change starts a crossfade unless one is running; then it waits for that one (process).
    if (st_.prevWeight <= 0.0f && shapeTarget_ != st_.shape) {
        st_.prevShape = st_.shape;
        st_.shape = shapeTarget_;
        st_.prevWeight = 1.0f;
    }
    const float inv = 1.0f / static_cast<float>(rampSamples_);
    for (std::size_t i = 0; i < kLines; ++i) {
        st_.b0Step[i] = (st_.b0Target[i] - st_.b0[i]) * inv;
        st_.b1Step[i] = (st_.b1Target[i] - st_.b1[i]) * inv;
        st_.a1Step[i] = (st_.a1Target[i] - st_.a1[i]) * inv;
        st_.depthStep[i] = (st_.depthTarget[i] - st_.depth[i]) * inv;
    }
    st_.driveStep = (st_.driveTarget - st_.drive) * inv;
    st_.prevWeightStep = -st_.prevWeight * inv;
    st_.rampLeft = rampSamples_;
}

void FdnCore::process(const float* in, float* out, std::size_t n) noexcept KM_REALTIME {
    if (ring() == nullptr) { // before prepare(): silence, not a null ring
        std::fill(out, out + n, 0.0f);
        return;
    }
    while (n > 0) {
        const std::size_t k = st_.rampLeft > 0 ? std::min<std::size_t>(n, st_.rampLeft) : n;
        simd::processFdn(path_, st_, ring(), in, out, k);
        in += k;
        out += k;
        n -= k;
        // A shape asked for during a crossfade starts on the sample where that crossfade ends.
        if (st_.rampLeft == 0 && st_.shape != shapeTarget_) startRamp();
    }
}

void FdnCore::setDecay(float t60Seconds) noexcept {
    if (!std::isfinite(t60Seconds)) return; // D-058: a non-finite parameter keeps the previous value
    const float t = std::clamp(t60Seconds, kMinDecay * kMinSize, kMaxDecay);
    if (t == t60_) return;
    t60_ = t;
    updateDamping();
}

void FdnCore::setHfDamping(float ratio) noexcept {
    if (!std::isfinite(ratio)) return; // D-058: a non-finite parameter keeps the previous value
    const float r = std::clamp(ratio, kMinHfRatio, 1.0f);
    if (r == hfRatio_) return;
    hfRatio_ = r;
    updateDamping();
}

void FdnCore::setDampingFrequency(float hz) noexcept {
    if (!std::isfinite(hz)) return; // D-058: a non-finite parameter keeps the previous value
    const float f = std::clamp(hz, 500.0f, 16000.0f);
    if (f == dampingHz_) return;
    dampingHz_ = f;
    updateDamping();
}

void FdnCore::updateDamping() noexcept {
    // Jot absorption filter per line: gain 10^(-3 m / (T60 fs)) at DC with the LF T60 and at high
    // frequencies with the HF T60 (a first-order shelf, transition at dampingHz_).
    const auto t60 = static_cast<double>(decay());
    for (std::size_t i = 0; i < kLines; ++i) {
        const double m = len_[i];
        const double gDc = std::pow(10.0, -3.0 * m / (t60 * rate_));
        const double gHf = std::pow(10.0, -3.0 * m / (t60 * hfRatio_ * rate_));
        const ShelfCoefs c = dampingShelf(gDc, gHf, dampingHz_, rate_);
        st_.b0Target[i] = static_cast<float>(c.b0);
        st_.b1Target[i] = static_cast<float>(c.b1);
        st_.a1Target[i] = static_cast<float>(c.a1);
    }
    startRamp();
}

void FdnCore::setModulation(float depthMs, float rateHz) noexcept {
    if (!std::isfinite(depthMs) || !std::isfinite(rateHz)) return; // D-058
    depthMs_ = std::clamp(depthMs, 0.0f, kMaxModDepthMs);
    rateHz_ = std::clamp(rateHz, 0.0f, kMaxModRateHz);
    const auto depth = static_cast<float>(depthMs_ * 1e-3 * rate_);
    const bool depthChanged = depth != st_.depthTarget[0];
    for (std::size_t i = 0; i < kLines; ++i) {
        st_.depthTarget[i] = depth;
        const double w = 2.0 * std::numbers::pi * rateHz_ * kRateFactor[i] / rate_;
        st_.rotCos[i] = static_cast<float>(std::cos(w));
        st_.rotSin[i] = static_cast<float>(std::sin(w));
    }
    if (depthChanged) startRamp();
}

void FdnCore::setLoopShape(LoopShape s, float drive) noexcept {
    if (!std::isfinite(drive)) return; // D-058: a non-finite parameter keeps the previous value
    const float d = std::max(drive, 1.0f);
    if (d == st_.driveTarget && s == shapeTarget_) return;
    st_.driveTarget = d;
    shapeTarget_ = s;
    startRamp();
}

double FdnCore::designT60(double hz) const noexcept {
    double rate = 0.0; // mean decay in dB per second
    for (std::size_t i = 0; i < kLines; ++i) {
        const ShelfCoefs c{st_.b0Target[i], st_.b1Target[i], st_.a1Target[i]};
        const double mag = c.magnitude(hz, rate_);
        rate += -20.0 * std::log10(mag) * rate_ / len_[i];
    }
    rate /= kLines;
    return 60.0 / rate;
}

void FdnReverb::prepare(double sampleRate, int maxBlock, double maxSize, std::span<simd::FdnFrame> shared) {
    maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
    wet_.assign(maxBlock_, 0.0f);
    pre_.prepare(sampleRate, kMaxPreDelayMs);
    core_.prepare(sampleRate, maxSize, shared);
    reset();
}

void FdnReverb::reset() noexcept {
    pre_.reset();
    core_.reset();
    mix_.snap(mix_.target());
}

void FdnReverb::setMix(float wet) noexcept {
    if (std::isfinite(wet)) mix_.setTarget(std::clamp(wet, 0.0f, 1.0f)); // D-058, D-230
}

void FdnReverb::process(float* data, std::size_t n) noexcept KM_REALTIME {
    // FTZ/DAZ for the whole call (D-078); the flushes inside the loop stay as the second defence.
    const ScopedNoDenormals noDenormals;
    while (n > 0) {
        const std::size_t m = std::min(n, maxBlock_);
        float* wet = wet_.data();
        pre_.process(data, wet, m);
        core_.process(wet, wet, m);
        for (std::size_t i = 0; i < m; ++i) {
            const float k = mix_.next();
            data[i] = (1.0f - k) * data[i] + k * wet[i];
        }
        data += m;
        n -= m;
    }
}

} // namespace km::dsp
