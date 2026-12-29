#include "engine/Preset.h"

#include "engine/Json.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <cctype>
#include <span>
#include <fstream>
#include <iterator>
#include <limits>
#include <system_error>

namespace km::engine {

namespace {

using json::Value;

// A canonical preset is some tens of KB (checked in test_break_it); 1 MiB leaves a wide margin and
// bounds the parse time of junk input (D-237).
constexpr std::size_t kMaxPresetBytes = 1u << 20;
constexpr std::size_t kMaxTextLength = 1024;
constexpr std::size_t kMaxOpaqueRun = 200;

bool isAlpha(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }
bool isAlnum(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; }

std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

/// Why a text field looks like a path, file name or embedded blob; empty when it is clean.
std::string pathLikeReason(std::string_view s) {
    if (s.size() > kMaxTextLength) return "is longer than 1024 characters";
    if (s.find('\\') != std::string_view::npos) return "contains a backslash (path)";
    if (!s.empty() && (s.front() == '/' || s.front() == '~')) return "starts like a path";
    if (s.find("://") != std::string_view::npos) return "contains a URL";
    for (std::size_t i = 0; i + 1 < s.size(); ++i) {
        if (isAlpha(s[i]) && (i == 0 || !isAlnum(s[i - 1])) && s[i + 1] == ':' &&
            (i + 2 >= s.size() || s[i + 2] == '/' || s[i + 2] == '\\'))
            return "contains a drive letter";
        if (s[i + 1] == '/' && (isAlpha(s[i]) || (i + 2 < s.size() && isAlpha(s[i + 2]))))
            return "contains a folder separator";
    }
    const auto l = lower(s);
    for (const char* ext : {".wav", ".aiff", ".aif", ".flac", ".mp3", ".ogg"}) {
        const std::string_view e(ext);
        for (auto pos = l.find(e); pos != std::string::npos; pos = l.find(e, pos + 1)) {
            const auto end = pos + e.size();
            if (end >= l.size() || !isAlnum(l[end])) return "names an audio file";
        }
    }
    std::size_t run = 0;
    for (char c : s) {
        run = std::isspace(static_cast<unsigned char>(c)) ? 0 : run + 1;
        if (run > kMaxOpaqueRun) return "contains a long opaque blob";
    }
    return {};
}

const char* kTopLevel[] = {"format", "schema_version", "metadata", "macros", "params", "curves"};
const char* kCurveGroups[] = {"shpA", "shpB", "shpC", "shpD"};
const char* kMetaFields[] = {"name", "style", "family", "verified", "author", "description", "tags", "home_note"};

template <std::size_t N>
bool known(const char* const (&list)[N], const std::string& key) {
    return std::find_if(std::begin(list), std::end(list), [&](const char* k) { return key == k; }) != std::end(list);
}

void readMetadata(const Value& meta, PresetMetadata& out, std::vector<std::string>& warnings) {
    auto str = [&](const char* field, std::string& target) {
        const auto* v = meta.get(field);
        if (!v) return;
        if (v->isString()) target = v->asString();
        else warnings.push_back(std::string("metadata.") + field + " is not a string; ignored");
    };
    str("name", out.name);
    str("style", out.style);
    str("family", out.family);
    str("author", out.author);
    str("description", out.description);
    if (const auto* v = meta.get("verified")) {
        if (v->isBool()) out.verified = v->asBool();
        else warnings.push_back("metadata.verified is not a boolean; false used");
    }
    if (const auto* v = meta.get("tags")) {
        if (!v->isArray()) {
            warnings.push_back("metadata.tags is not an array; ignored");
        } else {
            for (std::size_t i = 0; i < v->size(); ++i) {
                if (v->at(i).isString()) out.tags.push_back(v->at(i).asString());
                else warnings.push_back("metadata.tags holds a non-string; skipped");
            }
        }
    }
    if (const auto* v = meta.get("home_note")) {
        const double note = v->isNumber() ? v->asNumber() : 0.5;
        if (note != std::floor(note)) {
            warnings.push_back("metadata.home_note is not a whole number; ignored");
        } else {
            out.homeNote = static_cast<int>(std::clamp(note, 0.0, 127.0));
            if (*out.homeNote != note) warnings.push_back("metadata.home_note out of range; clamped");
        }
    }
    for (std::size_t i = 0; i < meta.size(); ++i)
        if (!known(kMetaFields, meta.keyAt(i))) warnings.push_back("unknown metadata field '" + meta.keyAt(i) + "' ignored");
}

/// double to float without the undefined behaviour of an out-of-range conversion (1e300 in a file).
float toFloatSaturating(double d) noexcept {
    constexpr double kMax = static_cast<double>(std::numeric_limits<float>::max());
    return static_cast<float>(std::clamp(d, -kMax, kMax));
}

void readParam(const ParamSpec& spec, std::size_t index, const Value& v, ParamValues& values,
               std::vector<std::string>& warnings) {
    auto setChecked = [&](float x) {
        const float s = sanitise(spec, x);
        if (x < spec.min || x > spec.max) warnings.push_back("parameter '" + spec.key + "' out of range; clamped");
        values.setAt(index, s);
    };
    switch (spec.type) {
    case ParamType::Float:
    case ParamType::Int:
        if (v.isNumber()) return setChecked(toFloatSaturating(v.asNumber()));
        break;
    case ParamType::Bool:
        if (v.isBool()) return values.setAt(index, v.asBool() ? 1.0f : 0.0f);
        if (v.isNumber()) return setChecked(toFloatSaturating(v.asNumber()));
        break;
    case ParamType::Choice:
        if (v.isString()) {
            const auto it = std::find(spec.choices.begin(), spec.choices.end(), v.asString());
            if (it != spec.choices.end()) return values.setAt(index, static_cast<float>(it - spec.choices.begin()));
            warnings.push_back("parameter '" + spec.key + "' has unknown choice '" + v.asString() + "'; default used");
            return;
        }
        if (v.isNumber()) return setChecked(toFloatSaturating(v.asNumber()));
        break;
    }
    warnings.push_back("parameter '" + spec.key + "' has the wrong type; default used");
}

void readMacros(const Value& arr, MacroSet& out, std::vector<std::string>& warnings) {
    const auto& reg = ParamRegistry::instance();
    out = MacroSet{};
    for (std::size_t m = 0; m < arr.size(); ++m) {
        const Value& e = arr.at(m);
        if (out.count >= kMaxMacros) {
            warnings.push_back("more than 8 macros; extra ones ignored");
            break;
        }
        if (!e.isObject()) {
            // The position is the number of the knob: without a place holder every later macro moves one down.
            warnings.push_back("macro entry " + std::to_string(m + 1) + " is not an object; its knob does nothing");
            out.add(Macro{});
            continue;
        }
        Macro macro;
        if (const auto* n = e.get("name"); n && n->isString()) macro.setName(n->asString());
        else warnings.push_back("macro " + std::to_string(m + 1) + " has no name");
        if (const auto* targets = e.get("targets"); targets && targets->isArray()) {
            for (std::size_t t = 0; t < targets->size(); ++t) {
                const Value& tv = targets->at(t);
                const Value* p = tv.isObject() ? tv.get("param") : nullptr;
                const ParamSpec* spec = nullptr;
                if (p && p->isString()) spec = reg.find(p->asString());
                else if (p && p->isNumber()) {
                    // Only a whole number inside the ID range is an ID: the cast of anything else is
                    // undefined (1e300) or silently another parameter (4294972948, 5652.9).
                    const double d = p->asNumber();
                    if (d >= 0.0 && d <= static_cast<double>(kMaxParamId) && d == std::floor(d))
                        spec = reg.find(static_cast<ParamId>(d));
                }
                if (!spec || !spec->automatable || isMacroParam(spec->id)) {
                    warnings.push_back("macro '" + std::string(macro.name()) + "' target " + std::to_string(t + 1) +
                                       " is not an automatable parameter; skipped");
                    continue;
                }
                auto num = [&](const char* k, float def, const char* defName) {
                    const Value* x = tv.get(k);
                    if (x && !x->isNumber())
                        warnings.push_back("macros[" + std::to_string(m) + "].targets[" + std::to_string(t) + "]." + k +
                                           " is not a number; " + defName + " used");
                    return x && x->isNumber() ? toFloatSaturating(x->asNumber()) : def;
                };
                MacroTarget target{spec->id, num("from", spec->min, "the lowest value of the parameter"),
                                   num("to", spec->max, "the highest value of the parameter"), num("curve", 0.0f, "0"), MacroMode::Set};
                MacroTarget clamped{target.param, std::clamp(target.from, spec->min, spec->max),
                                          std::clamp(target.to, spec->min, spec->max),
                                          std::clamp(target.curve, -1.0f, 1.0f), MacroMode::Set};
                if (const auto* mode = tv.get("mode"); mode != nullptr) {
                    if (mode->isString() && mode->asString() == "add") clamped.mode = MacroMode::Add;
                    else if (!mode->isString() || mode->asString() != "set")
                        warnings.push_back("macros[" + std::to_string(m) + "].targets[" + std::to_string(t) +
                                           "].mode is not \"set\" or \"add\"; \"set\" used");
                }
                if (clamped.from != target.from || clamped.to != target.to || clamped.curve != target.curve)
                    warnings.push_back("macro '" + std::string(macro.name()) + "' target '" + spec->key +
                                       "' clamped to the parameter range");
                if (!macro.addTarget(clamped)) {
                    warnings.push_back("macro '" + std::string(macro.name()) + "' has more than 8 targets");
                    break;
                }
            }
            if (macro.targetCount == 0)
                warnings.push_back("macro " + std::to_string(m + 1) + " '" + std::string(macro.name()) + "' has no targets");
        } else {
            warnings.push_back("macro '" + std::string(macro.name()) + "' has no targets array");
        }
        out.add(macro);
    }
}

void readCurves(const Value& curves, CurveSet& out, std::vector<std::string>& warnings) {
    for (std::size_t i = 0; i < curves.size(); ++i) {
        const auto& key = curves.keyAt(i);
        std::size_t group = pid::kNumShaperGroups;
        for (std::size_t g = 0; g < pid::kNumShaperGroups; ++g)
            if (key == kCurveGroups[g]) group = g;
        if (group == pid::kNumShaperGroups) {
            warnings.push_back("unknown curve group '" + key + "' ignored");
            continue;
        }
        const auto& arr = curves.valueAt(i);
        std::array<CurvePoint, kMaxCurvePoints> pts{};
        bool ok = arr.isArray() && arr.size() >= kMinCurvePoints && arr.size() <= kMaxCurvePoints;
        for (std::size_t p = 0; ok && p < arr.size(); ++p) {
            const auto& e = arr.at(p);
            ok = e.isArray() && e.size() == 3 && e.at(0).isNumber() && e.at(1).isNumber() && e.at(2).isNumber();
            if (ok)
                pts[p] = {toFloatSaturating(e.at(0).asNumber()), toFloatSaturating(e.at(1).asNumber()),
                          toFloatSaturating(e.at(2).asNumber())};
        }
        if (!ok || !out.set(group, std::span<const CurvePoint>(pts.data(), arr.size())))
            warnings.push_back("curve '" + key +
                               "' is invalid (2 to 64 [x, y, tension] points, x in [-1, 1] non-decreasing, "
                               "|y| <= 4, tension in [-1, 1]); dropped");
    }
}

Value writeParamValue(const ParamSpec& spec, float v) {
    switch (spec.type) {
    case ParamType::Bool: return Value(v >= 0.5f);
    case ParamType::Choice: {
        const auto i = static_cast<std::size_t>(std::clamp(static_cast<int>(v), 0, static_cast<int>(spec.choices.size()) - 1));
        return Value(spec.choices[i]);
    }
    case ParamType::Int: return Value(static_cast<int>(v));
    case ParamType::Float: break;
    }
    return Value::fromFloat(v);
}

bool hasAdding(const MacroSet& set) {
    for (std::size_t m = 0; m < set.count && m < kMaxMacros; ++m)
        for (std::size_t t = 0; t < set.macros[m].targetCount && t < kMaxMacroTargets; ++t)
            if (set.macros[m].targets[t].mode == MacroMode::Add) return true;
    return false;
}

} // namespace

bool validatePresetText(const Preset& preset, std::string& error) {
    auto check = [&](const std::string& field, std::string_view text) {
        const auto why = pathLikeReason(text);
        if (why.empty()) return true;
        error = field + " " + why + "; presets hold parameters only, never paths, file names or audio";
        return false;
    };
    const auto& m = preset.meta;
    if (!check("metadata.name", m.name) || !check("metadata.style", m.style) || !check("metadata.family", m.family) ||
        !check("metadata.author", m.author) || !check("metadata.description", m.description))
        return false;
    for (const auto& t : m.tags)
        if (!check("metadata.tags", t)) return false;
    for (std::size_t i = 0; i < preset.macros.count; ++i)
        if (!check("macro name", preset.macros.macros[i].name())) return false;
    return true;
}

PresetResult loadPreset(std::string_view jsonText, Preset& out) {
    PresetResult r;
    if (jsonText.size() > kMaxPresetBytes) {
        r.error = "preset larger than 1 MB";
        return r;
    }
    Value root;
    const auto parsed = json::parse(jsonText, root);
    if (!parsed.ok) {
        r.error = "invalid JSON at byte " + std::to_string(parsed.offset) + ": " + parsed.error;
        return r;
    }
    r = presetFromJson(root, out);
    if (r.ok) warnOfDuplicates(parsed, r.warnings);
    return r;
}

void warnOfDuplicates(const json::ParseResult& parsed, std::vector<std::string>& warnings) {
    for (const auto& path : parsed.duplicateKeys) warnings.push_back("duplicate key '" + path + "'; the last one counts");
    if (parsed.moreDuplicateKeys) warnings.push_back("more duplicate keys than are listed here");
}

PresetResult presetFromJson(const json::Value& root, Preset& out) {
    PresetResult r;
    if (!root.isObject()) {
        r.error = "a preset must be a JSON object";
        return r;
    }
    auto& w = r.warnings;

    const auto* f = root.get("format");
    if (f != nullptr) {
        if (f->isString() && f->asString() != kPresetFormatAdding && f->asString().starts_with(std::string(kPresetFormat) + ".")) {
            r.error = "this preset was made by a newer version of KicksMachine";
            return r;
        }
        if (!f->isString() || (f->asString() != kPresetFormat && f->asString() != kPresetFormatAdding)) {
            r.error = std::string("not a KicksMachine preset (format must be \"") + kPresetFormat + "\")";
            return r;
        }
    } else {
        w.push_back("missing \"format\"; assuming a KicksMachine preset");
    }
    if (const auto* v = root.get("schema_version"); v && v->isNumber()) {
        if (!(v->asNumber() >= 1.0) || v->asNumber() != std::floor(v->asNumber()))
            w.push_back("preset schema_version " + json::formatNumber(v->asNumber()) + " is not a version number; assuming 1");
        else if (v->asNumber() > kParamSchemaVersion)
            w.push_back("preset schema_version " + json::formatNumber(v->asNumber()) +
                        " is newer than this build; unknown parameters are ignored");
    } else {
        w.push_back("missing or invalid schema_version; assuming 1");
    }
    for (std::size_t i = 0; i < root.size(); ++i)
        if (!known(kTopLevel, root.keyAt(i))) w.push_back("unknown field '" + root.keyAt(i) + "' ignored");

    Preset tmp; // defaults
    if (const auto* meta = root.get("metadata")) {
        if (meta->isObject()) readMetadata(*meta, tmp.meta, w);
        else w.push_back("metadata is not an object; ignored");
    }
    if (!tmp.meta.style.empty() && !findStyle(tmp.meta.style))
        w.push_back("unknown style '" + tmp.meta.style + "'");

    if (const auto* params = root.get("params")) {
        if (!params->isObject()) {
            r.error = "\"params\" must be an object";
            return r;
        }
        const auto& reg = ParamRegistry::instance();
        for (std::size_t i = 0; i < params->size(); ++i) {
            const auto& key = params->keyAt(i);
            const auto idx = reg.indexOf(std::string_view(key));
            if (!idx) {
                w.push_back("unknown parameter '" + key + "' ignored");
                continue;
            }
            readParam(reg[*idx], *idx, params->valueAt(i), tmp.values, w);
        }
    } else {
        w.push_back("missing \"params\"; every parameter takes its default");
    }

    if (const auto* macros = root.get("macros")) {
        if (macros->isArray()) readMacros(*macros, tmp.macros, w);
        else {
            w.push_back("\"macros\" is not an array; style template used");
            tmp.macros = styleMacros(tmp.meta.style);
        }
    } else {
        tmp.macros = styleMacros(tmp.meta.style);
    }
    if (f != nullptr && f->asString() == kPresetFormat && hasAdding(tmp.macros))
        w.push_back(std::string("a macro target with \"mode\": \"add\" belongs in a preset of the format \"") + kPresetFormatAdding + "\"");

    if (const auto* curves = root.get("curves")) {
        if (curves->isObject()) readCurves(*curves, tmp.curves, w);
        else w.push_back("\"curves\" is not an object; ignored");
    }

    std::string privacy;
    if (!validatePresetText(tmp, privacy)) {
        r.error = privacy;
        r.warnings.clear();
        return r;
    }
    out = std::move(tmp);
    r.ok = true;
    return r;
}

std::string savePreset(const Preset& preset) { return json::write(presetToJson(preset)); }

json::Value presetToJson(const Preset& preset) {
    const auto& reg = ParamRegistry::instance();
    Value root = Value::object();
    root.set("format", hasAdding(preset.macros) ? kPresetFormatAdding : kPresetFormat);
    root.set("schema_version", static_cast<int>(kParamSchemaVersion));

    Value meta = Value::object();
    meta.set("name", preset.meta.name);
    meta.set("style", preset.meta.style);
    meta.set("family", preset.meta.family);
    meta.set("verified", preset.meta.verified);
    meta.set("author", preset.meta.author);
    meta.set("description", preset.meta.description);
    Value tags = Value::array();
    for (const auto& t : preset.meta.tags) tags.push(t);
    meta.set("tags", std::move(tags));
    if (preset.meta.homeNote) meta.set("home_note", *preset.meta.homeNote);
    root.set("metadata", std::move(meta));

    Value macros = Value::array();
    for (std::size_t m = 0; m < preset.macros.count && m < kMaxMacros; ++m) {
        const Macro& macro = preset.macros.macros[m];
        Value e = Value::object();
        e.set("name", std::string(macro.name()));
        Value targets = Value::array();
        for (std::size_t t = 0; t < macro.targetCount && t < kMaxMacroTargets; ++t) {
            const MacroTarget& tg = macro.targets[t];
            const auto* spec = reg.find(tg.param);
            if (!spec) continue;
            Value tv = Value::object();
            tv.set("param", spec->key);
            tv.set("from", Value::fromFloat(tg.from));
            tv.set("to", Value::fromFloat(tg.to));
            tv.set("curve", Value::fromFloat(tg.curve));
            if (tg.mode == MacroMode::Add) tv.set("mode", "add");
            targets.push(std::move(tv));
        }
        e.set("targets", std::move(targets));
        macros.push(std::move(e));
    }
    root.set("macros", std::move(macros));

    Value params = Value::object();
    for (std::size_t i = 0; i < reg.size(); ++i) params.set(reg[i].key, writeParamValue(reg[i], preset.values.at(i)));
    root.set("params", std::move(params));

    if (!preset.curves.empty()) {
        Value curves = Value::object();
        for (std::size_t g = 0; g < pid::kNumShaperGroups; ++g) {
            if (preset.curves.count[g] == 0) continue;
            Value pts = Value::array();
            for (const auto& p : preset.curves.curve(g)) {
                Value e = Value::array();
                e.push(Value::fromFloat(p.x));
                e.push(Value::fromFloat(p.y));
                e.push(Value::fromFloat(p.tension));
                pts.push(std::move(e));
            }
            curves.set(kCurveGroups[g], std::move(pts));
        }
        root.set("curves", std::move(curves));
    }
    return root;
}

PresetResult loadPresetFile(const std::filesystem::path& path, Preset& out) {
    PresetResult r;
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec || size > kMaxPresetBytes) {
        r.error = ec ? "cannot read preset file" : "preset larger than 1 MB";
        return r;
    }
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        r.error = "cannot open preset file";
        return r;
    }
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return loadPreset(text, out);
}

bool savePresetFile(const std::filesystem::path& path, const Preset& preset, std::string* error) {
    std::string privacy;
    if (!validatePresetText(preset, privacy)) {
        if (error) *error = privacy;
        return false;
    }
    const auto text = savePreset(preset);
    auto tmp = path;
    tmp += ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f || !f.write(text.data(), static_cast<std::streamsize>(text.size()))) {
            if (error) *error = "cannot write preset file";
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        if (error) *error = "cannot replace preset file";
        return false;
    }
    return true;
}

} // namespace km::engine
