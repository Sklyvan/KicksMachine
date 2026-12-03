#pragma once
// Building blocks for the dynamics and bus blocks (features P3-DSP-018, P3-DSP-019). DECISIONS
// D-100, D-101, D-104. Used by: MultibandDynamics, TransientShaper, StereoWidener,
// MonoBelowCrossover.
//
// TptSvf: Simper's trapezoidal (zero-delay-feedback) state-variable filter. Stable under
// per-sample coefficient changes, so the crossover frequencies can be ramped.
//
// ThreeBandSplit: Linkwitz-Riley 4th-order (two cascaded Butterworth SVFs) crossovers at f1 and
// f2. low = LR4 low-pass at f1, then the 2nd-order allpass at f2; mid and high = LR4 split of the
// f1 high-pass at f2. LR4 low + high equals the Butterworth-Q allpass at the same frequency
// (LP^2 + HP^2 = (s^4 + w^4) / D^2 = AP), so low + mid + high = AP_f2(AP_f1(x)): flat magnitude.
// The bilinear map keeps the identity exact, up to rounding.
//
// PowerDetector: mean power through two one-poles (2 ms each), level in dB. Smoothing the power
// (not a peak) keeps the steady-state ripple of a sine 80 dB down even at 20 kHz, so a gain that
// follows it adds no audible (or aliasing) sidebands (D-101).
//
// SideHighpass: 8th-order elliptic high-pass whose stopband (>= 80 dB) ends at the crossover and
// whose passband (+0.1 dB ripple) starts at 1.5 x the crossover (SideHighpassCoeffs.h). Double
// precision sections: the poles sit very close to z = 1 at low crossovers and high rates.

#include "dsp/Denormals.h"
#include "dsp/FastMath.h"
#include "dsp/SideHighpassCoeffs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace km::dsp {

/// 2 sqrt 2 / 2: the Butterworth damping k = 1 / Q with Q = 1 / sqrt 2.
inline constexpr float kButterworthK = 1.41421356f;

/// Prewarped TPT integrator gain for a cutoff at `hz`, kept below 0.49 fs.
inline float tptGain(double hz, double sampleRate) noexcept {
    return static_cast<float>(std::tan(std::numbers::pi * std::min(hz, 0.49 * sampleRate) / sampleRate));
}

class TptSvf {
public:
    struct Out {
        float lp, bp, hp;
    };

    void setGain(float g, float k = kButterworthK) noexcept {
        k_ = k;
        a1_ = 1.0f / (1.0f + g * (g + k));
        a2_ = g * a1_;
        a3_ = g * a2_;
    }
    void reset() noexcept { ic1_ = ic2_ = 0.0f; }

    Out tick(float x) noexcept {
        const float v3 = x - ic2_;
        const float v1 = a1_ * ic1_ + a2_ * v3;
        const float v2 = ic2_ + a2_ * ic1_ + a3_ * v3;
        // Dead zone (D-078): a silent input leaves exact zeros, never subnormals.
        ic1_ = flushTiny(2.0f * v1 - ic1_);
        ic2_ = flushTiny(2.0f * v2 - ic2_);
        return {v2, v1, x - k_ * v1 - v2};
    }
    /// Allpass output for the same tick: x - 2 k bp.
    float allpass(float x) noexcept {
        const Out o = tick(x);
        return x - 2.0f * k_ * o.bp;
    }

private:
    float k_ = kButterworthK, a1_ = 1.0f, a2_ = 0.0f, a3_ = 0.0f;
    float ic1_ = 0.0f, ic2_ = 0.0f;
};

/// One channel of the three-band LR4 split (see the file comment).
class ThreeBandSplit {
public:
    void setGains(float g1, float g2) noexcept {
        a1_.setGain(g1);
        lo1_.setGain(g1);
        hi1_.setGain(g1);
        a2_.setGain(g2);
        lo2_.setGain(g2);
        hi2_.setGain(g2);
        ap2_.setGain(g2);
    }
    void reset() noexcept {
        for (TptSvf* f : {&a1_, &lo1_, &hi1_, &a2_, &lo2_, &hi2_, &ap2_}) f->reset();
    }
    /// band[0] low, band[1] mid, band[2] high; their sum is an allpass of x.
    void tick(float x, float* band) noexcept {
        const TptSvf::Out s1 = a1_.tick(x);
        const float low = lo1_.tick(s1.lp).lp;
        const float rest = hi1_.tick(s1.hp).hp;
        const TptSvf::Out s2 = a2_.tick(rest);
        band[0] = ap2_.allpass(low);
        band[1] = lo2_.tick(s2.lp).lp;
        band[2] = hi2_.tick(s2.hp).hp;
    }

private:
    TptSvf a1_, lo1_, hi1_, a2_, lo2_, hi2_, ap2_;
};

/// Mean-power detector with two one-poles; level in dB (D-101).
class PowerDetector {
public:
    static constexpr double kTimeMs = 2.0;
    /// Levels below this read as this (silence), so dB gains stay finite.
    static constexpr float kFloorDb = -120.0f;

    void prepare(double sampleRate) noexcept {
        c_ = static_cast<float>(1.0 - std::exp(-1.0 / (kTimeMs * 1e-3 * sampleRate)));
        reset();
    }
    void reset() noexcept { p1_ = p2_ = 0.0f; }
    /// Feeds one power sample (x^2, or the mean over channels); returns the level in dB.
    float tick(float power) noexcept {
        p1_ = flushTiny(p1_ + c_ * (power - p1_));
        p2_ = flushTiny(p2_ + c_ * (p1_ - p2_));
        // 10 log10(p) = 10 log10(2) log2(p).
        return std::max(3.01029996f * fastmath::log2(p2_), kFloorDb);
    }

private:
    float c_ = 1.0f, p1_ = 0.0f, p2_ = 0.0f;
};

/// One-pole time constant coefficient for `ms` at `sampleRate` (1 for ms <= 0: no smoothing).
inline float onePoleCoef(double ms, double sampleRate) noexcept {
    return ms > 0.0 ? static_cast<float>(1.0 - std::exp(-1.0 / (ms * 1e-3 * sampleRate))) : 1.0f;
}

/// dB to linear gain (fast path; exactly 1 at 0 dB).
inline float dbToGain(float db) noexcept { return fastmath::exp2(db * 0.166096405f); }

/// Elliptic side high-pass (see the file comment): stopband >= 80 dB below the crossover,
/// passband from 1.5 x the crossover, gain 1 at Nyquist.
class SideHighpass {
public:
    static constexpr int kSections = static_cast<int>(sidehp::kSections.size());

    void design(double crossoverHz, double sampleRate) noexcept {
        const double ws = std::tan(std::numbers::pi * std::min(crossoverHz, 0.3 * sampleRate) / sampleRate);
        const double wp = sidehp::kTransition * ws;
        for (std::size_t i = 0; i < sidehp::kSections.size(); ++i) {
            const auto& s = sidehp::kSections[i];
            const double p2 = s.re * s.re + s.im * s.im;
            // H(s) = (|p|^2 s^2 + |p|^2 wp^2 / wz^2) / (|p|^2 s^2 - 2 re wp s + wp^2), bilinear
            // s = (1 - 1/z) / (1 + 1/z): gain 1 at Nyquist (s -> infinity).
            const double a2 = p2, a0 = p2 * wp * wp / (s.wz * s.wz);
            const double c2 = p2, c1 = -2.0 * s.re * wp, c0 = wp * wp;
            const double d0 = c2 + c1 + c0;
            Biquad& q = sec_[i];
            q.b0 = (a2 + a0) / d0;
            q.b1 = 2.0 * (a0 - a2) / d0;
            q.b2 = (a2 + a0) / d0;
            q.a1 = 2.0 * (c0 - c2) / d0;
            q.a2 = (c2 - c1 + c0) / d0;
        }
    }
    void reset() noexcept {
        for (Biquad& q : sec_) q.z1 = q.z2 = 0.0;
    }
    float tick(float x) noexcept {
        double v = x;
        for (Biquad& q : sec_) {
            const double y = q.b0 * v + q.z1;
            q.z1 = flushTinyD(q.b1 * v - q.a1 * y + q.z2);
            q.z2 = flushTinyD(q.b2 * v - q.a2 * y);
            v = y;
        }
        return static_cast<float>(v);
    }

private:
    static double flushTinyD(double v) noexcept { return (v < 1e-30 && v > -1e-30) ? 0.0 : v; }
    struct Biquad {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    };
    std::array<Biquad, sidehp::kSections.size()> sec_{};
};

} // namespace km::dsp
