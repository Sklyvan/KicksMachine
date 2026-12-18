#include "dsp/AllpassDisperser.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>

namespace km::dsp {

namespace {

/// Pole angle theta that puts the group-delay peak of the pole pair r e^(+-j theta) exactly at w0
/// (DECISIONS D-052). The group delay of the section is g(w - theta) + g(w + theta) with
/// g(p) = (1 - r^2) / (1 - 2 r cos p + r^2); its derivative at w0 vanishes when
/// h(theta) = sin(w0 - theta) / D(w0 - theta)^2 + sin(w0 + theta) / D(w0 + theta)^2 = 0.
/// Plain bilinear designs (RBJ) use theta from w0 directly and land up to 35% low at Q 0.7.
double solvePoleAngle(double w0, double r) noexcept {
    auto den = [r](double p) { return 1.0 - 2.0 * r * std::cos(p) + r * r; };
    auto h = [&](double th) {
        const double dm = den(w0 - th), dp = den(w0 + th);
        return std::sin(w0 - th) / (dm * dm) + std::sin(w0 + th) / (dp * dp);
    };
    const double eps = 1e-4 * (1.0 - r) + 1e-12;
    double th = w0;
    for (int it = 0; it < 16; ++it) {
        const double d = (h(th + eps) - h(th - eps)) / (2.0 * eps);
        if (!(std::abs(d) > 0.0)) break;
        const double step = h(th) / d;
        th = std::clamp(th - step, 1e-9, std::numbers::pi - 1e-9);
        if (std::abs(step) < 1e-13 * th) break;
    }
    if (!std::isfinite(th) || th < 0.5 * w0 || th > std::min(2.0 * w0, std::numbers::pi)) return w0;
    return th;
}

} // namespace

void AllpassDisperser::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sr_ = sampleRate;
    if (!pathSet_) path_ = simd::best();
    reset();
}

void AllpassDisperser::reset() noexcept {
    applySettings();
    std::fill(std::begin(c_.ic1), std::end(c_.ic1), 0.0);
    std::fill(std::begin(c_.ic2), std::end(c_.ic2), 0.0);
}

void AllpassDisperser::setStages(int stages) noexcept { pendingStages_ = std::clamp(stages, 0, kMaxStages); }

// Non-finite values are ignored (D-058).
void AllpassDisperser::setFrequency(float hz) noexcept {
    if (std::isfinite(hz)) pendingFreq_ = hz;
}

void AllpassDisperser::setPinch(float q) noexcept {
    if (std::isfinite(q)) pendingPinch_ = std::clamp(q, kMinPinch, kMaxPinch);
}

float AllpassDisperser::pinchForSpread(float spread) noexcept {
    // Power law through (kMinSpread, kMaxPinch) and (kMaxSpread, kMinPinch): pinch = kMaxPinch *
    // (spread / kMinSpread)^-e, e = ln(kMaxPinch / kMinPinch) / ln(kMaxSpread / kMinSpread)
    // (0.8164), so spread 1 (the registry default) gives pinch 4.58.
    if (!std::isfinite(spread)) spread = 1.0f; // the registry default
    const double e = std::log(static_cast<double>(kMaxPinch) / kMinPinch) / std::log(static_cast<double>(kMaxSpread) / kMinSpread);
    const double s = std::clamp(static_cast<double>(spread), static_cast<double>(kMinSpread), static_cast<double>(kMaxSpread));
    const double q = static_cast<double>(kMaxPinch) * std::pow(s / kMinSpread, -e);
    return std::clamp(static_cast<float>(q), kMinPinch, kMaxPinch);
}

void AllpassDisperser::setSpread(float spread) noexcept {
    if (std::isfinite(spread)) setPinch(pinchForSpread(spread));
}

void AllpassDisperser::setSimdPath(simd::Path p) noexcept {
    path_ = simd::resolve(p);
    pathSet_ = true;
}

void AllpassDisperser::applySettings() noexcept {
    stages_ = pendingStages_;
    const double f = std::clamp(static_cast<double>(pendingFreq_), 10.0, 0.45 * sr_);
    const double w0 = 2.0 * std::numbers::pi * f / sr_;
    const double alpha = std::sin(w0) / (2.0 * static_cast<double>(pendingPinch_));
    radius_ = std::sqrt((1.0 - alpha) / (1.0 + alpha));
    theta_ = solvePoleAngle(w0, radius_);

    // Map the digital pole pair onto a TPT SVF (bilinear): with a1 = -2 r cos(theta), a2 = r^2,
    // g^2 = (1 + a1 + a2) / (1 - a1 + a2) and g k = 2 (1 - a2) / (1 - a1 + a2). Written with
    // 1 - cos(theta) = 2 sin^2(theta / 2) to stay accurate for poles close to z = 1.
    const double r = radius_;
    const double s2 = 4.0 * r * std::sin(0.5 * theta_) * std::sin(0.5 * theta_);
    const double pPlus = (1.0 - r) * (1.0 - r) + s2;  // 1 + a1 + a2
    const double pMinus = (1.0 + r) * (1.0 + r) - s2; // 1 - a1 + a2
    const double g = std::sqrt(pPlus / pMinus);
    const double k = 2.0 * (1.0 - r * r) / (pMinus * g);
    const double a1 = 1.0 / (1.0 + g * (g + k));

    // Exactly allpass for the coefficients actually used (DECISIONS D-175). Whatever a1, a2 and
    // a3 are, the section's band-pass v1 has the numerator a2 (1 - z^-2) over the denominator
    // D(z) = 1 - (2 a1 - 2 a3) z^-1 + det z^-2, det = (2 a1 - 1)(1 - 2 a3) + 4 a2^2, so
    // y = x - k2 v1 is allpass exactly when k2 a2 = 1 - det. Rounding a1, a2, a3 and 2 k to
    // float separately broke that (at 20 Hz and pinch 30, g k is about 1e-4 and the rounding of
    // a1 alone moved the implied damping by 1e-3 relative: 0.18 dB over 32 stages). The cascade
    // now runs in double, and k2 still comes from the a1, a2, a3 it uses.
    const double ca1 = a1, ca2 = g * a1, ca3 = g * g * a1;
    const double det = (2.0 * ca1 - 1.0) * (1.0 - 2.0 * ca3) + 4.0 * ca2 * ca2;
    const double ck2 = ca2 > 0.0 ? (1.0 - det) / ca2 : 2.0 * k;

    const auto n = static_cast<std::size_t>(stages_);
    c_.active = n;
    c_.padded = simd::padToGroup(n);
    for (std::size_t s = 0; s < simd::AllpassCascade::kMaxSections; ++s) {
        if (s < n) {
            c_.a1[s] = ca1;
            c_.a2[s] = ca2;
            c_.a3[s] = ca3;
            c_.k2[s] = ck2;
        } else {
            c_.a1[s] = c_.a2[s] = c_.a3[s] = c_.k2[s] = 0.0; // identity padding
            c_.ic1[s] = c_.ic2[s] = 0.0;
        }
    }
}

void AllpassDisperser::process(float* data, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
    if (stages_ == 0) return;
    simd::processCascade(path_, c_, data, n);
}

} // namespace km::dsp
