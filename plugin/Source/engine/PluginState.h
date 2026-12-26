#pragma once
// The saved state of a plugin instance (feature P5-PLG-004, D-485, D-540). No JUCE.
//
// Version 2, written now, is canonical UTF-8 JSON:
//   {"format": "kicksmachine.state", "state_version": 2, "preset_id": "zaag_01", "preset": {...}}
// "preset" is what savePreset() writes: metadata, macros, every parameter, drawn curves. The state holds
// the values themselves, so a set keeps its sound when a later release changes the bundled preset.
// "moved" (after "preset", left out when empty) holds the preset's own value of every host parameter that
// was moved since it was loaded: {"macro1": 0.5}. With it a preset the release has revised can be told from
// one whose knobs the user moved (D-543).
// "recent_notes" (at the end, left out when empty; D-614) holds up to 12 notes that were played last, newest
// first. Builds before P4-CCH-010 ignore it, so the version stays 2.
// Every parameter is on its display step, which is what the voice renders.
//
// Version 1 (D-461) holds the host parameters only: a JUCE binary XML block, read here without JUCE.
// The rest of such a state is "init".
//
// Everything here allocates: call it off the audio thread. SessionController puts it to use.

#include "engine/Preset.h"
#include "engine/PresetCatalog.h"
#include "engine/RecentNotes.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace km::engine {

inline constexpr const char* kStateFormat = "kicksmachine.state";
inline constexpr int kStateVersion = 2;
/// Larger input is refused unread. A state is 20 to 80 KB.
inline constexpr std::size_t kMaxStateBytes = 1u << 20;

struct PluginState {
    std::string presetId{kInitPresetId}; ///< of the bundled preset it began as; empty for none
    Preset preset;                       ///< as it is now, host parameters included
    /// The values as the preset was loaded; only those of host parameters can differ. Nothing: no difference.
    std::optional<ParamValues> loaded = std::nullopt;
    RecentNotes recent{}; ///< "recent_notes" (D-614). Read by loadState(); saveState() leaves it out
};

struct StateResult {
    bool ok = false;
    int version = 0;                   ///< that the state says it has
    std::string error;                 ///< why it was refused (empty when ok)
    std::vector<std::string> warnings; ///< tolerated problems
};

std::string saveState(const PluginState& state);
/// A state of saveState() with "recent_notes": [29, 31] as its last field; unchanged when there are none.
/// Apart from saveState(), because a note that was played is not an edit.
std::string withRecentNotes(std::string state, const RecentNotes& recent);
/// Reads every version. A newer one loads as far as this build knows it, with a warning. On failure
/// (damaged, foreign, too large) `out` is unchanged.
StateResult loadState(std::string_view bytes, PluginState& out);

} // namespace km::engine
