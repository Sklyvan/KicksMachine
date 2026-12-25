#pragma once
// LevelLanes: the automation lanes of one note that move a level (P4-ENG-003, D-563). Targets: the `level`
// of the six layers and the `outGain` of the four shaper groups; a lane with any other target does nothing.
//
// Offsets are in dB: depth x breakpoint value (0 to 1) x the range of the target parameter in the registry.
// Lanes on one target add up with its base value, then the sum is clamped to that range. The result is
// handed out as a factor on the base gain, so a user that applies it after its own gain leaves the sound
// without lanes untouched. After the last breakpoint the factor stays.
//
// KickVoice owns one per render core and starts it at note-on, which latches breakpoints, length and tempo.
// It takes the layer levels; LayerGraph takes the output gains, each delayed by the latency in front of it.
// Real-time safe after prepare().

#include "dsp/AutomationLane.h"
#include "dsp/FastMath.h"
#include "dsp/Realtime.h"
#include "engine/ParamValues.h"
#include "engine/TempoTime.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace km::engine {

[[nodiscard]] constexpr bool isLevelTarget(ParamId id) noexcept KM_REALTIME {
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l)
        if (id == pid::layer(static_cast<pid::Layer>(l), pid::LayerSlot::Level)) return true;
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g)
        if (id == pid::shaper(g, pid::ShaperSlot::OutGain)) return true;
    return false;
}

/// True when lane i is on and moves `target` (a level target).
[[nodiscard]] inline bool laneMoves(const ParamValues& v, std::uint32_t i, ParamId target) noexcept KM_REALTIME {
    return v.getBool(pid::lane(i, pid::LaneSlot::Enabled)) &&
           static_cast<ParamId>(v.getInt(pid::lane(i, pid::LaneSlot::Target))) == target;
}

[[nodiscard]] inline std::uint32_t lanePoints(const ParamValues& v, std::uint32_t i) noexcept KM_REALTIME {
    return static_cast<std::uint32_t>(std::clamp(v.getInt(pid::lane(i, pid::LaneSlot::PointCount)), 3,
                                                 static_cast<int>(pid::kMaxLanePoints)));
}

/// The largest value a level target reaches in a note, in dB: what the level walk judges. Every lane at its
/// highest breakpoint, summed and clamped like the lanes themselves; exactly the base value without lanes.
[[nodiscard]] inline float highestLevelDb(const ParamValues& v, ParamId target) noexcept KM_REALTIME {
    const float base = v.get(target);
    float db = base;
    bool moved = false;
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) {
        if (!laneMoves(v, i, target)) continue;
        const ParamSpec& spec = *ParamRegistry::instance().find(target);
        const float full = v.get(pid::lane(i, pid::LaneSlot::Depth)) * (spec.max - spec.min);
        float top = full * v.get(pid::lanePoint(i, 0, 1));
        for (std::uint32_t p = 1; p < lanePoints(v, i); ++p) top = std::max(top, full * v.get(pid::lanePoint(i, p, 1)));
        db += top;
        moved = true;
    }
    if (!moved) return base;
    const ParamSpec& spec = *ParamRegistry::instance().find(target);
    return std::clamp(db, spec.min, spec.max);
}

class LevelLanes {
public:
    static constexpr std::size_t kMaxBlock = 32;

    void prepare(double sampleRate) noexcept {
        for (Lane& l : lanes_) l.shape.prepare(sampleRate, static_cast<int>(kMaxBlock));
        reset();
    }
    void reset() noexcept KM_REALTIME {
        for (Lane& l : lanes_) l.target = 0;
        endSample_ = 0;
    }

    /// Note-on: latches the lanes that are on and have a level target.
    void start(const ParamValues& v, double bpm) noexcept KM_REALTIME {
        reset();
        for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) {
            if (!v.getBool(pid::lane(i, pid::LaneSlot::Enabled))) continue;
            const auto target = static_cast<ParamId>(v.getInt(pid::lane(i, pid::LaneSlot::Target)));
            if (!isLevelTarget(target)) continue;
            Lane& l = lanes_[i];
            const ParamSpec& spec = *ParamRegistry::instance().find(target);
            l.target = target;
            l.base = v.get(target);
            l.lo = spec.min;
            l.hi = spec.max;
            const std::uint32_t n = lanePoints(v, i);
            std::array<dsp::LaneBreakpoint, pid::kMaxLanePoints> points{};
            const float full = v.get(pid::lane(i, pid::LaneSlot::Depth)) * (spec.max - spec.min);
            float time = 0.0f;
            for (std::uint32_t p = 0; p < n; ++p) {
                // Nothing in the schema orders the times: a point is never earlier than the one before (D-564).
                time = std::max(time, v.get(pid::lanePoint(i, p, 0)));
                points[p] = {time, full * v.get(pid::lanePoint(i, p, 1)), v.get(pid::lanePoint(i, p, 2))};
            }
            l.shape.setBreakpoints({points.data(), n});
            if (laneInBeats(v, i)) l.shape.setLengthBeats(v.get(pid::lane(i, pid::LaneSlot::LengthBeats)), bpm);
            else l.shape.setLengthSeconds(laneLengthSeconds(v, i, bpm));
            l.shape.noteOn();
            l.wait = 0;
        }
    }

    /// For the one user of `target` in this note: true when a lane moves it. The curve then starts `delay`
    /// samples into the factors() of the target, and the note sounds until it has ended.
    bool use(ParamId target, double delay) noexcept KM_REALTIME {
        bool moved = false;
        for (Lane& l : lanes_) {
            if (l.target != target) continue;
            l.wait = static_cast<std::size_t>(std::llround(std::max(0.0, delay)));
            endSample_ = std::max(endSample_, static_cast<std::int64_t>(l.shape.breakpointSample(pid::kMaxLanePoints)));
            moved = true;
        }
        return moved;
    }

    /// Output sample on which the last lane in use reaches its last breakpoint (0 without one).
    [[nodiscard]] std::int64_t endSample() const noexcept KM_REALTIME { return endSample_; }

    /// The next n (at most kMaxBlock) gains of a target that use() found moved, relative to its base value;
    /// 1 for a target without a lane.
    void factors(ParamId target, float* out, std::size_t n) noexcept KM_REALTIME {
        constexpr float kOctavesPerDb = 0.166096404744368f; // log2(10) / 20
        std::array<float, kMaxBlock> db, lane;
        float base = 0.0f, lo = 0.0f, hi = 0.0f;
        bool first = true;
        for (Lane& l : lanes_) {
            if (l.target != target) continue;
            if (first) {
                base = l.base;
                lo = l.lo;
                hi = l.hi;
                std::fill_n(db.data(), n, base);
                first = false;
            }
            const std::size_t held = std::min(n, l.wait);
            l.wait -= held;
            std::fill_n(lane.data(), held, l.shape.value());
            if (held < n && !l.shape.process(lane.data() + held, n - held))
                std::fill_n(lane.data() + held, n - held, l.shape.value());
            for (std::size_t i = 0; i < n; ++i) db[i] += lane[i];
        }
        if (first) { // no lane moves the target
            std::fill_n(out, n, 1.0f);
            return;
        }
        for (std::size_t i = 0; i < n; ++i) db[i] = (std::clamp(db[i], lo, hi) - base) * kOctavesPerDb;
        dsp::fastmath::exp2(db.data(), out, n);
    }

private:
    struct Lane {
        ParamId target = 0; ///< 0: off
        float base = 0.0f, lo = 0.0f, hi = 0.0f; ///< dB
        std::size_t wait = 0; ///< samples before the curve starts
        dsp::AutomationLane shape; ///< the offset in dB
    };
    std::array<Lane, pid::kNumLanes> lanes_{};
    std::int64_t endSample_ = 0;
};

} // namespace km::engine
