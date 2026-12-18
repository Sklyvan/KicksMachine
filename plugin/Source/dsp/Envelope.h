#pragma once
// Multi-stage breakpoint envelope with per-segment tension (BRIEF 6.1).
// Used for amplitude, pitch (in semitones) and automation lanes (3 to 5 breakpoints).
// Per-sample output, recursive evaluation (two multiply-adds per sample, one on the recursion chain), no allocation.
// process() holds ScopedNoDenormals itself (D-154).

#include <array>
#include <cstddef>

namespace km::dsp {

struct EnvSegment {
    double seconds = 0.0; ///< segment duration; 0 jumps immediately
    float target = 0.0f;  ///< value reached at the end of the segment
    float tension = 0.0f; ///< -1..1 (clamped; NaN is linear); 0 linear, > 0 fast start, < 0 slow start
};

class Envelope {
public:
    static constexpr std::size_t kMaxSegments = 8;

    void prepare(double sampleRate, int maxBlock) noexcept;
    void reset() noexcept;

    /// Configure; takes effect on the next noteOn(). Extra segments beyond kMaxSegments are ignored.
    void setStart(float value) noexcept { start_ = value; }
    void setSegments(const EnvSegment* segs, std::size_t count) noexcept;

    void noteOn() noexcept;
    void process(float* out, std::size_t n) noexcept;

    [[nodiscard]] bool finished() const noexcept { return segIndex_ >= count_; }
    /// Samples process() still has to produce before finished() turns true (0 once it is).
    [[nodiscard]] std::size_t samplesToFinish() const noexcept;
    /// Index of the segment the next sample belongs to; equals the segment count once finished().
    [[nodiscard]] std::size_t stage() const noexcept { return segIndex_; }
    [[nodiscard]] float value() const noexcept { return static_cast<float>(current_); }

    /// Shape function used by every segment: maps x in [0, 1] to [0, 1]. Exposed for tests and the UI.
    static double shape(double x, float tension) noexcept;

private:
    void beginSegment() noexcept;
    [[nodiscard]] std::size_t segmentLength(std::size_t i) const noexcept;

    std::array<EnvSegment, kMaxSegments> segs_{};
    std::size_t count_ = 0;
    std::size_t segIndex_ = 0;
    double sampleRate_ = 48000.0;
    float start_ = 0.0f;

    // Recursive state: value = from_ + b_ * u_, u_ = u_ * r_ + rm1_ each sample (exponential,
    // u = e^{kx} - 1, r = e^{k/len}, rm1 = r - 1 from expm1), or current_ += step_ (linear).
    double current_ = 0.0;
    double from_ = 0.0, b_ = 0.0, u_ = 0.0, r_ = 1.0, rm1_ = 0.0, step_ = 0.0;
    bool linear_ = true;
    std::size_t remaining_ = 0;
};

} // namespace km::dsp
