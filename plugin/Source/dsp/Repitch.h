#pragma once
// Render and repitch (BRIEF 6.1, feature P3-DSP-021): a layer is rendered at its base note and read
// back varispeed per MIDI note through a windowed-sinc polyphase interpolator.
//
// SincKernel: Kaiser-windowed sinc prototype tabulated at `phases` points per input sample and read
// with linear interpolation between phases. Live: 32 taps, 256 phases; reference: 64 taps, 512
// phases; Kaiser beta 8.5 (about -85 dB stopband). The cutoff puts the stopband edge at Nyquist
// (live 0.825, reference 0.913 of Nyquist). Pitching up by a ratio r > 1 stretches the kernel by r
// (cutoff divided by r, r times the taps), so content that would land above the output Nyquist is
// removed instead of folding back.
//
// Repitcher: streams. It pulls base-rate samples from a source callable `src(float* dst, size_t n)`
// in 32-sample chunks into a fixed ring (no allocation) just ahead of the read position, so there is
// no up-front render and the cost per output block is bounded (at most ratio x 32 base samples plus
// taps x ratio multiply-adds per output sample). Base samples before the start are silence. The
// read position is an exact multiple of the ratio (count x ratio in double), so the pitch has no
// drift. A ratio of exactly 1 is a bit-exact pass-through. Deterministic and block-size independent.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::dsp {

inline constexpr double kMaxRepitchRatio = 4.0;  ///< +24 semitones
inline constexpr double kMinRepitchRatio = 0.25; ///< -24 semitones

class SincKernel {
public:
    /// Builds the table (allocates). cutoff is relative to Nyquist.
    SincKernel(int taps, int phases, double beta, double cutoff);

    static const SincKernel& live();      ///< 32 taps, 256 phases
    static const SincKernel& reference(); ///< 64 taps, 512 phases

    [[nodiscard]] int taps() const noexcept { return taps_; }
    [[nodiscard]] int phases() const noexcept { return phases_; }
    [[nodiscard]] double beta() const noexcept { return beta_; }
    [[nodiscard]] double cutoff() const noexcept { return cutoff_; }
    /// Table K(j / phases), j = 0 .. taps/2 * phases, followed by a zero guard entry.
    [[nodiscard]] const float* data() const noexcept { return table_.data(); }

    /// Kernel value at offset t (input samples); 0 outside [-taps/2, taps/2].
    [[nodiscard]] float operator()(double t) const noexcept {
        const double a = std::abs(t) * static_cast<double>(phases_);
        const auto i = static_cast<std::size_t>(a);
        if (i + 1 >= table_.size()) return 0.0f;
        const auto f = static_cast<float>(a - static_cast<double>(i));
        return table_[i] + f * (table_[i + 1] - table_[i]);
    }

private:
    int taps_;
    int phases_;
    double beta_;
    double cutoff_;
    std::vector<float> table_; ///< K(j / phases), j = 0 .. taps/2 * phases, plus a zero guard
};

class Repitcher {
public:
    static constexpr std::size_t kRing = 2048; ///< power of two; covers 4x ratio with 64 taps
    static constexpr std::size_t kMask = kRing - 1;
    static constexpr std::size_t kChunk = 32;  ///< base samples per source call

    void setKernel(const SincKernel* kernel) noexcept { kernel_ = kernel; }
    /// Restart at base sample 0 with a new ratio (clamped to [kMinRepitchRatio, kMaxRepitchRatio]).
    void start(double ratio) noexcept {
        ratio_ = std::fmin(std::fmax(ratio, kMinRepitchRatio), kMaxRepitchRatio);
        scale_ = std::fmax(1.0, ratio_);
        identity_ = ratio_ == 1.0;
        count_ = 0;
        written_ = 0; // no clear needed: every read is of a sample written since this start
    }
    [[nodiscard]] double ratio() const noexcept { return ratio_; }
    /// Base samples pulled from the source so far.
    [[nodiscard]] std::int64_t baseSamplesRendered() const noexcept { return written_; }
    /// Base-sample position of the next output sample.
    [[nodiscard]] double position() const noexcept { return static_cast<double>(count_) * ratio_; }

    /// Writes n output samples (any n).
    template <typename Source>
    void process(Source&& src, float* out, std::size_t n) noexcept {
        const double halfWidth = 0.5 * static_cast<double>(kernel_->taps()) * scale_;
        for (std::size_t i = 0; i < n; ++i) {
            const double x = static_cast<double>(count_) * ratio_;
            const auto need = static_cast<std::int64_t>(std::floor(x + halfWidth)) + 1;
            while (written_ <= need) {
                const std::size_t w = static_cast<std::size_t>(written_) & kMask;
                float* dst = ring_.data() + w;
                src(dst, kChunk); // kRing is a multiple of kChunk: a chunk never wraps
                // Mirror into the second half so any kernel window reads contiguously.
                for (std::size_t c = 0; c < kChunk; ++c) ring_[w + kRing + c] = dst[c];
                written_ += static_cast<std::int64_t>(kChunk);
            }
            out[i] = identity_ ? ring_[static_cast<std::size_t>(count_) & kMask] : interpolate(x, halfWidth);
            ++count_;
        }
    }

private:
    // Sum over base samples j in the kernel window of K((j - x) / scale) * base[j], / scale. The
    // table position |j - x| * phases / scale stays inside the table plus its zero guard because
    // the window is [ceil(x - halfWidth), floor(x + halfWidth)]. Left and right halves run as two
    // loops so there is no abs or range check per tap; the mirrored ring makes the window contiguous.
    float interpolate(double x, double halfWidth) const noexcept {
        const auto lo = std::max<std::int64_t>(static_cast<std::int64_t>(std::ceil(x - halfWidth)), 0);
        const auto hi = static_cast<std::int64_t>(std::floor(x + halfWidth));
        const auto mid = std::min<std::int64_t>(static_cast<std::int64_t>(std::floor(x)), hi); // last j <= x
        const double step = static_cast<double>(kernel_->phases()) / scale_;
        const float* table = kernel_->data();
        const float* r = ring_.data() + (static_cast<std::size_t>(lo) & kMask); // r[j - lo] is base[j]
        float acc = 0.0f;
        for (std::int64_t j = lo; j <= mid; ++j) {
            const double pos = (x - static_cast<double>(j)) * step;
            const int idx = static_cast<int>(pos); // signed: one cvttsd2si
            const auto f = static_cast<float>(pos - static_cast<double>(idx));
            acc += (table[idx] + f * (table[idx + 1] - table[idx])) * r[j - lo];
        }
        for (std::int64_t j = mid + 1; j <= hi; ++j) {
            const double pos = (static_cast<double>(j) - x) * step;
            const int idx = static_cast<int>(pos);
            const auto f = static_cast<float>(pos - static_cast<double>(idx));
            acc += (table[idx] + f * (table[idx + 1] - table[idx])) * r[j - lo];
        }
        return acc * static_cast<float>(1.0 / scale_);
    }
    const SincKernel* kernel_ = nullptr;
    std::array<float, 2 * kRing> ring_{}; ///< kRing samples, mirrored once
    double ratio_ = 1.0;
    double scale_ = 1.0;
    bool identity_ = true;
    std::int64_t count_ = 0;   ///< output samples produced
    std::int64_t written_ = 0; ///< base samples in the ring (indices 0 .. written_-1)
};

} // namespace km::dsp
