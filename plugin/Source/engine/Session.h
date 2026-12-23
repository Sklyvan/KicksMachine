#pragma once
// What the plugin window knows about the loaded preset (features P5-PRE-001 and P5-PAR-004, D-481,
// D-483): which one it is, what its macro knobs are called and which parameters they move. Message
// thread only, no JUCE. The sound side is PresetLoader; the values live in the host parameters.

#include "engine/ParamIds.h"
#include "engine/PresetCatalog.h"

#include <cstddef>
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
    /// Makes a preset the current one, after its plan was handed over. False (no change) for an unknown id.
    bool setCurrent(std::string_view id);

    [[nodiscard]] const PresetEntry& current() const noexcept { return *current_; }
    [[nodiscard]] std::size_t macroCount() const noexcept;
    /// Name of a macro knob (0 to 7); empty from macroCount() on.
    [[nodiscard]] std::string_view macroName(std::size_t macro) const noexcept;
    /// The macro that sets a parameter (the first that maps it), if any: its own value is then ignored.
    [[nodiscard]] std::optional<std::size_t> macroOf(ParamId param) const noexcept;

private:
    const PresetCatalog* catalogue_;
    const PresetEntry* current_;
};

} // namespace km::engine
