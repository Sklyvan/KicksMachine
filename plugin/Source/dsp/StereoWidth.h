#pragma once
// StereoWidth: left and right from a mono signal (part of P3-DSP-019, docs/contracts/stereo-width.md,
// D-606 to D-610). Used by: the output of the engine, after the render cache, and render_cli --stereo.
//
//   side  = gain x low bypass (first-order high-pass (freq) (five second-order allpasses (mid)))
//   left  = mid + side, right = mid - side
//
// The mid is never changed, so left + right is twice the mono signal. The side is turned down, with
// lookahead and smoothly, where |mid| + |side| would pass the ceiling. The caller therefore gives the mid
// twice: `early` runs lookahead samples ahead of `mid`.
//
// Settings count from a note. begin() sets them at once, for a note from silence. schedule() moves them
// over a fade while another kick still sounds. With no side the stage does no work and left and right are
// copies of the mid.
//
// STUB: makes no side.

#include "dsp/Realtime.h"

#include <cstddef>

namespace km::dsp {

class StereoWidth {
public:
    struct Settings {
        float width = 1.0f;       ///< 0 to 2; the side gain is 2 (width - 1), none at 1 or less
        float freqHz = 4000.0f;   ///< corner of the first-order high-pass, 500 to 16000
        float bypassHz = 200.0f;  ///< no side below, 20 to 500
    };
    static constexpr float kMaxGain = 2.0f;

    /// lookahead: samples by which `early` runs ahead of `mid`, at least kMinLookahead. The ceiling is linear.
    static constexpr int kMinLookahead = 24;
    void prepare(double sampleRate, int lookahead, float ceiling);
    void reset() noexcept KM_REALTIME;
    /// Both ignore values that are not finite and clamp the others.
    void begin(const Settings& s) noexcept KM_REALTIME;
    /// From `delay` samples of `early` on, over `fade` samples. A schedule that has not begun is replaced.
    void schedule(const Settings& s, std::size_t delay, std::size_t fade) noexcept KM_REALTIME;

    /// mid may be left. The output does not depend on how the stream is cut.
    void process(const float* early, const float* mid, float* left, float* right, std::size_t n) noexcept KM_REALTIME;
    /// Nothing to add and nothing scheduled: left and right are copies.
    [[nodiscard]] bool isSilent() const noexcept KM_REALTIME { return true; }
    /// Smallest factor on the side since reset(), 1 when it was never turned down.
    [[nodiscard]] float minSideFactor() const noexcept { return 1.0f; }
};

} // namespace km::dsp
