#pragma once
// The presets that were taken off the list (D-697): tests/fixtures/retired/*.json. No user can pick one, and
// the plugin does not hold it, but projects saved with it must open and sound as before. So every check that
// runs over the bundled presets runs over these too: use testPresets() instead of bundledPresets().

#include "engine/BundledPresets.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#ifndef KM_RETIRED_PRESET_DIR
#error "KM_RETIRED_PRESET_DIR is defined by the CMakeLists.txt of the target"
#endif

namespace km::test {

struct RetiredPreset {
    std::string id, json;
};

/// Sorted by id. Throws when there is none: a wrong path must not pass as "nothing to check".
inline const std::vector<RetiredPreset>& retiredPresets() {
    static const std::vector<RetiredPreset> all = [] {
        std::vector<RetiredPreset> v;
        for (const auto& file : std::filesystem::directory_iterator(KM_RETIRED_PRESET_DIR)) {
            if (file.path().extension() != ".json") continue;
            std::ifstream in(file.path(), std::ios::binary);
            v.push_back({file.path().stem().string(), {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()}});
        }
        if (v.empty()) throw std::runtime_error("no retired preset in " KM_RETIRED_PRESET_DIR);
        std::ranges::sort(v, {}, &RetiredPreset::id);
        return v;
    }();
    return all;
}

/// The bundled presets and the retired ones, sorted by id as bundledPresets() is. Static storage.
inline std::span<const km::engine::BundledPreset> testPresets() {
    static const std::vector<km::engine::BundledPreset> all = [] {
        const auto bundled = km::engine::bundledPresets();
        std::vector<km::engine::BundledPreset> v(bundled.begin(), bundled.end());
        for (const auto& r : retiredPresets()) v.push_back({r.id, r.json});
        std::ranges::sort(v, {}, &km::engine::BundledPreset::id);
        return v;
    }();
    return all;
}

/// The state a project holds that was saved with the preset, before a knob was moved.
inline std::string savedWith(const km::engine::BundledPreset& preset) {
    return R"({"format": "kicksmachine.state", "state_version": 2, "preset_id": ")" + std::string(preset.id) + R"(", "preset": )" +
           std::string(preset.json) + "}";
}

} // namespace km::test
