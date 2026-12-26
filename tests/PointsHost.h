#pragma once
// The host's side of P5-PAR-002: automation points on the time line of a stream, cut into blocks as a host cuts them.

#include "engine/HostParams.h"
#include "engine/HostPoints.h"
#include "engine/ParamRegistry.h"

#include <cstddef>
#include <limits>
#include <map>
#include <utility>
#include <vector>

namespace km::test {

inline constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
using Points = std::vector<std::pair<int, double>>;

inline bool readFrom(void* host, int index, int& sample, double& value) noexcept KM_REALTIME {
    const auto& points = *static_cast<const Points*>(host);
    if (index < 0 || index >= static_cast<int>(points.size())) return false;
    sample = points[static_cast<std::size_t>(index)].first;
    value = points[static_cast<std::size_t>(index)].second;
    return true;
}
inline km::engine::PointQueue queueOf(Points& points) { return {&points, static_cast<int>(points.size()), readFrom}; }

/// Plain defaults, in hostParams() order.
inline std::vector<float> defaults() {
    std::vector<float> v(km::engine::kMaxAutomatable, 0.0f);
    const auto list = km::engine::hostParams();
    for (std::size_t i = 0; i < list.size(); ++i) v[i] = km::engine::ParamRegistry::instance()[list[i].index].def;
    return v;
}

/// Points of one or more parameters on the time line of a stream, cut into blocks as a host cuts them.
struct Automation {
    struct Lane {
        double before = 0.0;
        Points points;
    };
    std::map<std::size_t, Lane> lanes; ///< by host slot

    double at(std::size_t slot, int sample) const {
        const Lane& lane = lanes.at(slot);
        double value = lane.before;
        for (std::size_t i = 0; i < lane.points.size(); ++i) {
            const auto [x2, y2] = lane.points[i];
            if (x2 <= sample) value = y2;
            else {
                if (i == 0) return lane.before;
                const auto [x1, y1] = lane.points[i - 1];
                return y1 + (y2 - y1) * (sample - x1) / (x2 - x1);
            }
        }
        return value;
    }

    /// The queues of one block, as a host cuts the lines: a line that goes on past the block gets a point on
    /// the block's last sample. Lanes that do not move in the block have no queue.
    std::map<std::size_t, Points> cut(int pos, int n) const {
        std::map<std::size_t, Points> queues;
        const int end = pos + n;
        for (const auto& [slot, lane] : lanes) {
            Points q;
            for (const auto& [x, y] : lane.points)
                if (x >= pos && x < end) q.emplace_back(x - pos, y);
            if (at(slot, end) != at(slot, end - 1) && (q.empty() || q.back().first != n - 1)) q.emplace_back(n - 1, at(slot, end - 1));
            if (!q.empty()) queues[slot] = q;
        }
        return queues;
    }
};

} // namespace km::test
