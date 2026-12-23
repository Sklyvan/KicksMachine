#pragma once
// LiveFormant: zero-latency formant shift for the live renderer, the approximation of
// FormantShifter (P3-DSP-013, docs/contracts/P3-DSP-013.md, D-504). Meant for color punch and gated
// reverb (BRIEF 6.1); nothing uses it yet.
//
// Audio path: up to 3 tracked formants, each with two TPT state-variable bells (A. Simper's form):
// a cancel bell at f with the inverse gain, which takes the input's peak out, and a restore bell,
// the same bell at r f, r = 2^(st / 12), which puts it back shifted:
//   bell(f, G, Q): (s^2 + s A/Q + 1) / (s^2 + s / (A Q) + 1), A = 10^(G / 40)  = x + m band(x)
// All cancel bells run first, then the restore bells in reverse order. Every bell is 1 at DC and at
// Nyquist. At r = 1 each pair runs the same state trajectory and cancels to float rounding (about
// 1e-7), also while f, G and Q move, so a shift that glides away from 0 starts with no transient.
// At G = 0 a pair is the identity: formants appear and vanish by fading G.
//
// Gain bound: no bell exceeds 24 dB, and what a restore bell adds is held to what its cancel bell
// takes out of the same signal: at most 1.1 times its RMS level (12 ms average, once per tick) and
// at most 1.3 times its held peak (every sample, for sudden changes). A formant leaves and comes
// back at about the same level. A line that sweeps into a restore bell, or that a late track points
// at, was not taken out anywhere and is not boosted. The rule is a ratio of two levels of the same
// signal, so scaling the input scales the output (above the silence gate at -180 dBFS). At downward
// shifts it is active most of the time (D-504). Input beyond 1e12 counts as 0.
//
// Analysis (causal, never delays the audio): decimation to about 8.5 kHz, a one-sided window of
// about 40 ms with a 5 ms fall at the newest samples, pre-emphasis, autocorrelation with a lag
// window, LPC, log envelope on a logarithmic frequency grid, peak picking, damped least-squares fit
// of up to 4 bells and a tilt to that envelope, tracking of the 3 strongest. One hop is 64 decimated
// samples (7 to 8 ms) and its work is split into 32 ticks, one step per tick.
//
// Everything that moves (tracks, shift, mix) advances once per tick. Ticks are counted in samples
// from reset(), so the output does not depend on the block sizes. process() uses no libm function
// except the correctly rounded sqrt; the tables of prepare() do (sin, cos, exp, log2, pow), so
// another math library may change the last bit of a table entry. Shift settled at 0, or mix settled
// at 0, leaves the buffer untouched; only the analysis keeps running.

#include "dsp/Realtime.h"

#include <array>
#include <cstddef>
#include <vector>

namespace km::dsp {

class LiveFormant {
public:
    static constexpr int kMaxFormants = 3;

    void prepare(double sampleRate, int maxBlock); // allocates here only
    void reset() noexcept KM_REALTIME;             // clears state, snaps shift and mix to the targets

    void setShift(float semitones) noexcept KM_REALTIME; // -24 to 24; non-finite values are ignored
    void setMix(float wet) noexcept KM_REALTIME;         // 0 to 1; non-finite values are ignored

    int latency() const noexcept KM_REALTIME { return 0; }
    int formantCount() const noexcept KM_REALTIME;         // tracked input formants, 0 to 3
    float formantHz(int index) const noexcept KM_REALTIME; // ascending, 0 for an index out of range

    void process(float* data, std::size_t n) noexcept KM_REALTIME; // in place, any n

    /// Heap memory owned after prepare(), in bytes.
    std::size_t heapBytes() const noexcept;

private:
    static constexpr int kOrder = 16;       // LPC order at the decimated rate
    static constexpr int kGrid = 48;        // envelope points
    static constexpr int kTicksPerHop = 32; // one tick is 2 decimated samples
    static constexpr int kMaxPeaks = 4;     // envelope peaks fitted per frame
    // Ticks of the hop: 0 window, 1 to 9 two lags each, then LPC, envelope, peaks, two fit steps, tracks.
    // The fit steps are the most expensive ticks: 13 ticks apart (156 samples at 48 kHz) they never
    // share a 128-sample block.
    static constexpr int kLpcTick = 2 + kOrder / 2, kFitTick = kLpcTick + 3, kFitSpacing = 13;
    static_assert(kFitTick + kFitSpacing + 1 < kTicksPerHop);

    /// Peak bell: log2 of the centre in Hz, gain in dB, log2 of Q.
    struct Bell {
        float pitch = 0.0f, gain = 0.0f, logQ = 0.0f;
    };
    /// A tracked formant. The audio path runs at `now`, which reaches `goal` at the end of the hop.
    struct Track {
        Bell now, goal, step;
        bool used = false;    // holds a formant, or one that is fading out
        bool matched = false; // seen in the last frame
    };
    /// TPT state-variable bell: coefficients and integrator states.
    struct Svf {
        float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, m = 0.0f;
        float s1 = 0.0f, s2 = 0.0f;
    };

    void push(const float* data, std::size_t n) noexcept;
    void render(float* data, std::size_t n) noexcept;
    void beginTick() noexcept;
    void decimate() noexcept;
    void analyse(int tick) noexcept;
    void updateSections() noexcept;
    void clearSections() noexcept;
    void balance() noexcept;

    void windowFrame() noexcept;
    void correlate(int lag) noexcept;
    void solveLpc() noexcept;
    void envelope() noexcept;
    void findPeaks() noexcept;
    void fitBells() noexcept;
    void track() noexcept;

    double sr_ = 48000.0;
    int factor_ = 4;            // decimation factor
    int tickSamples_ = 8;       // 2 * factor_
    float gridStart_ = 0.0f;    // log2 Hz of grid point 0
    float gridStep_ = 0.1f;     // octaves per grid point
    float maxHz_ = 21600.0f;    // highest centre of a section
    float piOverSr_ = 0.0f;

    std::vector<float> taps_;    // decimation low-pass, symmetric
    std::vector<float> input_;   // the newest taps + tick input samples, written twice (contiguous reads)
    std::vector<float> window_;  // analysis window, oldest sample first
    std::vector<float> history_; // decimated samples, written twice
    std::vector<float> frame_;   // windowed frame with a zero pad for the lags
    std::vector<float> cosines_; // kGrid rows of cos(k w), k = 1 to kOrder, stored by k

    int inputAt_ = 0, historyAt_ = 0;
    int inTick_ = 0;  // samples into the current tick
    int tick_ = 0;    // tick of the hop
    bool frameLive_ = false;
    float formantLike_ = 0.0f; // 1 for a formant spectrum, 0 for spectral lines
    std::array<double, kOrder + 1> corr_{};
    std::array<double, kOrder + 1> lagWindow_{};
    std::array<float, kOrder + 1> polyCorr_{};
    std::array<float, kGrid> level_{};
    std::array<Bell, kMaxPeaks> peaks_{};
    int peakCount_ = 0;

    std::array<Track, kMaxFormants> tracks_{};
    std::array<Svf, kMaxFormants> cancel_{}, restore_{};
    std::array<float, kMaxFormants> removed_{}, added_{};           // energy in this tick
    std::array<float, kMaxFormants> removedPower_{}, addedPower_{}; // smoothed over about a pitch period
    std::array<float, kMaxFormants> removedPeak_{}, addedPeak_{};   // held peaks
    std::array<float, kMaxFormants> trim_{1.0f, 1.0f, 1.0f}, trimStep_{}; // gain of what a restore bell adds

    float shiftTarget_ = 0.0f, shift_ = 0.0f; // semitones
    float mixTarget_ = 1.0f, mix_ = 1.0f;
    float fade_ = 0.0f;              // 0 when the shift is settled at 0
    float wet_ = 0.0f, wetStep_ = 0.0f;
    float shiftGlide_ = 0.1f, mixGlide_ = 0.1f, slowGlide_ = 0.1f, fadeStep_ = 0.1f; // per tick
    float removedHold_ = 0.9f, addedHold_ = 0.9f;                                    // per sample
    bool bypassed_ = true;
};

} // namespace km::dsp
