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
constexpr float kDiffGain[4] = {0.75f, 0.75f, 0.625f, 0.625f};
constexpr float kDecayDiffusion1 = -0.70f; // tank modulated allpasses (sign as in Dattorro's figure)
constexpr float kDecayDiffusion2 = 0.50f;  // tank fixed allpasses
// The 4 diffusers, then the left and the right half: allpass, delay, allpass, delay.
constexpr double kLen[12] = {142, 107, 379, 277, 672, 4453, 1800, 3720, 908, 4217, 2656, 3163};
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

PlateReverb::Lengths PlateReverb::lengthsFor(double sampleRate, double size) noexcept {
    Lengths len{};
    for (std::size_t i = 0; i < kNumLines; ++i)
        len[i] = static_cast<std::size_t>(std::max(1L, std::lround(kLen[i] * (size * (sampleRate / kDattorroRate)))));
    return len;
}

std::size_t PlateReverb::spare(std::size_t line, double sampleRate) noexcept {
    const bool modulated = line == kApL || line == kApR;
    return 4 + (modulated ? static_cast<std::size_t>(std::ceil(kMaxModDepthMs * 1e-3 * sampleRate)) : 0);
}

std::size_t PlateReverb::samplesFor(double sampleRate, double maxSize) noexcept {
    const Lengths len = lengthsFor(sampleRate, maxSize);
    std::size_t need = 0, size = 1;
    for (std::size_t i = 0; i < kNumLines; ++i) need += len[i] + spare(i, sampleRate);
    while (size < need) size <<= 1;
    return size;
}

void PlateReverb::prepare(double sampleRate, int maxBlock, double maxSize, std::span<float> shared) {
    sr_ = sampleRate;
    rampSamples_ = static_cast<std::uint32_t>(std::max(1L, std::lround(kRampSeconds * sampleRate)));
    maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
    wet_.assign(maxBlock_, 0.0f);
    pre_.prepare(sampleRate, kMaxPreDelayMs);
    maxSize_ = static_cast<float>(maxSize);
    size_ = sizeTarget_ = std::clamp(sizeTarget_, kMinSize, maxSize_);
    const std::size_t samples = samplesFor(sampleRate, maxSize);
    shared_ = shared.size() >= samples ? shared.first(samples) : std::span<float>{};
    if (shared_.empty()) ring_.assign(samples, 0.0f);
    else std::vector<float>(1, 0.0f).swap(ring_);
    mask_ = samples - 1;
    setBandwidthHz(bandwidthHz_);
    setModulation(depthMs_, rateHz_);
    layOutLines();
    reset();
}

void PlateReverb::layOutLines() noexcept {
    // Delay i reads the samples behind its offset and writes at it, so its oldest samples end where
    // the delay before it begins to write.
    len_ = lengthsFor(sr_, static_cast<double>(size_));
    used_ = 0;
    for (std::size_t i = 0; i < kNumLines; ++i) {
        used_ += len_[i] + spare(i, sr_);
        base_[i] = used_;
    }
    for (std::size_t i = 0; i < taps_.size(); ++i)
        taps_[i] = static_cast<std::size_t>(std::max(1L, std::lround(kTaps[i] * (static_cast<double>(size_) * (sr_ / kDattorroRate)))));
    updateDecay();
}

void PlateReverb::setSize(float factor) noexcept {
    if (std::isfinite(factor)) sizeTarget_ = std::clamp(factor, kMinSize, maxSize_); // D-058
}

void PlateReverb::reset() noexcept {
    if (size_ != sizeTarget_) {
        size_ = sizeTarget_;
        layOutLines();
    }
    pre_.reset();
    std::fill(ring(), ring() + std::min(used_, mask_ + 1), 0.0f); // what the delays can read before they write it
    pos_ = 0;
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
    const float t = std::clamp(t60Seconds, kMinDecay * kMinSize, kMaxDecay);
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
    // A plate of another size is the same plate on another time scale, so the calibration takes the
    // decay in units of the size, and so does the shortest exact decay below size 1 (D-678).
    const auto size = static_cast<double>(size_);
    const double t60 = std::max(t60_, kMinDecay * std::min(size_, 1.0f));
    const double t = t60 / size;
    const double loop = size * kLoopSamples * (kLoopCalibration + kLoopCalibrationShort / (t * t)) / kDattorroRate; // s
    decay_.target = static_cast<float>(std::pow(10.0, -0.75 * loop / t60));
    // One damping shelf per half: DC gain 1, high-frequency gain giving T60 * ratio there.
    const double extra = 1.0 / (t60 * hfRatio_) - 1.0 / t60;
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

float PlateReverb::allpass(const Line& l, std::size_t m, float g, float x) noexcept {
    const float d = l.read(m);
    const float w = flushTiny(x + g * d);
    l.write(w);
    return d - g * w;
}

float PlateReverb::allpassModulated(const Line& l, float delay, float g, float x, float& thiran) noexcept {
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
    const float baseL = static_cast<float>(len_[kApL]), baseR = static_cast<float>(len_[kApR]);
    float* const ringData = ring();
    while (n > 0) {
        const std::size_t m = std::min(n, maxBlock_);
        float* wet = wet_.data();
        pre_.process(data, wet, m);
        for (std::size_t i = 0; i < m; ++i) {
            if (rampLeft_ > 0) advanceRamp(); // D-087
            const float decay = decay_.cur, db0 = db0_.cur, db1 = db1_.cur, da1 = da1_.cur, bw = bw_.cur;
            bwState_ = flushTiny(bwState_ + bw * (wet[i] - bwState_));
            const auto line = [&](std::size_t i) noexcept { return Line{ringData, mask_, pos_ + base_[i]}; };
            const Line apL = line(kApL), dlL1 = line(kDlL1), apL2 = line(kApL2), dlL2 = line(kDlL2);
            const Line apR = line(kApR), dlR1 = line(kDlR1), apR2 = line(kApR2), dlR2 = line(kDlR2);
            float v = bwState_;
            for (std::size_t k = 0; k < 4; ++k) v = allpass(line(kDiff0 + k), len_[kDiff0 + k], kDiffGain[k], v);

            const float fromR = decay * dlR2.read(len_[kDlR2]);
            const float fromL = decay * dlL2.read(len_[kDlL2]);
            const float modL = depth_.cur * static_cast<float>(lfoS_);
            const float modR = depth_.cur * static_cast<float>(lfoC_);

            // Left half.
            float a = allpassModulated(apL, baseL + modL, kDecayDiffusion1, v + fromR, thiranL_);
            dlL1.write(a);
            const float xl = dlL1.read(len_[kDlL1]);
            const float ul = db0 * xl + dampL_;
            dampL_ = flushTiny(db1 * xl + da1 * ul);
            a = allpass(apL2, len_[kApL2], kDecayDiffusion2, decay * ul);
            dlL2.write(a);

            // Right half.
            float b = allpassModulated(apR, baseR + modR, kDecayDiffusion1, v + fromL, thiranR_);
            dlR1.write(b);
            const float xr = dlR1.read(len_[kDlR1]);
            const float ur = db0 * xr + dampR_;
            dampR_ = flushTiny(db1 * xr + da1 * ur);
            b = allpass(apR2, len_[kApR2], kDecayDiffusion2, decay * ur);
            dlR2.write(b);

            const float yl = dlR1.read(taps_[0]) + dlR1.read(taps_[1]) - apR2.read(taps_[2]) + dlR2.read(taps_[3]) -
                             dlL1.read(taps_[4]) - apL2.read(taps_[5]) - dlL2.read(taps_[6]);
            const float yr = dlL1.read(taps_[7]) + dlL1.read(taps_[8]) - apL2.read(taps_[9]) + dlL2.read(taps_[10]) -
                             dlR1.read(taps_[11]) - apR2.read(taps_[12]) - dlR2.read(taps_[13]);

            pos_ = (pos_ + 1) & mask_;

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
