#pragma once
// Band-limited oscillator: sine, triangle, saw, square (BRIEF 6.1, P1-DSP-004).
// Saw and square add a 32-tap windowed-sinc BLEP residual at every step, the triangle a BLAMP
// residual at every corner (tables in BlepTables.h, DECISIONS D-195). The residuals are evaluated
// from the current phase and increment: no latency, no history, exact for a constant frequency
// (every harmonic k f0 scaled by the kernel response H(k f0 / fs): flat to 18 kHz, below -100 dB
// from 28 kHz at 48 kHz). Sine is computed directly.
// Deterministic: phase is reset to a stored start phase on every note-on (BRIEF 4, 6.1).

#include "dsp/Realtime.h"

#include <cstddef>

namespace km::dsp {

enum class Waveform : int { Sine = 0, Triangle = 1, Saw = 2, Square = 3 };

class Oscillator {
public:
    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    void setWaveform(Waveform w) noexcept { waveform_ = w; }
    /// Start phase in cycles [0, 1). Applied on every reset() / noteOn().
    void setStartPhase(double cycles) noexcept;
    /// Restart at the stored start phase. Called on note-on.
    void noteOn() noexcept { reset(); }

    /// Render `n` samples. `freqHz` holds a per-sample frequency (pitch envelope already applied).
    /// Output is written (not accumulated) into `out`.
    void process(const float* freqHz, float* out, std::size_t n) noexcept KM_REALTIME;

    /// Constant-frequency convenience overload.
    void process(float freqHz, float* out, std::size_t n) noexcept KM_REALTIME;

    [[nodiscard]] double phase() const noexcept { return phase_; }

private:
    float renderSample(double dt) noexcept;

    double sampleRate_ = 48000.0;
    double phase_ = 0.0;
    double startPhase_ = 0.0;
    Waveform waveform_ = Waveform::Sine;
};

} // namespace km::dsp
