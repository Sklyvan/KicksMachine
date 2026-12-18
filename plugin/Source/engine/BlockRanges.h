#pragma once
// Where a frozen registry range is wider than the block behind it (D-177, D-233). The registry
// ranges of automatable parameters are frozen (D-063: tests/golden/param_schema_v1.json and v2), so
// a block limit that is tighter than the range cannot be fixed by narrowing the range; the engine
// maps the registry value onto the block's range instead. Every other registry range lies inside
// its block's limits (tests/unit/test_registry_block_ranges.cpp checks them all).

#include "dsp/Phaser.h"
#include "dsp/Realtime.h"

#include <algorithm>

namespace km::engine {

/// Registry maximum of phaser.resonance (frozen, automatable).
inline constexpr float kRegistryPhaserResonanceMax = 0.99f;

/// phaser.resonance (0 to 0.99) onto Phaser::setResonance (0 to Phaser::kMaxResonance = 0.98), linear,
/// so the whole knob stays audible and the top of the range is the block's maximum, not a dead zone.
/// Out-of-range input clamps; NaN gives 0 (the block would ignore it).
inline float phaserResonanceFor(float registryValue) noexcept KM_REALTIME {
    if (!(registryValue == registryValue)) return 0.0f;
    const float x = std::clamp(registryValue, 0.0f, kRegistryPhaserResonanceMax);
    return x * (dsp::Phaser::kMaxResonance / kRegistryPhaserResonanceMax);
}

} // namespace km::engine
