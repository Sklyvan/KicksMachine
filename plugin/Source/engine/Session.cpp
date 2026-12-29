#include "engine/Session.h"

#include "engine/HostParams.h"

#include <algorithm>
#include <utility>

namespace km::engine {

namespace {

bool sameMacros(const MacroSet& a, const MacroSet& b) {
    auto sameTarget = [](const MacroTarget& x, const MacroTarget& y) {
        return x.param == y.param && x.from == y.from && x.to == y.to && x.curve == y.curve && x.mode == y.mode;
    };
    auto sameMacro = [&](const Macro& x, const Macro& y) {
        return x.name() == y.name() && x.targetCount == y.targetCount &&
               std::equal(x.targets.begin(), x.targets.begin() + x.targetCount, y.targets.begin(), sameTarget);
    };
    return a.count == b.count && std::equal(a.macros.begin(), a.macros.begin() + a.count, b.macros.begin(), sameMacro);
}

bool sameCurves(const CurveSet& a, const CurveSet& b) {
    for (std::size_t g = 0; g < a.count.size(); ++g) {
        const auto x = a.curve(g), y = b.curve(g);
        if (!std::equal(x.begin(), x.end(), y.begin(), y.end(), [](const CurvePoint& p, const CurvePoint& q) {
                return p.x == q.x && p.y == q.y && p.tension == q.tension;
            }))
            return false;
    }
    return true;
}

/// Equal in name and style and in all that is heard or set. Author, description, tags and the verified flag
/// may be revised without making a saved set differ.
bool samePreset(const Preset& a, const Preset& b) {
    const auto& registry = ParamRegistry::instance();
    for (std::size_t i = 0; i < registry.size(); ++i)
        if (quantise(registry[i], a.values.at(i)) != quantise(registry[i], b.values.at(i)))
            return false;
    return a.meta.name == b.meta.name && a.meta.style == b.meta.style && a.meta.family == b.meta.family &&
           sameMacros(a.macros, b.macros) && sameCurves(a.curves, b.curves);
}

} // namespace

Session::Session(const PresetCatalog& catalogue) : catalogue_(&catalogue), current_(catalogue.find(kInitPresetId)) {}

std::optional<LoadPlan> Session::planFor(std::string_view id) const {
    const PresetEntry* entry = catalogue_->find(id);
    if (entry == nullptr) return std::nullopt;
    return planOf(entry->preset);
}

LoadPlan Session::planOf(const Preset& preset) {
    LoadPlan plan{{preset.values, preset.macros, preset.curves}, {}};
    const auto& registry = ParamRegistry::instance();
    for (const HostParam& p : hostParams()) {
        plan.snapshot.values.setAt(p.index, quantise(registry[p.index], preset.values.at(p.index)));
        plan.hostValues.push_back(plan.snapshot.values.at(p.index));
    }
    return plan;
}

bool Session::setCurrent(std::string_view id) {
    const PresetEntry* entry = catalogue_->find(id);
    if (entry == nullptr) return false;
    current_ = entry;
    copy_.reset();
    return true;
}

void Session::restore(const PluginState& state) {
    Preset asLoaded = state.preset;
    if (state.loaded)
        for (const HostParam& p : hostParams()) asLoaded.values.setAt(p.index, state.loaded->at(p.index));
    const PresetEntry* entry = catalogue_->find(state.presetId);
    if (entry != nullptr && samePreset(entry->preset, asLoaded)) {
        current_ = entry;
        copy_.reset();
        return;
    }
    if (state.presetId == kInitPresetId && samePreset(catalogue_->plainInit().preset, asLoaded)) {
        current_ = &catalogue_->plainInit(); // a set from before Init had knobs: they would change its sound (D-689)
        copy_.reset();
        return;
    }
    auto copy = std::make_shared<PresetEntry>();
    copy->id = state.presetId;
    copy->preset = std::move(asLoaded);
    if (const StyleInfo* style = findStyle(copy->preset.meta.style)) {
        copy->family = style->family;
        copy->styleName = style->name;
    }
    copy->unverified = state.presetId != kInitPresetId && !copy->preset.meta.verified;
    copy_ = std::move(copy);
    current_ = copy_.get();
}

PluginState Session::state(const float* hostValues) const {
    PluginState out{current_->id, current_->preset, current_->preset.values};
    for (const HostParam& p : hostParams()) out.preset.values.setAt(p.index, *hostValues++);
    return out;
}

std::size_t Session::macroCount() const noexcept { return current_->preset.macros.count; }

std::string_view Session::macroName(std::size_t macro) const noexcept {
    return macro < macroCount() ? current_->preset.macros.macros[macro].name() : std::string_view{};
}

std::optional<std::size_t> Session::macroOf(ParamId param) const noexcept {
    for (std::size_t m = 0; m < macroCount(); ++m) {
        const Macro& macro = current_->preset.macros.macros[m];
        for (std::size_t t = 0; t < macro.targetCount; ++t)
            if (macro.targets[t].param == param && macro.targets[t].mode == MacroMode::Set) return m;
    }
    return std::nullopt;
}

} // namespace km::engine
