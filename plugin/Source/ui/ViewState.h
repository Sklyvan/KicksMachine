#pragma once
// What the window shows, as plain data (P7-UI-003). Built from a preset; the components in Views.h only
// draw it. The real editor fills the same struct from the session and the host parameters.

#include "engine/PresetCatalog.h"
#include "ui/KickPicture.h"

#include <juce_core/juce_core.h>

#include <array>
#include <optional>
#include <string_view>
#include <vector>

namespace km::ui {

enum class RenderStatus { Ready, Rendering };

struct HeaderState {
    juce::String preset, style;
    bool showsB = false; ///< of A and B
    bool canUndo = false, canRedo = false;
    juce::String quality;
    RenderStatus status = RenderStatus::Ready;
    float cpuPercent = 0.0f;
};

struct DisplayState {
    KickPicture kick;
    juce::String note;
    double bpm = 0.0;
    std::optional<double> playheadMs; ///< while a kick plays
};

/// One switch on a layer card: a sound source, an effect, or a run of EQ bells that follow each other.
struct BlockItem {
    juce::String id; ///< group of its parameters, e.g. "shpA"; of the first bell for a run
    juce::String name;
    bool on = false;
};

struct LayerState {
    juce::String name;
    juce::String level; ///< empty when nothing on this card sounds
    std::vector<BlockItem> blocks; ///< in the order the sound runs through them
};

struct MacroState {
    juce::String name;
    float value = 0.0f; ///< 0 to 1
};

struct ParamRow {
    enum class Kind { Slider, Choice, Switch };
    juce::String name, value;
    Kind kind = Kind::Slider;
    float position = 0.0f; ///< Slider: 0 to 1
    bool centred = false;  ///< Slider: the bar starts at the middle, for a range from -x to x
    int macro = 0;         ///< 1 to 8 when a macro knob sets it, else 0
};

struct PanelState {
    juce::String id, title;
    juce::String subtitle; ///< e.g. "Shaper A on tail"
    bool on = false; ///< the switch of the block
    std::vector<ParamRow> rows; ///< without the switch of the block itself
};

struct BrowserState {
    struct Filter {
        juce::String name;
        int count = 0;
        bool style = false; ///< indented under its family
        bool chosen = false;
    };
    struct Row {
        juce::String name, style;
        bool favourite = false, loaded = false, chosen = false;
    };
    juce::String query;
    std::vector<Filter> filters;
    std::vector<Row> rows;
    juce::String title, style, tempo, description;
    juce::String approval; ///< "Unverified" or "Verified"; empty for the blank start
    juce::StringArray tags;
};

struct ViewState {
    HeaderState header;
    DisplayState display;
    std::array<LayerState, 5> layers; ///< Tok (with tick and noise), Punch, Tail, Rumble, Bus
    std::vector<MacroState> macros;
    std::optional<PanelState> panel;
    std::optional<BrowserState> browser;
};

inline constexpr std::size_t kPictureColumns = 1920; ///< one per pixel of the widest window

/// The window with a preset loaded, nothing open, nothing playing.
ViewState viewOf(const engine::PresetEntry&, int note, double bpm);
/// The parameters of a block (BlockItem::id); empty rows for an unknown id.
PanelState panelOf(const engine::PresetEntry&, std::string_view id);
/// The whole list, with one entry loaded and chosen.
BrowserState browserOf(const engine::PresetCatalog&, std::string_view loaded);

/// "F0" for 29: C3 is note 60, as in Ableton Live (D-685). render_cli names octaves one higher.
juce::String noteName(int note);

} // namespace km::ui
