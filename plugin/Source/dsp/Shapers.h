#pragma once
// Memoryless shapers with first-order antiderivative anti-aliasing (ADAA1), BRIEF 6.2.
// Only for stages OUTSIDE feedback loops. Shapers inside feedback get oversampling only.
//
// ADAA1: y[n] = (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1]); when |dx| is below a relative epsilon
// the function is evaluated at the midpoint instead (ill-conditioning rule). The antiderivative
// difference is computed in double to avoid cancellation. ADAA1 adds a half-sample delay.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace km::dsp {

namespace shape {

struct HardClip {
    static double f(double x) noexcept { return std::clamp(x, -1.0, 1.0); }
    static double F(double x) noexcept {
        const double a = std::abs(x);
        return a <= 1.0 ? 0.5 * x * x : a - 0.5;
    }
};

struct Tanh {
    static double f(double x) noexcept { return std::tanh(x); }
    /// log(cosh(x)), stable for large |x|.
    static double F(double x) noexcept {
        const double a = std::abs(x);
        return a + std::log1p(std::exp(-2.0 * a)) - std::numbers::ln2;
    }
};

/// Cubic soft clip: 1.5x - 0.5x^3 on [-1, 1], saturates at +-1.
struct Cubic {
    static double f(double x) noexcept {
        if (x >= 1.0) return 1.0;
        if (x <= -1.0) return -1.0;
        return 1.5 * x - 0.5 * x * x * x;
    }
    static double F(double x) noexcept {
        const double a = std::abs(x);
        if (a >= 1.0) return a - 0.375; // continuity at |x| = 1: 0.75 - 0.125 = 0.625 = 1 - 0.375
        const double x2 = x * x;
        return 0.75 * x2 - 0.125 * x2 * x2;
    }
};

/// Sine fold: sin(x). Antiderivative -cos(x).
struct SineFold {
    static double f(double x) noexcept { return std::sin(x); }
    static double F(double x) noexcept { return -std::cos(x); }
};

} // namespace shape

/// Relative epsilon for the ADAA ill-conditioning fallback.
inline constexpr double kAdaaRelEps = 1.0e-5;

template <typename Fn>
class Adaa1 {
public:
    void reset() noexcept {
        x1_ = 0.0;
        F1_ = Fn::F(0.0);
    }

    double tick(double x) noexcept {
        const double dx = x - x1_;
        const double F0 = Fn::F(x);
        double y;
        if (std::abs(dx) > kAdaaRelEps * std::max(1.0, std::max(std::abs(x), std::abs(x1_)))) {
            y = (F0 - F1_) / dx;
        } else {
            y = Fn::f(0.5 * (x + x1_));
        }
        x1_ = x;
        F1_ = F0;
        return y;
    }

    /// In-place block processing with pre-gain (drive) and post-gain.
    void process(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f) noexcept {
        for (std::size_t i = 0; i < n; ++i) {
            data[i] = static_cast<float>(tick(static_cast<double>(data[i]) * drive) * outGain);
        }
    }

private:
    double x1_ = 0.0;
    double F1_ = 0.0;
};

/// Naive (non anti-aliased) shaper, used as a reference in tests and inside oversampled feedback paths.
template <typename Fn>
inline void processNaive(float* data, std::size_t n, float drive = 1.0f, float outGain = 1.0f) noexcept {
    for (std::size_t i = 0; i < n; ++i) {
        data[i] = static_cast<float>(Fn::f(static_cast<double>(data[i]) * drive) * outGain);
    }
}

} // namespace km::dsp
