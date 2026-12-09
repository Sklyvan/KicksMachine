#pragma once
// WavetableOscillator: mip-mapped wavetable playback with table-position morph (BRIEF 6.1,
// P1-DSP-005, DECISIONS D-200 to D-203). Used by: layers that need a timbre the four basic
// waveforms cannot give (tonal and color layers, morphing punches).
//
// Band limit: no harmonic above fStop(fs) = max(fs / 2, min(fs - 20 kHz, 28 kHz)), so at 44.1 and
// 48 kHz content beyond Nyquist folds to 20 to 24 kHz only (as the P1-DSP-004 kernel), and at
// 88.2 kHz and up nothing folds. Each sample crossfades the richest mip level whose top harmonic
// stays below fStop with the next poorer level of the playback chain, linearly in frequency, so
// pitch sweeps change the level continuously. A band fades over its level's whole tenure: from
// K f0 = r fStop (r = K / K_previous, 1 / sqrt(2) for the richest level) to K f0 = fStop.
// Harmonics below fStop / sqrt(2) keep unit gain, except harmonics 2 to 4 (they start to fade at
// 0.6 to 0.67 fStop) and harmonics above 861 below f0 = fStop / 1024. The chain skips the stored
// 4-harmonic level so a square does not sit on its 1.2004 Gibbs peak (h1 + h3 / 3) from fStop / 5
// to fStop / 4 (D-200). Table position morphs linearly between adjacent frames. Each level is read
// with an 8-tap degree-7 B-spline.
//
// Real time: the table is built elsewhere (Wavetable::build*, off the audio thread) and must not
// change while process() runs; the oscillator holds a non-owning pointer. process() allocates
// nothing and is deterministic: the phase resets to a stored start phase on note-on, and all
// per-sample state (phase, position slew) advances per sample, so block size never matters.

#include "dsp/Realtime.h"
#include "dsp/Wavetable.h"

#include <cstddef>

namespace km::dsp {

class WavetableOscillator {
public:
    /// Full-range time of the setPosition() slew (D-203).
    static constexpr double kPositionSlewSeconds = 0.010;

    void prepare(double sampleRate, int maxBlock) noexcept;
    /// Restart at the stored start phase; the position slew snaps to its target.
    void reset() noexcept;
    void noteOn() noexcept { reset(); }

    /// Non-owning; nullptr or an empty table renders silence.
    void setTable(const Wavetable* table) noexcept;
    /// Start phase in cycles [0, 1). Applied on every reset() / noteOn().
    void setStartPhase(double cycles) noexcept;
    /// Table position in [0, 1] (0: first frame, 1: last). Slewed linearly, full range in
    /// kPositionSlewSeconds. NaN is ignored.
    void setPosition(float position) noexcept;

    /// Per-sample frequency in Hz; position from setPosition(). Output is written, not accumulated.
    void process(const float* freqHz, float* out, std::size_t n) noexcept KM_REALTIME;
    /// Constant frequency in Hz (double, so a coherent test frequency is exact at any rate).
    void process(double freqHz, float* out, std::size_t n) noexcept KM_REALTIME;
    /// Per-sample frequency and per-sample position (unsmoothed: for automation lanes that are
    /// already smooth). Leaves the setPosition() slew untouched.
    void process(const float* freqHz, const float* position, float* out, std::size_t n) noexcept KM_REALTIME;

    [[nodiscard]] double phase() const noexcept { return phase_; }
    /// Highest frequency any harmonic reaches at this sample rate (Hz).
    [[nodiscard]] double stopFrequency() const noexcept { return stopNorm_ * sampleRate_; }
    [[nodiscard]] static double stopFrequencyFor(double sampleRate) noexcept;

private:
    /// The mip levels one sample reads: `weight` of level `rich` plus (1 - weight) of `poor`.
    struct Mix {
        std::size_t rich = 0;
        std::size_t poor = 0;
        float weight = 1.0f;
        bool silent = false;
        bool single = true; ///< weight is 1: poor is not read
    };

    Mix selectLevels(double dt) noexcept;
    float renderSample(double dt, const Mix& mix, float position) noexcept;
    float advancePosition() noexcept;

    const Wavetable* table_ = nullptr;
    double sampleRate_ = 48000.0;
    double stopNorm_ = 28000.0 / 48000.0; ///< fStop / fs
    double invStopNorm_ = 48000.0 / 28000.0;
    double phase_ = 0.0;
    double startPhase_ = 0.0;
    float position_ = 0.0f;
    float positionTarget_ = 0.0f;
    float positionStep_ = 1.0f / 480.0f;
    std::size_t level_ = 0; ///< search start (a playback-chain index) only; the result never depends on it
};

} // namespace km::dsp
