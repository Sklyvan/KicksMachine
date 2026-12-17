#pragma once
// STUB (P1-DSP-009, tests-first commit): declares the API of docs/contracts/P1-DSP-009.md so the
// acceptance tests compile. rbjCoefs() returns the identity filter. The dsp-engineer replaces this
// whole file with the RBJ Audio EQ Cookbook maths; the signature and the types stay.

namespace km::dsp {

enum class RbjType { Peak, LowShelf, HighShelf, LowCut, HighCut };

/// Biquad coefficients normalised by a0: y = b0 x + s1; s1' = b1 x - a1 y + s2; s2' = b2 x - a2 y.
struct RbjCoefs {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

/// STUB: identity. Contract: pure, double precision, no clamping (callers sanitise), no allocation.
inline RbjCoefs rbjCoefs(RbjType /*type*/, double /*sampleRate*/, double /*freqHz*/, double /*gainDb*/,
                         double /*q*/) noexcept {
    return {};
}

} // namespace km::dsp
