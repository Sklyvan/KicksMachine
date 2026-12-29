#pragma once
// Engine preset loader and saver (BRIEF 0.1, 7.7 and 8, feature P3-PRE-001).
//
// A preset is parameters only: metadata, the macro mapping and one value per registry parameter.
// Never audio, never paths or library file names (the loader rejects strings that look like them).
//
// Canonical JSON (byte-identical on load, save, load):
//   {
//     "format": "kicksmachine.preset",
//     "schema_version": 1,
//     "metadata": {"name", "style", "family", "verified", "author", "description", "tags"},
//     "macros": [{"name": "...", "targets": [{"param": "<key>", "from": x, "to": y, "curve": c}]}],
//     "params": {"<key>": value, ...},     // every parameter, in stable ID order
//     "curves": {"shpA": [[x, y, tension], ...]}   // drawn shaper curves; omitted when none
//   }
// Floats are written in their shortest round-trip form, Int as integers, Bool as true/false and
// Choice by name. Loading is tolerant: unknown fields and parameter keys are ignored with a warning,
// missing parameters get their defaults, out-of-range values are clamped, of a key that stands twice the
// last value counts (with a warning), a broken macro entry keeps its knob, a missing "macros" array
// takes the style's starter mapping, and a newer schema_version loads with a warning. Malformed JSON,
// a wrong "format" or path-like strings fail the load and leave the target untouched.
//
// Everything here allocates and may do file I/O: call it off the audio thread and hand the result
// over with PresetHandoff (lock-free triple buffer).

#include "engine/Curves.h"
#include "engine/Json.h"
#include "engine/Macros.h"
#include "engine/ParamValues.h"
#include "engine/TripleBuffer.h"

#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace km::engine {

inline constexpr const char* kPresetFormat = "kicksmachine.preset";
/// Of a preset with a macro target that adds (P5-PAR-006). Builds that do not know them would take the target for
/// one that sets; they load a newer schema_version with a warning, but refuse another name.
inline constexpr const char* kPresetFormatAdding = "kicksmachine.preset.2";

struct PresetMetadata {
    std::string name = "Init";
    std::string style;
    std::string family;
    bool verified = false;
    std::string author;
    std::string description;
    std::vector<std::string> tags;
    /// MIDI note the kick was made on. Display only: what the window shows before a note is played. No render depends on it.
    std::optional<int> homeNote;

    friend bool operator==(const PresetMetadata&, const PresetMetadata&) = default;
};

struct Preset {
    PresetMetadata meta;
    MacroSet macros;
    ParamValues values;
    CurveSet curves; ///< drawn shaper curves (internal, not automatable)
};

struct PresetResult {
    bool ok = false;
    std::string error;                 ///< why the load failed (empty when ok)
    std::vector<std::string> warnings; ///< tolerated problems (unknown fields, clamped values)
};

/// Parses a preset. On failure `out` is unchanged.
PresetResult loadPreset(std::string_view jsonText, Preset& out);
/// Canonical JSON of a preset.
std::string savePreset(const Preset& preset);
/// The same two on a parsed document: the preset inside a plugin state (PluginState.h).
PresetResult presetFromJson(const json::Value& root, Preset& out);
json::Value presetToJson(const Preset& preset);
/// One warning for each key the parser met twice in one object (D-486). For whoever parsed the document.
void warnOfDuplicates(const json::ParseResult& parsed, std::vector<std::string>& warnings);

PresetResult loadPresetFile(const std::filesystem::path& path, Preset& out);
bool savePresetFile(const std::filesystem::path& path, const Preset& preset, std::string* error = nullptr);

/// Privacy rule for every text field: no paths, drive letters, audio file names or long opaque
/// blobs. Returns false and an explanation for the first offending field.
bool validatePresetText(const Preset& preset, std::string& error);

/// The part of a preset the audio thread needs. Trivially copyable.
struct EngineSnapshot {
    ParamValues values;
    MacroSet macros;
    CurveSet curves;
};

/// Lock-free handoff of loaded presets (or any parameter snapshot) to the audio thread.
/// publish(): any non-audio thread (message thread, preset loader, setStateInformation, which some
/// hosts call from their own thread). Publishers are serialised by a mutex that the audio thread
/// never touches, so the triple buffer keeps its single-producer contract (review finding 9).
/// acquire()/current()/hasNew(): the audio thread only, wait-free.
class PresetHandoff {
public:
    void publish(const Preset& p) {
        const std::lock_guard<std::mutex> lock(producer_);
        auto& w = buffer_.writeBuffer();
        w.values = p.values;
        w.macros = p.macros;
        w.curves = p.curves;
        buffer_.publish();
    }
    void publish(const EngineSnapshot& s) {
        const std::lock_guard<std::mutex> lock(producer_);
        buffer_.writeBuffer() = s;
        buffer_.publish();
    }
    /// Audio thread: take the newest snapshot if there is one. Real-time safe.
    bool acquire() noexcept KM_REALTIME { return buffer_.acquire(); }
    /// True when a snapshot was published since the last acquire().
    [[nodiscard]] bool hasNew() const noexcept KM_REALTIME { return buffer_.hasNew(); }
    [[nodiscard]] const EngineSnapshot& current() const noexcept KM_REALTIME { return buffer_.readBuffer(); }

private:
    std::mutex producer_; ///< never locked on the audio thread
    TripleBuffer<EngineSnapshot> buffer_;
};

} // namespace km::engine
