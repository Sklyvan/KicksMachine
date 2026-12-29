#include "ui/ViewState.h"

#include "engine/LayerGraph.h"
#include "engine/Macros.h"
#include "engine/ParamRegistry.h"

#include <algorithm>
#include <cmath>

namespace km::ui {
namespace {

using namespace engine;
using pid::Fx;
using pid::Layer;
using pid::LayerSlot;

juce::String text(std::string_view s) { return juce::String::fromUTF8(s.data(), static_cast<int>(s.size())); }

/// "highShelf" to "High shelf".
juce::String words(std::string_view id) {
    juce::String out;
    for (const char c : id) {
        const bool upper = c >= 'A' && c <= 'Z';
        if (out.isEmpty()) out << juce::String::charToString(c).toUpperCase();
        else if (upper) out << " " << juce::String::charToString(c).toLowerCase();
        else out << juce::String::charToString(c);
    }
    return out;
}

ParamValues effective(const Preset& p) {
    ParamValues v;
    applyMacros(p.macros, p.values, v);
    return v;
}

juce::String choiceName(const ParamSpec& spec, float value) {
    const auto i = static_cast<std::size_t>(std::max(value, 0.0f));
    if (i >= spec.choices.size()) return {};
    // Short enough for a chip.
    static constexpr std::array<std::pair<std::string_view, const char*>, 9> kNames{{{"hard", "Hard clip"},
                                                                                     {"sinefold", "Sine fold"},
                                                                                     {"halfsine", "Half sine"},
                                                                                     {"waveshaper", "Curve"},
                                                                                     {"wavefolder", "Folder"},
                                                                                     {"bitcrusher", "Crusher"},
                                                                                     {"fdn", "Hall"},
                                                                                     {"ms", "Time"},
                                                                                     {"bandPass", "Band pass"}}};
    for (const auto& [id, name] : kNames)
        if (spec.choices[i] == id) return name;
    return words(spec.choices[i]);
}

juce::String number(double value, int decimals) {
    if (decimals == 0) return juce::String(juce::roundToInt(value)); // JUCE reads 0 as "all of them"
    const juce::String s(value, decimals);
    return s.containsOnly("-0.") ? s.trimCharactersAtStart("-") : s; // no "-0.0"
}

juce::String valueText(const ParamSpec& spec, float value) {
    const double v = value;
    if (spec.type == ParamType::Choice) return choiceName(spec, value);
    if (spec.type == ParamType::Bool) return value != 0.0f ? "On" : "Off";
    if (spec.type == ParamType::Int && spec.unit != ParamUnit::Semitones && spec.unit != ParamUnit::Note) return number(v, 0);
    switch (spec.unit) {
    case ParamUnit::Decibels: return number(v, 1) + " dB";
    case ParamUnit::Hertz: return v < 1000.0 ? number(v, 0) + " Hz" : number(0.001 * v, 2) + " kHz";
    case ParamUnit::Milliseconds: return number(v, v < 10.0 ? 1 : 0) + " ms";
    case ParamUnit::Seconds: return number(v, 2) + " s";
    case ParamUnit::Semitones: return number(v, spec.type == ParamType::Int ? 0 : 1) + " st";
    case ParamUnit::Cents: return number(v, 0) + " ct";
    case ParamUnit::Beats: return number(v, 2) + " bt";
    case ParamUnit::Note: return noteName(static_cast<int>(v));
    case ParamUnit::None:
        if (spec.min == 0.0f && spec.max == 1.0f) return number(100.0 * v, 0) + "%";
        break;
    case ParamUnit::Ratio: break;
    }
    return number(v, 2);
}

/// The key prefix that the block's parameters share, from the graph.
std::string groupOf(const GraphBlock& b) {
    const ParamId on = b.kind == BlockKind::ShaperGroup ? pid::shaper(b.index, pid::ShaperSlot::Enabled)
                       : b.kind == BlockKind::EqBell    ? pid::bell(b.index, pid::BellSlot::Enabled)
                                                        : ParamId{0};
    if (on != 0) return ParamRegistry::instance().find(on)->group;
    static constexpr std::array kFx{Fx::Flanger,  Fx::RingMod, Fx::Disperser, Fx::Phaser,    Fx::Resonator, Fx::Vocoder,
                                    Fx::Formant, Fx::ReverbA, Fx::ReverbB,   Fx::Multiband, Fx::Transient};
    const auto i = static_cast<std::size_t>(b.kind) - static_cast<std::size_t>(BlockKind::Flanger);
    return ParamRegistry::instance().find(pid::fx(kFx[i], pid::kFxEnabled))->group;
}

/// "Flanger" of "Flanger On".
juce::String labelOf(const ParamSpec& enabled) { return text(enabled.name).upToLastOccurrenceOf(" On", false, false); }

void addChain(std::vector<BlockItem>& out, const GraphDesc& graph, Route route, const ParamValues& v) {
    const auto& registry = ParamRegistry::instance();
    std::size_t bells = 0;
    for (std::size_t i = 0; i < graph.size(route); ++i) {
        const GraphBlock& b = graph.at(route, i);
        if (b.kind == BlockKind::EqBell) {
            if (bells++ == 0) out.push_back({text(groupOf(b)), "EQ", true});
            else out.back().name = "EQ x" + juce::String(static_cast<int>(bells));
            continue;
        }
        bells = 0;
        const std::string group = groupOf(b);
        if (b.kind == BlockKind::ShaperGroup) {
            const auto* type = registry.find(pid::shaper(b.index, pid::ShaperSlot::Type));
            out.push_back({text(group), choiceName(*type, v.get(type->id)), true});
            continue;
        }
        for (const auto& spec : registry.all())
            if (spec.group == group && spec.name.ends_with(" On")) {
                out.push_back({text(group), labelOf(spec), true});
                break;
            }
    }
}

struct Source {
    Layer layer;
    const char* name;
};

LayerState card(const char* name, std::initializer_list<Source> sources, const GraphDesc& graph, const ParamValues& v) {
    LayerState out;
    out.name = name;
    std::optional<float> loudest;
    for (const Source& s : sources) {
        const auto* enabled = ParamRegistry::instance().find(pid::layer(s.layer, LayerSlot::Enabled));
        const bool on = v.getBool(enabled->id);
        out.blocks.push_back({text(enabled->group), s.name, on});
        if (!on) continue;
        const float level = v.get(pid::layer(s.layer, LayerSlot::Level));
        loudest = loudest ? std::max(*loudest, level) : level;
        addChain(out.blocks, graph, static_cast<Route>(s.layer), v);
    }
    if (loudest) out.level = number(*loudest, 1) + " dB";
    return out;
}

LayerState busCard(const GraphDesc& graph, const ParamValues& v) {
    LayerState out;
    out.name = "Bus";
    out.level = number(v.get(pid::kMasterGain), 1) + " dB";
    addChain(out.blocks, graph, Route::Bus, v);
    // Every kick has these four, on or off.
    const auto fixed = [&](Fx fx, const char* name) {
        const auto* enabled = ParamRegistry::instance().find(pid::fx(fx, pid::kFxEnabled));
        out.blocks.push_back({text(enabled->group), name, v.getBool(enabled->id)});
    };
    fixed(Fx::BusClip, "Clip");
    fixed(Fx::Output, "Loudness");
    fixed(Fx::Widener, "Width");
    fixed(Fx::MonoBelow, "Mono low");
    return out;
}

juce::String styleOf(const PresetEntry& e) { return e.styleName.empty() ? juce::String("Blank") : text(e.styleName); }

} // namespace

juce::String noteName(int note) {
    static constexpr std::array kNames{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return kNames[static_cast<std::size_t>(note % 12)] + juce::String(note / 12 - 2);
}

ViewState viewOf(const PresetEntry& entry, int note, double bpm) {
    const ParamValues v = effective(entry.preset);
    const GraphDesc graph = describeGraph(v, entry.preset.curves);

    ViewState out;
    out.header.preset = text(entry.preset.meta.name);
    out.header.style = styleOf(entry);
    out.header.quality = "Live";
    out.display.kick = pictureOf(entry.preset, note, bpm, kPictureColumns);
    out.display.note = noteName(note);
    out.display.bpm = bpm;
    out.layers = {card("Tok", {{Layer::Tok, "Tok"}, {Layer::Tick, "Tick"}, {Layer::Noise, "Noise"}}, graph, v),
                  card("Punch", {{Layer::Punch, "Osc"}}, graph, v), card("Tail", {{Layer::Tail, "Osc"}}, graph, v),
                  card("Rumble", {{Layer::Rumble, "Osc"}}, graph, v), busCard(graph, v)};
    for (std::uint32_t i = 0; i < entry.preset.macros.count; ++i)
        out.macros.push_back({text(entry.preset.macros.macros[i].name()), entry.preset.values.get(pid::macro(i))});
    return out;
}

PanelState panelOf(const PresetEntry& entry, std::string_view id) {
    const ParamValues v = effective(entry.preset);
    PanelState out;
    out.id = text(id);
    juce::String label, layer;
    for (const auto& spec : ParamRegistry::instance().all()) {
        if (spec.group != id) continue;
        if (label.isEmpty() && spec.type == ParamType::Bool) { // the switch comes first in every group
            label = labelOf(spec);
            out.title = label;
            out.on = v.getBool(spec.id);
            continue;
        }
        const float value = v.get(spec.id);
        ParamRow row;
        row.name = text(spec.name);
        if (row.name.startsWith(label + " ")) row.name = row.name.substring(label.length() + 1);
        row.value = valueText(spec, value);
        row.kind = spec.type == ParamType::Choice ? ParamRow::Kind::Choice
                   : spec.type == ParamType::Bool ? ParamRow::Kind::Switch
                                                  : ParamRow::Kind::Slider;
        row.position = toNormalised(spec, value);
        row.centred = spec.scale == ParamScale::Linear && spec.min == -spec.max;
        for (int m = entry.preset.macros.count; m-- > 0;)
            for (int t = 0; t < entry.preset.macros.macros[static_cast<std::size_t>(m)].targetCount; ++t)
                if (const auto& target = entry.preset.macros.macros[static_cast<std::size_t>(m)].targets[static_cast<std::size_t>(t)];
                    target.param == spec.id && target.mode == engine::MacroMode::Set) // one that adds leaves the row free
                    row.macro = m + 1;
        if (spec.key.ends_with(".route")) layer = row.value;
        // A shaper is called after what it does, as on its chip.
        if (spec.key.starts_with("shp") && spec.key.ends_with(".type")) out.title = row.value;
        out.rows.push_back(std::move(row));
    }
    out.subtitle = out.title == label ? juce::String() : label;
    if (layer.isNotEmpty()) out.subtitle << (out.subtitle.isEmpty() ? "on " : " on ") << layer.toLowerCase();
    return out;
}

BrowserState browserOf(const PresetCatalog& catalogue, std::string_view loaded) {
    BrowserState out;
    const auto entries = catalogue.entries();
    out.filters.push_back({"All presets", static_cast<int>(entries.size()), false, true});
    out.filters.push_back({"Favourites", 0, false, false});
    for (const auto& family : catalogue.families()) {
        const std::size_t head = out.filters.size();
        out.filters.push_back({words(family), 0, false, false});
        for (const auto& style : catalogue.stylesIn(family)) {
            const auto with = catalogue.withStyle(style);
            out.filters.push_back({text(with.front()->styleName), static_cast<int>(with.size()), true, false});
            out.filters[head].count += static_cast<int>(with.size());
        }
        // A family whose only style has its name does not need a second line.
        if (out.filters.size() == head + 2 && out.filters.back().name.equalsIgnoreCase(out.filters[head].name))
            out.filters.pop_back();
    }
    for (const auto& e : entries) {
        const bool chosen = e.id == loaded;
        out.rows.push_back({text(e.preset.meta.name), styleOf(e), false, chosen, chosen});
        if (!chosen) continue;
        out.title = text(e.preset.meta.name);
        out.style = styleOf(e);
        if (e.id != kInitPresetId) out.approval = e.unverified ? "Unverified" : "Verified";
        out.description = text(e.preset.meta.description);
        for (const auto& tag : e.preset.meta.tags) out.tags.add(text(tag));
        if (const auto* style = findStyle(e.preset.meta.style))
            out.tempo = number(style->bpmLow, 0) + " to " + number(style->bpmHigh, 0) + " BPM";
    }
    return out;
}

} // namespace km::ui
