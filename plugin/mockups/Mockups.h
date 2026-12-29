#pragma once
// The three states of the mockups (P7-UI-003), for the tool and the tests. The sound, its picture, the
// layers, the macros and the list are of the bundled preset; the CPU figure, the undo state, the
// playhead, the render state and the quality are examples (D-683).

#include "engine/BundledPresets.h"
#include "engine/PresetCatalog.h"
#include "ui/ViewState.h"

#include <array>
#include <string_view>

namespace km::ui::mockups {

inline constexpr std::array<std::string_view, 3> kStates{"kick_playing", "block_panel", "preset_browser"};
inline constexpr std::string_view kPreset = "raw_01";
inline constexpr std::string_view kBlock = "shpA";
inline constexpr int kNote = 29;
inline constexpr double kBpm = 155.0;

inline ViewState state(const engine::PresetCatalog& catalogue, std::string_view preset, std::string_view name,
                       std::string_view block = kBlock) {
    const engine::PresetEntry& entry = *catalogue.find(preset);
    ViewState view = viewOf(entry, kNote, kBpm);
    view.header.canUndo = true;
    view.header.cpuPercent = 0.2f;
    if (name == kStates[0]) view.display.playheadMs = 0.42 * view.display.kick.lengthMs;
    if (name == kStates[1]) view.panel = panelOf(entry, block);
    if (name == kStates[2]) view.browser = browserOf(catalogue, preset);
    return view;
}

} // namespace km::ui::mockups
