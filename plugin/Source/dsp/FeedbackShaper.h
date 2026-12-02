#pragma once
// FeedbackShaper: the only way to put a nonlinearity inside a feedback loop (BRIEF 6.2, skill
// adaa-and-oversampling-rules, feature P3-DSP-015). Used by: DistortedReverb (FDN loop).
//
// ADAA must never run inside feedback: it adds memory (a half to one sample of delay and a
// frequency-dependent gain), which changes the loop response and can make it unstable. ADAA needs
// the previous input, so every ADAA shaper is stateful; loop shapes are stateless structs with a
// static apply() written once for float and for xsimd batches (same operations in the same order,
// so every SIMD path is bit-identical to the scalar one). Feedback loops get oversampling only.
//
// FeedbackShaper<S> refuses any S that is not such a loop shape at compile time (static_assert),
// checked by tests/unit/test_distorted_reverb.cpp and the compile-fail tests in tests/compile_fail.
//
// Each loop shape is passive: |apply(x)| <= |x| and slope <= 1, so with drive d the loop shaper
// apply(d x) / d never raises the loop gain above the linear loop's. That makes the loop stable
// for every drive: energy can only be removed.

#include <algorithm>
#include <concepts>
#include <cstdint>
#include <type_traits>

namespace km::dsp {

enum class LoopShape : std::uint8_t { Linear = 0, Tanh = 1, HardClip = 2 };

namespace loopshape {

/// min(max(x, lo), hi) for float and for xsimd batches (found by ADL); same result either way.
template <class T>
inline T clampv(T x, T lo, T hi) noexcept {
    if constexpr (std::is_same_v<T, float>) {
        return std::min(std::max(x, lo), hi);
    } else {
        return min(max(x, lo), hi);
    }
}

struct Linear {
    template <class T>
    static T apply(T x) noexcept {
        return x;
    }
};

/// tanh: Pade [7/6] on x clamped to [-4, 4] (error below 1.5e-5 there, |f(4)| = 0.99933).
/// Monotonic, odd, |f(x)| <= |x|; flat beyond +-4 (slope of tanh there is 0.0013).
struct Tanh {
    template <class T>
    static T apply(T x) noexcept {
        const T c = clampv(x, T(-4.0f), T(4.0f));
        const T c2 = c * c;
        const T num = c * (T(135135.0f) + c2 * (T(17325.0f) + c2 * (T(378.0f) + c2)));
        const T den = T(135135.0f) + c2 * (T(62370.0f) + c2 * (T(3150.0f) + c2 * T(28.0f)));
        return num / den;
    }
};

struct HardClip {
    template <class T>
    static T apply(T x) noexcept {
        return clampv(x, T(-1.0f), T(1.0f));
    }
};

} // namespace loopshape

/// True for shapes allowed inside a feedback loop: stateless, with a static float apply().
template <class S>
inline constexpr bool kFeedbackSafe = std::is_empty_v<S> && requires(float x) {
    { S::apply(x) } -> std::same_as<float>;
};

/// Drive d in front, 1 / d behind: passive for every d >= 1 (see the file comment).
template <class S>
struct FeedbackShaper {
    static_assert(std::is_empty_v<S>,
                  "ADAA must not run inside a feedback loop (BRIEF 6.2): feedback shapers are stateless; use oversampling only");
    static_assert(kFeedbackSafe<S>,
                  "ADAA must not run inside a feedback loop (BRIEF 6.2): use a km::dsp::loopshape shape with a static apply()");

    template <class T>
    static T process(T x, T drive, T invDrive) noexcept {
        return S::apply(x * drive) * invDrive;
    }
};

} // namespace km::dsp
