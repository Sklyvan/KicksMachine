#include "engine/KickVoice.h"

#include "dsp/Denormals.h"
#include "dsp/FastMath.h"
#include "dsp/FastMathBlock.h"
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
    kernel_ = quality == dsp::RenderQuality::Reference ? &dsp::SincKernel::reference() : &dsp::SincKernel::live();
    constexpr int sub = static_cast<int>(kSubBlock);
    auto prepareInst = [&](LayerInst& L) {
        L.osc.prepare(sampleRate_, sub);
        L.pitch.prepare(sampleRate_, sub);
        L.amp.prepare(sampleRate_, sub);
        L.rp.setKernel(kernel_);
    };
    for (auto& c : cores_) {
        for (auto& l : c.layers) prepareInst(l);
        for (auto& h : c.hits) prepareInst(h);
        c.noise.amp.prepare(sampleRate_, sub);
        c.clipMain.prepare(sampleRate_, sub, quality_);
        if (usesHqSwitch(quality_)) c.clipHq.prepare(sampleRate_, sub, dsp::RenderQuality::LiveHq);
        c.hq = false;
        c.dc.prepare(sampleRate_, sub, params_.get(pid::fx(pid::Fx::Output, 3)));
        c.hitHist.assign(kHitHistory, 0.0f);
    }
    endFadeSamples_ = std::max(1.0, kEndFadeSeconds * sampleRate_);
    fadeBuf_.assign(static_cast<std::size_t>(std::ceil(kMaxDeclickSeconds * sampleRate_)) + 1, 0.0f);
    reset();
}

void KickVoice::resetCore(Core& c) noexcept {
    auto resetInst = [](LayerInst& L) {
        L.on = false;
        L.osc.reset();
        L.pitch.reset();
        L.amp.reset();
    };
    for (auto& l : c.layers) resetInst(l);
    for (auto& h : c.hits) resetInst(h);
    c.noise.on = false;
    c.noise.amp.reset();
    c.noise.hpS = c.noise.lpS = 0.0f;
    c.clipMain.reset();
    c.clipHq.reset();
    c.dc.reset();
    c.fracX1 = c.fracY1 = 0.0f;
    c.active = false;
    c.pendingLen = c.pendingPos = kSubBlock;
    c.gridSounding = false;
    c.gridPeak = 0.0f;
    c.sharedHits = 0;
    c.hitWritten = 0;
}

void KickVoice::reset() noexcept {
    for (auto& c : cores_) resetCore(c);
    cur_ = 0;
    fadeLen_ = fadePos_ = 0;
    lastNewOut_ = lastOldOut_ = 0.0f;
    residual_ = residualStep_ = 0.0f;
    residualLeft_ = 0;
}

void KickVoice::setParams(const ParamValues& values) noexcept { params_.assignQuantised(values); }

void KickVoice::setTempo(double bpm) noexcept { bpm_ = quantiseBpm(bpm); }

int KickVoice::activeLayerCount() const noexcept {
    const Core& c = cores_[cur_];
    if (!c.active) return 0;
    int n = 0;
    for (const auto& L : c.layers) n += (L.on && (L.repitch ? L.baseEnd < 0 : !L.amp.finished())) ? 1 : 0;
    n += (c.noise.on && !c.noise.amp.finished()) ? 1 : 0;
    return n;
}

int KickVoice::clipOversampling() const noexcept { return cores_[cur_].clip().oversampler().factor(); }

std::int64_t KickVoice::repitchBaseSamplesRendered() const noexcept {
    const Core& c = cores_[cur_];
    std::int64_t n = 0;
    for (const auto& L : c.layers) n += (L.on && L.repitch) ? L.rp.baseSamplesRendered() : 0;
    for (const auto& L : c.hits) n += (L.on && L.repitch) ? L.rp.baseSamplesRendered() : 0;
    return n;
}

void KickVoice::configureAmp(dsp::Envelope& env, Layer l, double timeScale) const noexcept {
    const double attack = 0.001 * params_.get(pid::layer(l, LayerSlot::AmpAttack)) * timeScale;
    const double hold = layerHoldSeconds(params_, l, bpm_) * timeScale;
    const double decay = 0.001 * params_.get(pid::layer(l, LayerSlot::AmpDecay)) * timeScale;
    const float tension = params_.get(pid::layer(l, LayerSlot::AmpTension));
    const dsp::EnvSegment segs[] = {{attack, 1.0f, 0.0f}, {hold, 1.0f, 0.0f}, {decay, 0.0f, tension}};
    env.setStart(0.0f);
    env.setSegments(segs, 3);
    env.noteOn();
}

double KickVoice::startInstance(LayerInst& L, Layer l, int midiNote, double extraSemis, float gainMul,
                                std::int64_t startAt) noexcept {
    const auto& p = params_;
    L.on = true;
    L.gain = dbToGain(p.get(pid::layer(l, LayerSlot::Level))) * gainMul;
    L.startAt = startAt;
    L.baseRendered = 0;
    L.baseEnd = -1;

    // Render and repitch (D-080): synthesise at the base note (the layer's fixed note, where key
    // tracking is neutral) and read back at ratio 2^(semis / 12). Semitones beyond the varispeed
    // range move the base note instead, so the pitch is still exact. Range: -24 to +24 semitones
    // (ratio 1/4 to 4) in Reference, -24 to +12 (1/4 to 2) live, where pitching up costs the ratio
    // in synthesis and taps on the audio thread (D-083).
    double ratio = 1.0;
    double synthNote = layerBaseNote(p, l, midiNote) + extraSemis;
    L.repitch = false;
    if (p.getBool(pid::layer(l, LayerSlot::Repitch))) {
        const double fixed = p.get(pid::layer(l, LayerSlot::FixedNote));
        const double semis = p.get(pid::layer(l, LayerSlot::KeyTrack)) * (static_cast<double>(midiNote) - fixed) + extraSemis;
        const double maxUp =
            quality_ == dsp::RenderQuality::Reference ? kMaxRepitchSemitones : kMaxLiveRepitchUpSemitones;
        const double varispeed = std::clamp(semis, -kMaxRepitchSemitones, maxUp);
        synthNote = layerBaseNote(p, l, static_cast<int>(fixed)) + (semis - varispeed);
        if (varispeed != 0.0) {
            ratio = std::exp2(varispeed / 12.0);
            L.repitch = true;
            L.rp.start(ratio);
        }
    }
    L.synthHz = std::clamp(midiNoteHz(synthNote), 1.0, 0.45 * sampleRate_);

    L.osc.reset();
    L.osc.setWaveform(waveformFor(p.getInt(pid::layer(l, LayerSlot::Waveform))));
    L.osc.setStartPhase(p.get(pid::layer(l, LayerSlot::StartPhase)));
    L.osc.noteOn();
    L.pitch.reset();
    L.pitch.setStart(p.get(pid::layer(l, LayerSlot::PitchStart)));
    // Envelope times are stretched by the ratio in the base render, so after varispeed the pitch
    // drop and the amplitude envelope (and with them the kick length and any beat-locked hold) are
    // the same at every note; only the rendered waveform is repitched (D-080).
    const dsp::EnvSegment pitchSeg{0.001 * p.get(pid::layer(l, LayerSlot::PitchTime)) * ratio, 0.0f,
                                   p.get(pid::layer(l, LayerSlot::PitchTension))};
    L.pitch.setSegments(&pitchSeg, 1);
    L.pitch.noteOn();
    L.amp.reset();
    configureAmp(L.amp, l, ratio);
    return 0.001 * (p.get(pid::layer(l, LayerSlot::AmpAttack)) + p.get(pid::layer(l, LayerSlot::AmpDecay))) +
           layerHoldSeconds(p, l, bpm_);
}

void KickVoice::noteOn(int midiNote, int velocity) noexcept {
    dsp::ScopedNoDenormals noDenormals; // latency priming renders here
    // Overlapping note: the sounding core keeps going inside process() for the declick time while
    // the new kick starts on the other core. Nothing is rendered here beyond latency priming.
    // A note-on during a running crossfade: only two cores exist, so one of the two sounding kicks
    // must make room. Keep the louder-weighted one and fade it out from the weight it has now (not
    // from full weight), and start the new kick on the other core. The dropped kick had at most half
    // weight, and early or late in a fade (the common case) nearly none. Its last output value is
    // not cut: it ramps to zero over the new declick time (residual fade), on top of any residual
    // still running.
    const bool fading = fadePos_ < fadeLen_;
    const bool started = fading && fadePos_ > 0; // the crossfade has produced output already
    const double wCur = fading ? static_cast<double>(fadePos_) / static_cast<double>(fadeLen_ + 1) : 1.0;
    fadeLen_ = fadePos_ = 0;
    if ((cores_[cur_].active || fading) && !fadeBuf_.empty()) {
        const double declick = 0.001 * std::clamp(static_cast<double>(params_.get(pid::kDeclickMs)), 2.0, 5.0);
        fadeLen_ = std::min(fadeBuf_.size(), static_cast<std::size_t>(std::lround(declick * sampleRate_)));
        float dropped = 0.0f;
        if (fading && wCur < 0.5) {
            oldGain_ = static_cast<float>(oldGain_ * (1.0 - wCur)); // keep the fading core, reuse cur_
            dropped = started ? lastNewOut_ : 0.0f;
        } else {
            oldGain_ = static_cast<float>(playbackGain_ * wCur);
            cur_ ^= 1u;
            dropped = started ? lastOldOut_ : 0.0f;
        }
        if (dropped != 0.0f) {
            residual_ = (residualLeft_ > 0 ? residual_ : 0.0f) + dropped;
            residualLeft_ = std::max<std::size_t>(fadeLen_, 1);
            residualStep_ = residual_ / static_cast<float>(residualLeft_); // reaches zero on the last sample
        }
    }
    startCore(cores_[cur_], midiNote, velocity);
}

void KickVoice::startCore(Core& c, int midiNote, int velocity) noexcept {
    const auto& p = params_;
    double lengthSec = p.get(pid::kVoiceLengthSec);

    for (std::uint32_t i = 0; i < pid::kNumOscLayers; ++i) {
        const auto l = static_cast<Layer>(i);
        auto& L = c.layers[i];
        if (!p.getBool(pid::layer(l, LayerSlot::Enabled))) {
            L.on = false;
            continue;
        }
        const double end = startInstance(L, l, midiNote, 0.0, 1.0f, 0);
        if (layerInBeats(p, l)) lengthSec = std::max(lengthSec, end);
    }

    // Punch retrigger (D-081): hit k (1..count) starts k * offset beats after the note, the same
    // punch with its own level and pitch offset; tempo-locked in output time, also when repitched.
    const bool retrig = p.getBool(pid::retrig(pid::RetrigSlot::Enabled)) && c.layers[static_cast<std::size_t>(Layer::Punch)].on;
    const int hits = retrig ? std::clamp(p.getInt(pid::retrig(pid::RetrigSlot::Count)), 1, kMaxRetriggers) : 0;
    const double stepSec = beatsToSeconds(p.get(pid::retrig(pid::RetrigSlot::OffsetBeats)), bpm_);
    const float hitGain = dbToGain(p.get(pid::retrig(pid::RetrigSlot::Level)));
    const double hitSemis = p.get(pid::retrig(pid::RetrigSlot::Pitch));
    for (int k = 0; k < kMaxRetriggers; ++k) {
        auto& H = c.hits[static_cast<std::size_t>(k)];
        if (k >= hits) {
            H.on = false;
            continue;
        }
        const double startSec = static_cast<double>(k + 1) * stepSec;
        const auto startAt = std::llround(startSec * sampleRate_);
        const double end = startInstance(H, Layer::Punch, midiNote, hitSemis, hitGain, startAt);
        lengthSec = std::max(lengthSec, static_cast<double>(startAt) / sampleRate_ + end);
    }
    // Every hit is the same punch instance (same note, pitch offset, level and envelopes), only
    // started later, so its samples by hit-local time are those of the first hit (D-084). A hit
    // replays them while the history still holds what it reads: it starts at most kHitHistory -
    // kSubBlock samples after the first. Start times grow with k, so the replaying hits are
    // hits[1..sharedHits]; later ones render themselves (D-110).
    c.hitWritten = 0;
    c.hitAmpLen = hits > 0 ? static_cast<std::int64_t>(c.hits[0].amp.samplesToFinish()) : 0;
    c.sharedHits = 0;
    if (sharedHits_ && !c.hitHist.empty()) {
        constexpr auto maxLag = static_cast<std::int64_t>(kHitHistory - kSubBlock);
        while (c.sharedHits + 1 < static_cast<std::size_t>(hits) &&
               c.hits[c.sharedHits + 1].startAt - c.hits[0].startAt <= maxLag)
            ++c.sharedHits;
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
    configureAmp(N.amp, Layer::Noise, 1.0);
    if (N.on && layerInBeats(p, Layer::Noise)) {
        lengthSec = std::max(lengthSec, 0.001 * (p.get(pid::layer(Layer::Noise, LayerSlot::AmpAttack)) +
                                                 p.get(pid::layer(Layer::Noise, LayerSlot::AmpDecay))) +
                                            layerHoldSeconds(p, Layer::Noise, bpm_));
    }

    const int buckets = p.getInt(pid::kVelBuckets);
    bucket_ = velocityBucket(velocity, buckets);
    const float driveDb = p.get(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive)) +
                          timbreDriveOffsetDb(bucket_, buckets, p.get(pid::kVelTimbreDepth));
    c.clipOn = p.getBool(pid::fx(pid::Fx::BusClip, pid::kFxEnabled));
    c.hq = usesHqSwitch(quality_) && driveDb > kHqDriveThresholdDb;
    auto& clip = c.clip();
    auto& shaper = clip.stage<0>();
    shaper.setDrive(dbToGain(driveDb));
    shaper.setOutputGain(dbToGain(p.get(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling))));
    clip.reset();
    playbackGain_ = velocityGain(velocity, p.get(pid::kVelGainDepth)) * dbToGain(p.get(pid::kMasterGain));

    c.dc.prepare(sampleRate_, 0, p.get(pid::fx(pid::Fx::Output, 3))); // sets the cutoff and resets
    c.lengthSamples = std::llround(lengthSec * sampleRate_);
    c.active = true;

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
    c.layerPos = 0;
    c.renderPos = -static_cast<std::int64_t>(drop);
    c.pendingLen = c.pendingPos = kSubBlock;
    // Priming renders exactly the dropped latency samples (D-084), in chunks of at most kSubBlock
    // on the core's 32-sample grid in layer time. When the priming ends inside a grid sub-block, the
    // next render completes it (renderCore). Every stage runs sample by sample, so the chunk sizes
    // do not change the samples, and lifetime decisions are taken per whole grid sub-block, so the
    // output is the same as rendering a whole first sub-block at note-on (D-110), without the up to
    // 31 extra samples of render in the note-on block.
    while (drop > 0) {
        const std::size_t take = std::min(drop, kSubBlock);
        renderSubBlock(c, c.pending.data(), take);
        drop -= take;
    }
}

void KickVoice::renderSynth(LayerInst& L, float* dst, std::size_t n) noexcept {
    L.pitch.process(pitchBuf_.data(), n);
    // Block forms of base * semitonesToRatio(pitch) and osc * amp * gain: the same bits, vectorised
    // on every compiler (D-112).
    dsp::fastmath::semitonesToRatioTimes(pitchBuf_.data(), static_cast<float>(L.synthHz), freqBuf_.data(), n);
    L.osc.process(freqBuf_.data(), oscBuf_.data(), n);
    L.amp.process(ampBuf_.data(), n);
    dsp::fastmath::multiply3(oscBuf_.data(), ampBuf_.data(), L.gain, dst, n);
    L.baseRendered += static_cast<std::int64_t>(n);
    if (L.baseEnd < 0 && L.amp.finished()) L.baseEnd = L.baseRendered;
}

bool KickVoice::instanceDone(const LayerInst& L) const noexcept {
    if (L.repitch) {
        // Finished once the base envelope has ended and the kernel has read past its last sample.
        const double halfWidth = 0.5 * static_cast<double>(kernel_->taps()) * std::max(1.0, L.rp.ratio());
        return L.baseEnd >= 0 && L.rp.position() > static_cast<double>(L.baseEnd) + halfWidth;
    }
    return L.amp.finished(); // finished layers cost nothing
}

bool KickVoice::renderInstance(LayerInst& L, std::int64_t layerPos, float* out, std::size_t len) noexcept {
    const auto n = static_cast<std::int64_t>(len);
    if (!L.on) return false;
    if (L.startAt >= layerPos + n) return true; // a retrigger hit still to come
    if (instanceDone(L)) return false;
    const auto off = static_cast<std::size_t>(std::max<std::int64_t>(0, L.startAt - layerPos));
    const std::size_t m = len - off;
    if (L.repitch) {
        L.rp.process([this, &L](float* d, std::size_t k) { renderSynth(L, d, k); }, instBuf_.data(), m);
    } else {
        renderSynth(L, instBuf_.data(), m);
    }
    for (std::size_t i = 0; i < m; ++i) out[off + i] += instBuf_[i];
    instOff_ = off;
    instLen_ = m;
    return true;
}

bool KickVoice::addSharedHit(const Core& c, const LayerInst& H, float* out, std::size_t len) const noexcept {
    // The same decisions renderInstance(H) would take, from H's own hit-local time tau (the outputs
    // it would have produced): hits[0] is ahead of H by their start difference, so it has already
    // recorded H's samples for this sub-block.
    const auto n = static_cast<std::int64_t>(len);
    if (!H.on) return false;
    if (H.startAt >= c.layerPos + n) return true; // still to come
    const std::int64_t tau = std::max<std::int64_t>(0, c.layerPos - H.startAt);
    const LayerInst& first = c.hits[0];
    if (H.repitch) {
        // instanceDone() at count = tau. If hits[0] does not know its envelope end yet, neither would
        // H (it pulls no further ahead than hits[0] has), so H is not done.
        const double halfWidth = 0.5 * static_cast<double>(kernel_->taps()) * std::max(1.0, H.rp.ratio());
        if (first.baseEnd >= 0 &&
            static_cast<double>(tau) * H.rp.ratio() > static_cast<double>(first.baseEnd) + halfWidth)
            return false;
    } else if (tau >= c.hitAmpLen) {
        return false; // amp.finished() after tau samples
    }
    const auto off = static_cast<std::size_t>(std::max<std::int64_t>(0, H.startAt - c.layerPos));
    // Past what hits[0] recorded (it has finished), H's samples are exact zeros: adding them changes
    // nothing, so they are skipped.
    const auto m = static_cast<std::size_t>(
        std::clamp<std::int64_t>(c.hitWritten - tau, 0, static_cast<std::int64_t>(len - off)));
    const float* hist = c.hitHist.data();
    constexpr std::size_t mask = kHitHistory - 1;
    for (std::size_t i = 0; i < m; ++i)
        out[off + i] += hist[static_cast<std::size_t>(tau + static_cast<std::int64_t>(i)) & mask];
    return true;
}

void KickVoice::renderSubBlock(Core& c, float* out, std::size_t n) noexcept {
    constexpr auto gridMask = static_cast<std::int64_t>(kSubBlock - 1);
    std::fill_n(out, n, 0.0f);
    if (!c.active) return;
    // Lifetime decisions belong to the 32-sample grid in layer time (D-110): the length check and
    // the sub-block count at a grid start, the idle check over a whole grid sub-block.
    if ((c.layerPos & gridMask) == 0) {
        if (c.renderPos >= c.lengthSamples) {
            c.active = false;
            return;
        }
        ++subBlocks_;
        c.gridSounding = false;
        c.gridPeak = 0.0f;
    }
    bool sounding = false;
    for (auto& L : c.layers) sounding = renderInstance(L, c.layerPos, out, n) || sounding;
    if (c.sharedHits > 0) {
        // hits[0] renders and records by hit-local time; hits[1..sharedHits] replay it delayed, the
        // later ones render themselves (D-084, D-110): the same values added in the same order as
        // rendering every hit.
        auto& first = c.hits[0];
        instLen_ = 0;
        sounding = renderInstance(first, c.layerPos, out, n) || sounding;
        if (instLen_ > 0) {
            const std::int64_t tau = c.layerPos + static_cast<std::int64_t>(instOff_) - first.startAt;
            float* hist = c.hitHist.data();
            constexpr std::size_t mask = kHitHistory - 1;
            for (std::size_t i = 0; i < instLen_; ++i)
                hist[static_cast<std::size_t>(tau + static_cast<std::int64_t>(i)) & mask] = instBuf_[i];
            c.hitWritten = tau + static_cast<std::int64_t>(instLen_);
        }
        for (std::size_t k = 1; k < c.hits.size(); ++k) {
            sounding = (k <= c.sharedHits ? addSharedHit(c, c.hits[k], out, n)
                                          : renderInstance(c.hits[k], c.layerPos, out, n)) ||
                       sounding;
        }
    } else {
        for (auto& H : c.hits) sounding = renderInstance(H, c.layerPos, out, n) || sounding;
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
    c.layerPos += static_cast<std::int64_t>(n);

    c.gridSounding = c.gridSounding || sounding;
    if (!c.gridSounding) {
        // Every envelope has finished: once the DC blocker, the clipper's filters and the allpass
        // have settled (peak over the whole grid sub-block), the core is idle. The part of a grid
        // sub-block rendered during the priming is never output, so only this part is cleared.
        for (std::size_t i = 0; i < n; ++i) c.gridPeak = std::max(c.gridPeak, std::abs(out[i]));
        if ((c.layerPos & gridMask) == 0 && c.gridPeak < kIdleLevel) {
            std::fill_n(out, n, 0.0f);
            c.active = false;
        }
    }
}

void KickVoice::renderCore(Core& c, float* out, std::size_t n) noexcept {
    // Callers hold the denormal guard (processTimbre, process).
    std::size_t written = 0;
    while (written < n) {
        if (c.pendingPos >= c.pendingLen) {
            // Up to the next grid boundary: a whole sub-block, or the rest of the one the latency
            // priming ended in.
            c.pendingLen = kSubBlock - static_cast<std::size_t>(c.layerPos & static_cast<std::int64_t>(kSubBlock - 1));
            renderSubBlock(c, c.pending.data(), c.pendingLen);
            c.pendingPos = 0;
        }
        const std::size_t take = std::min(n - written, c.pendingLen - c.pendingPos);
        std::copy_n(c.pending.data() + c.pendingPos, take, out + written);
        c.pendingPos += take;
        written += take;
    }
}

void KickVoice::processTimbre(float* out, std::size_t n) noexcept {
    dsp::ScopedNoDenormals noDenormals;
    renderCore(cores_[cur_], out, n);
}

void KickVoice::prefetchCore(Core& c, std::size_t n) noexcept {
    // Repitch work ahead of need (D-084). Each instance may advance by its own n (what the next
    // block will consume: same work, done earlier) plus a share of a core-wide extra 2 n while its
    // lookahead fills, so a steady block costs at most its own work plus 2 n outputs' worth.
    if (!c.active) return; // ended (idle or voice.length): nothing will be read
    const auto own = static_cast<std::int64_t>(n);
    auto extra = static_cast<std::int64_t>(2 * n);
    auto run = [&](LayerInst& L) {
        if (!L.on || !L.repitch || L.startAt >= c.layerPos || instanceDone(L)) return;
        const std::int64_t used =
            L.rp.prefetch([this, &L](float* d, std::size_t k) { renderSynth(L, d, k); }, own + extra);
        extra -= std::max<std::int64_t>(0, used - own);
    };
    for (auto& L : c.layers) run(L);
    for (std::size_t k = 0; k < c.hits.size(); ++k) {
        if (k == 0 || k > c.sharedHits) run(c.hits[k]); // replaying hits have no stream of their own
    }
}

void KickVoice::process(float* out, std::size_t n) noexcept {
    dsp::ScopedNoDenormals noDenormals; // covers both cores and the repitch work ahead (prefetchCore)
    // Crossfade blocks render two cores; steady blocks also do some of the current core's future
    // repitch work, so the outgoing core has little left to do when the next note-on fades it out.
    const bool steady = fadePos_ >= fadeLen_;
    renderCore(cores_[cur_], out, n);
    if (steady) prefetchCore(cores_[cur_], n);
    const float g = playbackGain_;
    std::size_t i = 0;
    if (fadePos_ < fadeLen_) {
        // Linear crossfade: the old core keeps rendering here, one fade-length at most in total.
        Core& old = cores_[cur_ ^ 1u];
        const std::size_t m = std::min(n, fadeLen_ - fadePos_);
        renderCore(old, fadeBuf_.data(), m);
        const float inv = 1.0f / static_cast<float>(fadeLen_ + 1);
        const float lastIn = m > 0 ? out[m - 1] : 0.0f;
        for (; i < m; ++i, ++fadePos_) {
            const float r = static_cast<float>(fadePos_ + 1) * inv;
            const float o = fadeBuf_[i] * oldGain_;
            out[i] = out[i] * g * r + o * (1.0f - r);
        }
        if (m > 0) {
            // Both contributions of the last crossfade sample, for the residual fade in noteOn().
            const float r = static_cast<float>(fadePos_) * inv;
            lastNewOut_ = lastIn * g * r;
            lastOldOut_ = fadeBuf_[m - 1] * oldGain_ * (1.0f - r);
        }
        if (fadePos_ >= fadeLen_) old.active = false;
    }
    for (; i < n; ++i) out[i] = out[i] * g;
    if (residualLeft_ > 0) {
        const std::size_t m = std::min(n, residualLeft_);
        for (std::size_t k = 0; k < m; ++k) {
            residual_ -= residualStep_;
            out[k] += residual_;
        }
        residualLeft_ -= m;
        if (residualLeft_ == 0) residual_ = 0.0f;
    }
    for (std::size_t k = 0; k < n; ++k) out[k] = std::clamp(out[k], -kSafetyCeiling, kSafetyCeiling);
}

} // namespace km::engine