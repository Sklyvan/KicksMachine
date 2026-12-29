#pragma once
// What the host's points do to a kick that already sounds (P5-PAR-002, D-651). Used by KickEngine only.
//
// Five parameters act behind the stored render and may move under a sounding kick: master.gain, widener.width,
// widener.freq, widener.lowBypass and monoBelow.freq, also through a macro. A change begins at its sample.
// Every value runs through an average over 4/3 ms, so a jump becomes a straight line of that length and a line
// stays one: no step, whatever the host sends. The result depends on the values at the samples alone, not on
// how the stream is cut. Audio thread, except prepare() and the constructors: no allocation, lock or I/O.

#include "dsp/Realtime.h"
#include "dsp/StereoWidth.h"
#include "engine/HostPoints.h"
#include "engine/Macros.h"
#include "engine/ParamValues.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace km::engine {

/// 4/3 ms, at least one sample: 64 at 48 kHz.
[[nodiscard]] std::size_t moveSamples(double sampleRate) noexcept;

/// The value one parameter has under the host's points, macros applied, at its display step: what a note on that
/// sample would play.
class MovingParam {
public:
    /// Off the audio thread.
    explicit MovingParam(ParamId id);
    /// For the points of one block. base: the values the macros and the host's points work on. The macros must
    /// stay until end().
    void begin(const HostPoints& points, const MacroSet& macros, const ParamValues& base) noexcept KM_REALTIME;
    void end() noexcept KM_REALTIME { moves_ = false; }
    /// The host moves this parameter, or a macro on it, in this block. Else at() must not be called.
    [[nodiscard]] bool moves() const noexcept KM_REALTIME { return moves_; }
    /// Samples may not go back.
    [[nodiscard]] float at(std::size_t sample) noexcept KM_REALTIME;
    /// The value of the last at() counts for a kick that sounds: it has left the one before the block, in this
    /// call of the engine or an earlier one for the same block (a value may come back on the sample of a note, which
    /// starts a new call). Until then a curve says nothing new. The kick may have another value, for a knob of the window does not reach
    /// it, and must not move before the host's curve does, in whatever block that starts.
    [[nodiscard]] bool left() const noexcept KM_REALTIME { return left_; }

private:
    [[nodiscard]] float valueAt(std::int64_t sample) noexcept KM_REALTIME;
    static constexpr std::size_t kNoSlot = static_cast<std::size_t>(-1);
    /// A host parameter that may have points.
    struct Source {
        std::size_t slot = kNoSlot;
        const HostParam* param = nullptr;
        const ParamSpec* spec = nullptr;
        HostCurve curve;
        bool curved = false;
        float value = 0.0f; ///< without points, or behind the last
        void begin(const HostPoints& points, const ParamValues& base) noexcept KM_REALTIME;
        [[nodiscard]] float at(std::int64_t sample) noexcept KM_REALTIME;
        [[nodiscard]] bool done() const noexcept KM_REALTIME { return !curved || !curve.line; }
    };
    struct Term { // of macros_
        std::uint8_t macro = 0, target = 0;
    };
    static Source sourceOf(ParamId id);

    ParamId id_;
    const ParamSpec* spec_;
    Source own_;
    std::array<Source, kMaxMacros> knobs_;
    std::array<Term, kMaxMacros * kMaxMacroTargets> terms_{};
    std::size_t termCount_ = 0, setCount_ = 0; ///< the setting mappings come first in terms_, then the adding ones
    const MacroSet* macros_ = nullptr;
    bool moves_ = false;
    bool still_ = false; ///< behind the last point of everything: value_ stays
    bool left_ = false;
    std::uint64_t block_ = 0; ///< HostPoints::block() that left_ is about
    float value_ = 0.0f, before_ = 0.0f;
};

/// The gain of one note: velocity times master gain, and its way to a new master gain. Below 1 the gain is
/// applied behind the note's smoothing stage, above 1 in front of it (D-454), so the lower half is
/// handed out one stage latency later and both meet on the same sample of the output.
class NoteGain {
public:
    void prepare(double sampleRate, std::size_t delay, std::size_t maxChunk);
    void latch(float velocityGain, float gain) noexcept KM_REALTIME;
    /// The next n <= maxChunk samples. master: the master gain at each from sample `first` on, or null where the
    /// host moves nothing.
    /// False: the gain stands, up() and down() hold for all of them; else they are in ups and downs.
    bool next(const float* master, std::size_t first, std::size_t n, float* ups, float* downs) noexcept KM_REALTIME;
    [[nodiscard]] float up() const noexcept KM_REALTIME { return gain_ > 1.0f ? gain_ : 1.0f; }
    [[nodiscard]] float down() const noexcept KM_REALTIME { return gain_ < 1.0f ? gain_ : 1.0f; }
    /// The lower half i < delay samples from now, already fixed.
    [[nodiscard]] float downAhead(std::size_t i) const noexcept KM_REALTIME {
        return !moving_ ? down() : late_[i] < 1.0f ? late_[i] : 1.0f;
    }

private:
    float velocity_ = 1.0f;
    float gain_ = 1.0f;        ///< where it stands, or goes
    bool moving_ = false;
    std::size_t delay_ = 0;
    std::size_t held_ = 0;     ///< samples since the goal last changed
    std::vector<float> goals_; ///< the last goals, as many as the average is long
    std::size_t at_ = 0;
    double sum_ = 0.0;
    std::vector<float> late_;  ///< the gains of the last `delay` samples, then the chunk's
};

/// The width stage's settings under a sounding kick. While nothing moves, the engine tells the stage at a note and
/// this class only keeps count; from the first point on it leads the stage in short straight pieces.
class WidthMoves {
public:
    WidthMoves();
    /// delay: samples by which the stage's input trails the notes and points.
    void prepare(double sampleRate, std::size_t delay, std::size_t maxChunk);
    void reset() noexcept KM_REALTIME { leading_ = false; }
    void beginBlock(const HostPoints& points, const MacroSet& macros, const ParamValues& base) noexcept KM_REALTIME;
    void endBlock() noexcept KM_REALTIME;

    /// A note's settings. True: the caller tells the stage, begin() from silence, else schedule(). False: they
    /// go the same way as the points.
    bool note(const ParamValues& effective, std::size_t fade, bool fromSilence) noexcept KM_REALTIME;
    /// process() has to be called for the next samples, in place of the stage's own. It leaves the stage alone
    /// until a value moves.
    [[nodiscard]] bool leads() const noexcept KM_REALTIME { return leading_ || moves_; }
    /// n samples passed without process().
    void pass(std::size_t n) noexcept KM_REALTIME { fadeLeft_ -= n < fadeLeft_ ? n : fadeLeft_; }
    /// StereoWidth::process() with the settings of each sample. sample: the first one's place in the host's block.
    void process(dsp::StereoWidth& stage, std::size_t sample, const float* early, const float* mid, float* left, float* right,
                 std::size_t n) noexcept KM_REALTIME;

private:
    static constexpr std::size_t kValues = 3; ///< width, frequency, low bypass, as in StereoWidth::Settings
    using Values = std::array<double, kValues>;
    using Stored = std::array<float, kValues>; ///< the buffers count against the memory of an instance
    struct Point {
        Stored v{};
        bool cut = false; ///< the line bends here: a new piece
    };
    [[nodiscard]] Values goal() const noexcept KM_REALTIME;
    [[nodiscard]] Values faded() const noexcept KM_REALTIME; ///< what the fade of the last note still adds
    static Values scaled(const Values& v) noexcept KM_REALTIME;
    static Stored stored(const Values& v) noexcept KM_REALTIME;
    [[nodiscard]] Values average() const noexcept KM_REALTIME;
    void settleAt(const Values& settings) noexcept KM_REALTIME;
    void read(std::size_t sample) noexcept KM_REALTIME; ///< the host's values at a sample
    void lead(std::size_t sample, std::size_t n) noexcept KM_REALTIME; ///< fills ahead_ behind the delay
    static bool same(const Stored& a, const Stored& b) noexcept KM_REALTIME;
    static dsp::StereoWidth::Settings settingsOf(const Stored& v) noexcept KM_REALTIME;

    std::array<MovingParam, 4> params_; ///< widener.width, .freq, .lowBypass, monoBelow.freq
    std::array<float, 4> raw_{1.0f, 4000.0f, 200.0f, 200.0f}; ///< of the last note, then the host's
    bool widener_ = false, monoBelow_ = false; ///< the switches, of the last note
    bool moves_ = false;               ///< some of the four move in this block
    bool leading_ = false;

    std::size_t length_ = 1, delay_ = 1, piece_ = 1, maxChunk_ = 1;
    Values goal_{};                    ///< settings of the sample before
    std::vector<Stored> goals_;        ///< the last goals scaled(), as many as the average is long
    std::vector<std::uint8_t> bends_;         ///< of each of them
    std::size_t at_ = 0;
    Values sum_{}, last_{}, beforeLast_{};
    std::size_t held_ = 0;             ///< samples since the goal last changed
    std::size_t calm_ = 0;             ///< samples since nothing moves any more
    Values fadeFrom_{};                ///< what the last note's fade began with, against its settings
    std::size_t fadeLeft_ = 0, fadeLen_ = 1;
    std::vector<Point> ahead_;         ///< the settings from the stage's sample on: `delay` samples, then the chunk's
    Stored now_{};                     ///< what the stage was last sent to
    std::size_t pieceLeft_ = 0;
};

} // namespace km::engine
