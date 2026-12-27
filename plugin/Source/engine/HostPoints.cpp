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
    curve.slot = slot;
    curve.queue = queue;
    curve.before = std::clamp(static_cast<double>(before), 0.0, 1.0);
    curve.rewind();
    if (!curve.line) return;
    ++count_;
    // One point at the start, as many hosts send it: the value of the whole block already.
    if (curve.to > 0 || queue.count != 1) ++inside_;
}

bool HostPoints::curveOf(std::size_t slot, HostCurve& curve) const noexcept KM_REALTIME {
    for (std::size_t i = count_; i-- > 0;) { // of two the later one counts, as in at()
        if (curves_[i].slot != slot) continue;
        curve = curves_[i];
        curve.rewind();
        return true;
    }
    return false;
}

void HostPoints::setLast(const float* last) noexcept KM_REALTIME {
    last_ = last;
    if (count_ > 0) std::copy_n(last, params_.size(), values_.begin());
}

void HostCurve::rewind() noexcept KM_REALTIME {
    next = 0;
    to = -1;
    toValue = before;
    advance();
}

void HostCurve::advance() noexcept KM_REALTIME {
    from = to;
    fromValue = toValue;
    line = false;
    while (next < queue.count) {
        int sample = 0;
        double value = 0.0;
        if (!queue.read(queue.host, next++, sample, value)) {
            next = queue.count; // the count was wrong: do not walk up to it
            return;
        }
        if (!std::isfinite(value)) continue;
        to = std::max<std::int64_t>({sample, from, 0});
        toValue = std::clamp(value, 0.0, 1.0);
        line = true;
        return;
    }
}

float HostCurve::at(std::int64_t sample, const HostParam& param, float last) noexcept KM_REALTIME {
    while (line && to <= sample) advance();
    if (!line) return last;
    double value = fromValue;
    if (param.numSteps == 0)
        value += (toValue - fromValue) * static_cast<double>(sample - from) / static_cast<double>(to - from);
    return plainOf(param, static_cast<float>(value));
}

const float* HostPoints::at(std::size_t sample) noexcept KM_REALTIME {
    for (std::size_t i = 0; i < count_; ++i) {
        Curve& curve = curves_[i];
        values_[curve.slot] = curve.at(static_cast<std::int64_t>(sample), params_[curve.slot], last_[curve.slot]);
    }
    return values_.data();
}

} // namespace km::engine
