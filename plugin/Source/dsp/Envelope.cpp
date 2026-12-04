#include "dsp/Envelope.h"

#include <algorithm>
#include <cmath>

namespace km::dsp {

namespace {
constexpr double kMaxCurve = 10.0; // curvature k at |tension| = 1

inline double curvature(float tension) noexcept {
    return -kMaxCurve * static_cast<double>(std::clamp(tension, -1.0f, 1.0f));
}
} // namespace

double Envelope::shape(double x, float tension) noexcept {
    x = std::clamp(x, 0.0, 1.0);
    const double k = curvature(tension);
    if (std::abs(k) < 1e-6) return x;
    return std::expm1(k * x) / std::expm1(k);
}

void Envelope::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    reset();
}

void Envelope::reset() noexcept {
    segIndex_ = count_;
    current_ = start_;
    remaining_ = 0;
}

void Envelope::setSegments(const EnvSegment* segs, std::size_t count) noexcept {
    count_ = std::min(count, kMaxSegments);
    for (std::size_t i = 0; i < count_; ++i) segs_[i] = segs[i];
}

void Envelope::noteOn() noexcept {
    current_ = start_;
    segIndex_ = 0;
    beginSegment();
}

std::size_t Envelope::segmentLength(std::size_t i) const noexcept {
    return static_cast<std::size_t>(std::llround(std::max(0.0, segs_[i].seconds) * sampleRate_));
}

std::size_t Envelope::samplesToFinish() const noexcept {
    if (segIndex_ >= count_) return 0;
    std::size_t n = remaining_;
    for (std::size_t i = segIndex_ + 1; i < count_; ++i) n += segmentLength(i);
    return n;
}

void Envelope::beginSegment() noexcept {
    while (segIndex_ < count_) {
        const EnvSegment& s = segs_[segIndex_];
        const std::size_t len = segmentLength(segIndex_);
        if (len == 0) {
            current_ = s.target;
            ++segIndex_;
            continue;
        }
        remaining_ = len;
        const double from = current_;
        const double to = s.target;
        const double k = curvature(s.tension);
        if (std::abs(k) < 1e-6) {
            linear_ = true;
            step_ = (to - from) / static_cast<double>(len);
        } else {
            // value(x) = from + (to - from) * (e^{kx} - 1) / (e^k - 1), x = i / len
            //          = a + b * g,  g = e^{kx},  g_{i+1} = g_i * e^{k/len}
            linear_ = false;
            const double denom = std::expm1(k);
            b_ = (to - from) / denom;
            a_ = from - b_;
            g_ = 1.0;
            r_ = std::exp(k / static_cast<double>(len));
        }
        return;
    }
}

void Envelope::process(float* out, std::size_t n) noexcept {
    std::size_t i = 0;
    while (i < n) {
        if (segIndex_ >= count_) {
            const auto v = static_cast<float>(current_);
            for (; i < n; ++i) out[i] = v;
            return;
        }
        const std::size_t todo = std::min(n - i, remaining_);
        if (linear_) {
            for (std::size_t j = 0; j < todo; ++j) {
                out[i + j] = static_cast<float>(current_);
                current_ += step_;
            }
        } else {
            for (std::size_t j = 0; j < todo; ++j) {
                current_ = a_ + b_ * g_;
                out[i + j] = static_cast<float>(current_);
                g_ *= r_;
            }
        }
        i += todo;
        remaining_ -= todo;
        if (remaining_ == 0) {
            current_ = segs_[segIndex_].target; // land exactly on the breakpoint
            ++segIndex_;
            beginSegment();
        }
    }
}

} // namespace km::dsp
