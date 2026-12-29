#pragma once
// KickVoice: monophonic kick voice driven by the parameter registry. Renders the oscillator layers
// (Tok, Tick, Punch, Tail, Rumble) and the Noise layer, each with key tracking (KeyTracking.h), a
// pitch envelope and an attack / hold / decay amplitude envelope whose hold can be given in beats
// (TempoTime.h), then the DC blocker and the bus clipper.
//
// Velocity (Velocity.h): the rendered "timbre" depends only on the velocity bucket (bus drive
// offset); the playback gain (velocity gain and master gain) is applied afterwards, so velocities in
// one bucket share one cacheable timbre buffer.
//
// Bus clipper (D-069 updates): a tanh ShaperStage inside dsp::NonlinearStage at the render quality
// given to prepare() (live IIR 4x + ADAA1, reference FIR 8x + ADAA2). Eco and Live switch to LiveHq
// (IIR 8x + ADAA1) when the effective drive is above +3 dB (D-018). Latency is compensated so every
// quality puts the onset on output sample 0: whole samples are rendered and dropped at note-on, and
// a fractional IIR latency is topped up to a whole sample with a first-order Thiran allpass.
// In front of the clipper (after the DC blocker) a band-limit low-pass (dsp::BusBandLimit, flat to
// 0.375 fs, 100 dB down from 0.4167 fs) keeps layer content out of the oversampler's transition
// band (D-310); it runs only while the clipper is on and its 1.26-sample delay joins the clipper
// latency in the compensation. reportedLatencySamples() is the constant live ceiling (D-313).
//
// Lifetime: the voice ends at voice.length (a 5 ms fade that is exactly zero on the last sample,
// length - 1, so a buffer of the kick's length ends on zero, D-263) or at the end of the longest
// beat-held layer envelope, whichever is later, or earlier when every
// amplitude envelope has finished and the output has settled below -120 dBFS. Finished layers are
// skipped; an idle voice writes zeros and does no layer work.
//
// Retrigger: the voice owns kNumCores render cores (layers, clip chains, DC blocker). A note-on
// while a core sounds starts the new kick on a free core; process() keeps rendering the old cores
// for voice.declickMs (2 to 5 ms) on a linear weight ramp from their current weight to zero while
// the new core ramps from zero to one, so a note-on never renders audio up front. A note-on during
// a running crossfade starts another core: a core that was fading in turns around and fades out
// from the weight it has reached, a core already fading out keeps its schedule, so no weight ever
// jumps (D-235). A core that has not emitted a sample when the next note-on arrives (two note-ons
// on one timestamp) is dropped, so the result is the second note alone. A core already fading
// out keeps its schedule unless declickMs changed in between: then it restarts from its current
// weight over the new length, which keeps the weights adding up to one. Only with all
// cores busy is the quietest one dropped, which with kNumCores = 3 takes a third retrigger
// inside one fade; its step is its weight times its signal.
//
// Output: process() clamps the playback output to kSafetyCeiling, a runaway guard far above the
// legal range (the true-peak output clipper, BRIEF 6.1, will own the legal ceiling).
// processTimbre() is the unclamped cacheable render of the current core.
//
// Render and repitch (P3-DSP-021, D-080): a layer with `repitch` on is synthesised at its base note
// (its fixed note, where key tracking is neutral) and read back varispeed by dsp::Repitcher at
// 2^(keyTrack * (note - fixedNote) / 12), streamed sub-block by sub-block (no up-front render).
// Envelope times are stretched by the ratio in the base render, so timing is note-independent.
// The live kernel serves Eco, Live and LiveHq, the reference kernel serves Reference. Live
// varispeed spans -24 to +12 semitones, reference -24 to +24; beyond that the base note moves (D-083).
// Steady blocks (one core, no fade) also do some of the current core's future repitch work
// (prefetch, output unchanged), so a core has little repitch work left when a note-on fades it out
// (D-084, D-248).
//
// Punch retrigger (P3-DSP-022, D-081): up to 8 extra punch hits at k * retrig.offsetBeats with
// retrig.level and retrig.pitch, each an independent punch instance (repitched like the punch).
// Every render core has its own hits and its own shared-hit history (D-084, D-110, D-248), so a
// retrigger crossfade with three sounding cores keeps each core's hits exact.
//
// Layer graph (P1-ENG-003, D-253): every core owns a LayerGraph. setParams derives the graph
// description (describeGraph); a note-on configures the core's graph with it. When the description
// runs a block, each layer renders into its own buffer (punch hits into the punch buffer), the graph
// runs the layer chains, aligns them, sums them in the fixed order and runs the bus chain; then the
// DC blocker and the bus clipper follow as before, and the graph latency is dropped at note-on with
// the clipper's. With an empty description the voice sums the layers directly, exactly as before.
//
// Level lanes (P4-ENG-003, D-563, LevelLanes.h): an enabled lane on a layer's `level` or on a shaper
// group's `outGain` moves it per sample from the note-on. Lanes on a bell's gain or frequency, a shaper's
// drive and a reverb's Mix act inside the graph (D-696, LayerGraph.h); any other target does nothing. The
// layer's factor goes onto its output, after the repitch and after the sum of the punch hits, so the curve
// has the same length at every note and the shared-hit history holds no lane. The clipper tiers and
// busPeak use the highest value a lane reaches. A core counts as sounding until its lanes have ended.
//
// Real-time: prepare() allocates and touches the registry (call it off the audio thread); afterwards
// setParams, setTempo, noteOn, reset, processTimbre and process are allocation- and lock-free, hold
// the FTZ/DAZ guard for the whole call (noteOn's latency priming included, D-154) and are marked
// KM_REALTIME (RTSan, D-232). setParams
// walks every parameter (a few microseconds): call it when parameters change or at note-on, never
// per block. Fixed 32-sample sub-blocks make the output independent of the host block size.

#include "dsp/BusBandLimit.h"
#include "dsp/DcBlocker.h"
#include "dsp/Envelope.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Realtime.h"
#include "dsp/Repitch.h"
#include "dsp/Shapers.h"
#include "engine/Curves.h"
#include "engine/LayerGraph.h"
#include "engine/LevelLanes.h"
#include "engine/ParamValues.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::engine {

/// Playback runaway guard (linear, +24 dBFS) applied by KickVoice::process(). Legal settings peak
/// near +12 dBFS (master.gain +12 dB over a 0 dB bus ceiling) plus the clipper decimator's overshoot
/// of that ceiling (up to 1.52 x on the test corpus, D-441); this only catches broken states.
inline constexpr float kSafetyCeiling = 16.0f;

class KickVoice {
public:
    static constexpr std::size_t kSubBlock = 32;
    static constexpr double kEndFadeSeconds = 0.005; ///< fade into voice.length
    static constexpr double kMaxDeclickSeconds = 0.005;
    static constexpr float kIdleLevel = 1e-6f;       ///< -120 dBFS: below this a finished voice is idle
    static constexpr float kHqDriveThresholdDb = 3.0f;
    static constexpr std::size_t kNumCores = 3;
    /// Bus peak (linear) up to which the bus clipper is judged as if the layer sum were full scale:
    /// the default kick sums to 1.71 (punch 0 dB, tail -3 dB). Above it the clipper's input peak
    /// counts, in units of this allowance (D-236).
    static constexpr double kBusPeakAllowance = 2.0;
    /// Pole of the first-order Nyquist zero after the live bus clipper (D-356):
    /// H(z) = (1 + r) / 2 (1 + z^-1) / (1 + r z^-1), unity at DC, -0.02 dB at 0.375 fs, a zero at
    /// Nyquist. It takes the clipper's float noise floor out of the last few hundred hertz below
    /// Nyquist (at 96 and 192 kHz that floor sat 86 and 82 dB under a band whose signal falls
    /// towards Nyquist). DC group delay (1 - r) / (2 (1 + r)) = 0.0128 samples.
    static constexpr double kNyquistZeroPole = 0.95;
    static constexpr double kNyquistZeroDelay = (1.0 - kNyquistZeroPole) / (2.0 * (1.0 + kNyquistZeroPole));

    /// Allocates (oversamplers, crossfade buffer). Call off the audio thread.
    void prepare(double sampleRate, int maxBlock, dsp::RenderQuality quality = dsp::RenderQuality::Live);
    void reset() noexcept KM_REALTIME;

    /// Parameter snapshot (effective values, after macros) for the next note-on. Values are
    /// quantised to their display resolution, matching the render cache key. Change-only call.
    void setParams(const ParamValues& values) noexcept KM_REALTIME;
    /// Host tempo, quantised exactly like the render cache key (quantiseBpm).
    void setTempo(double bpm) noexcept KM_REALTIME;

    void noteOn(int midiNote, int velocity) noexcept KM_REALTIME;

    /// The cacheable render of the current note (before velocity and master gain, no crossfade, no
    /// clamp). Any n. It ignores a pending crossfade and drops the cores of earlier notes.
    void processTimbre(float* out, std::size_t n) noexcept KM_REALTIME;
    /// Playback output: processTimbre() times playbackGain(), the retrigger crossfade, then the
    /// runaway clamp.
    void process(float* out, std::size_t n) noexcept KM_REALTIME;

    [[nodiscard]] float playbackGain() const noexcept { return playbackGain_; }
    /// Length of the current note in samples as noteOn computed it: voice.length extended by
    /// beat-held layer envelopes and retrigger hits (the output after it is silence). 0 before the
    /// first noteOn. Read-only; the reference renderer sizes its render with it (P1-ENG-004).
    [[nodiscard]] std::int64_t lengthSamples() const noexcept { return cores_[cur_].lengthSamples; }
    [[nodiscard]] int timbreBucket() const noexcept { return bucket_; }
    /// True while the current note sounds or an older one is still fading out.
    [[nodiscard]] bool isActive() const noexcept {
        for (const auto& c : cores_)
            if (c.active) return true;
        return false;
    }
    /// Layers of the current note still computing (enabled, envelope not finished); 0 when idle.
    [[nodiscard]] int activeLayerCount() const noexcept;
    /// Constant latency ceiling of the live clipper path (D-313): ceil of the slowest live tier's
    /// exact latency (Eco 2x, Live 4x, LiveHq 8x IIR + ADAA1) plus the bus band-limiter's DC delay.
    /// Fixed in prepare(), changed only by the sample rate: the same for every live mode, drive,
    /// note and preset. A voice prepared for Reference reports its own FIR clipper path instead.
    /// The voice output starts on the note-on sample (latency priming), so a host must not be
    /// told this number while the voice primes (P5-PLG-003 forwards 0, D-313).
    [[nodiscard]] int reportedLatencySamples() const noexcept { return reportedLatency_; }
    /// Oversampling factor of the bus clipper chosen at the last note-on.
    [[nodiscard]] int clipOversampling() const noexcept;
    /// The clipper stage's own live quality verdict for the drive and bus peak of the last note-on
    /// (NonlinearStage::liveQuality(busLevel)); the voice's 4x / 8x choice is this verdict (D-232, D-236).
    [[nodiscard]] dsp::RenderQuality clipLiveQuality() const noexcept;
    /// Diagnostics: 32-sample sub-blocks rendered so far, all cores (tests the no-spike note-on).
    [[nodiscard]] std::uint64_t subBlocksRendered() const noexcept { return subBlocks_; }
    /// Diagnostics: base-note samples the current note's repitch streams have rendered so far.
    [[nodiscard]] std::int64_t repitchBaseSamplesRendered() const noexcept;

    /// Shared retrigger hits (D-084, D-110): the hits of one note are the same punch instance at
    /// different start times, so the first hit is rendered and the others replay its output from a
    /// history ring, delayed. A hit that starts more than kHitHistory - kSubBlock samples after the
    /// first renders itself. Bit-identical to rendering every hit; on by default. Off is for tests
    /// and diagnostics only. Takes effect at the next note-on.
    void setSharedHits(bool on) noexcept { sharedHits_ = on; }
    /// LayerGraph::setRestSkip() of every core: the same bits either way; on by default. Off is for tests only.
    void setRestSkip(bool on) noexcept {
        for (auto& c : cores_) c.graph.setRestSkip(on);
    }
    /// LayerGraph::restSkippedSamples() over the cores.
    [[nodiscard]] std::uint64_t restSkippedSamples() const noexcept {
        std::uint64_t n = 0;
        for (const auto& c : cores_) n += c.graph.restSkippedSamples();
        return n;
    }

    static constexpr int kMaxRetriggers = 8;           ///< retrig.count upper bound
    /// Shared-hit history per core (samples, power of two): a hit replays the first one's render
    /// while it starts at most kHitHistory - kSubBlock samples after it (1.36 s at 48 kHz).
    static constexpr std::size_t kHitHistory = std::size_t{1} << 16;
    static constexpr double kMaxRepitchSemitones = 24; ///< varispeed range; the rest moves the base note
    /// Live qualities (Eco, Live, LiveHq) varispeed upwards by at most an octave; the rest moves the
    /// base note. Pitching up costs the ratio in base synthesis and kernel taps (D-083). Reference
    /// keeps the full +-24 range, and downwards live keeps it too.
    static constexpr double kMaxLiveRepitchUpSemitones = 12;

    // Slots (D-452): the render cores one by one, for a caller that mixes the notes itself (KickEngine).
    // A slot plays processTimbre()'s stream of its own note: no gain, crossfade or clamp. The caller
    // chooses the slot, so nothing here takes a core another note uses. Do not mix with noteOn(),
    // process() and processTimbre() without reset(). A slot index from kNumCores on does nothing.
    // lengthSamples(), timbreBucket(), playbackGain() and the other queries follow the newest note.

    /// Starts the note in this slot, on sample 0 of its stream; whatever it played stops at once.
    void noteOnSlot(std::size_t slot, int midiNote, int velocity) noexcept KM_REALTIME;
    /// The slot's next n samples (any n), zeros once its note has ended. prefetch: also do some of its
    /// future repitch work, for blocks in which no other slot runs (output unchanged, D-084).
    void processSlot(std::size_t slot, float* out, std::size_t n, bool prefetch) noexcept KM_REALTIME;
    /// Ends the slot's note without a fade.
    void releaseSlot(std::size_t slot) noexcept KM_REALTIME;
    /// True until the slot's note has ended or was released.
    [[nodiscard]] bool slotActive(std::size_t slot) const noexcept KM_REALTIME {
        return slot < kNumCores && cores_[slot].active;
    }
    /// Velocity gain times master gain of the slot's note, for the caller to apply.
    [[nodiscard]] float slotPlaybackGain(std::size_t slot) const noexcept KM_REALTIME {
        return slot < kNumCores ? cores_[slot].playbackGain : 0.0f;
    }

private:
    using ClipChain = dsp::NonlinearStage<dsp::ShaperStage<dsp::shape::Tanh>>;

    /// One sounding instance of an oscillator layer: the layer itself or a punch retrigger hit.
    /// Direct: synthesised at the played pitch. Repitch: synthesised at the base note into the
    /// Repitcher's ring and read back varispeed.
    struct LayerInst {
        bool on = false;
        bool repitch = false;
        float gain = 0.0f;
        double synthHz = 50.0;       ///< oscillator pitch before the pitch envelope
        std::int64_t startAt = 0;    ///< layer-time sample where the instance begins
        std::int64_t baseRendered = 0;
        std::int64_t baseEnd = -1;   ///< base samples rendered when the amp envelope finished
        dsp::Oscillator osc;
        dsp::Envelope pitch;
        dsp::Envelope amp;
        dsp::Repitcher rp;
    };
    struct NoiseLayer {
        bool on = false;
        float gain = 0.0f;
        std::uint32_t seed = 1, state = 1;
        float hpG = 0.0f, lpG = 1.0f, hpS = 0.0f, lpS = 0.0f;
        dsp::Envelope amp;
    };
    /// Everything one sounding kick needs. kNumCores of them make the retrigger crossfade.
    struct Core {
        std::array<LayerInst, pid::kNumOscLayers> layers{};
        std::array<LayerInst, kMaxRetriggers> hits{}; ///< punch retrigger hits
        NoiseLayer noise{};
        ClipChain clipMain; ///< at the voice quality
        ClipChain clipHq;   ///< LiveHq, used by Eco and Live above +3 dB drive
        bool hq = false;
        LayerGraph graph;     ///< this core's block pool (P1-ENG-003)
        bool graphOn = false; ///< the note's description runs a block
        std::int64_t graphHold = 0; ///< LayerGraph::holdSamples() of the note (D-254)
        std::int64_t holdUntil = 0; ///< layer time until which the core counts as sounding
        LevelLanes lanes;           ///< the note's lanes on layer levels and output gains (D-563)
        std::array<bool, kNumSources> laneOn{}; ///< a lane moves this layer's level
        dsp::DcBlocker dc;
        dsp::BusBandLimit band; ///< in front of the bus clipper, only while it is on (D-310)
        dsp::BusBandLimit post; ///< Reference: after the bus clipper, only while it is on (D-356)
        double zeroX1 = 0.0, zeroY1 = 0.0; ///< Live tiers: Nyquist zero after the clipper (D-356)
        bool clipOn = true;
        // First-order Thiran allpass topping the clipper latency up to a whole sample.
        bool fracOn = false;
        float fracA = 0.0f, fracX1 = 0.0f, fracY1 = 0.0f;
        bool active = false;
        // Crossfade weight (D-235): Steady 1; In (k + 1) / (fadeLen + 1) for sample k; Out
        // startWeight x (1 - that); after fadeLen samples an Out core is off.
        enum class Fade : std::uint8_t { Steady, In, Out } fade = Fade::Steady;
        std::size_t fadePos = 0, fadeLen = 0;
        float startWeight = 1.0f;
        bool emitted = false;      ///< process() has taken at least one sample from this core
        float playbackGain = 1.0f; ///< velocity and master gain of this core's note
        float busLevel = 1.0f;     ///< bus peak the clipper verdict was made for
        std::int64_t layerPos = 0;  ///< layer-time index of the next sub-block (0 at note-on)
        std::int64_t renderPos = 0; ///< output-time index of the next rendered sample (negative while priming)
        std::int64_t lengthSamples = 0;
        // Shared retrigger hits (D-084, D-110): hits[0] renders and records its output by hit-local
        // time; hits[1..sharedHits] add it back delayed, later hits render themselves.
        std::size_t sharedHits = 0;
        std::int64_t hitWritten = 0; ///< hit-local samples of hits[0] recorded so far
        std::int64_t hitAmpLen = 0;  ///< samples until a direct (not repitched) hit's envelope ends
        std::vector<float> hitHist;  ///< kHitHistory samples, sized in prepare()
        std::array<float, kSubBlock> pending{};
        std::size_t pendingLen = kSubBlock; ///< samples in pending: up to the next grid boundary
        std::size_t pendingPos = kSubBlock;
        // The core runs on a 32-sample grid in layer time (D-110). Latency priming may end inside a
        // grid sub-block; lifetime decisions are taken once per whole grid sub-block.
        bool gridSounding = false;
        float gridPeak = 0.0f;

        ClipChain& clip() noexcept { return hq ? clipHq : clipMain; }
        const ClipChain& clip() const noexcept { return hq ? clipHq : clipMain; }
    };

    /// Delay of the bus clipper path besides the clipper itself (D-310, D-356): the band-limit in
    /// front, plus the band-limit after it (Reference) or the Nyquist zero (live tiers).
    [[nodiscard]] double clipPathExtraLatency() const noexcept {
        return dsp::BusBandLimit::latencyExact() +
               (quality_ == dsp::RenderQuality::Reference ? dsp::BusBandLimit::latencyExact() : kNyquistZeroDelay);
    }
    void configureAmp(dsp::Envelope& env, pid::Layer l, double timeScale) const noexcept KM_REALTIME;
    /// Sets up one oscillator instance; returns its end in output seconds after its start.
    double startInstance(LayerInst& L, pid::Layer l, int midiNote, double extraSemis, float gainMul,
                         std::int64_t startAt) noexcept KM_REALTIME;
    /// Weight of the last sample this core emitted (what a new note-on turns around from).
    [[nodiscard]] static float currentWeight(const Core& c) noexcept KM_REALTIME;
    /// Index of a core for a new note: a free one, else the quietest of the others.
    [[nodiscard]] std::size_t acquireCore() noexcept KM_REALTIME;
    void dropFades() noexcept KM_REALTIME;
    void startCore(Core& c, int midiNote, int velocity) noexcept KM_REALTIME;
    void resetCore(Core& c) noexcept KM_REALTIME;
    void renderSynth(LayerInst& L, float* dst, std::size_t n) noexcept KM_REALTIME;
    /// Adds the instance's next len samples (len <= kSubBlock) into out; returns false once it has
    /// finished for good. The rendered samples stay in instBuf_[0, instLen_), placed at out + instOff_.
    bool renderInstance(LayerInst& L, std::int64_t layerPos, float* out, std::size_t len) noexcept KM_REALTIME;
    /// Shared hit: adds hits[0]'s recorded output, delayed to H's start; same result and return
    /// value as renderInstance(H, ...) would give.
    bool addSharedHit(const Core& c, const LayerInst& H, float* out, std::size_t len) const noexcept KM_REALTIME;
    /// Renders the core's next n samples, n <= kSubBlock and never across a 32-sample boundary of
    /// layer time (shorter only around the end of the latency priming).
    void renderSubBlock(Core& c, float* out, std::size_t n = kSubBlock) noexcept KM_REALTIME;
    /// True once the instance can no longer contribute (envelope done and, repitched, read past).
    [[nodiscard]] bool instanceDone(const LayerInst& L) const noexcept KM_REALTIME;
    void renderCore(Core& c, float* out, std::size_t n) noexcept KM_REALTIME;
    /// Repitch work ahead of need on the core's sounding instances (output unchanged, D-084).
    void prefetchCore(Core& c, std::size_t n) noexcept KM_REALTIME;

    ParamValues params_;
    CurveSet curves_{};  ///< drawn curves (not yet carried by setParams; the default set)
    GraphDesc desc_{};   ///< describeGraph(params_), for the next note-on
    /// Bounds of the bells setParams has seen (D-417): a pure function's cache, so reset() keeps it.
    BellBoundCache bellBounds_{};
    double sampleRate_ = 48000.0;
    double bpm_ = 150.0;
    dsp::RenderQuality quality_ = dsp::RenderQuality::Live;
    const dsp::SincKernel* kernel_ = nullptr;
    std::array<Core, kNumCores> cores_{};
    std::size_t cur_ = 0;
    float playbackGain_ = 1.0f;
    int bucket_ = 0;
    double endFadeSamples_ = 240.0;
    int reportedLatency_ = 0; ///< reportedLatencySamples(), set in prepare()
    std::uint64_t subBlocks_ = 0;
    bool sharedHits_ = true;

    std::vector<float> fadeBuf_; ///< one core's output for a chunk of process(); sized in prepare()

    std::array<float, kSubBlock> pitchBuf_{};
    std::array<float, kSubBlock> ampBuf_{};
    std::array<float, kSubBlock> freqBuf_{};
    std::array<float, kSubBlock> oscBuf_{};
    std::array<float, kSubBlock> instBuf_{};
    std::array<std::array<float, kSubBlock>, kNumSources> srcBuf_{}; ///< per-layer sources for the graph
    std::size_t instOff_ = 0; ///< renderInstance(): where instBuf_ was added in out
    std::size_t instLen_ = 0; ///< renderInstance(): samples rendered (0 if none)
};

} // namespace km::engine
