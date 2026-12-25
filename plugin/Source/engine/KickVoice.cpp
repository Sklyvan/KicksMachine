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

// One call of factors() covers a sub-block of the voice and a chunk of the graph.
static_assert(LevelLanes::kMaxBlock == KickVoice::kSubBlock && LevelLanes::kMaxBlock == LayerGraph::kChunk);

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
        c.graph.prepare(sampleRate_, sub, quality_);
        c.lanes.prepare(sampleRate_);
        c.dc.prepare(sampleRate_, sub, params_.get(pid::fx(pid::Fx::Output, pid::kOutDcHz)));
        c.band.prepare(sampleRate_, sub);
        c.post.prepare(sampleRate_, sub);
        c.hitHist.assign(kHitHistory, 0.0f);
    }
    // D-313: the latency ceiling of the clipper path. Live modes: the slowest tier the live policy
    // can pick (Eco 2x, Live 4x, LiveHq 8x), so the figure is the same for every mode and drive.
    // Reference: its own FIR path. Measured on prepared stages (off the audio thread).
    {
        double slowest = 0.0;
        if (quality_ == dsp::RenderQuality::Reference) {
            slowest = cores_[0].clipMain.latencyExact();
        } else {
            for (const auto q : {dsp::RenderQuality::Eco, dsp::RenderQuality::Live, dsp::RenderQuality::LiveHq}) {
                ClipChain probe;
                probe.prepare(sampleRate_, sub, q);
                slowest = std::max(slowest, probe.latencyExact());
            }
        }
        reportedLatency_ = static_cast<int>(std::ceil(slowest + clipPathExtraLatency()));
    }
    endFadeSamples_ = std::max(1.0, kEndFadeSeconds * sampleRate_);
    fadeBuf_.assign(static_cast<std::size_t>(std::ceil(kMaxDeclickSeconds * sampleRate_)) + 1, 0.0f);
    reset();
}

void KickVoice::resetCore(Core& c) noexcept KM_REALTIME {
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
    c.graph.reset();
    c.graphOn = false;
    c.lanes.reset();
    c.laneOn.fill(false);
    c.dc.reset();
    c.band.reset();
    c.post.reset();
    c.zeroX1 = c.zeroY1 = 0.0;
    c.fracX1 = c.fracY1 = 0.0f;
    c.active = false;
    c.fade = Core::Fade::Steady;
    c.emitted = false;
    c.fadePos = c.fadeLen = 0;
    c.pendingLen = c.pendingPos = kSubBlock;
    c.gridSounding = false;
    c.gridPeak = 0.0f;
    c.sharedHits = 0;
    c.hitWritten = 0;
}

void KickVoice::reset() noexcept KM_REALTIME {
    for (auto& c : cores_) resetCore(c);
    cur_ = 0;
}

void KickVoice::setParams(const ParamValues& values) noexcept KM_REALTIME {
    params_.assignQuantised(values);
    desc_ = describeGraph(params_, curves_, bellBounds_);
}

void KickVoice::setTempo(double bpm) noexcept KM_REALTIME { bpm_ = quantiseBpm(bpm); }

int KickVoice::activeLayerCount() const noexcept {
    const Core& c = cores_[cur_];
    if (!c.active) return 0;
    int n = 0;
    for (const auto& L : c.layers) n += (L.on && (L.repitch ? L.baseEnd < 0 : !L.amp.finished())) ? 1 : 0;
    n += (c.noise.on && !c.noise.amp.finished()) ? 1 : 0;
    return n;
}

int KickVoice::clipOversampling() const noexcept { return cores_[cur_].clip().oversampler().factor(); }

dsp::RenderQuality KickVoice::clipLiveQuality() const noexcept {
    return cores_[cur_].clipMain.liveQuality(static_cast<double>(cores_[cur_].busLevel));
}

std::int64_t KickVoice::repitchBaseSamplesRendered() const noexcept {
    const Core& c = cores_[cur_];
    std::int64_t n = 0;
    for (const auto& L : c.layers) n += (L.on && L.repitch) ? L.rp.baseSamplesRendered() : 0;
    for (const auto& L : c.hits) n += (L.on && L.repitch) ? L.rp.baseSamplesRendered() : 0;
    return n;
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

void KickVoice::configureAmp(dsp::Envelope& env, Layer l, double timeScale) const noexcept KM_REALTIME {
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
                                std::int64_t startAt) noexcept KM_REALTIME {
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
    // Without a kernel (prepare() never ran) a repitched layer plays at its pitch directly.
    if (kernel_ != nullptr && p.getBool(pid::layer(l, LayerSlot::Repitch))) {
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

    // The lanes of this note (D-563): the voice takes those of the layers that are on, the graph the rest.
    c.lanes.start(p, bpm_);
    std::array<double, kNumSources> peakLift{}; // highest level a lane reaches against the base level
    for (std::size_t l = 0; l < kNumSources; ++l) {
        const ParamId id = pid::layer(static_cast<Layer>(l), LayerSlot::Level);
        c.laneOn[l] = (l < c.layers.size() ? c.layers[l].on : N.on) && c.lanes.use(id, 0.0);
        peakLift[l] = c.laneOn[l] ? std::pow(10.0, static_cast<double>(highestLevelDb(p, id) - p.get(id)) / 20.0) : 1.0;
    }

    // The layer graph (D-253) is configured for this note before the clipper: its output bound
    // feeds the clipper's level (D-254 round 2).
    {
        bool on = false;
        for (std::size_t r = 0; r < kNumRoutes; ++r) on = on || desc_.activeCount(static_cast<Route>(r)) > 0;
        c.graphOn = on;
        if (on) c.graph.configure(params_, curves_, desc_, midiNote, &c.lanes);
    }

    const int buckets = p.getInt(pid::kVelBuckets);
    bucket_ = velocityBucket(velocity, buckets);
    const double driveDb = static_cast<double>(p.get(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive))) +
                           static_cast<double>(timbreDriveOffsetDb(bucket_, buckets, p.get(pid::kVelTimbreDepth)));
    c.clipOn = p.getBool(pid::fx(pid::Fx::BusClip, pid::kFxEnabled));
    // D-018, D-089, D-236: the bus clipper is one Tanh stage. Its live quality is the stage's own
    // verdict, liveQuality(busLevel): the level it sees is the bus peak (the sum of the enabled
    // layer gains and of the punch retrigger hits, an upper bound of the layer sum before the
    // clipper, D-249) times the drive, against
    // Tanh::kLiveHqSwitchLevel (+3 dB). Up to kBusPeakAllowance the peak counts as 1 (the default
    // kick sums to 1.71), above it in units of the allowance. Up to and including +3 dB of drive the
    // stage gets the largest float not above the threshold, so at exactly +3 dB it still reads Live;
    // NaN gives LiveHq, as in liveQualityForGain().
    static_assert(dsp::smallSignalGain<dsp::shape::Tanh>() == 1.0 &&
                  dsp::shape::Tanh::kLiveHqSwitchLevel == dsp::kLiveHqGainThreshold);
    // A lane counts at the highest level it reaches (D-563).
    double busPeak = (N.on ? static_cast<double>(N.gain) * peakLift[static_cast<std::size_t>(Layer::Noise)] : 0.0);
    for (std::size_t l = 0; l < c.layers.size(); ++l)
        busPeak += (c.layers[l].on ? static_cast<double>(c.layers[l].gain) * peakLift[l] : 0.0);
    for (const auto& H : c.hits)
        busPeak += (H.on ? static_cast<double>(H.gain) * peakLift[static_cast<std::size_t>(Layer::Punch)] : 0.0);
    // With the layer graph on, the bus also carries the graph's gain (gain groups, bells, effects):
    // the level walk's bound of the graph output, when it is the larger (D-254 round 2).
    if (c.graphOn) busPeak = std::max(busPeak, c.graph.outputBound());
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
    c.band.reset();
    c.post.reset();
    c.zeroX1 = c.zeroY1 = 0.0;
    c.playbackGain = velocityGain(velocity, p.get(pid::kVelGainDepth)) * dbToGain(p.get(pid::kMasterGain));
    playbackGain_ = c.playbackGain;

    c.dc.prepare(sampleRate_, 0, p.get(pid::fx(pid::Fx::Output, pid::kOutDcHz))); // sets the cutoff and resets
    c.lengthSamples = std::llround(lengthSec * sampleRate_);
    c.active = true;
    c.emitted = false;

    // Latency compensation: drop whole samples and top a fractional IIR latency up to the next
    // whole sample with a Thiran allpass (delay d in [0.5, 1.5), its best-conditioned range).
    // The layer graph (configured above) adds its latency to the clipper's, and the band-limit in
    // front of the clipper adds its DC delay (D-310).
    const bool graphOn = c.graphOn;
    const double graphLatency = graphOn ? c.graph.latency() : 0.0;
    c.graphHold = graphOn ? static_cast<std::int64_t>(c.graph.holdSamples()) : 0;
    c.holdUntil = 0;
    std::size_t drop = 0;
    c.fracOn = false;
    c.fracX1 = c.fracY1 = 0.0f;
    if (c.clipOn || graphLatency > 0.0) {
        const double latency =
            (c.clipOn ? clip.latencyExact() + clipPathExtraLatency() : 0.0) + graphLatency;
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

void KickVoice::renderSynth(LayerInst& L, float* dst, std::size_t n) noexcept KM_REALTIME {
    L.pitch.process(pitchBuf_.data(), n);
    // Block forms of base * semitonesToRatio(pitch) and osc * amp * gain: the same bits, vectorised
    // on every compiler (D-112; the exp2 itself is the D-148 block form, D-247).
    dsp::fastmath::semitonesToRatioTimes(pitchBuf_.data(), static_cast<float>(L.synthHz), freqBuf_.data(), n);
    L.osc.process(freqBuf_.data(), oscBuf_.data(), n);
    L.amp.process(ampBuf_.data(), n);
    dsp::fastmath::multiply3(oscBuf_.data(), ampBuf_.data(), L.gain, dst, n);
    L.baseRendered += static_cast<std::int64_t>(n);
    if (L.baseEnd < 0 && L.amp.finished()) L.baseEnd = L.baseRendered;
}

bool KickVoice::instanceDone(const LayerInst& L) const noexcept KM_REALTIME {
    if (L.repitch) {
        // Finished once the base envelope has ended and the kernel has read past its last sample.
        const double halfWidth = 0.5 * static_cast<double>(kernel_->taps()) * std::max(1.0, L.rp.ratio());
        return L.baseEnd >= 0 && L.rp.position() > static_cast<double>(L.baseEnd) + halfWidth;
    }
    return L.amp.finished(); // finished layers cost nothing
}

bool KickVoice::renderInstance(LayerInst& L, std::int64_t layerPos, float* out, std::size_t len) noexcept KM_REALTIME {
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

bool KickVoice::addSharedHit(const Core& c, const LayerInst& H, float* out, std::size_t len) const noexcept KM_REALTIME {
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

void KickVoice::renderSubBlock(Core& c, float* out, std::size_t n) noexcept KM_REALTIME {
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
    // Graph on: every layer renders into its own source buffer (hits into the punch's); off: all
    // into out, the original sum, but for a layer with a lane.
    std::array<float*, kNumSources> dst{};
    for (std::size_t l = 0; l < kNumSources; ++l) {
        dst[l] = out;
        if (c.graphOn || c.laneOn[l]) {
            dst[l] = srcBuf_[l].data();
            std::fill_n(dst[l], n, 0.0f);
        }
    }
    float* const punchDst = dst[static_cast<std::size_t>(Layer::Punch)];
    for (std::size_t l = 0; l < c.layers.size(); ++l) sounding = renderInstance(c.layers[l], c.layerPos, dst[l], n) || sounding;
    if (c.sharedHits > 0) {
        // hits[0] renders and records by hit-local time; hits[1..sharedHits] replay it delayed, the
        // later ones render themselves (D-084, D-110): the same values added in the same order as
        // rendering every hit.
        auto& first = c.hits[0];
        instLen_ = 0;
        sounding = renderInstance(first, c.layerPos, punchDst, n) || sounding;
        if (instLen_ > 0) {
            const std::int64_t tau = c.layerPos + static_cast<std::int64_t>(instOff_) - first.startAt;
            float* hist = c.hitHist.data();
            constexpr std::size_t mask = kHitHistory - 1;
            for (std::size_t i = 0; i < instLen_; ++i)
                hist[static_cast<std::size_t>(tau + static_cast<std::int64_t>(i)) & mask] = instBuf_[i];
            c.hitWritten = tau + static_cast<std::int64_t>(instLen_);
        }
        for (std::size_t k = 1; k < c.hits.size(); ++k) {
            sounding = (k <= c.sharedHits ? addSharedHit(c, c.hits[k], punchDst, n)
                                          : renderInstance(c.hits[k], c.layerPos, punchDst, n)) ||
                       sounding;
        }
    } else {
        for (auto& H : c.hits) sounding = renderInstance(H, c.layerPos, punchDst, n) || sounding;
    }
    auto& N = c.noise;
    float* const noiseDst = dst[static_cast<std::size_t>(Layer::Noise)];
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
            noiseDst[i] += lp * ampBuf_[i] * N.gain;
        }
    }
    for (std::size_t l = 0; l < kNumSources; ++l) {
        if (!c.laneOn[l]) continue;
        std::array<float, kSubBlock> f;
        c.lanes.factors(pid::layer(static_cast<Layer>(l), LayerSlot::Level), f.data(), n);
        for (std::size_t i = 0; i < n; ++i) dst[l][i] *= f[i];
        if (!c.graphOn)
            for (std::size_t i = 0; i < n; ++i) out[i] += dst[l][i];
    }
    bool graphLoud = false; // the graph output of this sub-block is above kGraphHoldFloor
    if (c.graphOn) {
        std::array<const float*, kNumSources> src{};
        for (std::size_t l = 0; l < pid::kNumOscLayers; ++l)
            if (c.layers[l].on) src[l] = dst[l];
        if (N.on) src[static_cast<std::size_t>(Layer::Noise)] = dst[static_cast<std::size_t>(Layer::Noise)];
        c.graph.process(src, out, n);
        float pk = 0.0f;
        for (std::size_t i = 0; i < n; ++i) pk = std::max(pk, std::abs(out[i]));
        graphLoud = pk > kGraphHoldFloor;
    }
    // DC blocker before the final clipper (BRIEF 6.3): after it, it would lift the clipped output by
    // up to 2x. The clipper bounds the output to its ceiling only at the oversampled rate and for
    // content slower than the decimator's band: the decimator takes out the harmonics above the base
    // band, so clipped wide-band onsets leave it above the ceiling (up to 1.52 x live, D-441), and
    // the limiter of D-421, outside the voice, bounds them. DC the clipper itself makes from even
    // harmonics is not removed here (D-440, BLOCKERS P4-ENG-001). The band-limit between blocker and
    // clipper keeps the oversampler's transition band empty (D-310).
    c.dc.process(out, n);
    if (c.clipOn) {
        c.band.process(out, n);
        c.clip().process(out, n);
        // After the clipper (D-356): the clipper's own floor above 0.4167 fs goes too. Reference:
        // the same band-limit again (its FIR + ADAA2 path leaves a broadband floor 80 dB under a
        // quiet signal). Live tiers: a Nyquist zero, which keeps the live latency ceiling (D-313).
        if (quality_ == dsp::RenderQuality::Reference) {
            c.post.process(out, n);
        } else {
            constexpr double r = kNyquistZeroPole, k = 0.5 * (1.0 + kNyquistZeroPole);
            double x1 = c.zeroX1, y1 = c.zeroY1;
            for (std::size_t i = 0; i < n; ++i) {
                const double x = static_cast<double>(out[i]);
                double y = k * (x + x1) - r * y1;
                if (y < 1e-30 && y > -1e-30) y = 0.0; // the pole rings at Nyquist: no denormal tail
                x1 = x;
                y1 = y;
                out[i] = static_cast<float>(y);
            }
            c.zeroX1 = x1;
            c.zeroY1 = y1;
        }
    }
    {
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

    // voice.length: linear fade over the last kEndFadeSeconds that is exactly zero on the kick's last
    // sample (length - 1) and from there on, so the delivered buffer of `length` samples ends on zero
    // (D-263; it used to reach zero one sample after the buffer, leaving 1 / 240 of the tail).
    const auto fadeStart = static_cast<double>(c.lengthSamples) - endFadeSamples_;
    if (static_cast<double>(c.renderPos + static_cast<std::int64_t>(n)) > fadeStart) {
        for (std::size_t i = 0; i < n; ++i) {
            const double remaining =
                static_cast<double>(c.lengthSamples - 1 - (c.renderPos + static_cast<std::int64_t>(i)));
            const double g = std::clamp(remaining / endFadeSamples_, 0.0, 1.0);
            out[i] = static_cast<float>(static_cast<double>(out[i]) * g);
        }
    }
    c.renderPos += static_cast<std::int64_t>(n);
    c.layerPos += static_cast<std::int64_t>(n);

    // A lane is still running (D-563). renderPos is negative during the latency priming, endSample() 0 without one.
    if (c.lanes.endSample() > 0) sounding = sounding || c.renderPos < c.lanes.endSample();

    // The graph may hold delayed signal (latency, reverb predelay, flanger delay) after the last
    // sounding source: the core counts as sounding for holdSamples() more (D-254), restarted by
    // every sub-block whose graph output is above kGraphHoldFloor (late flanger echoes, reverb
    // tails; D-254 round 2).
    if (c.graphOn) {
        if (sounding || graphLoud) c.holdUntil = c.layerPos + c.graphHold;
        if (c.layerPos < c.holdUntil) sounding = true;
    }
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

void KickVoice::renderCore(Core& c, float* out, std::size_t n) noexcept KM_REALTIME {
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

void KickVoice::processTimbre(float* out, std::size_t n) noexcept KM_REALTIME {
    const dsp::ScopedNoDenormals noDenormals;
    dropFades(); // the cacheable render is the current note alone (D-235)
    renderCore(cores_[cur_], out, n);
    cores_[cur_].emitted = cores_[cur_].emitted || n > 0;
}

void KickVoice::prefetchCore(Core& c, std::size_t n) noexcept KM_REALTIME {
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
        // Steady blocks also do some of the current core's future repitch work, so a core has
        // little left to do when a note-on fades it out (D-084). Crossfade blocks do none (D-248).
        prefetchCore(cur, n);
        // 0 + x g, as the crossfade path below adds every core to a zeroed buffer: a -0.0f sample
        // (the end fade times a negative tail) leaves both paths as +0.0f, so which path a block
        // takes, and with it the host block size, cannot change a bit (D-264).
        const float g = cur.playbackGain;
        for (std::size_t i = 0; i < n; ++i) out[i] = 0.0f + out[i] * g;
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

// ---- Slots (D-452) ----

void KickVoice::noteOnSlot(std::size_t slot, int midiNote, int velocity) noexcept KM_REALTIME {
    if (slot >= kNumCores) return;
    const dsp::ScopedNoDenormals noDenormals; // the latency priming renders sub-blocks
    cur_ = slot;
    cores_[slot].fade = Core::Fade::Steady;
    startCore(cores_[slot], midiNote, velocity);
}

void KickVoice::processSlot(std::size_t slot, float* out, std::size_t n, bool prefetch) noexcept KM_REALTIME {
    if (slot >= kNumCores) {
        std::fill_n(out, n, 0.0f);
        return;
    }
    const dsp::ScopedNoDenormals noDenormals;
    Core& c = cores_[slot];
    renderCore(c, out, n);
    c.emitted = c.emitted || n > 0;
    if (prefetch) prefetchCore(c, n);
}

void KickVoice::releaseSlot(std::size_t slot) noexcept KM_REALTIME {
    if (slot >= kNumCores) return;
    cores_[slot].active = false;
    cores_[slot].pendingLen = cores_[slot].pendingPos = kSubBlock; // nothing rendered ahead is left
}

} // namespace km::engine
