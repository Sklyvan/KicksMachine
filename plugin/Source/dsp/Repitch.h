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
// no up-front render and the cost per output block is bounded. Base samples before the start are
// silence. The read position is an exact multiple of the ratio (count x ratio in double), so the
// pitch has no drift. A ratio of exactly 1 is a bit-exact pass-through. Deterministic and block-size
// independent. Both directions run on contiguous polyphase branches (BRIEF 6.3), two branches
// interpolated linearly, so every tap is a vectorisable multiply-add with no per-tap index math:
// pitching down gathers `taps` base samples per output (two dot products); pitching up uses the
// transposed form, each base sample scattering `taps` weighted copies into an output accumulator, so
// the stretched kernel costs ratio x taps multiply-adds per output without stretching the table.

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
    /// Builds the tables (allocates). cutoff is relative to Nyquist; taps is a multiple of 8.
    SincKernel(int taps, int phases, double beta, double cutoff);

    static const SincKernel& live();      ///< 32 taps, 256 phases
    static const SincKernel& reference(); ///< 64 taps, 512 phases

    [[nodiscard]] int taps() const noexcept { return taps_; }
    [[nodiscard]] int phases() const noexcept { return phases_; }
    [[nodiscard]] double beta() const noexcept { return beta_; }
    [[nodiscard]] double cutoff() const noexcept { return cutoff_; }

    /// Kernel value at offset t (input samples); 0 outside [-taps/2, taps/2].
    [[nodiscard]] float operator()(double t) const noexcept {
        const double a = std::abs(t) * static_cast<double>(phases_);
        const auto i = static_cast<std::size_t>(a);
        if (i + 1 >= table_.size()) return 0.0f;
        const auto f = static_cast<float>(a - static_cast<double>(i));
        return table_[i] + f * (table_[i + 1] - table_[i]);
    }

    /// Polyphase branch p (0..phases): K(k - taps/2 + 1 - p / phases) for k = 0..taps-1, contiguous.
    /// Branches p and p + 1 interpolated linearly give the kernel at any fractional offset.
    [[nodiscard]] const float* branch(int p) const noexcept {
        return bank_.data() + static_cast<std::size_t>(p) * static_cast<std::size_t>(taps_);
    }
    /// branch(p + 1) - branch(p), tap by tap (p in 0..phases-1).
    [[nodiscard]] const float* delta(int p) const noexcept {
        return delta_.data() + static_cast<std::size_t>(p) * static_cast<std::size_t>(taps_);
    }

private:
    int taps_;
    int phases_;
    double beta_;
    double cutoff_;
    std::vector<float> table_; ///< K(j / phases), j = 0 .. taps/2 * phases, plus a zero guard
    std::vector<float> bank_;  ///< (phases + 1) branches of taps coefficients
    std::vector<float> delta_; ///< phases branch differences of taps coefficients
};

class Repitcher {
public:
    static constexpr std::size_t kRing = 2048; ///< base ring, power of two, mirrored once
    static constexpr std::size_t kMask = kRing - 1;
    static constexpr std::size_t kChunk = 32; ///< base samples per source call
    static constexpr std::size_t kPad = 64;   ///< zeros before base sample 0 (>= taps / 2, multiple of kChunk)
    static constexpr std::size_t kAcc = 512;  ///< scatter accumulator ring (> kAhead + 64 taps + 1)
    /// prefetch(): scatter at most this many outputs ahead of the read position (pitching up), or
    /// pull at most this many base samples ahead (pitching down).
    static constexpr std::int64_t kAhead = 256;
    static constexpr int kMaxTaps = 64;

    void setKernel(const SincKernel* kernel) noexcept { kernel_ = kernel; }
    /// Restart at base sample 0 with a new ratio (clamped to [kMinRepitchRatio, kMaxRepitchRatio]).
    void start(double ratio) noexcept {
        // Only the accumulator slots the previous run scattered into and has not read yet can be
        // non-zero (process() clears each slot it reads): outputs count_ up to the last scattered
        // base sample's reach. Clearing just those keeps a note-on cheap with the larger ring.
        if (scatter_ && scattered_ > 0) {
            const auto reach = static_cast<std::int64_t>(std::floor(static_cast<double>(scattered_ - 1) * inv_)) +
                               static_cast<std::int64_t>(kMaxTaps / 2);
            const std::int64_t hi = std::min(reach, count_ + static_cast<std::int64_t>(kAcc) - 1);
            for (std::int64_t c = count_; c <= hi; ++c) acc_[static_cast<std::size_t>(c) & (kAcc - 1)] = 0.0f;
        }
        ratio_ = std::fmin(std::fmax(ratio, kMinRepitchRatio), kMaxRepitchRatio);
        inv_ = 1.0 / ratio_;
        identity_ = ratio_ == 1.0;
        scatter_ = ratio_ > 1.0;
        count_ = 0;
        written_ = 0;
        scattered_ = 0;
        std::fill(ring_.begin(), ring_.begin() + kPad, 0.0f); // silence before the start
        std::fill(ring_.begin() + kRing, ring_.begin() + kRing + kPad, 0.0f);
    }
    [[nodiscard]] double ratio() const noexcept { return ratio_; }

    /// Does up to `budget` output samples' worth of future work now, so a later process() has less
    /// to do: pitching up, it scatters base samples up to kAhead outputs ahead (pulling them from
    /// src as needed); pitching down, it pulls base samples up to kAhead ahead. The output does not
    /// change: base samples are pulled in the same order, and every accumulator slot receives its
    /// contributions in the same order (increasing base sample), only earlier. Returns the budget
    /// used (outputs ahead gained).
    template <typename Source>
    std::int64_t prefetch(Source&& src, std::int64_t budget) noexcept {
        if (identity_ || budget <= 0) return 0;
        const int taps = kernel_->taps();
        const auto half = static_cast<std::int64_t>(taps / 2);
        if (scatter_) {
            // Scattered base samples cover outputs below scattered / r - half (complete) and touch
            // outputs up to scattered / r + half, which must stay inside the accumulator ring.
            const double from = static_cast<double>(scattered_) * inv_;
            const double ahead = from - static_cast<double>(count_) - static_cast<double>(half);
            const double room = static_cast<double>(kAhead) - ahead;
            if (room <= 0.0) return 0;
            const double limit = from + std::min(room, static_cast<double>(budget));
            while (static_cast<double>(scattered_) * inv_ < limit) scatterOne(src, taps, half);
            return static_cast<std::int64_t>(static_cast<double>(scattered_) * inv_ - from);
        }
        const auto need = static_cast<std::int64_t>(std::floor(position())) + half + 1;
        const std::int64_t target = std::min(need + kAhead, written_ + budget);
        const std::int64_t before = written_;
        while (written_ < target) pull(src);
        return written_ - before;
    }
    /// Base samples pulled from the source so far.
    [[nodiscard]] std::int64_t baseSamplesRendered() const noexcept { return written_; }
    /// Base-sample position of the next output sample.
    [[nodiscard]] double position() const noexcept { return static_cast<double>(count_) * ratio_; }

    /// Writes n output samples (any n).
    template <typename Source>
    void process(Source&& src, float* out, std::size_t n) noexcept {
        const int taps = kernel_->taps();
        const auto half = static_cast<std::int64_t>(taps / 2);
        if (scatter_) {
            const double limitOffset = static_cast<double>(half);
            for (std::size_t i = 0; i < n; ++i) {
                // Output c is complete once every base sample j with j / r < c + taps/2 is scattered.
                const double limit = static_cast<double>(count_) + limitOffset;
                while (static_cast<double>(scattered_) * inv_ < limit) scatterOne(src, taps, half);
                float& slot = acc_[static_cast<std::size_t>(count_) & (kAcc - 1)];
                out[i] = slot;
                slot = 0.0f;
                ++count_;
            }
            return;
        }
        const auto phases = static_cast<double>(kernel_->phases());
        for (std::size_t i = 0; i < n; ++i) {
            const double x = static_cast<double>(count_) * ratio_;
            const double fl = floorNonNegative(x);
            const auto j0 = static_cast<std::int64_t>(fl);
            while (written_ <= j0 + half) pull(src);
            if (identity_) {
                out[i] = ring_[static_cast<std::size_t>(count_ + static_cast<std::int64_t>(kPad)) & kMask];
            } else {
                // Gather (r < 1, kernel not stretched): taps j0 - half + 1 .. j0 + half, offsets on
                // the branch grid of frac(x).
                const double fp = (x - fl) * phases;
                const int p = static_cast<int>(fp);
                const auto g = static_cast<float>(fp - static_cast<double>(p));
                const float* r =
                    ring_.data() + (static_cast<std::size_t>(j0 - half + 1 + static_cast<std::int64_t>(kPad)) & kMask);
                const float d0 = dot(kernel_->branch(p), r, taps);
                // On the branch grid (g = 0, e.g. every sample of an octave down) the second branch
                // has no weight: d0 + 0 * (d1 - d0) is d0.
                out[i] = g == 0.0f ? d0 : d0 + g * (dot(kernel_->branch(p + 1), r, taps) - d0);
            }
            ++count_;
        }
    }

private:
    template <typename Source>
    void pull(Source& src) noexcept {
        const std::size_t w = static_cast<std::size_t>(written_ + static_cast<std::int64_t>(kPad)) & kMask;
        float* dst = ring_.data() + w;
        src(dst, kChunk); // kRing and kPad are multiples of kChunk: a chunk never wraps
        for (std::size_t c = 0; c < kChunk; ++c) ring_[w + kRing + c] = dst[c]; // mirror
        written_ += static_cast<std::int64_t>(kChunk);
    }

    /// Scatter (r > 1, the transposed form of the stretched kernel): base sample j sits at output
    /// time u = j / r and adds x[j] / r * K(c - u) to outputs c = floor(u) - taps/2 + 1 .. floor(u)
    /// + taps/2, i.e. the unstretched kernel on the branch grid of frac(u). Same filter as
    /// sum_j K((j - c r) / r) x[j] / r, but every tap is a contiguous multiply-add.
    template <typename Source>
    void scatterOne(Source& src, int taps, std::int64_t half) noexcept {
        const std::int64_t j = scattered_++;
        while (written_ <= j) pull(src);
        const float v =
            ring_[static_cast<std::size_t>(j + static_cast<std::int64_t>(kPad)) & kMask] * static_cast<float>(inv_);
        const double u = static_cast<double>(j) * inv_;
        const double fl = floorNonNegative(u);
        const double fp = (u - fl) * static_cast<double>(kernel_->phases());
        const int p = static_cast<int>(fp);
        const auto g = static_cast<float>(fp - static_cast<double>(p));
        std::int64_t first = static_cast<std::int64_t>(fl) - half + 1;
        int k0 = 0;
        if (first < 0) { // outputs before the start do not exist
            k0 = static_cast<int>(-first);
            if (k0 >= taps) return;
            first = 0;
        }
        const auto s = static_cast<std::size_t>(first) & (kAcc - 1);
        const auto n = static_cast<std::size_t>(taps - k0);
        const std::size_t n1 = std::min(n, kAcc - s);
        float* __restrict a = acc_.data();
        const float* __restrict b = kernel_->branch(p) + k0;
        if (g == 0.0f) {
            // On the branch grid (every base sample of an exact octave up): the tap is b0 * v, as
            // (b0 + 0 * d) * v is. The tap is its own statement so a compiler that contracts
            // a * b + c (arm64) cannot fuse it into the accumulation: the rounding stays per tap.
            for (std::size_t m = 0; m < n1; ++m) {
                const float w = b[m] * v;
                a[s + m] += w;
            }
            for (std::size_t m = n1; m < n; ++m) {
                const float w = b[m] * v;
                a[m - n1] += w;
            }
            return;
        }
        const float* __restrict d = kernel_->delta(p) + k0;
        for (std::size_t m = 0; m < n1; ++m) {
            const float w = (b[m] + g * d[m]) * v;
            a[s + m] += w;
        }
        for (std::size_t m = n1; m < n; ++m) {
            const float w = (b[m] + g * d[m]) * v;
            a[m - n1] += w;
        }
    }

    /// std::floor for x >= 0 (read positions): truncation, no libm call on the SSE2 baseline.
    static double floorNonNegative(double x) noexcept { return static_cast<double>(static_cast<std::int64_t>(x)); }

    /// Dot product of n (multiple of 8) floats with eight independent partial sums (vectorises).
    static float dot(const float* __restrict a, const float* __restrict b, int n) noexcept {
        float s[8] = {};
        for (int k = 0; k < n; k += 8)
            for (int l = 0; l < 8; ++l) s[l] += a[k + l] * b[k + l];
        return ((s[0] + s[1]) + (s[2] + s[3])) + ((s[4] + s[5]) + (s[6] + s[7]));
    }

    const SincKernel* kernel_ = nullptr;
    std::array<float, 2 * kRing> ring_{}; ///< base sample j at (j + kPad) & kMask, mirrored once
    std::array<float, kAcc> acc_{};       ///< scatter: pending output c at c & (kAcc - 1)
    double ratio_ = 1.0;
    double inv_ = 1.0;
    bool identity_ = true;
    bool scatter_ = false;
    std::int64_t count_ = 0;     ///< output samples produced
    std::int64_t written_ = 0;   ///< base samples pulled (indices 0 .. written_-1)
    std::int64_t scattered_ = 0; ///< scatter: base samples already added to the accumulator
};

} // namespace km::dsp