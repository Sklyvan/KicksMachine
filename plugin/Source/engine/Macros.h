#pragma once
// Macros (BRIEF 8 and 12, feature P3-PAR-003): 4 to 8 macro knobs per style. The knob values are
// the automatable parameters macro1..macro8; what each knob does is a MacroSet stored in the preset:
//
//   "macros": [{"name": "Growl", "targets": [{"param": "eq02.freq", "from": 300, "to": 900, "curve": 0}]}]
//
// A target maps the knob m in 0..1 to from + (to - from) * shape(m, curve) (dsp::Envelope::shape,
// curve = tension in -1..1, monotonic). The first mapping of a parameter sets its value; further
// mappings of the same parameter add their offset (to - from) * shape(m, curve). Results are clamped
// to the parameter range. MacroSet is fixed-size and trivially copyable (audio-thread safe).
//
// A target with "mode": "add" (P5-PAR-006) never sets: its offset comes on top of what the mappings above
// give, or of the parameter's own value when there are none. The sum of these offsets is added and clamped once.
//
// styleMacros() returns the hand-written starter mapping per style (BRIEF 4 constructions and the
// MILESTONE 2 block choices); Phase 6 replaces the targets with the parameters the fit shows matter most.

#include "dsp/Realtime.h"
#include "engine/ParamValues.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace km::engine {

inline constexpr std::size_t kMinStyleMacros = 4;
inline constexpr std::size_t kMaxMacros = pid::kNumMacros; // 8
inline constexpr std::size_t kMaxMacroTargets = 8;
inline constexpr std::size_t kMacroNameLength = 24;

/// Set: as described above, the parameter's own value does not count. Add: on top of it.
enum class MacroMode : std::uint8_t { Set, Add };

struct MacroTarget {
    ParamId param = 0;
    float from = 0.0f;
    float to = 1.0f;
    float curve = 0.0f; ///< tension -1..1, 0 linear
    MacroMode mode = MacroMode::Set;
};

struct Macro {
    Macro() = default;
    explicit Macro(std::string_view name) noexcept { setName(name); }

    [[nodiscard]] std::string_view name() const noexcept;
    void setName(std::string_view n) noexcept;
    /// False when the macro is full or a value is NaN or infinite.
    bool addTarget(const MacroTarget& t) noexcept;

    std::array<char, kMacroNameLength + 1> nameBuf{};
    std::uint8_t targetCount = 0;
    std::array<MacroTarget, kMaxMacroTargets> targets{};
};

struct MacroSet {
    bool add(const Macro& m) noexcept;
    std::uint8_t count = 0;
    std::array<Macro, kMaxMacros> macros{};
};

constexpr bool isMacroParam(ParamId id) noexcept { return id >= pid::macro(0) && id < pid::macro(pid::kNumMacros); }

/// Value of one mapping for a knob position m (0..1), before clamping and stacking.
float macroTargetValue(const MacroTarget& t, float m) noexcept KM_REALTIME;

/// What an adding mapping gives for a knob position m (0..1): exactly 0 at m = 0.
double macroTargetOffset(const MacroTarget& t, float m) noexcept KM_REALTIME;
/// A value with the sum of its offsets, not yet in the range of its parameter.
float withOffsets(float value, double offsets) noexcept KM_REALTIME;

/// effective = base with every macro mapping applied (knob values read from base). Real-time safe. A mapping
/// with NaN or infinity does nothing; the result is in range whatever the set holds.
void applyMacros(const MacroSet& set, const ParamValues& base, ParamValues& effective) noexcept KM_REALTIME;

/// Problems with a macro set: unknown or non-automatable targets, macro-to-macro mappings, ranges, values
/// that are not finite.
std::vector<std::string> validateMacros(const MacroSet& set);

struct StyleInfo {
    const char* id;     ///< preset file prefix, e.g. "zaag" (plugin/presets/zaag_*.json)
    const char* family; ///< hardstyle, rawstyle, hardcore, uptempo, adjacent
    const char* name;   ///< display name
    float bpmLow;
    float bpmHigh;
};

/// Every style of BRIEF section 4 (37 families).
std::span<const StyleInfo> styles() noexcept;
const StyleInfo* findStyle(std::string_view id) noexcept;
/// Starter macro mapping for a style (empty set for an unknown style).
MacroSet styleMacros(std::string_view styleId) noexcept;

} // namespace km::engine
