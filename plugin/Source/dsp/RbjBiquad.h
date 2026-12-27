#pragma once
// RBJ biquad coefficients (R. Bristow-Johnson, "Cookbook formulae for audio EQ biquad filter
// coefficients"): the one place the cookbook formulas live (D-245). Used by StaticEq (P1-DSP-009)
// and the static bells of ParametricEq (P3-DSP-003).
//
// Each type is the prewarped bilinear transform (prewarped at w0) of an analog prototype in the
// normalised variable s (w0 = 1), A = 10^(gainDb / 40), Q the analog Q:
//   Peak       (s^2 + s A/Q + 1) / (s^2 + s / (A Q) + 1)
//   LowShelf   A (s^2 + s sqrt(A)/Q + A) / (A s^2 + s sqrt(A)/Q + 1)
//   HighShelf  A (A s^2 + s sqrt(A)/Q + 1) / (s^2 + s sqrt(A)/Q + A)
//   LowCut     s^2 / (s^2 + s/Q + 1)        (high pass, 12 dB per octave, gain ignored)
//   HighCut    1 / (s^2 + s/Q + 1)          (low pass, 12 dB per octave, gain ignored)
//   Notch      (s^2 + 1) / (s^2 + s/Q + 1)  (zero at the centre, gain ignored)
//   BandPass   (s/Q) / (s^2 + s/Q + 1)      (0 dB at the centre, gain ignored)

#include <cmath>
#include <numbers>

namespace km::dsp {

enum class RbjType { Peak, LowShelf, HighShelf, LowCut, HighCut, Notch, BandPass };

/// Biquad coefficients normalised by a0: y = b0 x + s1; s1' = b1 x - a1 y + s2; s2' = b2 x - a2 y.
struct RbjCoefs {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

/// Pure, double precision, allocation-free. Does NOT clamp or check its arguments: callers sanitise
/// (frequency in (0, fs/2), q > 0, finite gain); the result for illegal arguments is unspecified.
/// The peak keeps the exact operation order ParametricEq used before D-245 (bit-identical bells).
inline RbjCoefs rbjCoefs(RbjType type, double sampleRate, double freqHz, double gainDb, double q) noexcept {
    const double w0 = 2.0 * std::numbers::pi * freqHz / sampleRate;
    const double sn = std::sin(w0);
    const double cw = std::cos(w0);
    const double alpha = sn / (2.0 * q);
    RbjCoefs c;
    switch (type) {
    case RbjType::Peak: {
        const double A = std::exp(gainDb * (std::numbers::ln10 / 40.0));
        const double a0 = 1.0 + alpha / A;
        c.b0 = (1.0 + alpha * A) / a0;
        c.b1 = -2.0 * cw / a0;
        c.b2 = (1.0 - alpha * A) / a0;
        c.a1 = c.b1;
        c.a2 = (1.0 - alpha / A) / a0;
        return c;
    }
    case RbjType::LowShelf:
    case RbjType::HighShelf: {
        const double A = std::exp(gainDb * (std::numbers::ln10 / 40.0));
        const double ap = A + 1.0, am = A - 1.0;
        const double k = 2.0 * std::sqrt(A) * alpha;
        // The high shelf is the low shelf with cos(w0) negated and b1, a1 negated (z -> -z).
        const double sgn = type == RbjType::LowShelf ? 1.0 : -1.0;
        const double c1 = sgn * cw;
        const double a0 = ap + am * c1 + k;
        c.b0 = A * (ap - am * c1 + k) / a0;
        c.b1 = sgn * 2.0 * A * (am - ap * c1) / a0;
        c.b2 = A * (ap - am * c1 - k) / a0;
        c.a1 = -sgn * 2.0 * (am + ap * c1) / a0;
        c.a2 = (ap + am * c1 - k) / a0;
        return c;
    }
    case RbjType::LowCut:
    case RbjType::HighCut: {
        const double a0 = 1.0 + alpha;
        // (1 -+ cos w0) / 2 written as sin^2 and cos^2 of w0 / 2: no cancellation at low w0.
        const double h = 0.5 * w0;
        const double n = type == RbjType::HighCut ? std::sin(h) : std::cos(h);
        const double b = n * n / a0;
        c.b0 = b;
        c.b1 = type == RbjType::HighCut ? 2.0 * b : -2.0 * b;
        c.b2 = b;
        c.a1 = -2.0 * cw / a0;
        c.a2 = (1.0 - alpha) / a0;
        return c;
    }
    case RbjType::Notch: {
        const double a0 = 1.0 + alpha;
        c.b0 = 1.0 / a0;
        c.b1 = -2.0 * cw / a0;
        c.b2 = c.b0;
        c.a1 = c.b1;
        c.a2 = (1.0 - alpha) / a0;
        return c;
    }
    case RbjType::BandPass: {
        const double a0 = 1.0 + alpha;
        c.b0 = alpha / a0;
        c.b1 = 0.0;
        c.b2 = -c.b0;
        c.a1 = -2.0 * cw / a0;
        c.a2 = (1.0 - alpha) / a0;
        return c;
    }
    }
    return c;
}

} // namespace km::dsp
