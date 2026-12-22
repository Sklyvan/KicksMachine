#include "engine/HostParams.h"

#include <algorithm>
#include <vector>

namespace km::engine {

namespace {

const char* unitLabel(ParamUnit unit) noexcept {
    switch (unit) {
    case ParamUnit::None: return "";
    case ParamUnit::Decibels: return "dB";
    case ParamUnit::Hertz: return "Hz";
    case ParamUnit::Milliseconds: return "ms";
    case ParamUnit::Seconds: return "s";
    case ParamUnit::Semitones: return "st";
    case ParamUnit::Cents: return "ct";
    case ParamUnit::Beats: return "beats";
    case ParamUnit::Ratio: return "x";
    case ParamUnit::Note: return "note";
    }
    return "";
}

std::vector<HostParam> buildList() {
    const auto& reg = ParamRegistry::instance();
    std::vector<HostParam> list;
    list.reserve(reg.automatable().size());
    for (const std::size_t index : reg.automatable()) {
        const ParamSpec& spec = reg[index];
        const int steps = spec.type == ParamType::Float ? 0 : static_cast<int>(spec.max - spec.min) + 1;
        list.push_back(HostParam{index, spec.key, spec.name, unitLabel(spec.unit), steps});
    }
    return list;
}

} // namespace

std::span<const HostParam> hostParams() {
    static const std::vector<HostParam> list = buildList();
    return list;
}

float hostToNormalised(const HostParam& param, float plain) noexcept {
    return std::clamp(toNormalised(ParamRegistry::instance()[param.index], plain), 0.0f, 1.0f);
}

float hostFromNormalised(const HostParam& param, float normalised) noexcept {
    const ParamSpec& spec = ParamRegistry::instance()[param.index];
    return quantise(spec, fromNormalised(spec, normalised));
}

} // namespace km::engine
