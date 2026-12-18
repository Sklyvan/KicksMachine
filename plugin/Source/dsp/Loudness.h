#pragma once
// Short-term loudness meter and whole-render loudness normaliser (P1-DSP-020, BRIEF 6.1, DECISIONS
// D-252). Used by: every style (output chain, `out.normalise` and `out.targetLufs`).
//
// LoudnessMeter: K-weighted short-term loudness by the rule of tools/kicklab/features/loudness.py
// (maximum over 3 s windows, hop 100 ms, zero padded at both ends, channel powers added; the
// K-weighting is pyloudnorm's, designed for the actual sample rate). Streaming: one energy per 100 ms
// hop, a ring of the last 30 and a running maximum, nothing proportional to the render length.
// LoudnessNormaliser: control-side gain that brings a whole render to a target short-term LUFS.
#include "dsp/Realtime.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace km::dsp {

class LoudnessMeter {
public:
    static constexpr double kFloorLufs = -150.0; // silence and empty input, as kicklab DB_FLOOR

    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;
    /// Mono (or one channel). Non-finite samples count as 0. Block partition never changes the result.
    /// Use either process() or processStereo() between two reset() calls, not both.
    void process(const float* data, std::size_t n) noexcept KM_REALTIME;
    /// Two channels: their mean squares add (channel weight 1 each).
    void processStereo(const float* left, const float* right, std::size_t n) noexcept KM_REALTIME;
    /// Maximum short-term (3 s) loudness of everything processed since reset(), kFloorLufs if silent.
    /// A render shorter than 0.4 s includes the K-weighting's ringing up to 0.4 s, as kicklab pads it.
    double shortTermMaxLufs() const noexcept KM_REALTIME;

private:
    static constexpr std::size_t kMaxBlocks = 32;

    struct Biquad {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    };
    struct State {
        std::array<double, 8> z{};      // [channel][filter][2] transposed direct form II states
        double acc = 0.0;               // energy of the current (partial) hop
        std::uint64_t accFill = 0;      // samples in the current hop
        std::array<double, kMaxBlocks> ring{}; // energies of the last complete hops
        std::size_t ringPos = 0;
        double best = 0.0;              // largest window energy seen (sum over the window)
        std::uint64_t total = 0;        // samples processed
    };

    template <int Channels>
    static void feed(State& s, const std::array<Biquad, 2>& f, std::uint64_t hop, std::size_t blocks,
                     const double* x) noexcept KM_REALTIME;
    static void closeHop(State& s, std::size_t blocks) noexcept KM_REALTIME;

    std::array<Biquad, 2> filt_{}; // pyloudnorm's high shelf, then its high pass
    std::uint64_t hop_ = 4800, win_ = 144000, minLen_ = 19201;
    std::size_t blocks_ = 30;
    int channels_ = 0; // 0 until the first process call
    State st_{};
};

class LoudnessNormaliser {
public:
    static constexpr double kMinTargetLufs = -30.0;   // registry out.targetLufs range
    static constexpr double kMaxTargetLufs = 0.0;
    static constexpr double kDefaultTargetLufs = -8.0;
    static constexpr double kSilenceFloorLufs = -60.0; // measured at or below this: unity gain
    static constexpr double kMaxCutDb = -60.0;

    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;
    /// Clamped to [kMinTargetLufs, kMaxTargetLufs]; NaN keeps the current value.
    void setTargetLufs(double lufs) noexcept;
    double targetLufs() const noexcept { return target_; }
    /// Measure pass over the whole render (any number of calls), then gainDb() / process().
    void analyse(const float* data, std::size_t n) noexcept KM_REALTIME;
    void analyseStereo(const float* left, const float* right, std::size_t n) noexcept KM_REALTIME;
    double measuredLufs() const noexcept KM_REALTIME;
    /// Gain in dB for the analysed render: max(target - measured, kMaxCutDb) (so at most 60 dB of boost:
    /// target 0 over the floor), 0 when measured is at or below kSilenceFloorLufs or not a number.
    double gainDb() const noexcept KM_REALTIME;
    static double gainDbFor(double measuredLufs, double targetLufs) noexcept;
    /// In place: multiplies by the linear gain; exactly 1 leaves the data bit-identical.
    void process(float* data, std::size_t n) noexcept KM_REALTIME;

private:
    void refresh() const noexcept KM_REALTIME;

    LoudnessMeter meter_;
    double target_ = kDefaultTargetLufs;
    mutable bool valid_ = false; // measured_ and gain_ match the analysis and target
    mutable double measured_ = LoudnessMeter::kFloorLufs;
    mutable double gainDb_ = 0.0;
    mutable double gainLin_ = 1.0;
};

} // namespace km::dsp
