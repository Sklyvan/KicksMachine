#include "engine/Session.h"

#include "engine/HostParams.h"

namespace km::engine {

Session::Session(const PresetCatalog& catalogue) : catalogue_(&catalogue), current_(catalogue.find(kInitPresetId)) {}

std::optional<LoadPlan> Session::planFor(std::string_view id) const {
    const PresetEntry* entry = catalogue_->find(id);
    if (entry == nullptr) return std::nullopt;
    LoadPlan plan{{entry->preset.values, entry->preset.macros, entry->preset.curves}, {}};
    const auto& registry = ParamRegistry::instance();
    for (const HostParam& p : hostParams()) {
        plan.snapshot.values.setAt(p.index, quantise(registry[p.index], entry->preset.values.at(p.index)));
        plan.hostValues.push_back(plan.snapshot.values.at(p.index));
    }
    return plan;
}

bool Session::setCurrent(std::string_view id) {
    const PresetEntry* entry = catalogue_->find(id);
    if (entry == nullptr) return false;
    current_ = entry;
    return true;
}

std::size_t Session::macroCount() const noexcept { return current_->preset.macros.count; }

std::string_view Session::macroName(std::size_t macro) const noexcept {
    return macro < macroCount() ? current_->preset.macros.macros[macro].name() : std::string_view{};
}

std::optional<std::size_t> Session::macroOf(ParamId param) const noexcept {
    for (std::size_t m = 0; m < macroCount(); ++m) {
        const Macro& macro = current_->preset.macros.macros[m];
        for (std::size_t t = 0; t < macro.targetCount; ++t)
            if (macro.targets[t].param == param) return m;
    }
    return std::nullopt;
}

} // namespace km::engine
