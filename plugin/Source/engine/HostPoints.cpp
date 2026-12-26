#include "engine/HostPoints.h"

#include <algorithm>
#include <cmath>

namespace km::engine {

void HostPoints::addQueue(std::size_t slot, float before, const PointQueue& queue) noexcept KM_REALTIME {
    if (slot >= params_.size() || count_ == curves_.size() || queue.read == nullptr) return;
    Curve& curve = curves_[count_];
    curve = Curve{};
    curve.slot = slot;
    curve.queue = queue;
    curve.toValue = std::clamp(static_cast<double>(before), 0.0, 1.0);
    advance(curve);
    // One point at the start, as many hosts send it: the value of the whole block already.
    if (curve.line && curve.to <= 0 && queue.count == 1) return;
    if (curve.line) ++count_;
}

void HostPoints::setLast(const float* last) noexcept KM_REALTIME {
    if (count_ > 0) std::copy_n(last, params_.size(), values_.begin());
}

void HostPoints::advance(Curve& curve) noexcept KM_REALTIME {
    curve.from = curve.to;
    curve.fromValue = curve.toValue;
    curve.line = false;
    while (curve.next < curve.queue.count) {
        int sample = 0;
        double value = 0.0;
        if (!curve.queue.read(curve.queue.host, curve.next++, sample, value) || !std::isfinite(value)) continue;
        curve.to = std::max<std::int64_t>({sample, curve.from, 0});
        curve.toValue = std::clamp(value, 0.0, 1.0);
        curve.line = true;
        return;
    }
}

const float* HostPoints::at(std::size_t sample) noexcept KM_REALTIME {
    const auto now = static_cast<std::int64_t>(sample);
    for (std::size_t i = 0; i < count_; ++i) {
        Curve& curve = curves_[i];
        while (curve.line && curve.to <= now) advance(curve);
        const HostParam& param = params_[curve.slot];
        double value = curve.line ? curve.fromValue : curve.toValue;
        if (curve.line && param.numSteps == 0)
            value += (curve.toValue - curve.fromValue) * static_cast<double>(now - curve.from) /
                     static_cast<double>(curve.to - curve.from);
        values_[curve.slot] = hostFromNormalised(param, static_cast<float>(value));
    }
    return values_.data();
}

} // namespace km::engine
