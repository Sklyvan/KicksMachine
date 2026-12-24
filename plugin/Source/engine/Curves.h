#pragma once
// Drawn waveshaper curves in presets (BRIEF 6.1 "selectable and drawn curves"; review gap on
// P3-PRE-001, D-064 update). A curve is not a scalar, so it lives next to the parameter values rather
// than in the registry: internal, never automatable, saved under "curves" in the preset JSON.
//
// The point model matches dsp::DrawnCurve (feature P3-DSP-005): 2 to 64 points, x in [-1, 1] and
// non-decreasing, y finite with |y| <= 4, tension in [-1, 1] for the segment to the next point.
// One curve per shaper group (shpA..shpD); count 0 means "no drawn curve". Trivially copyable, so a
// CurveSet travels in EngineSnapshot through the lock-free handoff.

#include "dsp/Realtime.h"
#include "engine/ParamIds.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace km::engine {

struct CurvePoint {
    float x = 0.0f;       ///< input in [-1, 1]
    float y = 0.0f;       ///< output, |y| <= 4
    float tension = 0.0f; ///< shape of the segment from this point to the next (-1..1, 0 linear)
};

inline constexpr std::size_t kMinCurvePoints = 2;
inline constexpr std::size_t kMaxCurvePoints = 64;
inline constexpr float kMaxCurveY = 4.0f;

/// True when the points form a valid drawn curve.
inline bool validCurve(std::span<const CurvePoint> pts) noexcept {
    if (pts.size() < kMinCurvePoints || pts.size() > kMaxCurvePoints) return false;
    float prevX = -1.0f;
    for (const auto& p : pts) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.tension)) return false;
        if (p.x < -1.0f || p.x > 1.0f || p.x < prevX) return false;
        if (std::fabs(p.y) > kMaxCurveY) return false;
        if (p.tension < -1.0f || p.tension > 1.0f) return false;
        prevX = p.x;
    }
    return true;
}

struct CurveSet {
    std::array<std::array<CurvePoint, kMaxCurvePoints>, pid::kNumShaperGroups> points{};
    std::array<std::uint8_t, pid::kNumShaperGroups> count{};

    /// Stores a curve for a shaper group; false (and unchanged) when the group or points are invalid.
    bool set(std::size_t group, std::span<const CurvePoint> pts) noexcept {
        if (group >= pid::kNumShaperGroups || !validCurve(pts)) return false;
        for (std::size_t i = 0; i < pts.size(); ++i) points[group][i] = pts[i];
        for (std::size_t i = pts.size(); i < kMaxCurvePoints; ++i) points[group][i] = CurvePoint{};
        count[group] = static_cast<std::uint8_t>(pts.size());
        return true;
    }
    void clear(std::size_t group) noexcept {
        if (group >= pid::kNumShaperGroups) return;
        points[group].fill(CurvePoint{});
        count[group] = 0;
    }
    [[nodiscard]] std::span<const CurvePoint> curve(std::size_t group) const noexcept {
        return {points[group].data(), count[group]};
    }
    [[nodiscard]] bool empty() const noexcept {
        for (auto c : count)
            if (c) return false;
        return true;
    }
};

/// Hash of the drawn curves for the render cache key (RenderContext::curvesHash). 0 when no group
/// has a curve, so presets without curves keep their keys. Real-time safe.
std::uint64_t hashCurves(const CurveSet& curves) noexcept KM_REALTIME;

} // namespace km::engine
