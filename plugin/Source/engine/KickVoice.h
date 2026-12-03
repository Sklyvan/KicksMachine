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
//
// Lifetime: the voice ends at voice.length (a 5 ms fade that reaches zero exactly at the length) or
// at the end of the longest beat-held layer envelope, whichever is later, or earlier when every
// amplitude envelope has finished and the output has settled below -120 dBFS. Finished layers are
// skipped; an idle voice writes zeros and does no layer work.
//
// Retrigger: the voice owns two render cores (layers, clip chains, DC blocker). A note-on while the
// current core sounds starts the new kick on the other core; process() keeps rendering the old core
// for voice.declickMs (2 to 5 ms) and crossfades, so a note-on never renders audio up front. A
// note-on during a running crossfade keeps the louder-weighted of the two kicks, fading it out from
// its current weight, and reuses the other core. That kick (at most half weight) is dropped; its
// last output value is ramped to zero over the declick time (residual fade), so nothing steps.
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
//
// Punch retrigger (P3-DSP-022, D-081): up to 8 extra punch hits at k * retrig.offsetBeats with
// retrig.level and retrig.pitch, each an independent punch instance (repitched like the punch).
//
// Scope: shaper groups, EQ bells, lanes and effects are defined in the registry and rendered by
// their DSP blocks as they land (PR #7, PR #8); not processed here yet.
//
// Real-time: prepare() allocates and touches the registry (call it off the audio thread); afterwards
// setParams, setTempo, noteOn, processTimbre and process are allocation- and lock-free. setParams
// walks every parameter (a few microseconds): call it when parameters change or at note-on, never
// per block. Fixed 32-sample sub-blocks make the output independent of the host block size.

#include "dsp/DcBlocker.h"
#include "dsp/Envelope.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Repitch.h"
#include "dsp/Shapers.h"
#include "engine/ParamValues.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::engine {

/// Playback runaway guard (linear, +24 dBFS) applied by KickVoice::process(). Legal settings peak
/// near +12 dBFS (master.gain +12 dB over a 0 dB bus ceiling); this only catches broken states.
inline constexpr float kSafetyCeiling = 16.0f;

class KickVoice {
public:
    static constexpr std::size_t kSubBlock = 32;
    static constexpr double kEndFadeSeconds = 0.005; ///< fade into voice.length
    static constexpr double kMaxDeclickSeconds = 0.005;
    static constexpr float kIdleLevel = 1e-6f;       ///< -120 dBFS: below this a finished voice is idle
    static constexpr float kHqDriveThresholdDb = 3.0f;

    /// Allocates (oversamplers, crossfade buffer). Call off the audio thread.
    void prepare(double sampleRate, int maxBlock, dsp::RenderQuality quality = dsp::RenderQuality::Live);
    void reset() noexcept;

    /// Parameter snapshot (effective values, after macros) for the next note-on. Values are
    /// quantised to their display resolution, matching the render cache key. Change-only call.
    void setParams(const ParamValues& values) noexcept;
    /// Host tempo, quantised exactly like the render cache key (quantiseBpm).
    void setTempo(double bpm) noexcept;

    void noteOn(int midiNote, int velocity) noexcept;

    /// The cacheable render of the current note (before velocity and master gain, no crossfade, no
    /// clamp). Any n.
    void processTimbre(float* out, std::size_t n) noexcept;
    /// Playback output: processTimbre() times playbackGain(), the retrigger crossfade, then the
    /// runaway clamp.
    void process(float* out, std::size_t n) noexcept;

    [[nodiscard]] float playbackGain() const noexcept { return playbackGain_; }
    [[nodiscard]] int timbreBucket() const noexcept { return bucket_; }
    /// True while the current note sounds or a crossfade is running.
    [[nodiscard]] bool isActive() const noexcept {
        return cores_[cur_].active || fadePos_ < fadeLen_ || residualLeft_ > 0;
    }
    /// Layers of the current note still computing (enabled, envelope not finished); 0 when idle.
    [[nodiscard]] int activeLayerCount() const noexcept;
    /// Oversampling factor of the bus clipper chosen at the last note-on.
    [[nodiscard]] int clipOversampling() const noexcept;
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

    static constexpr int kMaxRetriggers = 8;           ///< retrig.count upper bound
    /// Shared-hit history per core (samples, power of two): a hit replays the first one's render
    /// while it starts at most kHitHistory - kSubBlock samples after it (1.36 s at 48 kHz).
    static constexpr std::size_t kHitHistory = std::size_t{1} << 16;
    static constexpr double kMaxRepitchSemitones = 24; ///< varispeed range; the rest moves the base note
    /// Live qualities (Eco, Live, LiveHq) varispeed upwards by at most an octave; the rest moves the
    /// base note. Pitching up costs the ratio in base synthesis and kernel taps (D-083). Reference
    /// keeps the full +-24 range, and downwards live keeps it too.
    static constexpr double kMaxLiveRepitchUpSemitones = 12;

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
    /// Everything one sounding kick needs. Two of them make the retrigger crossfade.
    struct Core {
        std::array<LayerInst, pid::kNumOscLayers> layers{};
        std::array<LayerInst, kMaxRetriggers> hits{}; ///< punch retrigger hits
        NoiseLayer noise{};
        ClipChain clipMain; ///< at the voice quality
        ClipChain clipHq;   ///< LiveHq, used by Eco and Live above +3 dB drive
        bool hq = false;
        dsp::DcBlocker dc;
        bool clipOn = true;
        // First-order Thiran allpass topping the clipper latency up to a whole sample.
        bool fracOn = false;
        float fracA = 0.0f, fracX1 = 0.0f, fracY1 = 0.0f;
        bool active = false;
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

    void configureAmp(dsp::Envelope& env, pid::Layer l, double timeScale) const noexcept;
    /// Sets up one oscillator instance; returns its end in output seconds after its start.
    double startInstance(LayerInst& L, pid::Layer l, int midiNote, double extraSemis, float gainMul,
                         std::int64_t startAt) noexcept;
    void startCore(Core& c, int midiNote, int velocity) noexcept;
    void resetCore(Core& c) noexcept;
    void renderSynth(LayerInst& L, float* dst, std::size_t n) noexcept;
    /// Adds the instance's next len samples (len <= kSubBlock) into out; returns false once it has
    /// finished for good. The rendered samples stay in instBuf_[0, instLen_), placed at out + instOff_.
    bool renderInstance(LayerInst& L, std::int64_t layerPos, float* out, std::size_t len) noexcept;
    /// Shared hit: adds hits[0]'s recorded output, delayed to H's start; same result and return
    /// value as renderInstance(H, ...) would give.
    bool addSharedHit(const Core& c, const LayerInst& H, float* out, std::size_t len) const noexcept;
    /// Renders the core's next n samples, n <= kSubBlock and never across a 32-sample boundary of
    /// layer time (shorter only around the end of the latency priming).
    void renderSubBlock(Core& c, float* out, std::size_t n = kSubBlock) noexcept;
    /// True once the instance can no longer contribute (envelope done and, repitched, read past).
    [[nodiscard]] bool instanceDone(const LayerInst& L) const noexcept;
    void renderCore(Core& c, float* out, std::size_t n) noexcept;
    /// Repitch work ahead of need on the core's sounding instances (output unchanged, D-084).
    void prefetchCore(Core& c, std::size_t n) noexcept;

    ParamValues params_;
    double sampleRate_ = 48000.0;
    double bpm_ = 150.0;
    dsp::RenderQuality quality_ = dsp::RenderQuality::Live;
    const dsp::SincKernel* kernel_ = nullptr;
    std::array<Core, 2> cores_{};
    std::size_t cur_ = 0;
    float playbackGain_ = 1.0f;
    float oldGain_ = 1.0f;
    int bucket_ = 0;
    double endFadeSamples_ = 240.0;
    std::uint64_t subBlocks_ = 0;
    bool sharedHits_ = true;

    std::vector<float> fadeBuf_; ///< old core's output for the current process() call; sized in prepare()
    std::size_t fadeLen_ = 0;
    std::size_t fadePos_ = 0;
    float lastNewOut_ = 0.0f; ///< last crossfade sample: weighted contribution of the current core
    float lastOldOut_ = 0.0f; ///< last crossfade sample: weighted contribution of the old core
    // Residual fade: the last output value of a kick dropped by a third note-on, ramped linearly to
    // zero over the declick time so the drop is continuous.
    float residual_ = 0.0f;
    float residualStep_ = 0.0f;
    std::size_t residualLeft_ = 0;

    std::array<float, kSubBlock> pitchBuf_{};
    std::array<float, kSubBlock> ampBuf_{};
    std::array<float, kSubBlock> freqBuf_{};
    std::array<float, kSubBlock> oscBuf_{};
    std::array<float, kSubBlock> instBuf_{};
    std::size_t instOff_ = 0; ///< renderInstance(): where instBuf_ was added in out
    std::size_t instLen_ = 0; ///< renderInstance(): samples rendered (0 if none)
};

} // namespace km::engine