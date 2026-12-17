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
// note-on during a running crossfade reuses the fading core (its remaining tail is dropped).
//
// Output: process() clamps the playback output to kSafetyCeiling, a runaway guard far above the
// legal range (the true-peak output clipper, BRIEF 6.1, will own the legal ceiling).
// processTimbre() is the unclamped cacheable render of the current core.
//
// Scope: shaper groups, EQ bells, lanes, effects, retrigger and render-and-repitch are defined in the
// registry and rendered by their DSP blocks as they land (P3 parallel work); not processed here yet.
//
// Real-time: prepare() allocates and touches the registry (call it off the audio thread); afterwards
// setParams, setTempo, noteOn, reset, processTimbre and process are allocation- and lock-free, hold
// the FTZ/DAZ guard for the whole call (noteOn's latency priming included, D-154) and are marked
// KM_REALTIME (RTSan, D-232). setParams
// walks every parameter (a few microseconds): call it when parameters change or at note-on, never
// per block. Fixed 32-sample sub-blocks make the output independent of the host block size.

#include "dsp/DcBlocker.h"
#include "dsp/Envelope.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Realtime.h"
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
    /// True when the bus clipper runs 8x (LiveHq) in the live qualities: total drive strictly above
    /// +3 dB. The one place the threshold is compared (D-232); NaN gives true (fail safe).
    [[nodiscard]] static constexpr bool needsHqClipper(double totalDriveDb) noexcept {
        return !(totalDriveDb <= static_cast<double>(kHqDriveThresholdDb));
    }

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
    /// clamp). Any n.
    void processTimbre(float* out, std::size_t n) noexcept KM_REALTIME;
    /// Playback output: processTimbre() times playbackGain(), the retrigger crossfade, then the
    /// runaway clamp.
    void process(float* out, std::size_t n) noexcept KM_REALTIME;

    [[nodiscard]] float playbackGain() const noexcept { return playbackGain_; }
    [[nodiscard]] int timbreBucket() const noexcept { return bucket_; }
    /// True while the current note sounds or a crossfade is running.
    [[nodiscard]] bool isActive() const noexcept { return cores_[cur_].active || fadePos_ < fadeLen_; }
    /// Layers of the current note still computing (enabled, envelope not finished); 0 when idle.
    [[nodiscard]] int activeLayerCount() const noexcept;
    /// Oversampling factor of the bus clipper chosen at the last note-on.
    [[nodiscard]] int clipOversampling() const noexcept;
    /// The clipper stage's own live quality verdict for the drive set at the last note-on
    /// (NonlinearStage::liveQuality()); the voice's 4x / 8x choice must agree with it (D-232).
    [[nodiscard]] dsp::RenderQuality clipLiveQuality() const noexcept;
    /// Diagnostics: 32-sample sub-blocks rendered so far, all cores (tests the no-spike note-on).
    [[nodiscard]] std::uint64_t subBlocksRendered() const noexcept { return subBlocks_; }

private:
    using ClipChain = dsp::NonlinearStage<dsp::ShaperStage<dsp::shape::Tanh>>;

    struct OscLayer {
        bool on = false;
        float gain = 0.0f;
        double baseHz = 50.0;
        dsp::Oscillator osc;
        dsp::Envelope pitch;
        dsp::Envelope amp;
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
        std::array<OscLayer, pid::kNumOscLayers> layers{};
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
        std::int64_t renderPos = 0; ///< output-time index of the next rendered sample (negative while priming)
        std::int64_t lengthSamples = 0;
        std::array<float, kSubBlock> pending{};
        std::size_t pendingPos = kSubBlock;

        ClipChain& clip() noexcept { return hq ? clipHq : clipMain; }
        const ClipChain& clip() const noexcept { return hq ? clipHq : clipMain; }
    };

    void configureAmp(dsp::Envelope& env, pid::Layer l) const noexcept KM_REALTIME;
    void startCore(Core& c, int midiNote, int velocity) noexcept KM_REALTIME;
    void resetCore(Core& c) noexcept KM_REALTIME;
    void renderSubBlock(Core& c, float* out) noexcept KM_REALTIME;
    void renderCore(Core& c, float* out, std::size_t n) noexcept KM_REALTIME;

    ParamValues params_;
    double sampleRate_ = 48000.0;
    double bpm_ = 150.0;
    dsp::RenderQuality quality_ = dsp::RenderQuality::Live;
    std::array<Core, 2> cores_{};
    std::size_t cur_ = 0;
    float playbackGain_ = 1.0f;
    float oldGain_ = 1.0f;
    int bucket_ = 0;
    double endFadeSamples_ = 240.0;
    std::uint64_t subBlocks_ = 0;

    std::vector<float> fadeBuf_; ///< old core's output for the current process() call; sized in prepare()
    std::size_t fadeLen_ = 0;
    std::size_t fadePos_ = 0;

    std::array<float, kSubBlock> pitchBuf_{};
    std::array<float, kSubBlock> ampBuf_{};
    std::array<float, kSubBlock> freqBuf_{};
    std::array<float, kSubBlock> oscBuf_{};
};

} // namespace km::engine
