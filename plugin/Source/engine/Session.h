#pragma once
// The loaded preset (features P5-PRE-001, P5-PAR-004 and P5-PLG-004, D-481, D-483, D-541): which one it
// is, what its macro knobs are called and which parameters they move. No JUCE. A value, cheap to copy, not
// synchronised: SessionController hands out copies. The sound side is PresetLoader; the automatable values
// live in the host parameters.

#include "engine/ParamIds.h"
#include "engine/PluginState.h"
#include "engine/PresetCatalog.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace km::engine {

/// Everything a load has to hand over.
struct LoadPlan {
    EngineSnapshot snapshot;       ///< all values, macros and curves; automatable values on their display step
    std::vector<float> hostValues; ///< plain value per host parameter, in hostParams() order: the same numbers
};

class Session {
public:
    /// Starts on "init". The catalogue must outlive the session.
    explicit Session(const PresetCatalog& catalogue);

    /// What loading a preset takes; nothing for an unknown id. Changes nothing.
    [[nodiscard]] std::optional<LoadPlan> planFor(std::string_view id) const;
    [[nodiscard]] static LoadPlan planOf(const Preset& preset);
    /// Makes a preset the current one, after its plan was handed over. False (no change) for an unknown id.
    bool setCurrent(std::string_view id);

    /// Makes the preset of a saved state, as it was loaded, the current one. It is the catalogue's entry
    /// when that one is still the same in everything, else a copy of its own.
    void restore(const PluginState& state);
    /// What to save. hostValues: plain values in hostParams() order.
    [[nodiscard]] PluginState state(const float* hostValues) const;

    /// An entry of the catalogue, or the copy. Its values are those it was loaded with.
    [[nodiscard]] const PresetEntry& current() const noexcept { return *current_; }
    /// True for a preset the catalogue does not hold, or not like this.
    [[nodiscard]] bool isOwnCopy() const noexcept { return current_ == copy_.get(); }
    [[nodiscard]] std::size_t macroCount() const noexcept;
    /// Name of a macro knob (0 to 7); empty from macroCount() on.
    [[nodiscard]] std::string_view macroName(std::size_t macro) const noexcept;
    /// The macro that sets a parameter (the first that maps it), if any: its own value is then ignored.
    /// The macro that sets this parameter, whose own value then does not count. One that only adds is not meant.
    [[nodiscard]] std::optional<std::size_t> macroOf(ParamId param) const noexcept;

private:
    const PresetCatalog* catalogue_;
    const PresetEntry* current_; ///< into the catalogue, or copy_
    std::shared_ptr<const PresetEntry> copy_; ///< never changed, so copies of the session share it
};

} // namespace km::engine
