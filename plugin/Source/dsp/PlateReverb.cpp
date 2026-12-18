// PlateReverb (feature P3-DSP-017). DECISIONS D-073.
#include "dsp/PlateReverb.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace km::dsp {

namespace {

constexpr double kDattorroRate = 29761.0;
constexpr double kDiffLen[4] = {142, 107, 379, 277};
constexpr float kDiffGain[4] = {0.75f, 0.75f, 0.625f, 0.625f};
constexpr float kDecayDiffusion1 = -0.70f; // tank modulated allpasses (sign as in Dattorro's figure)
constexpr float kDecayDiffusion2 = 0.50f;  // tank fixed allpasses
constexpr double kApL = 672, kDlL1 = 4453, kApL2 = 1800, kDlL2 = 3720;
constexpr double kApR = 908, kDlR1 = 4217, kApR2 = 2656, kDlR2 = 3163;
// Output taps (Dattorro table 2): left 266, 2974 (dlR1), 1913 (apR2), 1996 (dlR2), 1990 (dlL1),
// 187 (apL2), 1066 (dlL2); right 353, 3627 (dlL1), 1228 (apL2), 2673 (dlL2), 2111 (dlR1),
// 335 (apR2), 121 (dlR2).
constexpr double kTaps[14] = {266, 2974, 1913, 1996, 1990, 187, 1066, 353, 3627, 1228, 2673, 2111, 335, 121};
// Effective loop time of the tank for the decay law, in Dattorro samples: the sum of its delays
// (21589) times a calibration factor c(T60) = 1.055 + 0.14 / T60^2 measured once from impulse
// response decays (D-073, 44.1 to 96 kHz, depth 0 and 0.5 ms). The tank allpasses store energy
// where their group delay peaks, so the decay is about 3 to 10% slower than the delay sum
// predicts (less with modulation, which mixes those modes); below about 1 s the T60 is shorter
// than the loop and the early tank structure adds the 1 / T60^2 term.
constexpr double kLoopSamples = 21589.0;
constexpr double kLoopCalibration = 1.055;
constexpr double kLoopCalibrationShort = 0.14; // seconds^2

constexpr double kOutputGain = 0.6 * 0.5;

} // namespace

void PlateReverb::Line::allocate(std::size_t maxDelay) {
    std::size_t size = 1;
    while (size < maxDelay + 4) size <<= 1;
    buf.assign(size, 0.0f);
    mask = size - 1;
    pos = 0;
}

void PlateReverb::Line::clear() noexcept {
    std::fill(buf.begin(), buf.end(), 0.0f);
    pos = 0;
}

void PlateReverb::prepare(double sampleRate, int maxBlock) {
    sr_ = sampleRate;
    rampSamples_ = static_cast<std::uint32_t>(std::max(1L, std::lround(kRampSeconds * sampleRate)));
    maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
    wet_.assign(maxBlock_, 0.0f);
    pre_.prepare(sampleRate, kMaxPreDelayMs);
    const double k = sampleRate / kDattorroRate;
    const auto scale = [k](double v) { return static_cast<std::size_t>(std::max(1L, std::lround(v * k))); };
    for (std::size_t i = 0; i < 4; ++i) {
        diffLen_[i] = scale(kDiffLen[i]);
        diff_[i].allocate(diffLen_[i]);
    }
    const auto excursion = static_cast<std::size_t>(std::ceil(kMaxModDepthMs * 1e-3 * sampleRate)) + 4;
    apLLen_ = scale(kApL);
    dlL1Len_ = scale(kDlL1);
    apL2Len_ = scale(kApL2);
    dlL2Len_ = scale(kDlL2);
    apRLen_ = scale(kApR);
    dlR1Len_ = scale(kDlR1);
    apR2Len_ = scale(kApR2);
    dlR2Len_ = scale(kDlR2);
    apL_.allocate(apLLen_ + excursion);
    apR_.allocate(apRLen_ + excursion);
    dlL1_.allocate(dlL1Len_);
    apL2_.allocate(apL2Len_);
    dlL2_.allocate(dlL2Len_);
    dlR1_.allocate(dlR1Len_);
    apR2_.allocate(apR2Len_);
    dlR2_.allocate(dlR2Len_);
    for (std::size_t i = 0; i < taps_.size(); ++i) taps_[i] = scale(kTaps[i]);
    setBandwidthHz(bandwidthHz_);
    setModulation(depthMs_, rateHz_);
    updateDecay();
    reset();
}

void PlateReverb::reset() noexcept {
    pre_.reset();
    for (auto& l : diff_) l.clear();
    for (Line* l : {&apL_, &dlL1_, &apL2_, &dlL2_, &apR_, &dlR1_, &apR2_, &dlR2_}) l->clear();
    bwState_ = 0.0f;
    dampL_ = dampR_ = 0.0f;
    thiranL_ = thiranR_ = 0.0f;
    lfoC_ = 1.0;
    lfoS_ = 0.0;
    tick_ = 0;
    mix_.snap(mix_.target());
    // Parameters land on their targets (note-on, prepare): no ramp from stale values.
    for (Smoothed* v : {&bw_, &decay_, &db0_, &db1_, &da1_, &depth_}) v->snap();
    rampLeft_ = 0;
}

void PlateReverb::startRamp() noexcept {
    const float inv = 1.0f / static_cast<float>(rampSamples_);
    for (Smoothed* v : {&bw_, &decay_, &db0_, &db1_, &da1_, &depth_}) v->step = (v->target - v->cur) * inv;
    rampLeft_ = rampSamples_;
}

void PlateReverb::advanceRamp() noexcept {
    if (--rampLeft_ == 0) {
        for (Smoothed* v : {&bw_, &decay_, &db0_, &db1_, &da1_, &depth_}) v->snap();
        return;
    }
    for (Smoothed* v : {&bw_, &decay_, &db0_, &db1_, &da1_, &depth_}) v->cur += v->step;
}

void PlateReverb::setDecay(float t60Seconds) noexcept {
    if (!std::isfinite(t60Seconds)) return; // D-058: a non-finite parameter keeps the previous value
    const float t = std::clamp(t60Seconds, kMinDecay, kMaxDecay);
    if (t == t60_) return;
    t60_ = t;
    updateDecay();
}

void PlateReverb::setHfDamping(float ratio) noexcept {
    if (!std::isfinite(ratio)) return; // D-058: a non-finite parameter keeps the previous value
    const float r = std::clamp(ratio, kMinHfRatio, 1.0f);
    if (r == hfRatio_) return;
    hfRatio_ = r;
    updateDecay();
}

void PlateReverb::updateDecay() noexcept {
    // Four decay gains per round trip of the effective loop time: g^4 = 10^(-3 L / T60).
    const double t = t60_;
    const double loop = kLoopSamples * (kLoopCalibration + kLoopCalibrationShort / (t * t)) / kDattorroRate; // s
    decay_.target = static_cast<float>(std::pow(10.0, -0.75 * loop / t60_));
    // One damping shelf per half: DC gain 1, high-frequency gain giving T60 * ratio there.
    const double extra = 1.0 / (static_cast<double>(t60_) * hfRatio_) - 1.0 / t60_;
    const double gHf = std::pow(10.0, -3.0 * 0.5 * loop * extra);
    const ShelfCoefs c = dampingShelf(1.0, gHf, dampingHz_, sr_);
    db0_.target = static_cast<float>(c.b0);
    db1_.target = static_cast<float>(c.b1);
    da1_.target = static_cast<float>(c.a1);
    startRamp();
}

void PlateReverb::setDampingFrequency(float hz) noexcept {
    if (!std::isfinite(hz)) return; // D-058: a non-finite parameter keeps the previous value
    const float f = std::clamp(hz, 500.0f, 16000.0f);
    if (f == dampingHz_) return;
    dampingHz_ = f;
    updateDecay();
}

void PlateReverb::setModulation(float depthMs, float rateHz) noexcept {
    if (!std::isfinite(depthMs) || !std::isfinite(rateHz)) return; // D-058
    depthMs_ = std::clamp(depthMs, 0.0f, kMaxModDepthMs);
    rateHz_ = std::clamp(rateHz, 0.0f, kMaxModRateHz);
    const auto depth = static_cast<float>(depthMs_ * 1e-3 * sr_);
    const double w = 2.0 * std::numbers::pi * rateHz_ / sr_;
    rotC_ = std::cos(w);
    rotS_ = std::sin(w);
    if (depth == depth_.target) return;
    depth_.target = depth;
    startRamp();
}

void PlateReverb::setBandwidthHz(float hz) noexcept {
    if (!std::isfinite(hz)) return; // D-058: a non-finite parameter keeps the previous value
    bandwidthHz_ = std::clamp(hz, 20.0f, static_cast<float>(0.45 * sr_));
    const auto bw = static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * bandwidthHz_ / sr_));
    if (bw == bw_.target) return;
    bw_.target = bw;
    startRamp();
}

void PlateReverb::setMix(float wet) noexcept {
    if (std::isfinite(wet)) mix_.setTarget(std::clamp(wet, 0.0f, 1.0f)); // D-058, D-230
}

float PlateReverb::allpass(Line& l, std::size_t m, float g, float x) noexcept {
    const float d = l.read(m);
    const float w = flushTiny(x + g * d);
    l.write(w);
    return d - g * w;
}

float PlateReverb::allpassModulated(Line& l, float delay, float g, float x, float& thiran) noexcept {
    // First-order Thiran allpass interpolation (Dattorro's recommendation): unity magnitude, so the
    // modulation adds no loss inside the tank and the decay does not depend on the depth. The
    // fraction stays in [0.5, 1.5): the pole stays in (-0.2, 0.34].
    const auto m0 = static_cast<std::size_t>(delay - 0.5f);
    const float frac = delay - static_cast<float>(m0);
    const float a = (1.0f - frac) / (1.0f + frac);
    const float d = flushTiny(a * (l.read(m0) - thiran) + l.read(m0 + 1));
    thiran = d;
    const float w = flushTiny(x + g * d);
    l.write(w);
    return d - g * w;
}

void PlateReverb::process(float* data, std::size_t n) noexcept KM_REALTIME {
    // FTZ/DAZ for the whole call (D-078); the flushes inside the tank stay as the second defence.
    const ScopedNoDenormals noDenormals;
    const float baseL = static_cast<float>(apLLen_), baseR = static_cast<float>(apRLen_);
    while (n > 0) {
        const std::size_t m = std::min(n, maxBlock_);
        float* wet = wet_.data();
        pre_.process(data, wet, m);
        for (std::size_t i = 0; i < m; ++i) {
            if (rampLeft_ > 0) advanceRamp(); // D-087
            const float decay = decay_.cur, db0 = db0_.cur, db1 = db1_.cur, da1 = da1_.cur, bw = bw_.cur;
            bwState_ = flushTiny(bwState_ + bw * (wet[i] - bwState_));
            float v = bwState_;
            for (std::size_t k = 0; k < 4; ++k) v = allpass(diff_[k], diffLen_[k], kDiffGain[k], v);

            const float fromR = decay * dlR2_.read(dlR2Len_);
            const float fromL = decay * dlL2_.read(dlL2Len_);
            const float modL = depth_.cur * static_cast<float>(lfoS_);
            const float modR = depth_.cur * static_cast<float>(lfoC_);

            // Left half.
            float a = allpassModulated(apL_, baseL + modL, kDecayDiffusion1, v + fromR, thiranL_);
            dlL1_.write(a);
            const float xl = dlL1_.read(dlL1Len_);
            const float ul = db0 * xl + dampL_;
            dampL_ = flushTiny(db1 * xl + da1 * ul);
            a = allpass(apL2_, apL2Len_, kDecayDiffusion2, decay * ul);
            dlL2_.write(a);

            // Right half.
            float b = allpassModulated(apR_, baseR + modR, kDecayDiffusion1, v + fromL, thiranR_);
            dlR1_.write(b);
            const float xr = dlR1_.read(dlR1Len_);
            const float ur = db0 * xr + dampR_;
            dampR_ = flushTiny(db1 * xr + da1 * ur);
            b = allpass(apR2_, apR2Len_, kDecayDiffusion2, decay * ur);
            dlR2_.write(b);

            const float yl = dlR1_.read(taps_[0]) + dlR1_.read(taps_[1]) - apR2_.read(taps_[2]) + dlR2_.read(taps_[3]) -
                             dlL1_.read(taps_[4]) - apL2_.read(taps_[5]) - dlL2_.read(taps_[6]);
            const float yr = dlL1_.read(taps_[7]) + dlL1_.read(taps_[8]) - apL2_.read(taps_[9]) + dlL2_.read(taps_[10]) -
                             dlR1_.read(taps_[11]) - apR2_.read(taps_[12]) - dlR2_.read(taps_[13]);

            for (auto& l : diff_) l.advance();
            for (Line* l : {&apL_, &dlL1_, &apL2_, &dlL2_, &apR_, &dlR1_, &apR2_, &dlR2_}) l->advance();

            // Quadrature LFO in double, renormalised every 32 samples on a fixed grid.
            const double s = lfoS_ * rotC_ + lfoC_ * rotS_;
            const double c = lfoC_ * rotC_ - lfoS_ * rotS_;
            lfoS_ = s;
            lfoC_ = c;
            if ((++tick_ & 31u) == 0u) {
                const double g = 1.5 - 0.5 * (lfoC_ * lfoC_ + lfoS_ * lfoS_);
                lfoC_ *= g;
                lfoS_ *= g;
            }

            const float k = mix_.next();
            const float y = static_cast<float>(kOutputGain) * (yl + yr);
            data[i] = (1.0f - k) * data[i] + k * y;
        }
        data += m;
        n -= m;
    }
}

} // namespace km::dsp
