#include "dsp/ParametricEq.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace km::dsp {

namespace {
constexpr double kMinQ = 0.1, kMaxQ = 40.0, kMaxGainDb = 36.0, kMinHz = 10.0;

double clampQ(double q) noexcept { return q >= kMinQ ? (q <= kMaxQ ? q : kMaxQ) : kMinQ; } // NaN -> min
double clampGain(double g) noexcept {
    return g >= -kMaxGainDb ? (g <= kMaxGainDb ? g : kMaxGainDb) : (g < 0.0 ? -kMaxGainDb : 0.0);
}
/// 10^(dB/40), the RBJ "A".
double ampFromDb(double gainDb) noexcept { return std::exp(gainDb * (std::numbers::ln10 / 40.0)); }

bool sameSettings(const BellSettings& a, const BellSettings& b) noexcept {
    return a.enabled == b.enabled && a.automated == b.automated && a.freqHz == b.freqHz && a.gainDb == b.gainDb &&
           a.q == b.q;
}
} // namespace

void ParametricEq::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    for (Bell& b : bells_) b.valid = false; // recompute for the new rate on the next setBell/process
    for (std::size_t i = 0; i < kMaxBells; ++i) setBell(i, bells_[i].settings);
    reset();
}

void ParametricEq::reset() noexcept {
    for (Bell& b : bells_) {
        b.s1 = 0.0;
        b.s2 = 0.0;
    }
}

double ParametricEq::clampFreq(double hz) const noexcept {
    const double hi = 0.49 * sampleRate_;
    return hz >= kMinHz ? (hz <= hi ? hz : hi) : kMinHz; // NaN -> min
}

ParametricEq::Svf ParametricEq::svfCoefs(double hz, double gainDb, double q) const noexcept {
    const double A = ampFromDb(clampGain(gainDb));
    const double g = std::tan(std::numbers::pi * clampFreq(hz) / sampleRate_);
    const double k = 1.0 / (clampQ(q) * A);
    Svf c;
    c.a1 = 1.0 / (1.0 + g * (g + k));
    c.a2 = g * c.a1;
    c.a3 = g * c.a2;
    c.m1 = k * (A * A - 1.0);
    return c;
}

ParametricEq::Biquad ParametricEq::rbjCoefs(double hz, double gainDb, double q) const noexcept {
    // Audio EQ Cookbook (R. Bristow-Johnson) peaking EQ.
    const double A = ampFromDb(clampGain(gainDb));
    const double w0 = 2.0 * std::numbers::pi * clampFreq(hz) / sampleRate_;
    const double alpha = std::sin(w0) / (2.0 * clampQ(q));
    const double cw = std::cos(w0);
    const double a0 = 1.0 + alpha / A;
    Biquad c;
    c.b0 = (1.0 + alpha * A) / a0;
    c.b1 = -2.0 * cw / a0;
    c.b2 = (1.0 - alpha * A) / a0;
    c.a1 = c.b1;
    c.a2 = (1.0 - alpha / A) / a0;
    return c;
}

void ParametricEq::setBell(std::size_t index, const BellSettings& s) noexcept {
    if (index >= kMaxBells) return;
    Bell& b = bells_[index];
    if (b.valid && sameSettings(b.settings, s)) return;
    // The two forms keep different states, and a bypassed bell's state is stale: start clean.
    const bool enabling = s.enabled && !(b.valid && b.settings.enabled);
    if (b.settings.automated != s.automated || enabling) {
        b.s1 = 0.0;
        b.s2 = 0.0;
    }
    b.settings = s;
    b.valid = true;
    if (!s.enabled) return;
    if (s.automated) b.svf = svfCoefs(s.freqHz, s.gainDb, s.q);
    else b.bq = rbjCoefs(s.freqHz, s.gainDb, s.q);
    ++updates_;
}

void ParametricEq::setModulation(std::size_t index, const float* freqHz, const float* gainDb, const float* q) noexcept {
    if (index >= kMaxBells) return;
    Bell& b = bells_[index];
    b.modFreq = freqHz;
    b.modGain = gainDb;
    b.modQ = q;
}

void ParametricEq::process(float* data, std::size_t n) noexcept KM_REALTIME {
    const ScopedNoDenormals noDenormals;
    for (Bell& b : bells_) {
        if (b.settings.enabled) {
            if (!b.settings.automated) processStatic(b, data, n);
            else if (b.modFreq || b.modGain || b.modQ) processSvfModulated(b, data, n);
            else processSvf(b, b.svf, data, n);
        }
        b.modFreq = b.modGain = b.modQ = nullptr; // modulation applies to one call only
    }
}

void ParametricEq::processStatic(Bell& b, float* data, std::size_t n) noexcept KM_REALTIME {
    const Biquad c = b.bq;
    double s1 = b.s1, s2 = b.s2;
    for (std::size_t i = 0; i < n; ++i) {
        const double x = data[i];
        const double y = c.b0 * x + s1;
        s1 = c.b1 * x - c.a1 * y + s2;
        s2 = c.b2 * x - c.a2 * y;
        data[i] = static_cast<float>(y);
    }
    b.s1 = s1;
    b.s2 = s2;
}

void ParametricEq::processSvf(Bell& b, const Svf& c, float* data, std::size_t n) noexcept KM_REALTIME {
    double ic1 = b.s1, ic2 = b.s2;
    for (std::size_t i = 0; i < n; ++i) {
        const double v0 = data[i];
        const double v3 = v0 - ic2;
        const double v1 = c.a1 * ic1 + c.a2 * v3;
        const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        data[i] = static_cast<float>(v0 + c.m1 * v1);
    }
    b.s1 = ic1;
    b.s2 = ic2;
}

void ParametricEq::processSvfModulated(Bell& b, float* data, std::size_t n) noexcept KM_REALTIME {
    const BellSettings& s = b.settings;
    double ic1 = b.s1, ic2 = b.s2;
    for (std::size_t i = 0; i < n; ++i) {
        const Svf c = svfCoefs(b.modFreq ? b.modFreq[i] : s.freqHz, b.modGain ? b.modGain[i] : s.gainDb,
                               b.modQ ? b.modQ[i] : s.q);
        const double v0 = data[i];
        const double v3 = v0 - ic2;
        const double v1 = c.a1 * ic1 + c.a2 * v3;
        const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        data[i] = static_cast<float>(v0 + c.m1 * v1);
    }
    updates_ += n;
    b.s1 = ic1;
    b.s2 = ic2;
}

} // namespace km::dsp
