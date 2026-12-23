#pragma once
// What the host sees of the parameter registry (feature P5-PAR-001, D-422): one entry per automatable
// parameter, in stable ID order, under its registry key. JUCE-free: the plugin glue builds its
// parameter layout from this list, and the engine facade reads the host values in the same order.
//
// The list is built once, on first use (allocates): call hostParams() off the audio thread first.
// After that it is immutable. The mapping functions are for the host side, not the audio thread.

#include "engine/ParamRegistry.h"

#include <cstddef>
#include <span>
#include <string>

namespace km::engine {

struct HostParam {
    std::size_t index = 0; ///< registry index of the entry
    std::string id;        ///< host parameter ID: the registry key (frozen, D-063)
    std::string name;      ///< display name
    std::string unit;      ///< unit label, empty for a plain number
    int numSteps = 0;      ///< Int, Bool, Choice: number of values (max - min + 1); Float: 0
};

/// The automatable parameters in ID order. The same storage on every call and every thread.
std::span<const HostParam> hostParams();

/// Plain value to 0..1 (NaN counts as the default, values outside the range clamp).
float hostToNormalised(const HostParam& param, float plain) noexcept;
/// 0..1 to the plain value, snapped to the display step (what the engine renders).
float hostFromNormalised(const HostParam& param, float normalised) noexcept;

} // namespace km::engine
