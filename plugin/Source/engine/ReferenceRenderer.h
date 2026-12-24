#pragma once
// ReferenceRenderer (P1-ENG-004, contract docs/contracts/P1-ENG-004.md, D-255): the offline,
// deterministic, block-size independent render that defines "the sound" (BRIEF 6.4 item 1). It is
// the KickVoice at RenderQuality::Reference (FIR half-band oversampling, ADAA2, 64 to 128 tap
// repitch kernel, reference reprocess) followed by the output chain of BRIEF 6.1:
//
//   voice timbre -> zero-phase subsonic removal (D-265) -> [normaliser gain, whole render,
//   out.normalise] -> [x playback gain, option]
//                -> true-peak limiter (always) -> [DC passes, D-265: where the limiter reduced gain and
//                   its output reads D-260 DC of 2.5e-4 or more, remove that reading and limit again,
//                   at most 3, a pass that does not lower it undone] -> drop the latency
//
// It runs off the audio thread (cache fills, offline bounce, render_cli, preset fitting); nothing
// in it is real-time safe by design, but after a first render it allocates nothing more for an
// equal or shorter kick at the same rate (contract section 6).
//
// Length: KickVoice::lengthSamples() (voice.length, extended by beat-held layers and retrigger hits).
// The voice is driven for length + 4 limiter latencies (the first limiter pass plus at most 3 D-265
// DC passes), so no tail is cut and the length never depends on the passes, and the limiter latency
// is dropped once per limiter pass kept: the onset stays on sample 0. The normaliser is two-pass
// (analyse the whole timbre, one gainDb(), then multiply) and never iterates; the only iteration is
// the D-265 DC passes after the limiter, at most 3 and only where it made DC. The ceiling is set
// once per render after limiter.reset() (BLOCKERS P1-DSP-020). options.blockSize is only the chunk
// the voice, the meter and the limiter are driven with; it never reaches the sound (D-255).
// Not copyable, not thread-safe: one renderer per render thread.

#include "dsp/Loudness.h"
#include "dsp/TruePeak.h"
#include "engine/KickVoice.h"
#include "engine/ParamValues.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace km::engine {

/// What is played: the note-on of one kick.
struct RenderRequest {
    int note = 41;               ///< MIDI note, clamped to 0..127
    int velocity = 127;          ///< clamped to 1..127
    double bpm = 150.0;          ///< host tempo; clampBpm (20..999, NaN gives 120), then quantised like the key
    double sampleRate = 48000.0; ///< 44100 to 384000 (D-257), else render() returns false; rounded to mHz like the key
};

struct RenderOptions {
    /// True-peak ceiling in dBTP, set once for the whole render. Clamped to the limiter's range
    /// [kMinCeilingDb, kMaxCeilingDb]; NaN takes kDefaultCeilingDb.
    double ceilingDb = dsp::TruePeakLimiter::kDefaultCeilingDb;
    /// false: the cacheable product (no velocity gain, no master gain; the key leaves them out).
    /// true: the delivered kick, the voice's playbackGain() applied before the limiter.
    bool applyPlaybackGain = false;
    /// Host block size the render is driven with, 1 or more. Internal chunking only: the output
    /// never depends on it (tests use 1, 7, 32, 33, 64, 509, 1024, 4096). 0 takes 512.
    std::size_t blockSize = 512;
};

struct RenderReport {
    /// Largest gain reduction the report ever shows (dB); TruePeakLimiter::maxGainReductionDb() is
    /// +inf after a 1e30 burst (BLOCKERS, P1-DSP-020), the report caps it.
    static constexpr double kMaxReportedReductionDb = 120.0;

    std::int64_t lengthSamples = 0;  ///< samples delivered (equals out.size())
    int latencySamples = 0;          ///< the limiter's latencySamples(), trimmed once per limiter pass
    double ceilingDb = 0.0;          ///< the ceiling actually used (after clamping)
    bool normalised = false;         ///< out.normalise was on
    double measuredLufs = dsp::LoudnessMeter::kFloorLufs; ///< short-term max of the timbre, only when normalised
    double normaliserGainDb = 0.0;   ///< applied gain, 0 when off
    double maxGainReductionDb = 0.0; ///< limiter, 0 to kMaxReportedReductionDb
    double playbackGain = 1.0;       ///< the voice's velocity x master gain (linear), applied or not
    /// Samples until the voice went idle, on its 32-sample grid and without the rest of the sub-block the
    /// note-on began; lengthSamples when less than one sub-block is missing. What follows is the inaudible
    /// rest of voice.length (D-534).
    std::int64_t soundingSamples = 0;
    int dcPasses = 0;                ///< post-limiter DC passes kept (D-265), 0 to 3

    friend bool operator==(const RenderReport&, const RenderReport&) = default;
};

class ReferenceRenderer {
public:
    ReferenceRenderer();
    ~ReferenceRenderer();
    ReferenceRenderer(const ReferenceRenderer&) = delete;
    ReferenceRenderer& operator=(const ReferenceRenderer&) = delete;

    /// Optional: allocates the voice and the output chain for a rate. render() calls it itself when
    /// the rate of the request differs from the prepared one. Not real-time safe.
    void prepare(double sampleRate);

    /// Renders one kick, mono float32, into `out` (resized to the kick's length, capacity reused).
    /// `effective` are the parameters after macros, rendered at their display steps (D-069), so an
    /// equal render key means equal bytes for the same options and supported rates. Returns false, with `out` empty and the report
    /// reset, when the sample rate is not finite or outside 44100 to 384000 (D-257). Same inputs give the same
    /// bytes, for any options.blockSize and for a fresh or a reused renderer.
    bool render(const ParamValues& effective, const RenderRequest& request, std::vector<float>& out,
                RenderReport* report = nullptr, const RenderOptions& options = {});

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace km::engine
