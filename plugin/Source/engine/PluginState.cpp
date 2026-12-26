#include "engine/PluginState.h"

#include "engine/HostParams.h"
#include "engine/Json.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>

namespace km::engine {

namespace {

using json::Value;

StateResult refused(std::string why) {
    StateResult r;
    r.error = std::move(why);
    return r;
}

// ---- Version 1 ----

constexpr std::string_view kV1Magic = "VC2!";
constexpr std::string_view kV1Root = "KicksMachineState";
constexpr std::string_view kV1Entry = "PARAM";
constexpr std::string_view kBlank = " \t\r\n";

/// The text inside JUCE's binary block: magic number, little-endian text length, text, zero byte.
/// Nothing when the block is shorter than it says.
std::optional<std::string_view> v1Text(std::string_view bytes) {
    if (bytes.size() < 9) return std::nullopt;
    std::size_t length = 0;
    for (std::size_t i = 0; i < 4; ++i) length |= std::size_t{static_cast<unsigned char>(bytes[4 + i])} << (8 * i);
    if (length > bytes.size() - 9) return std::nullopt;
    return bytes.substr(8, length);
}

struct Tag {
    enum class Kind { Open, Close, Empty };
    Kind kind = Kind::Open;
    std::string_view name;
    std::vector<std::pair<std::string_view, std::string_view>> attributes;

    [[nodiscard]] std::string_view attribute(std::string_view key) const {
        for (const auto& [k, v] : attributes)
            if (k == key) return v;
        return {};
    }
};

/// Goes through the tags of an XML text one by one, without recursion. As much XML as version 1 needs:
/// text between tags, comments and the declaration are skipped, entities stay as they are.
class TagReader {
public:
    explicit TagReader(std::string_view text) : t_(text) {}

    /// Nothing at the end of the text and at an error.
    std::optional<Tag> next() {
        while (true) {
            pos_ = std::min(t_.find('<', pos_), t_.size());
            if (pos_ == t_.size()) return std::nullopt;
            if (startsWith("<?")) {
                if (!skipPast("?>")) return fail();
            } else if (startsWith("<!--")) {
                if (!skipPast("-->")) return fail();
            } else {
                ++pos_;
                return readTag();
            }
        }
    }
    [[nodiscard]] bool failed() const noexcept { return failed_; }

private:
    std::optional<Tag> fail() {
        failed_ = true;
        pos_ = t_.size();
        return std::nullopt;
    }
    [[nodiscard]] bool startsWith(std::string_view s) const { return t_.substr(pos_, s.size()) == s; }
    bool skipPast(std::string_view end) {
        const auto at = t_.find(end, pos_);
        if (at == std::string_view::npos) return false;
        pos_ = at + end.size();
        return true;
    }
    void skipBlank() { pos_ = std::min(t_.find_first_not_of(kBlank, pos_), t_.size()); }
    std::string_view readName() {
        const auto end = std::min(t_.find_first_of(" \t\r\n=/>\"'<", pos_), t_.size());
        const auto name = t_.substr(pos_, end - pos_);
        pos_ = end;
        return name;
    }

    std::optional<Tag> readTag() {
        Tag tag;
        if (startsWith("/")) {
            ++pos_;
            tag.kind = Tag::Kind::Close;
        }
        tag.name = readName();
        if (tag.name.empty()) return fail();
        while (true) {
            skipBlank();
            if (startsWith(">")) {
                ++pos_;
                return tag;
            }
            if (tag.kind == Tag::Kind::Close) return fail();
            if (startsWith("/>")) {
                pos_ += 2;
                tag.kind = Tag::Kind::Empty;
                return tag;
            }
            const auto key = readName();
            skipBlank();
            if (key.empty() || !startsWith("=")) return fail();
            ++pos_;
            skipBlank();
            if (!startsWith("\"") && !startsWith("'")) return fail();
            const char quote = t_[pos_++];
            const auto end = t_.find(quote, pos_);
            if (end == std::string_view::npos) return fail();
            tag.attributes.emplace_back(key, t_.substr(pos_, end - pos_));
            pos_ = end + 1;
        }
    }

    std::string_view t_;
    std::size_t pos_ = 0;
    bool failed_ = false;
};

std::optional<double> numberIn(std::string_view text) {
    Value v;
    if (!json::parse(text, v).ok || !v.isNumber() || !std::isfinite(v.asNumber())) return std::nullopt;
    return v.asNumber();
}

StateResult loadV1(std::string_view bytes, PluginState& out) {
    const auto text = v1Text(bytes);
    if (!text) return refused("the state is cut off");
    StateResult r;
    r.version = 1;
    PluginState state; // init
    state.loaded = ParamValues{};
    const auto list = hostParams();
    const auto& registry = ParamRegistry::instance();
    std::vector<bool> seen(list.size(), false);

    TagReader reader(*text);
    std::vector<std::string_view> open;
    bool closed = false; // the root element is complete
    while (const auto tag = reader.next()) {
        if (closed) return refused("the state holds more than one document");
        if (tag->kind == Tag::Kind::Close) {
            if (open.empty() || open.back() != tag->name) return refused("the state is damaged");
            open.pop_back();
            closed = open.empty();
            continue;
        }
        if (open.empty()) {
            if (tag->name != kV1Root) return refused("not a KicksMachine state");
            if (const auto version = numberIn(tag->attribute("version")); version && *version > 1.0)
                r.warnings.push_back("a newer version of the old state format; what is known was read");
        } else if (open.size() == 1 && tag->name == kV1Entry) {
            const auto id = tag->attribute("id");
            const auto it = std::find_if(list.begin(), list.end(), [id](const HostParam& p) { return p.id == id; });
            const auto slot = static_cast<std::size_t>(it - list.begin());
            if (it == list.end()) {
                r.warnings.push_back("unknown parameter ignored");
            } else if (!seen[slot]) { // the first entry counts
                seen[slot] = true;
                const ParamSpec& spec = registry[it->index];
                if (const auto value = numberIn(tag->attribute("value")))
                    state.preset.values.setAt(
                        it->index, quantise(spec, static_cast<float>(std::clamp(*value, double{spec.min}, double{spec.max}))));
                else
                    r.warnings.push_back("parameter '" + spec.key + "' has no usable value; default used");
            }
        }
        if (tag->kind == Tag::Kind::Open) open.push_back(tag->name);
        else closed = open.empty();
    }
    if (reader.failed() || !closed) return refused("the state is damaged");
    out = std::move(state);
    r.ok = true;
    return r;
}

// ---- Version 2 ----

/// Keeps what is saved again far below kMaxStateBytes, whatever was read.
constexpr std::size_t kMaxTags = 64;

StateResult loadV2(std::string_view bytes, PluginState& out) {
    Value root;
    const auto parsed = json::parse(bytes, root);
    if (!parsed.ok)
        return refused("invalid JSON at byte " + std::to_string(parsed.offset) + ": " + parsed.error);
    const Value* format = root.get("format");
    if (format == nullptr || !format->isString() || format->asString() != kStateFormat)
        return refused("not a KicksMachine state");
    const Value* version = root.get("state_version");
    if (version == nullptr || !version->isNumber() || !(version->asNumber() >= 2.0) ||
        version->asNumber() > 2147483647.0 || version->asNumber() != std::floor(version->asNumber()))
        return refused("the state has no usable version");
    // Without its values a state would replace the sound by the defaults.
    const Value* preset = root.get("preset");
    if (preset == nullptr || preset->get("format") == nullptr || preset->get("params") == nullptr)
        return refused("the state holds no preset");

    PluginState state;
    PresetResult loaded = presetFromJson(*preset, state.preset);
    if (!loaded.ok) return refused(std::move(loaded.error));
    StateResult r;
    r.version = static_cast<int>(version->asNumber());
    r.warnings = std::move(loaded.warnings);
    warnOfDuplicates(parsed, r.warnings);
    if (state.preset.meta.tags.size() > kMaxTags) {
        state.preset.meta.tags.resize(kMaxTags);
        r.warnings.push_back("more than 64 tags; the rest ignored");
    }
    if (r.version > kStateVersion) r.warnings.push_back("the state is newer than this build; what is known was read");
    const Value* id = root.get("preset_id");
    state.presetId = id != nullptr && id->isString() ? id->asString() : std::string();
    if (!state.presetId.empty() && !isPresetId(state.presetId)) {
        state.presetId.clear();
        r.warnings.push_back("malformed preset_id ignored");
    }
    if (const Value* moved = root.get("moved"); moved != nullptr && moved->isObject()) {
        const auto& registry = ParamRegistry::instance();
        state.loaded = state.preset.values;
        for (std::size_t i = 0; i < moved->size(); ++i) {
            const auto index = registry.indexOf(std::string_view(moved->keyAt(i)));
            const Value& v = moved->valueAt(i);
            if (!index || !registry[*index].automatable || !v.isNumber()) {
                r.warnings.push_back("unusable entry in \"moved\" ignored");
                continue;
            }
            const ParamSpec& spec = registry[*index];
            state.loaded->setAt(
                *index, quantise(spec, static_cast<float>(std::clamp(v.asNumber(), double{spec.min}, double{spec.max}))));
        }
    } else if (moved != nullptr) {
        r.warnings.push_back("\"moved\" is not an object; ignored");
    }
    if (const Value* recent = root.get("recent_notes"); recent != nullptr && recent->isArray()) {
        std::size_t unusable = 0;
        for (std::size_t i = 0; i < recent->size(); ++i) {
            const double note = recent->at(i).isNumber() ? recent->at(i).asNumber() : -1.0;
            const bool whole = note >= 0.0 && note <= 127.0 && note == std::floor(note);
            if (!whole || !state.recent.append(static_cast<std::uint8_t>(note))) ++unusable;
        }
        if (unusable > 0) r.warnings.push_back(std::to_string(unusable) + " entries of \"recent_notes\" ignored");
    } else if (recent != nullptr) {
        r.warnings.push_back("\"recent_notes\" is not an array; ignored");
    }
    out = std::move(state);
    r.ok = true;
    return r;
}

} // namespace

std::string saveState(const PluginState& state) {
    Preset preset = state.preset;
    preset.values.assignQuantised(state.preset.values);
    Value root = Value::object();
    root.set("format", kStateFormat);
    root.set("state_version", kStateVersion);
    root.set("preset_id", state.presetId);
    root.set("preset", presetToJson(preset));
    if (state.loaded) {
        Value moved = Value::object();
        for (const HostParam& p : hostParams()) {
            const ParamSpec& spec = ParamRegistry::instance()[p.index];
            if (const float own = quantise(spec, state.loaded->at(p.index)); own != preset.values.at(p.index))
                moved.set(spec.key, Value::fromFloat(own));
        }
        if (moved.size() > 0) root.set("moved", std::move(moved));
    }
    return json::write(root);
}

StateResult loadState(std::string_view bytes, PluginState& out) {
    if (bytes.empty()) return refused("the state is empty");
    if (bytes.size() > kMaxStateBytes) return refused("the state is larger than 1 MB");
    return bytes.starts_with(kV1Magic) ? loadV1(bytes, out) : loadV2(bytes, out);
}

std::string withRecentNotes(std::string state, const RecentNotes& recent) {
    constexpr std::string_view kEnd = "\n}\n"; // of the canonical text, whose root always has fields
    if (recent.count == 0 || !state.ends_with(kEnd)) return state;
    std::string field = ",\n  \"recent_notes\": [";
    for (std::size_t i = 0; i < recent.count; ++i) {
        if (i > 0) field += ", ";
        field += std::to_string(recent.notes[i]);
    }
    return state.insert(state.size() - kEnd.size(), field + "]");
}

} // namespace km::engine
