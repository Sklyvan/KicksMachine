#include "engine/HostPoints.h"

#include <algorithm>
#include <cmath>

namespace km::engine {

namespace {
/// The plain value JUCE gives the parameter for this one: the same rule as in a block without points.
float plainOf(const HostParam& param, float normalised) noexcept KM_REALTIME {
    const ParamSpec& spec = ParamRegistry::instance()[param.index];
    if (spec.type != ParamType::Int && spec.type != ParamType::Choice) return hostFromNormalised(param, normalised);
    return std::nearbyint(spec.min + normalised * (spec.max - spec.min)) + 0.0f; // a half goes to the even step; no -0
}
} // namespace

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
    last_ = last;
    if (count_ > 0) std::copy_n(last, params_.size(), values_.begin());
}

void HostPoints::advance(Curve& curve) noexcept KM_REALTIME {
    curve.from = curve.to;
    curve.fromValue = curve.toValue;
    curve.line = false;
    while (curve.next < curve.queue.count) {
        int sample = 0;
        double value = 0.0;
        if (!curve.queue.read(curve.queue.host, curve.next++, sample, value)) {
            curve.next = curve.queue.count; // the count was wrong: do not walk up to it
            return;
        }
        if (!std::isfinite(value)) continue;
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
        if (!curve.line) {
            values_[curve.slot] = last_[curve.slot];
            continue;
        }
        const HostParam& param = params_[curve.slot];
        double value = curve.fromValue;
        if (param.numSteps == 0)
            value += (curve.toValue - curve.fromValue) * static_cast<double>(now - curve.from) /
                     static_cast<double>(curve.to - curve.from);
        values_[curve.slot] = plainOf(param, static_cast<float>(value));
    }
    return values_.data();
}

} // namespace km::engine
