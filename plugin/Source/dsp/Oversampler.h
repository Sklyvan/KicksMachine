#pragma once
// Oversampler: cascaded 2x half-band up/down sampling for factors 1, 2, 4, 8 and 16. BRIEF 6.2,
// DECISIONS D-015. Used by NonlinearStage (all nonlinear layers, both renderers).
//
// Two filter families behind one interface:
//  - LiveIir: polyphase allpass IIR half-bands (elliptic, all zeros on the unit circle, poles
//    inside: minimum phase, no pre-ringing before the tok). Latency is the round-trip DC group
//    delay, fractional: 2.70 / 2.99 / 4.18 / 5.33 base samples for 2x / 4x / 8x / 16x.
//    latencySamples() rounds it.
//  - ReferenceFir: linear-phase equiripple FIR half-bands, >= 113 dB stopband per stage. The
//    round trip is linear phase with an exact integer delay latencySamples(); a short pad at the
//    top rate makes it whole, including any integer inner delay the caller declares (one top-rate
//    sample per ADAA2 shaper), so callers can trim it sample-exactly.
//
// Per block (n <= maxBlock): auto hi = os.upsample(in, n); process hi in place; os.downsample(out, n).
// `in` and `out` may alias. Or, for any n: os.process(data, n, [&](std::span<float> hi) { ... }). No allocation after prepare(); deterministic; float32 audio path.
//
// Precondition: the caller holds FTZ and DAZ (ScopedNoDenormals) around upsample() and
// downsample(). The IIR allpass sections are recursive and carry no anti-denormal offset: without
// FTZ/DAZ their state decays into subnormals after a burst and stays there (a limit cycle near
// 1e-45 at 22x to 31x the CPU). process() and NonlinearStage::process hold the guard themselves
// (and restore the caller's mode). Debug builds assert the precondition in upsample() and
// downsample() on x86 (MXCSR FTZ and DAZ) and arm64 (FPCR FZ); elsewhere the check is a no-op.
//
// The designs are normalised: at 48 kHz the passband is 20 kHz and nothing folds into 0 to 20 kHz;
// at other rates the edges scale with the sample rate. The 20 to 24 kHz band is NOT protected:
// stage 1 folds 24 to 28 kHz into it on the way down, and a following up-sampler images it back
// above 24 kHz, where a later nonlinearity can mix it into the audio band. It is inaudible only if
// nothing nonlinear follows (DECISIONS D-017, docs/BLOCKERS.md).

#include "dsp/Denormals.h" // ScopedNoDenormals: the caller's precondition (above)
#include "dsp/Realtime.h"   // KM_REALTIME

#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace km::dsp {

enum class OversamplingFilter { LiveIir, ReferenceFir };

namespace detail {

/// FIR half-band interpolator (x2), polyphase: even outputs from the side taps, odd outputs a delay.
class FirHalfbandUp {
public:
    static constexpr std::size_t kMaxSide = 64;
    void setTaps(std::span<const float> side) noexcept;
    void reset() noexcept;
    void process(const float* in, std::size_t n, float* out) noexcept; // out: 2n samples
private:
    std::array<float, kMaxSide / 2> g_{}; // 2 * side taps, first half (symmetric)
    std::array<float, 2 * kMaxSide> hist_{};
    std::size_t k_ = 0, m_ = 0, pos_ = 0;
};

/// FIR half-band decimator (/2), polyphase. In place allowed (out == in).
class FirHalfbandDown {
public:
    static constexpr std::size_t kMaxSide = 64;
    void setTaps(std::span<const float> side) noexcept;
    void reset() noexcept;
    void process(const float* in, std::size_t n, float* out) noexcept; // in: 2n samples
private:
    std::array<float, kMaxSide / 2> h_{};
    std::array<float, 2 * kMaxSide> even_{};
    std::array<float, 2 * kMaxSide> odd_{};
    std::size_t k_ = 0, m_ = 0, pos_ = 0;
};

/// Cascade of first-order allpasses (a + z^-1) / (1 + a z^-1) at the low rate. Without FTZ a
/// decaying tail settles into a subnormal limit cycle (measured 25x slower on 10 s of silence after
/// a burst, feature P3-DSP-027), so the half-bands dead-zone flush the state every 32 samples on a
/// fixed grid (flushState(), DECISIONS D-078). Per-sample flushing cost 40 to 55% of the IIR round
/// trip; the grid keeps the output independent of the block size.
class AllpassChain {
public:
    static constexpr std::size_t kMax = 8;
    void setCoefs(std::span<const float> coefs, std::size_t first) noexcept; // every 2nd from `first`
    void reset() noexcept;
    float tick(float x) noexcept {
        for (std::size_t i = 0; i < n_; ++i) {
            const float y = a_[i] * (x - mem_[i + 1]) + mem_[i];
            mem_[i] = x;
            x = y;
        }
        mem_[n_] = x;
        return x;
    }
    void flushState() noexcept {
        for (std::size_t i = 0; i <= n_; ++i) mem_[i] = flushTiny(mem_[i]);
    }

    [[nodiscard]] bool atRest() const noexcept {
        for (std::size_t i = 0; i <= n_; ++i)
            if (mem_[i] != 0.0f) return false;
        return true;
    }

private:
    std::array<float, kMax> a_{};
    std::array<float, kMax + 1> mem_{};
    std::size_t n_ = 0;
};

class IirHalfbandUp {
public:
    void setCoefs(std::span<const float> coefs) noexcept;
    void reset() noexcept;
    void process(const float* in, std::size_t n, float* out) noexcept;
    [[nodiscard]] bool atRest() const noexcept { return p0_.atRest() && p1_.atRest(); }
    void skip(std::size_t n) noexcept { count_ += static_cast<unsigned>(n); }
private:
    AllpassChain p0_, p1_;
    unsigned count_ = 0; // flush grid (D-078)
};

class IirHalfbandDown {
public:
    void setCoefs(std::span<const float> coefs) noexcept;
    void reset() noexcept;
    void process(const float* in, std::size_t n, float* out) noexcept; // in place allowed
    [[nodiscard]] bool atRest() const noexcept { return prevOdd_ == 0.0f && p0_.atRest() && p1_.atRest(); }
    void skip(std::size_t n) noexcept { count_ += static_cast<unsigned>(n); }
private:
    AllpassChain p0_, p1_;
    float prevOdd_ = 0.0f;
    unsigned count_ = 0; // flush grid (D-078)
};

} // namespace detail

class Oversampler {
public:
    static constexpr int kMaxFactor = 16;
    static constexpr int kMaxStages = 4;

    /// factor in {1, 2, 4, 8, 16} (others are rounded up to the next power of two, max 16).
    /// innerDelayTopRate: whole top-rate samples of delay that the caller's processing between
    /// upsample() and downsample() adds; included in the latency (and in the FIR padding).
    /// prepare(sampleRate, maxBlock) alone selects the BRIEF 6.2 live default: IIR at 4x (D-026).
    void prepare(double sampleRate, int maxBlock, int factor = 4,
                 OversamplingFilter filter = OversamplingFilter::LiveIir, int innerDelayTopRate = 0);
    void reset() noexcept;

    /// High-rate host form of the block interface (P1-DSP-001): for any n, in chunks of at most
    /// maxBlock base-rate samples, upsample() the chunk, call atHighRate(std::span<float>) on the
    /// oversampled samples (process them in place), then downsample() back into `data`.
    /// Bit-identical to calling the three steps by hand. The callable is a template parameter
    /// (no std::function); it runs on the audio thread and must not throw or allocate. Holds
    /// FTZ/DAZ for the whole call, callable included, and restores the caller's mode on return.
    template <typename F>
    void process(float* data, std::size_t n, F&& atHighRate) noexcept KM_REALTIME {
        const ScopedNoDenormals noDenormals;
        const std::size_t chunk = maxBlock_ > 0 ? maxBlock_ : 1;
        while (n > 0) {
            const std::size_t m = n < chunk ? n : chunk;
            atHighRate(upsample(data, m));
            downsample(data, m);
            data += m;
            n -= m;
        }
    }

    /// Upsamples n <= maxBlock base-rate samples; returns n * factor samples at the high rate,
    /// valid until the next upsample(). Process them in place, then call downsample().
    std::span<float> upsample(const float* in, std::size_t n) noexcept;
    /// Downsamples the buffer returned by the last upsample() into n base-rate samples.
    void downsample(float* out, std::size_t n) noexcept;

    /// Live filters: every state is exactly zero, so zeros in give zeros out and leave it so. The
    /// reference FIR never says so.
    [[nodiscard]] bool atRest() const noexcept KM_REALTIME {
        if (filter_ != OversamplingFilter::LiveIir) return false;
        for (std::size_t s = 0; s < static_cast<std::size_t>(stages_); ++s)
            if (!iirUp_[s].atRest() || !iirDown_[s].atRest()) return false;
        return true;
    }
    /// What n base-rate zeros do at rest: only the time of the flush grids moves on.
    void skip(std::size_t n) noexcept KM_REALTIME {
        for (std::size_t s = 0; s < static_cast<std::size_t>(stages_); ++s) {
            iirUp_[s].skip(n << s);
            iirDown_[s].skip(n << s);
        }
    }

    int factor() const noexcept { return factor_; }
    OversamplingFilter filter() const noexcept { return filter_; }
    double sampleRate() const noexcept { return sampleRate_; }
    /// Round-trip latency in base-rate samples: exact for the FIR, rounded DC group delay for the IIR.
    int latencySamples() const noexcept { return latency_; }
    /// FIR: equal to latencySamples(). IIR: DC group delay of the round trip plus the inner delay.
    double latencyExact() const noexcept { return latencyExact_; }
    /// Number of upsample() / downsample() calls since prepare() (diagnostics and tests).
    std::size_t upsampleCalls() const noexcept { return upCalls_; }
    std::size_t downsampleCalls() const noexcept { return downCalls_; }

    /// Side taps of FIR stage 1..4 (h[0], h[2], ..., symmetric, centre tap 1/2 implied).
    static std::span<const float> firStageTaps(int stage) noexcept;
    /// Allpass coefficients of IIR stage 1..log2(factor) for a factor; empty if out of range.
    static std::span<const float> iirStageCoefs(int factor, int stage) noexcept;

private:
    double sampleRate_ = 48000.0;
    int factor_ = 1;
    int stages_ = 0;
    std::size_t maxBlock_ = 0;
    OversamplingFilter filter_ = OversamplingFilter::LiveIir;
    int latency_ = 0;
    double latencyExact_ = 0.0;

    std::array<detail::FirHalfbandUp, kMaxStages> firUp_{};
    std::array<detail::FirHalfbandDown, kMaxStages> firDown_{};
    std::array<detail::IirHalfbandUp, kMaxStages> iirUp_{};
    std::array<detail::IirHalfbandDown, kMaxStages> iirDown_{};

    // Top-rate pad (FIR only) so the round trip is a whole number of base-rate samples.
    std::array<float, kMaxFactor> pad_{};
    std::size_t padLen_ = 0, padPos_ = 0;

    std::vector<float> bufA_, bufB_;
    bool topInA_ = true;
    std::size_t topLen_ = 0;
    std::size_t upCalls_ = 0, downCalls_ = 0;
};

} // namespace km::dsp
