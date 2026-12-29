#pragma once
// Roll: a new preset for a style from a seed (feature P5-PRE-002, D-700).
//
// A roll table (plugin/rolls/<style>.json, embedded) names a start preset and says which of its values move and
// how far. Everything the table does not name stays: blocks, order, routes, notes and tuning. The tables of today
// are hand-set. Fitted distributions (P6-FIT-008) of continuous values take the same form ("source": "fitted").
// Not covered by it: switches and choices, and a dependence between values beyond "they share one random number".
//
//   {"format": "kicksmachine.roll_table", "version": 1, "style": "zaag", "start": "zaag_01", "source": "hand-set",
//    "draws": [[{"param": "macro2", "at": [0.58, 1]}],
//              [{"param": "tail.ampHold", "times": [1, 1.2]}, {"param": "voice.length", "by": [0, 0.084]}],
//              [{"param": "eq*.gain", "by": [-3, 3]}]]}
//
// A draw is one random number and moves each of its parameters. The list of numbers of a parameter is its quantile
// function at evenly spaced probabilities, straight lines in between: two numbers are a uniform range, more of them
// any distribution. "at" gives values, "by" offsets and "times" factors on the start preset. "eq*.<field>" stands
// for every equaliser that is on, each with a draw of its own (a gain of 0 stays), without the parameters the table
// names and those a knob drives. A parameter that a knob drives is moved by its knob.
//
// The same style, seed and table give the same bytes on every platform: the generator is integer, values are drawn
// as whole display steps, and no render decides. Not for the audio thread.

#include "engine/BundledPresets.h"
#include "engine/Preset.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace km::engine {

inline constexpr const char* kRollTableFormat = "kicksmachine.roll_table";

/// The tables inside the binary, sorted by id; the id is the style.
std::span<const BundledPreset> bundledRollTables() noexcept;

struct RollResult {
    bool ok = false;
    std::string error; ///< why there is no roll
    Preset preset;
};

class Roller {
public:
    /// One parameter of a draw: its quantile function in whole display steps.
    struct Move {
        std::size_t param = 0; ///< dense registry index
        std::vector<std::int64_t> steps;
    };
    struct Draw {
        std::uint64_t stream = 0; ///< of the style and the first parameter: other draws do not move it
        std::vector<Move> moves;
    };
    struct Style {
        std::string id;
        std::string startId;
        std::string source; ///< "hand-set" or "fitted", as the table says
        Preset start;
        std::vector<Draw> draws;
    };

    Roller(std::span<const BundledPreset> tables, std::span<const BundledPreset> presets);

    /// The styles that can be rolled, sorted by id.
    [[nodiscard]] std::span<const Style> styles() const noexcept { return styles_; }
    /// One line for each table that was left out.
    [[nodiscard]] std::span<const std::string> errors() const noexcept { return errors_; }
    /// Refused for a style without a table. Thread safe.
    [[nodiscard]] RollResult roll(std::string_view style, std::uint64_t seed) const;

private:
    std::vector<Style> styles_;
    std::vector<std::string> errors_;
};

} // namespace km::engine
