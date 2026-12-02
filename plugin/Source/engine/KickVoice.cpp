#include "engine/KickVoice.h"

#include "dsp/Denormals.h"
#include "dsp/FastMath.h"
#include "engine/KeyTracking.h"
#include "engine/TempoTime.h"
#include "engine/Velocity.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace km::engine {

namespace {

using pid::Layer;
using pid::LayerSlot;

inline float dbToGain(float db) noexcept { return static_cast<float>(std::pow(10.0, static_cast<double>(db) / 20.0)); }

dsp::Waveform waveformFor(int choice) noexcept {
    switch (choice) {
    case 1: return dsp::Waveform::Triangle;
    case 2: return dsp::Waveform::Saw;
    case 3: return dsp::Waveform::Square;
    default: return dsp::Waveform::Sine; // sine; wavetable and slice fall back to sine until their DSP lands
    }
}

/// TPT one-pole coefficient g / (1 + g) for a cutoff.
float onePoleCoeff(double hz, double sr) noexcept {
    const double g = std::tan(std::numbers::pi * std::clamp(hz, 1.0, 0.49 * sr) / sr);
    return static_cast<float>(g / (1.0 + g));
}

bool usesHqSwitch(dsp::RenderQuality q) noexcept {
    return q == dsp::RenderQuality::Eco || q == dsp::RenderQuality::Live;
}

} // namespace

void KickVoice::prepare(double sampleRate, int maxBlock, dsp::RenderQuality quality) {
    (void)ParamRegistry::instance(); // build the registry off the audio thread
    (void)maxBlock;                  // the voice renders in fixed kSubBlock chunks
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    quality_ = quality;
    constexpr int sub = static_cast<int>(kSubBlock);
    for (auto& l : layers_) {
        l.osc.prepare(sampleRate_, sub);
        l.pitch.prepare(sampleRate_, sub);
        l.amp.prepare(sampleRate_, sub);
    }
    noise_.amp.prepare(sampleRate_, sub);
    clipMain_.prepare(sampleRate_, sub, quality_);
    if (usesHqSwitch(quality_)) clipHq_.prepare(sampleRate_, sub, dsp::RenderQuality::LiveHq);
    clip_ = &clipMain_;
    dc_.prepare(sampleRate_, sub, params_.get(pid::fx(pid::Fx::Output, 3)));
    endFadeSamples_ = std::max(1.0, kEndFadeSeconds * sampleRate_);
    fadeBuf_.assign(static_cast<std::size_t>(std::ceil(kMaxDeclickSeconds * sampleRate_)) + 1, 0.0f);
    reset();
}

void KickVoice::reset() noexcept {
    for (auto& l : layers_) {
        l.osc.reset();
        l.pitch.reset();
        l.amp.reset();
    }
    noise_.amp.reset();
    noise_.hpS = noise_.lpS = 0.0f;
    clipMain_.reset();
    clipHq_.reset();
    dc_.reset();
    active_ = false;
    pendingPos_ = kSubBlock;
    fadeLen_ = fadePos_ = 0;
}

void KickVoice::setParams(const ParamValues& values) noexcept { params_.assignQuantised(values); }

void KickVoice::setTempo(double bpm) noexcept { bpm_ = quantiseBpm(bpm); }

int KickVoice::activeLayerCount() const noexcept {
    if (!active_) return 0;
    int n = 0;
    for (const auto& L : layers_) n += (L.on && !L.amp.finished()) ? 1 : 0;
    n += (noise_.on && !noise_.amp.finished()) ? 1 : 0;
    return n;
}

int KickVoice::clipOversampling() const noexcept { return clip_->oversampler().factor(); }

void KickVoice::configureAmp(dsp::Envelope& env, Layer l) const noexcept {
    const double attack = 0.001 * params_.get(pid::layer(l, LayerSlot::AmpAttack));
    const double hold = layerHoldSeconds(params_, l, bpm_);
    const double decay = 0.001 * params_.get(pid::layer(l, LayerSlot::AmpDecay));
    const float tension = params_.get(pid::layer(l, LayerSlot::AmpTension));
    const dsp::EnvSegment segs[] = {{attack, 1.0f, 0.0f}, {hold, 1.0f, 0.0f}, {decay, 0.0f, tension}};
    env.setStart(0.0f);
    env.setSegments(segs, 3);
    env.noteOn();
}

void KickVoice::noteOn(int midiNote, int velocity) noexcept {
    const auto& p = params_;

    // Overlapping note: keep the old kick's next declick milliseconds (at its own playback gain) for
    // the crossfade in process(), then restart every stage from a clean state.
    fadeLen_ = fadePos_ = 0;
    if (active_ && !fadeBuf_.empty()) {
        const double declick = 0.001 * std::clamp(static_cast<double>(p.get(pid::kDeclickMs)), 2.0, 5.0);
        fadeLen_ = std::min(fadeBuf_.size(), static_cast<std::size_t>(std::lround(declick * sampleRate_)));
        processTimbre(fadeBuf_.data(), fadeLen_);
        const float g = playbackGain_;
        for (std::size_t i = 0; i < fadeLen_; ++i) fadeBuf_[i] *= g;
    }

    for (std::uint32_t i = 0; i < pid::kNumOscLayers; ++i) {
        const auto l = static_cast<Layer>(i);
        auto& L = layers_[i];
        L.on = p.getBool(pid::layer(l, LayerSlot::Enabled));
        L.gain = dbToGain(p.get(pid::layer(l, LayerSlot::Level)));
        L.baseHz = std::clamp(layerHz(p, l, midiNote), 1.0, 0.45 * sampleRate_);
        L.osc.reset();
        L.osc.setWaveform(waveformFor(p.getInt(pid::layer(l, LayerSlot::Waveform))));
        L.osc.setStartPhase(p.get(pid::layer(l, LayerSlot::StartPhase)));
        L.osc.noteOn();
        L.pitch.reset();
        L.pitch.setStart(p.get(pid::layer(l, LayerSlot::PitchStart)));
        const dsp::EnvSegment pitchSeg{0.001 * p.get(pid::layer(l, LayerSlot::PitchTime)), 0.0f,
                                       p.get(pid::layer(l, LayerSlot::PitchTension))};
        L.pitch.setSegments(&pitchSeg, 1);
        L.pitch.noteOn();
        L.amp.reset();
        configureAmp(L.amp, l);
    }

    noise_.on = p.getBool(pid::layer(Layer::Noise, LayerSlot::Enabled));
    noise_.gain = dbToGain(p.get(pid::layer(Layer::Noise, LayerSlot::Level)));
    noise_.seed = static_cast<std::uint32_t>(p.getInt(pid::layer(Layer::Noise, LayerSlot::NoiseSeed))) + 1u;
    noise_.state = noise_.seed * 2654435761u + 1u;
    if (noise_.state == 0) noise_.state = 1;
    noise_.hpG = onePoleCoeff(p.get(pid::layer(Layer::Noise, LayerSlot::NoiseLowCut)), sampleRate_);
    noise_.lpG = onePoleCoeff(p.get(pid::layer(Layer::Noise, LayerSlot::NoiseHighCut)), sampleRate_);
    noise_.hpS = noise_.lpS = 0.0f;
    noise_.amp.reset();
    configureAmp(noise_.amp, Layer::Noise);

    const int buckets = p.getInt(pid::kVelBuckets);
    bucket_ = velocityBucket(velocity, buckets);
    const float driveDb = p.get(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive)) +
                          timbreDriveOffsetDb(bucket_, buckets, p.get(pid::kVelTimbreDepth));
    clipOn_ = p.getBool(pid::fx(pid::Fx::BusClip, pid::kFxEnabled));
    clip_ = (usesHqSwitch(quality_) && driveDb > kHqDriveThresholdDb) ? &clipHq_ : &clipMain_;
    auto& shaper = clip_->stage<0>();
    shaper.setDrive(dbToGain(driveDb));
    shaper.setOutputGain(dbToGain(p.get(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling))));
    clip_->reset();
    playbackGain_ = velocityGain(velocity, p.get(pid::kVelGainDepth)) * dbToGain(p.get(pid::kMasterGain));

    dc_.prepare(sampleRate_, 0, p.get(pid::fx(pid::Fx::Output, 3))); // sets the cutoff and resets
    lengthSamples_ = std::llround(static_cast<double>(p.get(pid::kVoiceLengthSec)) * sampleRate_);
    active_ = true;

    // Prime the clipper's whole-sample latency so the onset lands on output sample 0.
    const auto latency = clipOn_ ? static_cast<std::size_t>(std::max(0, clip_->latencySamples())) : 0;
    renderPos_ = -static_cast<std::int64_t>(latency);
    pendingPos_ = kSubBlock;
    for (std::size_t drop = latency; drop > 0;) {
        renderSubBlock(pending_.data());
        const std::size_t take = std::min(drop, kSubBlock);
        pendingPos_ = take;
        drop -= take;
    }
}

void KickVoice::renderSubBlock(float* out) noexcept {
    constexpr std::size_t n = kSubBlock;
    std::fill_n(out, n, 0.0f);
    if (!active_) return;
    if (renderPos_ >= lengthSamples_) {
        active_ = false;
        return;
    }
    bool sounding = false;
    for (auto& L : layers_) {
        if (!L.on || L.amp.finished()) continue; // finished layers cost nothing
        sounding = true;
        L.pitch.process(pitchBuf_.data(), n);
        const auto base = static_cast<float>(L.baseHz);
        for (std::size_t i = 0; i < n; ++i) freqBuf_[i] = base * dsp::fastmath::semitonesToRatio(pitchBuf_[i]);
        L.osc.process(freqBuf_.data(), oscBuf_.data(), n);
        L.amp.process(ampBuf_.data(), n);
        for (std::size_t i = 0; i < n; ++i) out[i] += oscBuf_[i] * ampBuf_[i] * L.gain;
    }
    if (noise_.on && !noise_.amp.finished()) {
        sounding = true;
        noise_.amp.process(ampBuf_.data(), n);
        for (std::size_t i = 0; i < n; ++i) {
            noise_.state ^= noise_.state << 13; // xorshift32: seeded, deterministic
            noise_.state ^= noise_.state >> 17;
            noise_.state ^= noise_.state << 5;
            const float white = static_cast<float>(noise_.state) * (2.0f / 4294967296.0f) - 1.0f;
            // TPT one-poles: low-pass state for the high-pass (x - lp) and a second low-pass.
            const float v1 = (white - noise_.hpS) * noise_.hpG;
            const float lpOfX = v1 + noise_.hpS;
            noise_.hpS = lpOfX + v1;
            const float hp = white - lpOfX;
            const float v2 = (hp - noise_.lpS) * noise_.lpG;
            const float lp = v2 + noise_.lpS;
            noise_.lpS = lp + v2;
            out[i] += lp * ampBuf_[i] * noise_.gain;
        }
    }
    // DC blocker before the final clipper (BRIEF 6.3): the clipper then bounds the output to the ceiling.
    dc_.process(out, n);
    if (clipOn_) clip_->process(out, n);

    // voice.length: linear fade over the last kEndFadeSeconds, exactly zero from the length on.
    const auto fadeStart = static_cast<double>(lengthSamples_) - endFadeSamples_;
    if (static_cast<double>(renderPos_ + static_cast<std::int64_t>(n)) > fadeStart) {
        for (std::size_t i = 0; i < n; ++i) {
            const double remaining = static_cast<double>(lengthSamples_ - (renderPos_ + static_cast<std::int64_t>(i)));
            const double g = std::clamp(remaining / endFadeSamples_, 0.0, 1.0);
            out[i] = static_cast<float>(static_cast<double>(out[i]) * g);
        }
    }
    renderPos_ += static_cast<std::int64_t>(n);

    if (!sounding) {
        // Every envelope has finished: once the DC blocker and the clipper's filters have settled,
        // the voice is idle.
        float peak = 0.0f;
        for (std::size_t i = 0; i < n; ++i) peak = std::max(peak, std::abs(out[i]));
        if (peak < kIdleLevel) {
            std::fill_n(out, n, 0.0f);
            active_ = false;
        }
    }
}

void KickVoice::processTimbre(float* out, std::size_t n) noexcept {
    dsp::ScopedNoDenormals noDenormals;
    std::size_t written = 0;
    while (written < n) {
        if (pendingPos_ >= kSubBlock) {
            renderSubBlock(pending_.data());
            pendingPos_ = 0;
        }
        const std::size_t take = std::min(n - written, kSubBlock - pendingPos_);
        std::copy_n(pending_.data() + pendingPos_, take, out + written);
        pendingPos_ += take;
        written += take;
    }
}

void KickVoice::process(float* out, std::size_t n) noexcept {
    processTimbre(out, n);
    const float g = playbackGain_;
    std::size_t i = 0;
    if (fadePos_ < fadeLen_) {
        // Linear crossfade from the old kick's continuation to the new kick.
        const float inv = 1.0f / static_cast<float>(fadeLen_ + 1);
        for (; i < n && fadePos_ < fadeLen_; ++i, ++fadePos_) {
            const float r = static_cast<float>(fadePos_ + 1) * inv;
            out[i] = out[i] * g * r + fadeBuf_[fadePos_] * (1.0f - r);
        }
    }
    for (; i < n; ++i) out[i] = out[i] * g;
    for (std::size_t k = 0; k < n; ++k) out[k] = std::clamp(out[k], -kSafetyCeiling, kSafetyCeiling);
}

} // namespace km::engine
