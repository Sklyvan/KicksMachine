#pragma once
// The style presets inside the binary (feature P5-PRE-001, D-480). cmake/EmbedPresets.cmake turns every
// plugin/presets/*.json into bytes at build time (library km_presets, no JUCE): the plugin never reads a
// preset file. The bytes are those of the file.

#include <span>
#include <string_view>

namespace km::engine {

struct BundledPreset {
    std::string_view id;   ///< file stem, [a-z0-9_]{1,64}
    std::string_view json; ///< the file, byte for byte
};

/// Sorted by id. Static storage, shared by every instance in the process.
std::span<const BundledPreset> bundledPresets() noexcept;

} // namespace km::engine
