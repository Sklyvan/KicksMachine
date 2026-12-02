// FdnReverb and FdnCore (feature P3-DSP-014). DECISIONS D-070 to D-072.
#include "dsp/FdnReverb.h"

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

void FdnCore::prepare(double rate) {
    rate_ = rate;
    int maxLen = 0;
    for (std::size_t i = 0; i < kLines; ++i) {
        // Nearest prime to the nominal length that no other line uses (searched outwards).
        const int target = static_cast<int>(std::lround(kLineMs[i] * 1e-3 * rate));
        int m = target;
        for (int k = 0;; ++k) {
            const int c = (k % 2 == 0) ? target + k / 2 : target - (k + 1) / 2;
            const bool used = std::find(len_.begin(), len_.begin() + static_cast<std::ptrdiff_t>(i), c) !=
                              len_.begin() + static_cast<std::ptrdiff_t>(i);
            if (isPrime(c) && !used) {
                m = c;
                break;
            }
        }
        len_[i] = m;
        maxLen = std::max(maxLen, m);
    }
    const auto maxDepth = static_cast<std::size_t>(std::ceil(kMaxModDepthMs * 1e-3 * rate));
    std::size_t size = 1;
    while (size < static_cast<std::size_t>(maxLen) + maxDepth + 4) size <<= 1;
    ring_.assign(size, simd::FdnFrame{});
    st_.ring = ring_.data();
    st_.mask = size - 1;
    for (std::size_t i = 0; i < kLines; ++i) {
        st_.delay[i] = static_cast<float>(len_[i]);
        st_.inGain[i] = static_cast<float>(kInSign[i] * kInvSqrt8);
        st_.outGain[i] = static_cast<float>(kOutSign[i] * kInvSqrt8);
    }
    updateDamping();
    setModulation(depthMs_, rateHz_);
    reset();
}

void FdnCore::reset() noexcept {
    std::fill(ring_.begin(), ring_.end(), simd::FdnFrame{});
    st_.pos = 0;
    st_.tick = 0;
    for (std::size_t i = 0; i < kLines; ++i) {
        const double ph = 2.0 * std::numbers::pi * std::fmod(0.381966 * static_cast<double>(i), 1.0);
        st_.lfoCos[i] = static_cast<float>(std::cos(ph));
        st_.lfoSin[i] = static_cast<float>(std::sin(ph));
        st_.z[i] = 0.0f;
        st_.ap[i] = 0.0f;
    }
}

void FdnCore::setDecay(float t60Seconds) noexcept {
    const float t = std::clamp(t60Seconds, kMinDecay, kMaxDecay);
    if (t == t60_) return;
    t60_ = t;
    updateDamping();
}

void FdnCore::setHfDamping(float ratio) noexcept {
    const float r = std::clamp(ratio, kMinHfRatio, 1.0f);
    if (r == hfRatio_) return;
    hfRatio_ = r;
    updateDamping();
}

void FdnCore::setDampingFrequency(float hz) noexcept {
    const float f = std::clamp(hz, 500.0f, 16000.0f);
    if (f == dampingHz_) return;
    dampingHz_ = f;
    updateDamping();
}

void FdnCore::updateDamping() noexcept {
    // Jot absorption filter per line: gain 10^(-3 m / (T60 fs)) at DC with the LF T60 and at high
    // frequencies with the HF T60 (a first-order shelf, transition at dampingHz_).
    for (std::size_t i = 0; i < kLines; ++i) {
        const double m = len_[i];
        const double gDc = std::pow(10.0, -3.0 * m / (static_cast<double>(t60_) * rate_));
        const double gHf = std::pow(10.0, -3.0 * m / (static_cast<double>(t60_) * hfRatio_ * rate_));
        const ShelfCoefs c = dampingShelf(gDc, gHf, dampingHz_, rate_);
        st_.b0[i] = static_cast<float>(c.b0);
        st_.b1[i] = static_cast<float>(c.b1);
        st_.a1[i] = static_cast<float>(c.a1);
    }
}

void FdnCore::setModulation(float depthMs, float rateHz) noexcept {
    depthMs_ = std::clamp(depthMs, 0.0f, kMaxModDepthMs);
    rateHz_ = std::clamp(rateHz, 0.0f, kMaxModRateHz);
    for (std::size_t i = 0; i < kLines; ++i) {
        st_.depth[i] = static_cast<float>(depthMs_ * 1e-3 * rate_);
        const double w = 2.0 * std::numbers::pi * rateHz_ * kRateFactor[i] / rate_;
        st_.rotCos[i] = static_cast<float>(std::cos(w));
        st_.rotSin[i] = static_cast<float>(std::sin(w));
    }
}

void FdnCore::setLoopShape(LoopShape s, float drive) noexcept {
    st_.shape = s;
    st_.drive = std::max(drive, 1.0f);
    st_.invDrive = 1.0f / st_.drive;
}

double FdnCore::designT60(double hz) const noexcept {
    double rate = 0.0; // mean decay in dB per second
    for (std::size_t i = 0; i < kLines; ++i) {
        const ShelfCoefs c{st_.b0[i], st_.b1[i], st_.a1[i]};
        const double mag = c.magnitude(hz, rate_);
        rate += -20.0 * std::log10(mag) * rate_ / len_[i];
    }
    rate /= kLines;
    return 60.0 / rate;
}

void FdnReverb::prepare(double sampleRate, int maxBlock) {
    maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
    wet_.assign(maxBlock_, 0.0f);
    pre_.prepare(sampleRate, kMaxPreDelayMs);
    core_.prepare(sampleRate);
    reset();
}

void FdnReverb::reset() noexcept {
    pre_.reset();
    core_.reset();
    mix_.snap(mix_.target());
}

void FdnReverb::setMix(float wet) noexcept { mix_.setTarget(std::clamp(wet, 0.0f, 1.0f)); }

void FdnReverb::process(float* data, std::size_t n) noexcept {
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
