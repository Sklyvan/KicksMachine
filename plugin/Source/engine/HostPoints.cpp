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

/// All points have the plain value from before the block: the curve says nothing new. Reads on from the first
/// point, which the curve has, to the first one with another value.
bool onlyRepeats(const HostCurve& curve, const HostParam& param) noexcept KM_REALTIME {
    const auto before = static_cast<float>(curve.before);
    HostCurve walk = curve;
    while (walk.line) {
        const auto value = static_cast<float>(walk.toValue);
        if (value != before && plainOf(param, value) != plainOf(param, before)) return false;
        walk.advance();
    }
    return true;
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
    // One point at the start, as many hosts send it: the value of the whole block already.
    if (curve.to > 0 || queue.count != 1) ++inside_;
    // Many hosts send a standing value again in every block. Left out, unless it overrules an earlier queue.
    const bool first = std::none_of(curves_.begin(), curves_.begin() + static_cast<std::ptrdiff_t>(count_),
                                    [slot](const Curve& c) noexcept KM_REALTIME { return c.slot == slot; });
    if (first && onlyRepeats(curve, params_[slot])) return;
    ++count_;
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
    if (count_ > 0 || inside_ > 0) std::copy_n(last, params_.size(), values_.begin());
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
