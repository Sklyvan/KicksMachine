#include "engine/PresetCatalog.h"

#include <algorithm>
#include <iterator>
#include <tuple>
#include <utility>

namespace km::engine {

namespace {

constexpr std::string_view kWhitespace = " \t\n\v\f\r";

/// Appends text with A to Z in lower case; every other byte stays.
void appendFolded(std::string& out, std::string_view text) {
    for (const char c : text) out.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c);
}

/// The searched fields. A term holds no whitespace, so none matches across a line end.
std::string searchText(const PresetEntry& e) {
    std::string text;
    auto add = [&text](std::string_view field) {
        appendFolded(text, field);
        text.push_back('\n');
    };
    for (const std::string* field : {&e.id, &e.preset.meta.name, &e.preset.meta.style, &e.styleName, &e.family})
        add(*field);
    for (const std::string& tag : e.preset.meta.tags) add(tag);
    return text;
}

std::vector<std::string_view> termsOf(std::string_view text) {
    std::vector<std::string_view> terms;
    for (std::size_t at = 0; (at = text.find_first_not_of(kWhitespace, at)) != std::string_view::npos;) {
        const std::size_t end = std::min(text.find_first_of(kWhitespace, at), text.size());
        terms.push_back(text.substr(at, end - at));
        at = end;
    }
    return terms;
}

/// Position in styles(); its size for an unknown style.
std::size_t styleRank(std::string_view id) noexcept {
    const auto list = styles();
    return static_cast<std::size_t>(
        std::distance(list.begin(), std::find_if(list.begin(), list.end(), [id](const StyleInfo& s) { return s.id == id; })));
}

/// The knobs add to the default values: at 0 Init is the default kick, and the list still reaches every value.
MacroSet initMacros() {
    using pid::Layer, pid::LayerSlot;
    const struct {
        const char* name;
        MacroTarget target;
    } knobs[] = {
        {"Punch", {pid::layer(Layer::Punch, LayerSlot::PitchStart), 36.0f, 60.0f, 0.0f, MacroMode::Add}},
        {"Tail", {pid::layer(Layer::Tail, LayerSlot::Level), -3.0f, 6.0f, 0.0f, MacroMode::Add}},
        {"Drive", {pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 6.0f, 24.0f, 0.0f, MacroMode::Add}},
        {"Length", {pid::layer(Layer::Tail, LayerSlot::AmpHold), 150.0f, 900.0f, 0.0f, MacroMode::Add}},
    };
    MacroSet set;
    for (const auto& knob : knobs) {
        Macro macro(knob.name);
        macro.addTarget(knob.target);
        set.add(macro);
    }
    return set;
}

} // namespace

bool isPresetId(std::string_view id) noexcept {
    return !id.empty() && id.size() <= 64 && std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

PresetCatalog::PresetCatalog(std::span<const BundledPreset> presets) {
    PresetEntry& init = entries_.emplace_back();
    init.id = kInitPresetId;
    plainInit_ = init;
    init.preset.macros = initMacros();
    for (const BundledPreset& bundled : presets) {
        PresetEntry e;
        PresetResult result;
        if (isPresetId(bundled.id) && find(bundled.id) == nullptr) result = loadPreset(bundled.json, e.preset);
        if (!result.ok) {
            ++rejected_;
            continue;
        }
        const PresetMetadata& meta = e.preset.meta;
        e.id = bundled.id;
        e.unverified = !meta.verified;
        e.warnings = std::move(result.warnings);
        if (const StyleInfo* style = findStyle(meta.style)) {
            e.family = style->family;
            e.styleName = style->name;
            if (!meta.family.empty() && meta.family != e.family)
                e.warnings.push_back("family '" + meta.family + "' is not the one of style '" + meta.style + "'; '" +
                                     e.family + "' used");
        } else {
            e.family = kOtherFamily;
            e.styleName = meta.style;
            e.warnings.push_back("unknown style '" + meta.style + "'");
        }
        entries_.push_back(std::move(e));
    }
    std::sort(entries_.begin() + 1, entries_.end(), [](const PresetEntry& a, const PresetEntry& b) {
        const PresetMetadata &x = a.preset.meta, &y = b.preset.meta;
        // The style id only orders unknown styles, so each stays in one piece.
        return std::forward_as_tuple(styleRank(x.style), x.style, x.name, a.id) <
               std::forward_as_tuple(styleRank(y.style), y.style, y.name, b.id);
    });
}

const PresetEntry* PresetCatalog::find(std::string_view id) const noexcept {
    const auto it = std::find_if(entries_.begin(), entries_.end(), [id](const PresetEntry& e) { return e.id == id; });
    return it != entries_.end() ? &*it : nullptr;
}

std::vector<std::string> PresetCatalog::families() const {
    std::vector<std::string> out;
    for (const PresetEntry& e : entries_)
        if (!e.family.empty() && (out.empty() || out.back() != e.family)) out.push_back(e.family);
    return out;
}

std::vector<std::string> PresetCatalog::stylesIn(std::string_view family) const {
    std::vector<std::string> out;
    for (const PresetEntry& e : entries_)
        if (!e.family.empty() && e.family == family && (out.empty() || out.back() != e.preset.meta.style))
            out.push_back(e.preset.meta.style);
    return out;
}

std::vector<const PresetEntry*> PresetCatalog::withStyle(std::string_view style) const {
    std::vector<const PresetEntry*> out;
    for (const PresetEntry& e : entries_)
        if (!e.family.empty() && e.preset.meta.style == style) out.push_back(&e);
    return out;
}

std::vector<const PresetEntry*> PresetCatalog::search(std::string_view query) const {
    std::vector<const PresetEntry*> found;
    std::string folded;
    appendFolded(folded, query);
    std::vector<std::string_view> terms = termsOf(folded);
    if (terms.empty()) {
        for (const PresetEntry& e : entries_) found.push_back(&e);
        return found;
    }
    // Longest first: a term inside one already checked needs no look at the entries, which bounds the
    // work for a pasted query of thousands of terms.
    std::sort(terms.begin(), terms.end(), [](std::string_view a, std::string_view b) {
        return a.size() != b.size() ? a.size() > b.size() : a < b;
    });
    std::vector<std::pair<const PresetEntry*, std::string>> left;
    left.reserve(entries_.size());
    for (const PresetEntry& e : entries_) left.emplace_back(&e, searchText(e));
    std::string checked;
    for (const std::string_view term : terms) {
        if (left.empty()) break;
        if (checked.find(term) != std::string::npos) continue;
        std::erase_if(left, [term](const auto& e) { return e.second.find(term) == std::string::npos; });
        checked.append(term).push_back('\n');
    }
    for (const auto& e : left) found.push_back(e.first);
    return found;
}

} // namespace km::engine
