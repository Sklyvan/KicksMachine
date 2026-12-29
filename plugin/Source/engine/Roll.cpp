#include "engine/Roll.h"

#include "engine/Json.h"
#include "engine/Macros.h"
#include "engine/ParamRegistry.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <set>
#include <utility>

namespace km::engine {
namespace {

constexpr std::string_view kStar = "eq*.";
constexpr std::int64_t kMaxSteps = (std::int64_t{1} << 30) - 1; // so that a difference times 32 bits fits 64

std::uint64_t fnv1a(std::string_view text, std::uint64_t h = 14695981039346656037ull) noexcept {
    for (const char c : text) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull;
    return h;
}

/// The finaliser of SplitMix64.
std::uint64_t mix(std::uint64_t z) noexcept {
    z += 0x9e3779b97f4a7c15ull;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

/// The quantile function at u / 2^32, rounded to a whole step.
std::int64_t quantileAt(const std::vector<std::int64_t>& steps, std::uint32_t u) noexcept {
    const std::uint64_t scaled = std::uint64_t{u} * (steps.size() - 1);
    const auto i = static_cast<std::size_t>(scaled >> 32);
    const auto part = static_cast<std::int64_t>(scaled & 0xffffffffull);
    return steps[i] + (((steps[i + 1] - steps[i]) * part + (std::int64_t{1} << 31)) >> 32);
}

float valueOfSteps(const ParamSpec& spec, std::int64_t steps) noexcept {
    const auto n = static_cast<double>(steps);
    return quantise(spec, static_cast<float>(spec.invStep > 0.0 ? n / spec.invStep : n * static_cast<double>(spec.step)));
}

std::set<ParamId> drivenByKnobs(const MacroSet& macros) {
    std::set<ParamId> ids;
    for (std::size_t m = 0; m < macros.count; ++m)
        for (std::size_t t = 0; t < macros.macros[m].targetCount; ++t) ids.insert(macros.macros[m].targets[t].param);
    return ids;
}

struct TableError {
    std::string why;
};

/// Reads one table; throws TableError.
class Reader {
public:
    Reader(const BundledPreset& table, std::span<const BundledPreset> presets) {
        json::Value root;
        const auto parsed = json::parse(table.json, root, {.rejectDuplicateKeys = true});
        if (!parsed.ok) throw TableError{"is not JSON: " + parsed.error};
        if (text(root, "format") != kRollTableFormat) throw TableError{"is not a roll table"};
        const json::Value* version = root.get("version");
        if (!version || !version->isNumber() || version->asNumber() != 1.0) throw TableError{"has an unknown version"};
        style.id = text(root, "style");
        if (style.id != table.id) throw TableError{"names the style '" + style.id + "'"};
        style.source = text(root, "source");
        if (style.source != "hand-set" && style.source != "fitted") throw TableError{"does not say whether it is hand-set or fitted"};
        style.startId = text(root, "start");
        const auto at = std::find_if(presets.begin(), presets.end(), [&](const BundledPreset& p) { return p.id == style.startId; });
        if (at == presets.end()) throw TableError{"starts from '" + style.startId + "', which is no preset"};
        const PresetResult load = loadPreset(at->json, style.start);
        if (!load.ok) throw TableError{"starts from '" + style.startId + "': " + load.error};
        if (style.start.meta.style != style.id) throw TableError{"starts from a preset of the style '" + style.start.meta.style + "'"};
        driven_ = drivenByKnobs(style.start.macros);
        for (std::size_t m = 0; m < style.start.macros.count; ++m) // a curve is computed with expm1, whose last bit is the library's
            for (std::size_t k = 0; k < style.start.macros.macros[m].targetCount; ++k)
                if (style.start.macros.macros[m].targets[k].curve != 0.0f) throw TableError{"starts from a preset with a curved knob"};

        const json::Value* draws = root.get("draws");
        if (!draws || !draws->isArray() || draws->size() == 0) throw TableError{"has no draws"};
        for (std::size_t i = 0; i < draws->size(); ++i) { // the parameters by name first: a star leaves them out
            if (!draws->at(i).isArray() || draws->at(i).size() == 0) throw TableError{"has an empty draw"};
            if (!isStar(draws->at(i))) addDraw(draws->at(i));
        }
        for (std::size_t i = 0; i < draws->size(); ++i)
            if (isStar(draws->at(i))) addStar(draws->at(i));
    }

    Roller::Style style;

private:
    static std::string text(const json::Value& object, std::string_view key) {
        const json::Value* v = object.get(key);
        return v && v->isString() ? v->asString() : std::string();
    }
    static bool isStar(const json::Value& draw) {
        for (std::size_t i = 0; i < draw.size(); ++i)
            if (text(draw.at(i), "param").starts_with(kStar)) return true;
        return false;
    }

    Roller::Move move(const std::string& key, const json::Value& entry) {
        const auto& reg = ParamRegistry::instance();
        const auto index = reg.indexOf(key);
        if (!index) throw TableError{"moves the unknown parameter '" + key + "'"};
        const ParamSpec& spec = reg[*index];
        if (spec.type != ParamType::Float) throw TableError{"moves " + key + ", which is not continuous"};
        if (driven_.count(spec.id) != 0) throw TableError{"moves " + key + ", which a knob drives"};
        if (!used_.insert(*index).second) throw TableError{"moves " + key + " twice"};

        for (std::size_t i = 0; i < entry.size(); ++i) // a misspelt "times" would do nothing
            if (const std::string& k = entry.keyAt(i); k != "param" && k != "at" && k != "by" && k != "times") throw TableError{"gives " + key + " the unknown '" + k + "'"};
        const json::Value* numbers = nullptr;
        std::string kind;
        for (const char* k : {"at", "by", "times"})
            if (const json::Value* v = entry.get(k)) {
                if (numbers) throw TableError{"moves " + key + " in two ways"};
                numbers = v;
                kind = k;
            }
        if (!numbers || !numbers->isArray() || numbers->size() < 2) throw TableError{"gives " + key + " no two numbers"};
        Roller::Move out;
        out.param = *index;
        const auto start = static_cast<double>(style.start.values.at(*index));
        for (std::size_t i = 0; i < numbers->size(); ++i) {
            if (!numbers->at(i).isNumber()) throw TableError{"gives " + key + " something that is no number"};
            const double x = numbers->at(i).asNumber();
            const double value = kind == "at" ? x : kind == "by" ? start + x : start * x;
            // A knob setting such as 0.6 is a little more or less as a float.
            const double slack = 0.5 * static_cast<double>(spec.step);
            if (!(value >= static_cast<double>(spec.min) - slack && value <= static_cast<double>(spec.max) + slack))
                throw TableError{"takes " + key + " out of its range"};
            out.steps.push_back(quantisedSteps(spec, static_cast<float>(value)));
            if (std::abs(out.steps.back()) > kMaxSteps) throw TableError{"gives " + key + " too many steps"};
        }
        return out;
    }

    void push(std::vector<Roller::Move> moves, std::string_view name) {
        style.draws.push_back({fnv1a(name, fnv1a("/", fnv1a(style.id))), std::move(moves)});
    }

    void addDraw(const json::Value& draw) {
        std::vector<Roller::Move> moves;
        for (std::size_t i = 0; i < draw.size(); ++i) moves.push_back(move(text(draw.at(i), "param"), draw.at(i)));
        push(std::move(moves), text(draw.at(0), "param"));
    }

    void addStar(const json::Value& draw) {
        if (draw.size() != 1) throw TableError{"shares a draw with a star"};
        const auto& reg = ParamRegistry::instance();
        const std::string star = text(draw.at(0), "param"), field = star.substr(kStar.size());
        if (!stars_.insert(field).second) throw TableError{"has '" + star + "' twice"};
        bool known = false;
        for (std::uint32_t i = 0; i < pid::kNumEqBells; ++i) {
            const std::string block = std::string(i + 1 < 10 ? "eq0" : "eq") + std::to_string(i + 1) + ".";
            const auto index = reg.indexOf(block + field);
            if (!index) continue;
            known = true;
            const bool on = style.start.values.at(*reg.indexOf(block + "enabled")) != 0.0f;
            const bool flat = field == "gain" && style.start.values.at(*index) == 0.0f;
            if (!on || flat || driven_.count(reg[*index].id) != 0 || used_.count(*index) != 0) continue;
            push({move(block + field, draw.at(0))}, block + field);
        }
        if (!known) throw TableError{"moves the unknown parameter '" + star + "'"};
    }

    std::set<ParamId> driven_;
    std::set<std::size_t> used_;
    std::set<std::string> stars_;
};

} // namespace

Roller::Roller(std::span<const BundledPreset> tables, std::span<const BundledPreset> presets) {
    for (const BundledPreset& table : tables) {
        try {
            if (std::any_of(styles_.begin(), styles_.end(), [&](const Style& s) { return s.id == table.id; })) throw TableError{"is there twice"};
            styles_.push_back(Reader(table, presets).style);
        } catch (const TableError& e) {
            errors_.push_back("roll table '" + std::string(table.id) + "' " + e.why);
        }
    }
    std::sort(styles_.begin(), styles_.end(), [](const Style& a, const Style& b) { return a.id < b.id; });
}

RollResult Roller::roll(std::string_view style, std::uint64_t seed) const {
    RollResult out;
    const auto at = std::find_if(styles_.begin(), styles_.end(), [&](const Style& s) { return s.id == style; });
    if (at == styles_.end()) {
        out.error = "there is no roll table for this style";
        return out;
    }
    const auto& reg = ParamRegistry::instance();
    out.preset = at->start;
    Preset& p = out.preset;
    for (const Draw& draw : at->draws) {
        const auto u = static_cast<std::uint32_t>(mix(seed ^ mix(draw.stream)) >> 32);
        for (const Move& m : draw.moves) p.values.setAt(m.param, valueOfSteps(reg[m.param], quantileAt(m.steps, u)));
    }
    // What the knobs drive, as the bundled presets store it. The curves of today's knobs are straight lines: sums
    // and products only, the same bits everywhere (D-152).
    ParamValues effective;
    applyMacros(p.macros, p.values, effective);
    p.values = effective;

    const std::string name = p.meta.name;
    const StyleInfo* info = findStyle(style);
    p.meta.name = (info ? std::string(info->name) : std::string(style)) + " roll";
    p.meta.verified = false;
    p.meta.description = "Rolled from " + name + ", seed " + std::to_string(seed) + ".";
    p.meta.tags = {std::string(style), "roll"};
    out.ok = true;
    return out;
}

} // namespace km::engine
