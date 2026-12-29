#pragma once
// The shared engine test corpus (P1-ENG-005, D-259): every tests/fixtures/presets/*.json plus every
// *.json under plugin/presets/ found at run time, and the retired presets (tests/fixtures/retired/, D-697),
// which count as presets of the plugin here. The determinism, block-size independence and
// render-invariant tests all run over it, so a real preset added later joins all three with no test edit.
//
// The fixtures are parameter JSON written by tests/fixtures/presets/generate_presets.py: no audio,
// no library names. The two directories and the number of fixtures the build saw (a CONFIGURE_DEPENDS
// glob) arrive as compile definitions from tests/CMakeLists.txt, so a wrong path cannot give an empty
// corpus that passes everything.
//
// An entry holds the preset as loaded and the effective parameters after macros (what render_cli
// renders). Loading must be clean: an unknown key or a bad choice name would be ignored with a warning
// and the test would quietly render the default kick, so the corpus case asserts zero warnings.

#include "engine/Macros.h"
#include "engine/ParamValues.h"
#include "engine/Preset.h"

#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#ifndef KM_PRESET_FIXTURE_DIR
#error "KM_PRESET_FIXTURE_DIR is defined by tests/CMakeLists.txt"
#endif
#ifndef KM_PLUGIN_PRESET_DIR
#error "KM_PLUGIN_PRESET_DIR is defined by tests/CMakeLists.txt"
#endif
#ifndef KM_RETIRED_PRESET_DIR
#error "KM_RETIRED_PRESET_DIR is defined by tests/CMakeLists.txt"
#endif

namespace km::test {

struct CorpusEntry {
    std::string name;                 ///< file stem, unique across both directories
    std::filesystem::path path;
    bool fixture = false;             ///< from tests/fixtures/presets (else plugin/presets or tests/fixtures/retired)
    km::engine::PresetResult load;    ///< ok and warnings of the load
    km::engine::Preset preset;
    km::engine::ParamValues effective; ///< macros applied: what render_cli and the renderers use

    /// Kicks that are silent by construction: every layer off. Exactly zero output is expected.
    [[nodiscard]] bool silentByDesign() const { return name == "silent_layers_off" || name == "normalise_silent"; }
    /// Kicks that must have died well before their end (decays at most 120 ms in a 0.6 s kick).
    [[nodiscard]] bool decaysEarly() const { return name.rfind("decay_", 0) == 0; }
};

inline std::filesystem::path fixtureDir() { return std::filesystem::path(KM_PRESET_FIXTURE_DIR); }
inline std::filesystem::path pluginPresetDir() { return std::filesystem::path(KM_PLUGIN_PRESET_DIR); }

inline std::vector<std::filesystem::path> listJson(const std::filesystem::path& dir) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) return files;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec))
        if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
    std::sort(files.begin(), files.end());
    return files;
}

/// The presets of the plugin and the retired ones, sorted by file name.
inline std::vector<std::filesystem::path> presetFiles() {
    auto files = listJson(pluginPresetDir());
    const auto retired = listJson(KM_RETIRED_PRESET_DIR);
    if (files.empty() || retired.empty()) throw std::runtime_error("a preset folder is empty");
    files.insert(files.end(), retired.begin(), retired.end());
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.filename() < b.filename(); });
    return files;
}

/// The file of a preset, bundled or retired.
inline std::filesystem::path presetFile(const std::string& id) {
    const auto bundled = pluginPresetDir() / (id + ".json");
    return std::filesystem::exists(bundled) ? bundled : std::filesystem::path(KM_RETIRED_PRESET_DIR) / (id + ".json");
}

inline CorpusEntry loadCorpusEntry(const std::filesystem::path& path, bool fixture) {
    CorpusEntry e;
    e.name = path.stem().string();
    e.path = path;
    e.fixture = fixture;
    e.load = km::engine::loadPresetFile(path, e.preset);
    if (e.load.ok) km::engine::applyMacros(e.preset.macros, e.preset.values, e.effective);
    return e;
}

/// Fixtures first (sorted by file name), then the presets of presetFiles(). Loaded once per process.
inline const std::vector<CorpusEntry>& corpus() {
    static const std::vector<CorpusEntry> all = [] {
        std::vector<CorpusEntry> v;
        for (const auto& p : listJson(fixtureDir())) v.push_back(loadCorpusEntry(p, true));
        for (const auto& p : presetFiles()) v.push_back(loadCorpusEntry(p, false));
        return v;
    }();
    return all;
}

inline const CorpusEntry* findEntry(std::string_view name) {
    for (const auto& e : corpus())
        if (e.name == name) return &e;
    return nullptr;
}

/// Number of committed fixtures the contract lists (D-259). The build's glob count must equal it.
inline constexpr std::size_t kExpectedFixtureCount = 19;

} // namespace km::test
