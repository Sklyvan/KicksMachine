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
// Bus clipper (D-069 update, review finding 2): a tanh ShaperStage inside dsp::NonlinearStage at the
// render quality given to prepare() (live IIR 4x + ADAA1, reference FIR 8x + ADAA2). Eco and Live
// switch to LiveHq (IIR 8x + ADAA1) when the effective drive is above +3 dB (D-018). The clipper's
// whole-sample latency is primed away at note-on, so the onset stays at output sample 0.
//
// Lifetime (review findings 3 and 6): the voice ends at voice.length (a 5 ms fade that reaches zero
// exactly at the length), or earlier when every amplitude envelope has finished and the output has
// settled below -120 dBFS. Finished layers are skipped; an idle voice writes zeros and does no layer
// work. A note-on while the voice sounds crossfades from the old kick to the new one over
// voice.declickMs (2 to 5 ms) in process(); the old continuation is rendered at note-on into a
// buffer allocated in prepare().
//
// Output (review finding 7): process() clamps the playback output to kSafetyCeiling (0 dBFS) until
// the true-peak output clipper lands. processTimbre() is the unclamped cacheable render.
//
// Scope: shaper groups, EQ bells, lanes, effects, retrigger and render-and-repitch are defined in the
// registry and rendered by their DSP blocks as they land (P3 parallel work); not processed here yet.
//
// Real-time: prepare() allocates and touches the registry (call it off the audio thread); afterwards
// setParams, setTempo, noteOn, processTimbre and process are allocation- and lock-free. setParams
// walks every parameter (a few microseconds): call it when parameters change or at note-on, never
// per block. Fixed 32-sample sub-blocks make the output independent of the host block size.

#include "dsp/DcBlocker.h"
#include "dsp/Envelope.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oscillator.h"
#include "dsp/Shapers.h"
#include "engine/ParamValues.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::engine {

/// Fixed playback safety ceiling (linear, 0 dBFS) applied by KickVoice::process().
inline constexpr float kSafetyCeiling = 1.0f;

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

    /// The cacheable render (before velocity and master gain, no crossfade, no ceiling). Any n.
    void processTimbre(float* out, std::size_t n) noexcept;
    /// Playback output: processTimbre() times playbackGain(), the note-on crossfade, then the
    /// safety ceiling.
    void process(float* out, std::size_t n) noexcept;

    [[nodiscard]] float playbackGain() const noexcept { return playbackGain_; }
    [[nodiscard]] int timbreBucket() const noexcept { return bucket_; }
    [[nodiscard]] bool isActive() const noexcept { return active_; }
    /// Layers still computing (enabled, envelope not finished); 0 when the voice is idle.
    [[nodiscard]] int activeLayerCount() const noexcept;
    /// Oversampling factor of the bus clipper chosen at the last note-on.
    [[nodiscard]] int clipOversampling() const noexcept;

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

    void configureAmp(dsp::Envelope& env, pid::Layer l) const noexcept;
    void renderSubBlock(float* out) noexcept;

    ParamValues params_;
    double sampleRate_ = 48000.0;
    double bpm_ = 150.0;
    dsp::RenderQuality quality_ = dsp::RenderQuality::Live;
    std::array<OscLayer, pid::kNumOscLayers> layers_{};
    NoiseLayer noise_{};
    ClipChain clipMain_; ///< at quality_
    ClipChain clipHq_;   ///< LiveHq, used by Eco and Live above +3 dB drive
    ClipChain* clip_ = &clipMain_;
    dsp::DcBlocker dc_;
    bool clipOn_ = true;
    float playbackGain_ = 1.0f;
    int bucket_ = 0;
    bool active_ = false;

    std::int64_t renderPos_ = 0;   ///< output-time index of the next rendered sample (negative while priming)
    std::int64_t lengthSamples_ = 0;
    double endFadeSamples_ = 240.0;

    std::vector<float> fadeBuf_;   ///< old kick's continuation (playback gain applied); sized in prepare()
    std::size_t fadeLen_ = 0;
    std::size_t fadePos_ = 0;

    std::array<float, kSubBlock> pitchBuf_{};
    std::array<float, kSubBlock> ampBuf_{};
    std::array<float, kSubBlock> freqBuf_{};
    std::array<float, kSubBlock> oscBuf_{};
    std::array<float, kSubBlock> pending_{};
    std::size_t pendingPos_ = kSubBlock;
};

} // namespace km::engine
