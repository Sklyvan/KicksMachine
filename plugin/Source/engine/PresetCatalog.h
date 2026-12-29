#pragma once
// Preset catalogue: browse by family and style, search, unverified flag (feature P5-PRE-001, D-480).
// Built once, off the audio thread; immutable afterwards, so any thread may read it.
//
// Order: "init" (registry defaults, no macros) first, then by family and style in styles() order, then
// name, then id. A style unknown to styles() goes last, under the family "other". The family is always
// the one of the style: a file that says otherwise is listed with a warning.

#include "engine/BundledPresets.h"
#include "engine/Preset.h"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace km::engine {

inline constexpr std::string_view kInitPresetId = "init";
inline constexpr std::string_view kOtherFamily = "other";

/// [a-z0-9_]{1,64}: the only form of a preset id.
bool isPresetId(std::string_view id) noexcept;

struct PresetEntry {
    std::string id;
    Preset preset;                     ///< as loaded
    std::string family;                ///< of the style; empty for "init"
    std::string styleName;             ///< display name of the style; the style id when unknown
    bool unverified = false;           ///< !preset.meta.verified; false for "init"
    std::vector<std::string> warnings; ///< of the load and of the listing
};

class PresetCatalog {
public:
    /// An entry that does not load, has a malformed id, is called "init" or repeats an id is left out.
    explicit PresetCatalog(std::span<const BundledPreset> presets);

    [[nodiscard]] std::span<const PresetEntry> entries() const noexcept { return entries_; }
    /// Init as it was before it had knobs (P5-PAR-006), for the sets that were saved with it. Not in entries().
    [[nodiscard]] const PresetEntry& plainInit() const noexcept { return plainInit_; }
    /// How many presets were left out.
    [[nodiscard]] std::size_t rejected() const noexcept { return rejected_; }
    /// nullptr for an unknown id.
    [[nodiscard]] const PresetEntry* find(std::string_view id) const noexcept;

    /// The families that have entries, in catalogue order ("init" has none).
    [[nodiscard]] std::vector<std::string> families() const;
    /// The style ids of a family that have entries, in catalogue order.
    [[nodiscard]] std::vector<std::string> stylesIn(std::string_view family) const;
    /// The entries of a style, in catalogue order.
    [[nodiscard]] std::vector<const PresetEntry*> withStyle(std::string_view style) const;

    /// Every whitespace-separated term must occur (ASCII case ignored) in the id, name, style id, style
    /// name, family or a tag. An empty query matches everything. Catalogue order.
    [[nodiscard]] std::vector<const PresetEntry*> search(std::string_view query) const;

private:
    std::vector<PresetEntry> entries_;
    PresetEntry plainInit_;
    std::size_t rejected_ = 0;
};

} // namespace km::engine
