#pragma once
// ParamValues: a fixed-size snapshot of every registry parameter (plain values, not normalised).
// Trivially copyable, no allocation: safe to copy on the audio thread and to hand over through
// a lock-free triple buffer (engine/TripleBuffer.h). Indexed by dense registry index; get/set by
// stable ID go through the registry's O(1) ID table.

#include "dsp/Realtime.h"
#include "engine/ParamRegistry.h"

#include <array>
#include <cmath>
#include <cstddef>

namespace km::engine {

class ParamValues {
public:
    /// All values at their defaults. Touches the registry: construct off the audio thread first.
    ParamValues() noexcept { resetToDefaults(); }

    void resetToDefaults() noexcept {
        const auto& reg = ParamRegistry::instance();
        values_.fill(0.0f);
        for (std::size_t i = 0; i < reg.size(); ++i) values_[i] = reg[i].def;
    }

    [[nodiscard]] float at(std::size_t index) const noexcept KM_REALTIME { return values_[index]; }
    void setAt(std::size_t index, float v) noexcept KM_REALTIME {
        values_[index] = sanitise(ParamRegistry::instance()[index], v);
    }

    /// Value by stable ID; 0 for an unknown ID.
    [[nodiscard]] float get(ParamId id) const noexcept KM_REALTIME {
        const auto idx = ParamRegistry::instance().indexOf(id);
        return idx ? values_[*idx] : 0.0f;
    }
    /// Set by stable ID (clamped and rounded per type); ignored for an unknown ID.
    void set(ParamId id, float v) noexcept KM_REALTIME {
        if (const auto idx = ParamRegistry::instance().indexOf(id)) setAt(*idx, v);
    }

    [[nodiscard]] bool getBool(ParamId id) const noexcept KM_REALTIME { return get(id) >= 0.5f; }
    [[nodiscard]] int getInt(ParamId id) const noexcept KM_REALTIME { return static_cast<int>(std::lround(get(id))); }

    /// Every value rounded to its display resolution (what the renderers consume, so the cache
    /// key built from the same snapshot is exact).
    [[nodiscard]] ParamValues quantised() const noexcept {
        ParamValues q = *this;
        q.assignQuantised(*this);
        return q;
    }
    /// In place: this = src.quantised(), without the intermediate copy (KickVoice::setParams).
    void assignQuantised(const ParamValues& src) noexcept KM_REALTIME {
        const auto& reg = ParamRegistry::instance();
        const std::size_t n = reg.size();
        for (std::size_t i = 0; i < n; ++i) values_[i] = quantise(reg[i], src.values_[i]);
    }

    friend bool operator==(const ParamValues& a, const ParamValues& b) noexcept { return a.values_ == b.values_; }

private:
    std::array<float, kMaxParams> values_{};
};

} // namespace km::engine
