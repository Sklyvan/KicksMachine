// MultibandDynamics (feature P3-DSP-018). DECISIONS D-100 to D-102.
#include "dsp/MultibandDynamics.h"

#include <algorithm>
#include <cmath>

namespace km::dsp {

namespace {
float dbToLinear(float db) noexcept { return static_cast<float>(std::pow(10.0, db / 20.0)); }
} // namespace

void MultibandDynamics::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sr_ = sampleRate;
    for (auto& d : det_) d.prepare(sampleRate);
    setTimes(attackMs_, releaseMs_);
    g1_.snap(tptGain(lowHz_, sr_));
    g2_.snap(tptGain(highHz_, sr_));
    reset();
}

void MultibandDynamics::reset() noexcept {
    g1_.snap(g1_.target());
    g2_.snap(g2_.target());
    updateSplit(g1_.current(), g2_.current());
    for (auto& s : split_) s.reset();
    for (auto& d : det_) d.reset();
    gainDb_.fill(0.0f);
    for (auto& g : bandGain_) g.snap(g.target());
    depth_.snap(depth_.target());
    inGain_.snap(inGain_.target());
    outGain_.snap(outGain_.target());
}

void MultibandDynamics::setCrossovers(float lowHz, float highHz) noexcept {
    if (!std::isfinite(lowHz) || !std::isfinite(highHz)) return;
    lowHz_ = std::clamp(lowHz, 40.0f, 1000.0f);
    highHz_ = std::clamp(std::max(highHz, 2.0f * lowHz_), 500.0f, 16000.0f);
    g1_.setTarget(tptGain(lowHz_, sr_));
    g2_.setTarget(tptGain(highHz_, sr_));
}

void MultibandDynamics::setDepth(float depth) noexcept {
    if (std::isfinite(depth)) depth_.setTarget(std::clamp(depth, 0.0f, 1.0f));
}

void MultibandDynamics::setTimes(float attackMs, float releaseMs) noexcept {
    if (!std::isfinite(attackMs) || !std::isfinite(releaseMs)) return;
    attackMs_ = std::clamp(attackMs, kMinAttackMs, kMaxAttackMs);
    releaseMs_ = std::clamp(releaseMs, kMinReleaseMs, kMaxReleaseMs);
    attackC_ = onePoleCoef(attackMs_, sr_);
    releaseC_ = onePoleCoef(releaseMs_, sr_);
}

void MultibandDynamics::setMaxUpwardDb(float db) noexcept {
    if (std::isfinite(db)) maxUpDb_ = std::clamp(db, 0.0f, kMaxUpwardLimitDb);
}

void MultibandDynamics::setBand(int band, const Band& b) noexcept {
    if (band < 0 || band >= kBands) return;
    if (!std::isfinite(b.downThresholdDb) || !std::isfinite(b.upThresholdDb) || std::isnan(b.downRatio) || std::isnan(b.upRatio))
        return;
    Band& d = band_[static_cast<std::size_t>(band)];
    d.downThresholdDb = std::clamp(b.downThresholdDb, -80.0f, 12.0f);
    d.upThresholdDb = std::clamp(b.upThresholdDb, -80.0f, 12.0f);
    d.downRatio = std::max(b.downRatio, 1.0f);
    d.upRatio = std::max(b.upRatio, 1.0f);
}

void MultibandDynamics::setBandGainDb(int band, float db) noexcept {
    if (band < 0 || band >= kBands || !std::isfinite(db)) return;
    bandGain_[static_cast<std::size_t>(band)].setTarget(dbToLinear(std::clamp(db, -24.0f, 24.0f)));
}

void MultibandDynamics::setInputGainDb(float db) noexcept {
    if (std::isfinite(db)) inGain_.setTarget(dbToLinear(std::clamp(db, -24.0f, 24.0f)));
}

void MultibandDynamics::setOutputGainDb(float db) noexcept {
    if (std::isfinite(db)) outGain_.setTarget(dbToLinear(std::clamp(db, -24.0f, 24.0f)));
}

float MultibandDynamics::staticGainDb(int band, float levelDb) const noexcept {
    const Band& b = band_[static_cast<std::size_t>(band)];
    float g = 0.0f;
    if (mode_ != DynamicsMode::UpwardOnly && levelDb > b.downThresholdDb)
        g -= (levelDb - b.downThresholdDb) * (1.0f - 1.0f / b.downRatio);
    if (mode_ != DynamicsMode::DownwardOnly && levelDb < b.upThresholdDb)
        g += std::min((b.upThresholdDb - levelDb) * (1.0f - 1.0f / b.upRatio), maxUpDb_);
    return g;
}

void MultibandDynamics::updateSplit(float g1, float g2) noexcept {
    for (auto& s : split_) s.setGains(g1, g2);
}

void MultibandDynamics::process(float* left, float* right, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals;
    const int channels = right != nullptr ? 2 : 1;
    float* ch[kMaxChannels] = {left, right};
    const float powerScale = channels == 2 ? 0.5f : 1.0f;
    for (std::size_t i = 0; i < n; ++i) {
        if (g1_.ramping() || g2_.ramping()) updateSplit(g1_.next(), g2_.next());
        const float in = inGain_.next();
        const float depth = depth_.next();
        float bands[kMaxChannels][kBands];
        for (int c = 0; c < channels; ++c) split_[static_cast<std::size_t>(c)].tick(ch[c][i] * in, bands[c]);
        float gain[kBands];
        for (int b = 0; b < kBands; ++b) {
            float p = bands[0][b] * bands[0][b];
            if (channels == 2) p += bands[1][b] * bands[1][b];
            const float level = det_[static_cast<std::size_t>(b)].tick(p * powerScale);
            const float target = depth * staticGainDb(b, level);
            float& g = gainDb_[static_cast<std::size_t>(b)];
            g += (target < g ? attackC_ : releaseC_) * (target - g);
            gain[b] = dbToGain(g) * bandGain_[static_cast<std::size_t>(b)].next();
        }
        const float out = outGain_.next();
        for (int c = 0; c < channels; ++c) {
            // Fixed summation order: low + mid + high.
            ch[c][i] = ((bands[c][0] * gain[0] + bands[c][1] * gain[1]) + bands[c][2] * gain[2]) * out;
        }
    }
}

} // namespace km::dsp
