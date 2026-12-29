#pragma once
// The host's automation inside one block (P5-PAR-002, D-650): the value of every host parameter at any sample.
//
// A host sends a curve per parameter as points. As the VST3 header says: straight lines between points, the
// first one from the last value at sample -1; a jump is two points on neighbouring samples; after the last
// point the value stays. A parameter with steps (Int, Bool, Choice) has no values in between and holds until
// the point; half way between two steps it is the even one, as JUCE rounds. Behind the last point a parameter has
// the block's last value, bit for bit what a block without points plays. The curve is in the host's 0..1, so a line is straight on the knob.
//
// The points are read from the host while the block runs, not copied: no storage per point, none is dropped.
// Points out of order count from the sample already reached; one that is not a number is left out, and the
// first one the host does not give ends the queue, whatever count it named. Audio thread only: no allocation, lock or I/O.

#include "dsp/Realtime.h"
#include "engine/HostParams.h"
#include "engine/ParamValues.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace km::engine {

/// One parameter's points in this block, wherever the host keeps them. read() is false when there is none.
struct PointQueue {
    void* host = nullptr;
    int count = 0;
    bool (*read)(void* host, int index, int& sample, double& normalised) = nullptr;
};

/// One parameter's line through its points: from the last value before the block to the point that is next.
struct HostCurve {
    PointQueue queue;
    double before = 0.0;               ///< the value at sample -1
    int next = 0;                      ///< index of the point after `to`
    std::int64_t from = -1, to = -1;   ///< the line that is running
    double fromValue = 0.0, toValue = 0.0;
    bool line = false;                 ///< false: behind the last point

    void rewind() noexcept KM_REALTIME;
    void advance() noexcept KM_REALTIME;
    /// Plain value at a sample; last: the block's last value, for behind the last point. Samples may not go back.
    [[nodiscard]] float at(std::int64_t sample, const HostParam& param, float last) noexcept KM_REALTIME;
};

class HostPoints {
public:
    /// Asks for hostParams(), which allocates once: not on the audio thread.
    HostPoints() : params_(hostParams()) {}

    /// No points: the host has none for this block.
    void clear() noexcept KM_REALTIME {
        count_ = inside_ = 0;
        ++block_;
    }
    /// Another number for every block of the host: a block may reach the engine in several calls.
    [[nodiscard]] std::uint64_t block() const noexcept KM_REALTIME { return block_; }
    /// before: the value before this block, 0 to 1. At most one queue per slot; one over the capacity is
    /// left out, and its parameter has the block's last value throughout. So is one whose points only repeat the
    /// value before the block: it is read once and then costs nothing.
    void addQueue(std::size_t slot, float before, const PointQueue& queue) noexcept KM_REALTIME;
    /// last: the plain values after the block, which are those of every parameter without points. It must
    /// stay until the next clear().
    void setLast(const float* last) noexcept KM_REALTIME;
    /// The host sent points behind the first sample.
    [[nodiscard]] bool any() const noexcept KM_REALTIME { return inside_ > 0; }
    /// Some value moves, if only at the first sample.
    [[nodiscard]] bool sent() const noexcept KM_REALTIME { return count_ > 0; }
    /// The points of one slot, from the start of the block, to be read apart from at(). False: it has none.
    bool curveOf(std::size_t slot, HostCurve& curve) const noexcept KM_REALTIME;
    [[nodiscard]] const HostParam& param(std::size_t slot) const noexcept KM_REALTIME { return params_[slot]; }
    /// The block's last value of a slot.
    [[nodiscard]] float last(std::size_t slot) const noexcept KM_REALTIME { return last_[slot]; }
    /// Plain values at a sample, in hostParams() order, until the next call. After setLast(); samples may not go back.
    const float* at(std::size_t sample) noexcept KM_REALTIME;

private:
    struct Curve : HostCurve {
        std::size_t slot = 0;
    };

    std::span<const HostParam> params_;
    std::array<Curve, kMaxAutomatable> curves_{};
    std::uint64_t block_ = 1;
    std::size_t count_ = 0;  ///< curves, without the queues left out
    std::size_t inside_ = 0; ///< queues with points behind the first sample, also those left out
    const float* last_ = nullptr;
    std::array<float, kMaxAutomatable> values_{};
};

/// The points of the block an engine call belongs to, and the sample of the block the call starts at.
struct HostMoves {
    const HostPoints* points = nullptr;
    std::size_t at = 0;
};

} // namespace km::engine
