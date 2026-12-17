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

/// Linear drive of the bus clipper for a total drive in dB. The tie at the 4x / 8x switch (D-232):
/// up to and including +3 dB the stage must itself read Live (NonlinearStage::liveQuality() compares
/// the float drive, as a double, against kLiveHqGainThreshold with <=), but the float nearest to
/// 10^(3/20) is 3e-8 above that double. Up to +3 dB the drive is therefore the largest float that
/// does not exceed the threshold, a change of at most one float step (6e-8 relative) at the tie.
float clipperDrive(double driveDb) noexcept {
    const double gain = std::pow(10.0, driveDb / 20.0);
    float g = static_cast<float>(gain);
    if (driveDb <= static_cast<double>(KickVoice::kHqDriveThresholdDb) && static_cast<double>(g) > dsp::kLiveHqGainThreshold)
        g = std::nextafter(g, 0.0f);
    return g;
}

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
    for (auto& c : cores_) {
        for (auto& l : c.layers) {
            l.osc.prepare(sampleRate_, sub);
            l.pitch.prepare(sampleRate_, sub);
            l.amp.prepare(sampleRate_, sub);
        }
        c.noise.amp.prepare(sampleRate_, sub);
        c.clipMain.prepare(sampleRate_, sub, quality_);
        if (usesHqSwitch(quality_)) c.clipHq.prepare(sampleRate_, sub, dsp::RenderQuality::LiveHq);
        c.hq = false;
        c.dc.prepare(sampleRate_, sub, params_.get(pid::fx(pid::Fx::Output, pid::kOutDcHz)));
    }
    endFadeSamples_ = std::max(1.0, kEndFadeSeconds * sampleRate_);
    fadeBuf_.assign(static_cast<std::size_t>(std::ceil(kMaxDeclickSeconds * sampleRate_)) + 1, 0.0f);
    reset();
}

void KickVoice::resetCore(Core& c) noexcept KM_REALTIME {
    for (auto& l : c.layers) {
        l.osc.reset();
        l.pitch.reset();
        l.amp.reset();
    }
    c.noise.amp.reset();
    c.noise.hpS = c.noise.lpS = 0.0f;
    c.clipMain.reset();
    c.clipHq.reset();
    c.dc.reset();
    c.fracX1 = c.fracY1 = 0.0f;
    c.active = false;
    c.fade = Core::Fade::Steady;
    c.emitted = false;
    c.fadePos = c.fadeLen = 0;
    c.pendingPos = kSubBlock;
}

void KickVoice::reset() noexcept KM_REALTIME {
    for (auto& c : cores_) resetCore(c);
    cur_ = 0;
}

void KickVoice::setParams(const ParamValues& values) noexcept KM_REALTIME { params_.assignQuantised(values); }

void KickVoice::setTempo(double bpm) noexcept KM_REALTIME { bpm_ = quantiseBpm(bpm); }

int KickVoice::activeLayerCount() const noexcept {
    const Core& c = cores_[cur_];
    if (!c.active) return 0;
    int n = 0;
    for (const auto& L : c.layers) n += (L.on && !L.amp.finished()) ? 1 : 0;
    n += (c.noise.on && !c.noise.amp.finished()) ? 1 : 0;
    return n;
}

int KickVoice::clipOversampling() const noexcept { return cores_[cur_].clip().oversampler().factor(); }

dsp::RenderQuality KickVoice::clipLiveQuality() const noexcept {
    return cores_[cur_].clipMain.liveQuality(static_cast<double>(cores_[cur_].busLevel));
}

float KickVoice::currentWeight(const Core& c) noexcept KM_REALTIME {
    const float inv = 1.0f / static_cast<float>(c.fadeLen + 1);
    switch (c.fade) {
    case Core::Fade::Steady: return 1.0f;
    case Core::Fade::In: return c.fadePos == 0 ? 0.0f : static_cast<float>(c.fadePos) * inv;
    case Core::Fade::Out: return c.fadePos == 0 ? c.startWeight : c.startWeight * (1.0f - static_cast<float>(c.fadePos) * inv);
    }
    return 1.0f;
}

std::size_t KickVoice::acquireCore() noexcept KM_REALTIME {
    std::size_t best = 0;
    float quietest = 2.0f;
    for (std::size_t i = 0; i < cores_.size(); ++i) {
        if (!cores_[i].active) return i;
        const float w = currentWeight(cores_[i]);
        if (w < quietest) {
            quietest = w;
            best = i;
        }
    }
    return best;
}

void KickVoice::dropFades() noexcept KM_REALTIME {
    for (std::size_t i = 0; i < cores_.size(); ++i)
        if (i != cur_) cores_[i].active = false;
    cores_[cur_].fade = Core::Fade::Steady;
}

void KickVoice::configureAmp(dsp::Envelope& env, Layer l) const noexcept KM_REALTIME {
    const double attack = 0.001 * params_.get(pid::layer(l, LayerSlot::AmpAttack));
    const double hold = layerHoldSeconds(params_, l, bpm_);
    const double decay = 0.001 * params_.get(pid::layer(l, LayerSlot::AmpDecay));
    const float tension = params_.get(pid::layer(l, LayerSlot::AmpTension));
    const dsp::EnvSegment segs[] = {{attack, 1.0f, 0.0f}, {hold, 1.0f, 0.0f}, {decay, 0.0f, tension}};
    env.setStart(0.0f);
    env.setSegments(segs, 3);
    env.noteOn();
}

void KickVoice::noteOn(int midiNote, int velocity) noexcept KM_REALTIME {
    const dsp::ScopedNoDenormals noDenormals; // the latency priming below renders whole sub-blocks
    // Overlapping note: every sounding core keeps going inside process() for the declick time on a
    // weight ramp to zero while the new kick starts on a free core. Nothing is rendered here beyond
    // latency priming. A core that was still fading in turns around from the weight it has reached,
    // a core already fading out keeps its schedule (or restarts from its weight if declickMs changed):
    // no weight jumps and the weights add up to one (D-235).
    // A core that has not sounded yet (two note-ons on one timestamp) has nothing to fade: drop it.
    for (auto& c : cores_)
        if (c.active && !c.emitted) c.active = false;
    bool others = false;
    for (const auto& c : cores_) others = others || c.active;
    if (others && !fadeBuf_.empty()) {
        const double declick = 0.001 * std::clamp(static_cast<double>(params_.get(pid::kDeclickMs)), 2.0, 5.0);
        const std::size_t len =
            std::max<std::size_t>(1, std::min(fadeBuf_.size(), static_cast<std::size_t>(std::lround(declick * sampleRate_))));
        for (auto& c : cores_) {
            if (!c.active) continue;
            if (c.fade == Core::Fade::Out && c.fadeLen == len) continue; // keeps its schedule
            // Turns around (fading in or steady) or restarts for a changed declick time, from the
            // weight it has reached: no weight jumps and the out weights still add up to one.
            c.startWeight = currentWeight(c);
            c.fade = Core::Fade::Out;
            c.fadePos = 0;
            c.fadeLen = len;
        }
        cur_ = acquireCore();
        cores_[cur_].fade = Core::Fade::In;
        cores_[cur_].fadePos = 0;
        cores_[cur_].fadeLen = len;
    } else {
        // Idle voice, or not prepared (no fade buffer): the current core starts again, hard cut.
        for (std::size_t i = 0; i < cores_.size(); ++i)
            if (i != cur_) cores_[i].active = false;
        cores_[cur_].fade = Core::Fade::Steady;
    }
    startCore(cores_[cur_], midiNote, velocity);
}

void KickVoice::startCore(Core& c, int midiNote, int velocity) noexcept KM_REALTIME {
    const auto& p = params_;
    double lengthSec = p.get(pid::kVoiceLengthSec);
    auto envelopeEnd = [&](Layer l) {
        return 0.001 * p.get(pid::layer(l, LayerSlot::AmpAttack)) + layerHoldSeconds(p, l, bpm_) +
               0.001 * p.get(pid::layer(l, LayerSlot::AmpDecay));
    };

    for (std::uint32_t i = 0; i < pid::kNumOscLayers; ++i) {
        const auto l = static_cast<Layer>(i);
        auto& L = c.layers[i];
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
        if (L.on && layerInBeats(p, l)) lengthSec = std::max(lengthSec, envelopeEnd(l));
    }

    auto& N = c.noise;
    N.on = p.getBool(pid::layer(Layer::Noise, LayerSlot::Enabled));
    N.gain = dbToGain(p.get(pid::layer(Layer::Noise, LayerSlot::Level)));
    N.seed = static_cast<std::uint32_t>(p.getInt(pid::layer(Layer::Noise, LayerSlot::NoiseSeed))) + 1u;
    N.state = N.seed * 2654435761u + 1u;
    if (N.state == 0) N.state = 1;
    N.hpG = onePoleCoeff(p.get(pid::layer(Layer::Noise, LayerSlot::NoiseLowCut)), sampleRate_);
    N.lpG = onePoleCoeff(p.get(pid::layer(Layer::Noise, LayerSlot::NoiseHighCut)), sampleRate_);
    N.hpS = N.lpS = 0.0f;
    N.amp.reset();
    configureAmp(N.amp, Layer::Noise);
    if (N.on && layerInBeats(p, Layer::Noise)) lengthSec = std::max(lengthSec, envelopeEnd(Layer::Noise));

    const int buckets = p.getInt(pid::kVelBuckets);
    bucket_ = velocityBucket(velocity, buckets);
    const double driveDb = static_cast<double>(p.get(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive))) +
                           static_cast<double>(timbreDriveOffsetDb(bucket_, buckets, p.get(pid::kVelTimbreDepth)));
    c.clipOn = p.getBool(pid::fx(pid::Fx::BusClip, pid::kFxEnabled));
    // D-018, D-089, D-236: the bus clipper is one Tanh stage. Its live quality is the stage's own
    // verdict, liveQuality(busLevel): the level it sees is the bus peak (the sum of the enabled
    // layer gains, an upper bound of the layer sum before the clipper) times the drive, against
    // Tanh::kLiveHqSwitchLevel (+3 dB). Up to kBusPeakAllowance the peak counts as 1 (the default
    // kick sums to 1.71), above it in units of the allowance. Up to and including +3 dB of drive the
    // stage gets the largest float not above the threshold, so at exactly +3 dB it still reads Live;
    // NaN gives LiveHq, as in liveQualityForGain().
    static_assert(dsp::smallSignalGain<dsp::shape::Tanh>() == 1.0 &&
                  dsp::shape::Tanh::kLiveHqSwitchLevel == dsp::kLiveHqGainThreshold);
    double busPeak = (N.on ? static_cast<double>(N.gain) : 0.0);
    for (const auto& L : c.layers) busPeak += (L.on ? static_cast<double>(L.gain) : 0.0);
    c.busLevel = static_cast<float>(std::max(1.0, busPeak / kBusPeakAllowance));
    const float drive = clipperDrive(driveDb);
    const float ceiling = dbToGain(p.get(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling)));
    for (auto* chain : {&c.clipMain, &c.clipHq}) {
        chain->stage<0>().setDrive(drive);
        chain->stage<0>().setOutputGain(ceiling);
    }
    c.hq = usesHqSwitch(quality_) && c.clipMain.liveQuality(static_cast<double>(c.busLevel)) == dsp::RenderQuality::LiveHq;
    auto& clip = c.clip();
    clip.reset();
    c.playbackGain = velocityGain(velocity, p.get(pid::kVelGainDepth)) * dbToGain(p.get(pid::kMasterGain));
    playbackGain_ = c.playbackGain;

    c.dc.prepare(sampleRate_, 0, p.get(pid::fx(pid::Fx::Output, pid::kOutDcHz))); // sets the cutoff and resets
    c.lengthSamples = std::llround(lengthSec * sampleRate_);
    c.active = true;
    c.emitted = false;

    // Latency compensation: drop whole samples and top a fractional IIR latency up to the next
    // whole sample with a Thiran allpass (delay d in [0.5, 1.5), its best-conditioned range).
    std::size_t drop = 0;
    c.fracOn = false;
    c.fracX1 = c.fracY1 = 0.0f;
    if (c.clipOn) {
        const double latency = clip.latencyExact();
        const double whole = std::round(latency);
        if (std::abs(latency - whole) < 1e-6) {
            drop = static_cast<std::size_t>(whole);
        } else {
            drop = static_cast<std::size_t>(std::floor(latency + 1.5));
            const double d = static_cast<double>(drop) - latency;
            c.fracA = static_cast<float>((1.0 - d) / (1.0 + d));
            c.fracOn = true;
        }
    }
    c.renderPos = -static_cast<std::int64_t>(drop);
    c.pendingPos = kSubBlock;
    while (drop > 0) {
        renderSubBlock(c, c.pending.data());
        const std::size_t take = std::min(drop, kSubBlock);
        c.pendingPos = take;
        drop -= take;
    }
}

void KickVoice::renderSubBlock(Core& c, float* out) noexcept KM_REALTIME {
    constexpr std::size_t n = kSubBlock;
    std::fill_n(out, n, 0.0f);
    if (!c.active) return;
    if (c.renderPos >= c.lengthSamples) {
        c.active = false;
        return;
    }
    ++subBlocks_;
    bool sounding = false;
    for (auto& L : c.layers) {
        if (!L.on || L.amp.finished()) continue; // finished layers cost nothing
        sounding = true;
        L.pitch.process(pitchBuf_.data(), n);
        const auto base = static_cast<float>(L.baseHz);
        // base x semitonesToRatio(pitch) through the block exp2 (D-148: same bits, vectorised on MSVC too).
        for (std::size_t i = 0; i < n; ++i) freqBuf_[i] = pitchBuf_[i] * (1.0f / 12.0f);
        dsp::fastmath::exp2(freqBuf_.data(), freqBuf_.data(), n);
        for (std::size_t i = 0; i < n; ++i) freqBuf_[i] = base * freqBuf_[i];
        L.osc.process(freqBuf_.data(), oscBuf_.data(), n);
        L.amp.process(ampBuf_.data(), n);
        for (std::size_t i = 0; i < n; ++i) out[i] += oscBuf_[i] * ampBuf_[i] * L.gain;
    }
    auto& N = c.noise;
    if (N.on && !N.amp.finished()) {
        sounding = true;
        N.amp.process(ampBuf_.data(), n);
        for (std::size_t i = 0; i < n; ++i) {
            N.state ^= N.state << 13; // xorshift32: seeded, deterministic
            N.state ^= N.state >> 17;
            N.state ^= N.state << 5;
            const float white = static_cast<float>(N.state) * (2.0f / 4294967296.0f) - 1.0f;
            // TPT one-poles: low-pass state for the high-pass (x - lp) and a second low-pass.
            const float v1 = (white - N.hpS) * N.hpG;
            const float lpOfX = v1 + N.hpS;
            N.hpS = lpOfX + v1;
            const float hp = white - lpOfX;
            const float v2 = (hp - N.lpS) * N.lpG;
            const float lp = v2 + N.lpS;
            N.lpS = lp + v2;
            out[i] += lp * ampBuf_[i] * N.gain;
        }
    }
    // DC blocker before the final clipper (BRIEF 6.3): the clipper then bounds the output to the ceiling.
    c.dc.process(out, n);
    if (c.clipOn) {
        c.clip().process(out, n);
        if (c.fracOn) {
            const float a = c.fracA;
            float x1 = c.fracX1, y1 = c.fracY1;
            for (std::size_t i = 0; i < n; ++i) {
                const float x = out[i];
                const float y = a * x + x1 - a * y1;
                x1 = x;
                y1 = y;
                out[i] = y;
            }
            c.fracX1 = x1;
            c.fracY1 = y1;
        }
    }

    // voice.length: linear fade over the last kEndFadeSeconds, exactly zero from the length on.
    const auto fadeStart = static_cast<double>(c.lengthSamples) - endFadeSamples_;
    if (static_cast<double>(c.renderPos + static_cast<std::int64_t>(n)) > fadeStart) {
        for (std::size_t i = 0; i < n; ++i) {
            const double remaining =
                static_cast<double>(c.lengthSamples - (c.renderPos + static_cast<std::int64_t>(i)));
            const double g = std::clamp(remaining / endFadeSamples_, 0.0, 1.0);
            out[i] = static_cast<float>(static_cast<double>(out[i]) * g);
        }
    }
    c.renderPos += static_cast<std::int64_t>(n);

    if (!sounding) {
        // Every envelope has finished: once the DC blocker, the clipper's filters and the allpass
        // have settled, the core is idle.
        float peak = 0.0f;
        for (std::size_t i = 0; i < n; ++i) peak = std::max(peak, std::abs(out[i]));
        if (peak < kIdleLevel) {
            std::fill_n(out, n, 0.0f);
            c.active = false;
        }
    }
}

void KickVoice::renderCore(Core& c, float* out, std::size_t n) noexcept KM_REALTIME {
    std::size_t written = 0;
    while (written < n) {
        if (c.pendingPos >= kSubBlock) {
            renderSubBlock(c, c.pending.data());
            c.pendingPos = 0;
        }
        const std::size_t take = std::min(n - written, kSubBlock - c.pendingPos);
        std::copy_n(c.pending.data() + c.pendingPos, take, out + written);
        c.pendingPos += take;
        written += take;
    }
}

void KickVoice::processTimbre(float* out, std::size_t n) noexcept KM_REALTIME {
    const dsp::ScopedNoDenormals noDenormals;
    dropFades(); // the cacheable render is the current note alone (D-235)
    renderCore(cores_[cur_], out, n);
    cores_[cur_].emitted = cores_[cur_].emitted || n > 0;
}

void KickVoice::process(float* out, std::size_t n) noexcept KM_REALTIME {
    const dsp::ScopedNoDenormals noDenormals; // also covers the gain and crossfade loops below
    std::size_t sounding = 0;
    for (const auto& c : cores_) sounding += c.active ? 1u : 0u;
    Core& cur = cores_[cur_];
    if (sounding <= 1 && (!cur.active || cur.fade == Core::Fade::Steady) &&
        (sounding == 0 || cur.active)) {
        // One steady core (or silence): render straight into the output.
        renderCore(cur, out, n);
        cur.emitted = cur.emitted || n > 0;
        const float g = cur.playbackGain;
        for (std::size_t i = 0; i < n; ++i) out[i] = out[i] * g;
    } else {
        // Crossfade: every sounding core renders a chunk at a time and is added at its weight.
        std::fill_n(out, n, 0.0f);
        const std::size_t chunk = std::max<std::size_t>(1, fadeBuf_.size());
        for (std::size_t at = 0; at < n; at += chunk) {
            const std::size_t m = std::min(chunk, n - at);
            for (auto& c : cores_) {
                if (!c.active) continue;
                const std::size_t take = c.fade == Core::Fade::Out ? std::min(m, c.fadeLen - c.fadePos) : m;
                renderCore(c, fadeBuf_.data(), take);
                c.emitted = c.emitted || take > 0;
                const float inv = 1.0f / static_cast<float>(c.fadeLen + 1);
                for (std::size_t i = 0; i < take; ++i) {
                    float w = 1.0f;
                    if (c.fade == Core::Fade::In) {
                        w = static_cast<float>(c.fadePos + 1) * inv;
                        if (++c.fadePos >= c.fadeLen) c.fade = Core::Fade::Steady;
                    } else if (c.fade == Core::Fade::Out) {
                        w = c.startWeight * (1.0f - static_cast<float>(c.fadePos + 1) * inv);
                        ++c.fadePos;
                    }
                    out[at + i] += fadeBuf_[i] * c.playbackGain * w;
                }
                if (c.fade == Core::Fade::Out && c.fadePos >= c.fadeLen) c.active = false;
            }
        }
    }
    for (std::size_t k = 0; k < n; ++k) out[k] = std::clamp(out[k], -kSafetyCeiling, kSafetyCeiling);
}

} // namespace km::engine
