#pragma once
// Multi-stage breakpoint envelope with per-segment tension (BRIEF 6.1).
// Used for amplitude, pitch (in semitones) and automation lanes (3 to 5 breakpoints).
// Per-sample output, recursive evaluation (one multiply-add per sample), no allocation.

#include <array>
#include <cstddef>

namespace km::dsp {

struct EnvSegment {
    double seconds = 0.0; ///< segment duration; 0 jumps immediately
    float target = 0.0f;  ///< value reached at the end of the segment
    float tension = 0.0f; ///< -1..1; 0 linear, > 0 fast start (convex decay), < 0 slow start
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

    // Recursive state: value = a_ + b_ * g_, g_ *= r_ each sample (exponential), or += step (linear).
    double current_ = 0.0;
    double a_ = 0.0, b_ = 0.0, g_ = 0.0, r_ = 1.0, step_ = 0.0;
    bool linear_ = true;
    std::size_t remaining_ = 0;
};

} // namespace km::dsp
