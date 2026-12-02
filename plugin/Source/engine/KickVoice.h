#pragma once
// KickVoice: monophonic kick voice driven by the parameter registry. Renders the oscillator layers
// (Tok, Tick, Punch, Tail, Rumble) and the Noise layer, each with key tracking (KeyTracking.h), a
// pitch envelope and an attack / hold / decay amplitude envelope whose hold can be given in beats
// (TempoTime.h), then the bus clipper and the DC blocker.
//
// Velocity (Velocity.h): the rendered "timbre" depends only on the velocity bucket (bus drive
// offset); the playback gain (velocity gain and master gain) is applied afterwards, so velocities in
// one bucket share one cacheable timbre buffer.
//
// Scope: this is the parameter-driven voice skeleton. Shaper groups, EQ bells, lanes, effects,
// retrigger and render-and-repitch are defined in the registry and rendered by their DSP blocks as
// they land (P3 parallel work, P1-ENG-003 layer graph); here they are not processed yet.
//
// Real-time: prepare() touches the registry (call it off the audio thread); afterwards setParams,
// setTempo, noteOn and process are allocation- and lock-free. Fixed 32-sample sub-blocks make the
// output independent of the host block size (BRIEF 6.3).

#include "dsp/DcBlocker.h"
#include "dsp/Envelope.h"
#include "dsp/Oscillator.h"
#include "dsp/Shapers.h"
#include "engine/ParamValues.h"
#include "engine/TempoTime.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace km::engine {

class KickVoice {
public:
    static constexpr std::size_t kSubBlock = 32;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    /// Parameter snapshot (effective values, after macros) for the next note-on. Values are
    /// quantised to their display resolution, matching the render cache key.
    void setParams(const ParamValues& values) noexcept;
    /// Host tempo, quantised exactly like the render cache key (quantiseBpm).
    void setTempo(double bpm) noexcept { bpm_ = quantiseBpm(bpm); }

    void noteOn(int midiNote, int velocity) noexcept;

    /// The cacheable render (before velocity and master gain). Any n.
    void processTimbre(float* out, std::size_t n) noexcept;
    /// Playback output: processTimbre() times playbackGain(), sample for sample.
    void process(float* out, std::size_t n) noexcept;

    [[nodiscard]] float playbackGain() const noexcept { return playbackGain_; }
    [[nodiscard]] int timbreBucket() const noexcept { return bucket_; }

private:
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
    std::array<OscLayer, pid::kNumOscLayers> layers_{};
    NoiseLayer noise_{};
    dsp::Adaa1<dsp::shape::Tanh> clip_;
    dsp::DcBlocker dc_;
    bool clipOn_ = true;
    float drive_ = 1.0f;
    float ceiling_ = 1.0f;
    float playbackGain_ = 1.0f;
    int bucket_ = 0;
    bool active_ = false;

    std::array<float, kSubBlock> pitchBuf_{};
    std::array<float, kSubBlock> ampBuf_{};
    std::array<float, kSubBlock> freqBuf_{};
    std::array<float, kSubBlock> oscBuf_{};
    std::array<float, kSubBlock> pending_{};
    std::size_t pendingPos_ = kSubBlock;
};

} // namespace km::engine
