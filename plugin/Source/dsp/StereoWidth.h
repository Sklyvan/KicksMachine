#pragma once
// StereoWidth: left and right from a mono signal (part of P3-DSP-019, docs/contracts/stereo-width.md,
// D-606 to D-610). Used by: the output of the engine, after the render cache, and render_cli --stereo.
//
//   side  = gain x low bypass (first-order high-pass (freq) (five second-order allpasses (mid)))
//   left  = mid + side, right = mid - side
//
// The mid is never changed, so left + right is twice the mono signal. The side is turned down where
// |mid| + |side| would pass the ceiling: 4x detection, the least gain any point asks for held over the
// interpolator's support, then an average over what is left of the lookahead, so the gain moves in a
// straight line and is there in time. The caller therefore gives the mid twice: `early` runs lookahead
// samples ahead of `mid`. The ceiling is tested, not guaranteed for any input.
//
// Low bypass: 6th-order elliptic high-pass, 65 dB down at the edge, within 0.13 dB from 1.57 times the
// edge. Its sections are state-variable filters, so the edge can move while a signal runs.
//
// Settings count from a note. begin() sets them at once, for a note from silence. schedule() moves them
// over a fade while another kick still sounds. With no side the stage does no work and left and right are
// copies of the mid. When the input has been zero for 20 ms and the side is under -180 dBFS, the side
// ends in exact zeros.

#include "dsp/Realtime.h"
#include "dsp/Simd.h"

#include <array>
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
    static constexpr int kMinLookahead = 24, kMaxLookahead = 64;

    /// lookahead: samples by which `early` runs ahead of `mid`, kMinLookahead to kMaxLookahead (clamped).
    /// The ceiling is linear. Allocates nothing. Every path gives the same bits; one that this CPU has not
    /// falls back.
    void prepare(double sampleRate, int lookahead, float ceiling, simd::Path wanted = simd::Path::Avx2) noexcept;
    void reset() noexcept KM_REALTIME;
    /// Both keep a value for one that is not finite, and clamp the others.
    void begin(const Settings& s) noexcept KM_REALTIME;
    /// From `delay` samples of `early` on, over `fade` samples. A schedule that has not begun is replaced.
    void schedule(const Settings& s, std::size_t delay, std::size_t fade) noexcept KM_REALTIME;

    /// mid may be left. The output does not depend on how the stream is cut.
    void process(const float* early, const float* mid, float* left, float* right, std::size_t n) noexcept KM_REALTIME;
    /// Nothing sounds in the stage and nothing is scheduled.
    [[nodiscard]] bool isSilent() const noexcept KM_REALTIME { return zeroRun_ >= flushed_ && !pending_ && fadeLen_ == 0; }
    /// The side is off and has run out: left and right are copies until the next begin() or schedule().
    [[nodiscard]] bool isOff() const noexcept KM_REALTIME { return isSilent() && !running_; }
    /// The filters run: a schedule() goes on from what they hold and does not start them again.
    [[nodiscard]] bool isRunning() const noexcept KM_REALTIME { return running_; }
    /// Smallest factor on the side since reset(), 1 when it was never turned down.
    [[nodiscard]] float minSideFactor() const noexcept { return minFactor_; }

private:
    static constexpr std::size_t kChunk = 128, kSupport = 20, kAllpasses = 5, kSections = 3;
    static constexpr std::size_t kLook = static_cast<std::size_t>(kMaxLookahead);

    /// What the filters run on: the side gain, the high-pass coefficient g / (1 + g) and the low bypass's
    /// tan(pi edge / fs).
    struct Values {
        double gain = 0.0, corner = 0.0, edge = 0.0;
    };
    struct Section {
        double outIn = 0.0, outBand = 0.0, outLow = 0.0, keep = 0.0, band = 0.0, low = 0.0;
    };

    /// `current` where a setting is not finite.
    [[nodiscard]] Settings checked(const Settings& s) const noexcept KM_REALTIME;
    [[nodiscard]] Values valuesOf(const Settings& s) const noexcept KM_REALTIME;
    void setEdge(double edge) noexcept KM_REALTIME;
    void clearFilters() noexcept KM_REALTIME;
    void clearBuffers() noexcept KM_REALTIME;
    /// Side samples of k inputs with no change of phase inside; `fading` moves the values.
    void makeSide(const float* x, float* s, std::size_t k, bool fading) noexcept KM_REALTIME;
    /// The same through the AVX2 filters; nothing in the k samples may bring the filters to rest.
    void makeSideAvx2(const float* x, float* s, std::size_t k, bool fading) noexcept KM_REALTIME;
    /// The factor for the next k output samples; false when it is 1 throughout.
    bool sideFactor(std::size_t k) noexcept KM_REALTIME;
    void processChunk(const float* early, const float* mid, float* left, float* right, std::size_t k) noexcept KM_REALTIME;

    double fs_ = 48000.0;
    std::size_t look_ = 39, average_ = 20, hold_ = 40; ///< lookahead = kSupport + average - 1, hold = lookahead + 1
    std::size_t flushed_ = 0;   ///< zeros after which the buffers hold nothing
    std::size_t quietNeeded_ = 0;
    float ceiling_ = 1.0f;
    float reach_ = 1.0f;        ///< the most a point between samples can be of the largest sample around it
    simd::Path path_ = simd::Path::Baseline;

    Settings settings_;         ///< the latest given
    Values now_, from_, to_;
    std::size_t fadePos_ = 0, fadeLen_ = 0; ///< fadeLen_ 0: settled
    bool pending_ = false;
    Values next_;
    std::size_t delayLeft_ = 0, nextFade_ = 0;
    bool running_ = false;      ///< the filters run

    std::array<std::array<double, 2>, kAllpasses> apCoef_{};
    std::array<double, kAllpasses> z1_{}, z2_{};
    double hp_ = 0.0;
    std::array<Section, kSections> sec_{};
    std::array<double, kSections> ic1_{}, ic2_{};

    std::size_t quiet_ = 0;     ///< samples of zero input and inaudible side in a row
    std::size_t zeroRun_ = 0;   ///< samples in a row that put nothing into the buffers
    std::size_t calm_ = 0;      ///< samples in a row that asked for no reduction
    float minFactor_ = 1.0f;

    // Linear buffers: history, then the chunk.
    std::array<float, kSupport + kChunk> x_{};
    std::array<float, kLook + kChunk> s_{};
    std::array<float, 2 * kLook + kChunk> need_{}; ///< reduction each point asks for, 0 to 1
    std::array<float, 2 * kLook + kChunk> work_{}, held_{};
    std::array<float, kChunk> factor_{}, mids_{}, sides_{};
};

} // namespace km::dsp
