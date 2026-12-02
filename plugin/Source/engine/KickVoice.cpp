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

} // namespace

void KickVoice::prepare(double sampleRate, int maxBlock) noexcept {
    (void)ParamRegistry::instance(); // build the registry off the audio thread
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    for (auto& l : layers_) {
        l.osc.prepare(sampleRate_, maxBlock);
        l.pitch.prepare(sampleRate_, maxBlock);
        l.amp.prepare(sampleRate_, maxBlock);
    }
    noise_.amp.prepare(sampleRate_, maxBlock);
    dc_.prepare(sampleRate_, maxBlock, params_.get(pid::fx(pid::Fx::Output, 3)));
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
    clip_.reset();
    dc_.reset();
    active_ = false;
    pendingPos_ = kSubBlock;
}

void KickVoice::setParams(const ParamValues& values) noexcept {
    params_ = values;
    const auto& reg = ParamRegistry::instance();
    for (std::size_t i = 0; i < reg.size(); ++i) params_.setAt(i, quantise(reg[i], values.at(i)));
}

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
    for (std::uint32_t i = 0; i < pid::kNumOscLayers; ++i) {
        const auto l = static_cast<Layer>(i);
        auto& L = layers_[i];
        L.on = p.getBool(pid::layer(l, LayerSlot::Enabled));
        L.gain = dbToGain(p.get(pid::layer(l, LayerSlot::Level)));
        L.baseHz = std::clamp(layerHz(p, l, midiNote), 1.0, 0.45 * sampleRate_);
        L.osc.setWaveform(waveformFor(p.getInt(pid::layer(l, LayerSlot::Waveform))));
        L.osc.setStartPhase(p.get(pid::layer(l, LayerSlot::StartPhase)));
        L.osc.noteOn();
        L.pitch.setStart(p.get(pid::layer(l, LayerSlot::PitchStart)));
        const dsp::EnvSegment pitchSeg{0.001 * p.get(pid::layer(l, LayerSlot::PitchTime)), 0.0f,
                                       p.get(pid::layer(l, LayerSlot::PitchTension))};
        L.pitch.setSegments(&pitchSeg, 1);
        L.pitch.noteOn();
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
    configureAmp(noise_.amp, Layer::Noise);

    const int buckets = p.getInt(pid::kVelBuckets);
    bucket_ = velocityBucket(velocity, buckets);
    const float driveDb = p.get(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive)) +
                          timbreDriveOffsetDb(bucket_, buckets, p.get(pid::kVelTimbreDepth));
    clipOn_ = p.getBool(pid::fx(pid::Fx::BusClip, pid::kFxEnabled));
    drive_ = dbToGain(driveDb);
    ceiling_ = dbToGain(p.get(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling)));
    playbackGain_ = velocityGain(velocity, p.get(pid::kVelGainDepth)) * dbToGain(p.get(pid::kMasterGain));

    clip_.reset();
    dc_.prepare(sampleRate_, 0, p.get(pid::fx(pid::Fx::Output, 3))); // sets the cutoff and resets
    active_ = true;
    pendingPos_ = kSubBlock;
}

void KickVoice::renderSubBlock(float* out) noexcept {
    constexpr std::size_t n = kSubBlock;
    std::fill_n(out, n, 0.0f);
    if (!active_) return;
    for (auto& L : layers_) {
        if (!L.on) continue;
        L.pitch.process(pitchBuf_.data(), n);
        const auto base = static_cast<float>(L.baseHz);
        for (std::size_t i = 0; i < n; ++i) freqBuf_[i] = base * dsp::fastmath::semitonesToRatio(pitchBuf_[i]);
        L.osc.process(freqBuf_.data(), oscBuf_.data(), n);
        L.amp.process(ampBuf_.data(), n);
        for (std::size_t i = 0; i < n; ++i) out[i] += oscBuf_[i] * ampBuf_[i] * L.gain;
    }
    if (noise_.on) {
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
    if (clipOn_) clip_.process(out, n, drive_, ceiling_);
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
    for (std::size_t i = 0; i < n; ++i) out[i] = out[i] * g;
}

} // namespace km::engine
