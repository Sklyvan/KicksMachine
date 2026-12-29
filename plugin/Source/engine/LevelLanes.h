#pragma once
// LevelLanes: the automation lanes of one note (P4-ENG-003). Level targets (D-563): the `level` of the six
// layers and the `outGain` of the four shaper groups. Effect targets (D-681): `gain` and `freq` of the bells, `drive`
// of the shaper groups, `mix` of the two reverbs. A lane with any other target does nothing and is reported
// (kIssueLaneTarget, LayerGraph.h).
//
// Offset: depth x breakpoint value (0 to 1) x the range of the target parameter in the registry, in its unit; for a
// parameter with a logarithmic scale (the frequency) the unit is the octave. Lanes on one target add up with its base
// value, then the sum is clamped to that range. A level is handed out as a factor on the base gain, so a user
// that applies it after its own gain leaves the sound without lanes untouched; an effect target as the value itself.
// After the last breakpoint it stays.
//
// KickVoice owns one per render core and starts it at note-on, which latches breakpoints, length and tempo.
// It takes the layer levels; LayerGraph takes all others, each delayed by the latency in front of its block.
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

[[nodiscard]] constexpr bool isEffectTarget(ParamId id) noexcept KM_REALTIME {
    for (std::uint32_t b = 0; b < pid::kNumEqBells; ++b)
        if (id == pid::bell(b, pid::BellSlot::Gain) || id == pid::bell(b, pid::BellSlot::Freq)) return true;
    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g)
        if (id == pid::shaper(g, pid::ShaperSlot::Drive)) return true;
    return id == pid::fx(pid::Fx::ReverbA, 8) || id == pid::fx(pid::Fx::ReverbB, 8);
}

/// True when lane i is on and moves `target`.
[[nodiscard]] inline bool laneMoves(const ParamValues& v, std::uint32_t i, ParamId target) noexcept KM_REALTIME {
    return v.getBool(pid::lane(i, pid::LaneSlot::Enabled)) &&
           static_cast<ParamId>(v.getInt(pid::lane(i, pid::LaneSlot::Target))) == target;
}

[[nodiscard]] inline std::uint32_t lanePoints(const ParamValues& v, std::uint32_t i) noexcept KM_REALTIME {
    return static_cast<std::uint32_t>(std::clamp(v.getInt(pid::lane(i, pid::LaneSlot::PointCount)), 3,
                                                 static_cast<int>(pid::kMaxLanePoints)));
}

/// The value of a target in the unit its lanes count in: log2 for a parameter with a logarithmic scale.
[[nodiscard]] inline float laneUnit(const ParamSpec& spec, float value) noexcept KM_REALTIME {
    return spec.scale == ParamScale::Log ? std::log2(value) : value;
}

/// The lowest and the highest value a target can reach in a note, in the unit of its lanes: every lane at its lowest
/// or highest breakpoint, summed and clamped like the lanes themselves. Exactly the base value without lanes, or
/// with lanes that never leave it.
struct LaneReach {
    float lowest, highest;
};
[[nodiscard]] inline LaneReach laneReach(const ParamValues& v, ParamId target) noexcept KM_REALTIME {
    bool moved = false;
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) moved = moved || laneMoves(v, i, target);
    const ParamSpec& spec = *ParamRegistry::instance().find(target);
    const float base = laneUnit(spec, v.get(target));
    if (!moved) return {base, base};
    const float min = laneUnit(spec, spec.min), max = laneUnit(spec, spec.max);
    float low = base, high = base;
    for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) {
        if (!laneMoves(v, i, target)) continue;
        const float full = v.get(pid::lane(i, pid::LaneSlot::Depth)) * (max - min);
        float top = full * v.get(pid::lanePoint(i, 0, 1)), bottom = top;
        for (std::uint32_t p = 1; p < lanePoints(v, i); ++p) {
            const float x = full * v.get(pid::lanePoint(i, p, 1));
            top = std::max(top, x);
            bottom = std::min(bottom, x);
        }
        high += top;
        low += bottom;
    }
    return {std::clamp(low, min, max), std::clamp(high, min, max)};
}

/// The highest level or drive a target reaches, in dB: what the level walk judges.
[[nodiscard]] inline float highestLevelDb(const ParamValues& v, ParamId target) noexcept KM_REALTIME { return laneReach(v, target).highest; }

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

    /// Note-on: latches the lanes that are on and have a target. One on an effect target that no lane ever moves away
    /// from its base value is left out, so the block runs as without it.
    void start(const ParamValues& v, double bpm) noexcept KM_REALTIME {
        reset();
        for (std::uint32_t i = 0; i < pid::kNumLanes; ++i) {
            if (!v.getBool(pid::lane(i, pid::LaneSlot::Enabled))) continue;
            const auto target = static_cast<ParamId>(v.getInt(pid::lane(i, pid::LaneSlot::Target)));
            const ParamSpec* const known = isLevelTarget(target) || isEffectTarget(target) ? ParamRegistry::instance().find(target) : nullptr;
            if (known == nullptr) continue;
            const ParamSpec& spec = *known;
            Lane& l = lanes_[i];
            l.base = laneUnit(spec, v.get(target));
            if (isEffectTarget(target)) {
                const LaneReach reach = laneReach(v, target);
                if (reach.lowest == l.base && reach.highest == l.base) continue;
            }
            l.target = target;
            l.lo = laneUnit(spec, spec.min);
            l.hi = laneUnit(spec, spec.max);
            const std::uint32_t n = lanePoints(v, i);
            std::array<dsp::LaneBreakpoint, pid::kMaxLanePoints> points{};
            const float full = v.get(pid::lane(i, pid::LaneSlot::Depth)) * (l.hi - l.lo);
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

    /// The next n (at most kMaxBlock) gains of a level target that use() found moved, relative to its base value;
    /// 1 for a target without a lane.
    void factors(ParamId target, float* out, std::size_t n) noexcept KM_REALTIME {
        constexpr float kOctavesPerDb = 0.166096404744368f; // log2(10) / 20
        std::array<float, kMaxBlock> db;
        float base = 0.0f;
        if (!sum(target, db.data(), n, base)) {
            std::fill_n(out, n, 1.0f);
            return;
        }
        for (std::size_t i = 0; i < n; ++i) db[i] = (db[i] - base) * kOctavesPerDb;
        dsp::fastmath::exp2(db.data(), out, n);
    }

    /// The next n (at most kMaxBlock) values of an effect target that use() found moved, in the unit of its lanes.
    void values(ParamId target, float* out, std::size_t n) noexcept KM_REALTIME {
        float base = 0.0f;
        if (!sum(target, out, n, base)) std::fill_n(out, n, base);
    }

private:
    /// Base value and lanes of a target, clamped. False, with `out` untouched, when no lane moves it.
    bool sum(ParamId target, float* out, std::size_t n, float& base) noexcept KM_REALTIME {
        std::array<float, kMaxBlock> lane;
        float lo = 0.0f, hi = 0.0f;
        bool first = true;
        for (Lane& l : lanes_) {
            if (l.target != target) continue;
            if (first) {
                base = l.base;
                lo = l.lo;
                hi = l.hi;
                std::fill_n(out, n, base);
                first = false;
            }
            const std::size_t held = std::min(n, l.wait);
            l.wait -= held;
            std::fill_n(lane.data(), held, l.shape.value());
            if (held < n && !l.shape.process(lane.data() + held, n - held))
                std::fill_n(lane.data() + held, n - held, l.shape.value());
            for (std::size_t i = 0; i < n; ++i) out[i] += lane[i];
        }
        if (first) return false;
        for (std::size_t i = 0; i < n; ++i) out[i] = std::clamp(out[i], lo, hi);
        return true;
    }

    struct Lane {
        ParamId target = 0; ///< 0: off
        float base = 0.0f, lo = 0.0f, hi = 0.0f; ///< in the unit of the target's lanes
        std::size_t wait = 0; ///< samples before the curve starts
        dsp::AutomationLane shape; ///< the offset
    };
    std::array<Lane, pid::kNumLanes> lanes_{};
    std::int64_t endSample_ = 0;
};

} // namespace km::engine
