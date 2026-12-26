#pragma once
// Parameter registry (BRIEF 8, feature P3-PAR-001): every parameter of the layer graph with a
// stable ID, string key, range, default, display resolution, unit and flags.
//
// - Automatable parameters (exposed to the host) are capped at kMaxAutomatable = 256.
// - Internal parameters (chain topology, lane breakpoints, seeds, counts) are stored and saved
//   like any other parameter but are never exposed to host automation.
// - The registry is built once, on first use. Call ParamRegistry::instance() off the audio thread
//   (prepare, constructor) before any audio-thread access; after that it is immutable and every
//   accessor is lock-free and allocation-free.
// - Dense indices (0..size-1, sorted by ID) are a runtime detail: never persist them.

#include "dsp/Realtime.h"
#include "engine/ParamIds.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace km::engine {

/// Parameter schema version. Bump when parameters are appended; never when reordering (which is
/// forbidden). Recorded in presets and in the frozen snapshot (P3-PAR-002).
/// v1: initial freeze (D-063). v2: chain position for every routable effect (D-061 update).
inline constexpr std::uint16_t kParamSchemaVersion = 3;
inline constexpr std::size_t kMaxParams = 1024;
inline constexpr std::size_t kMaxAutomatable = 256;

enum class ParamType : std::uint8_t { Float = 0, Int = 1, Bool = 2, Choice = 3 };
enum class ParamUnit : std::uint8_t {
    None = 0,
    Decibels,
    Hertz,
    Milliseconds,
    Seconds,
    Semitones,
    Cents,
    Beats,
    Ratio,
    Note, ///< MIDI note number
};
/// Host normalisation: Log maps the 0..1 knob range exponentially (frequencies, times).
enum class ParamScale : std::uint8_t { Linear = 0, Log = 1 };

struct ParamSpec {
    ParamId id = 0;
    std::string key;   ///< stable string ID, e.g. "tail.ampHoldBeats"
    std::string name;  ///< display name (may change; not frozen)
    std::string group; ///< UI / documentation grouping, e.g. "tail", "eq07", "fx.flanger"
    ParamType type = ParamType::Float;
    ParamUnit unit = ParamUnit::None;
    ParamScale scale = ParamScale::Linear;
    float min = 0.0f;
    float max = 1.0f;
    float def = 0.0f;
    float step = 0.001f; ///< display resolution; values are quantised to it (render and cache key)
    bool automatable = false;
    bool keyed = true;           ///< part of the render cache key (false: playback-only or macro)
    std::uint16_t since = 1;     ///< schema version that added it
    std::vector<std::string> choices; ///< Choice only: index = value
    double invStep = 0.0; ///< round(1 / step) for steps below 1, else 0; set by the registry (finalise)
};

class ParamRegistry {
public:
    /// The process-wide registry. First call builds it (allocates): do it off the audio thread.
    static const ParamRegistry& instance();

    [[nodiscard]] std::size_t size() const noexcept { return specs_.size(); }
    [[nodiscard]] const ParamSpec& operator[](std::size_t index) const noexcept { return specs_[index]; }
    [[nodiscard]] std::span<const ParamSpec> all() const noexcept { return specs_; }

    /// Dense index for an ID or key; nullopt when unknown.
    [[nodiscard]] std::optional<std::size_t> indexOf(ParamId id) const noexcept KM_REALTIME;
    [[nodiscard]] std::optional<std::size_t> indexOf(std::string_view key) const noexcept;
    [[nodiscard]] const ParamSpec* find(ParamId id) const noexcept KM_REALTIME;
    [[nodiscard]] const ParamSpec* find(std::string_view key) const noexcept;

    /// Automatable parameters in ID order (the host parameter list).
    [[nodiscard]] std::span<const std::size_t> automatable() const noexcept { return automatable_; }
    /// Internal (non-automatable) parameters in ID order.
    [[nodiscard]] std::span<const std::size_t> internal() const noexcept { return internal_; }

    /// Builds a registry from an explicit list (tests of the schema rules). Throws nothing; the
    /// list is sorted by ID.
    static ParamRegistry fromSpecs(std::vector<ParamSpec> specs);

private:
    ParamRegistry() = default;
    void finalise();

    std::vector<ParamSpec> specs_;
    std::vector<std::size_t> automatable_;
    std::vector<std::size_t> internal_;
    std::vector<std::pair<std::string_view, std::size_t>> byKey_; // sorted by key
    std::array<std::uint16_t, kMaxParamId> byId_{};               // 0xFFFF = unknown
};

/// Clamp to the range and round Int, Bool and Choice values to whole numbers.
float sanitise(const ParamSpec& spec, float value) noexcept KM_REALTIME;
/// sanitise() then round to the display resolution (Float). This is the value the engine renders.
float quantise(const ParamSpec& spec, float value) noexcept KM_REALTIME;
/// Quantised value as an integer count of display steps from 0 (canonical cache-key word).
std::int64_t quantisedSteps(const ParamSpec& spec, float value) noexcept KM_REALTIME;
/// Host mapping: plain value to 0..1 and back (Log scale maps exponentially).
float toNormalised(const ParamSpec& spec, float value) noexcept;
float fromNormalised(const ParamSpec& spec, float normalised) noexcept;

/// Machine-readable schema (id, key, type, scale, range, flags, since) as canonical JSON. Used for
/// the frozen snapshots (tests/golden/param_schema_v<N>.json) and by the preset fitter.
std::string schemaSnapshotJson(const ParamRegistry& registry);

/// Attribute pin (id, key, scale, since, step) of every parameter with since <= maxSince. Written
/// once per frozen version as tests/golden/param_schema_v<N>_attrs.json (D-063 update).
std::string schemaAttributesJson(const ParamRegistry& registry, std::uint16_t maxSince);

/// Compatibility of `current` against a frozen snapshot (as produced by schemaSnapshotJson):
/// - `current` has no duplicate ID or key;
/// - every frozen parameter still exists with the same ID, key, type, automatable flag and since,
///   the same scale (when the snapshot records it), and, when automatable, the exact range and step;
/// - a Choice keeps its choices as a prefix;
/// - every parameter not in the snapshot has `since` above the snapshot's schema version (and not
///   above kParamSchemaVersion) and does not reuse a frozen key.
/// Returns the list of violations (empty when compatible).
std::vector<std::string> checkSchemaCompatible(std::string_view frozenSnapshotJson, const ParamRegistry& current);

/// Checks an attribute pin (schemaAttributesJson): scale and since of every pinned parameter, and
/// the step of the automatable ones. Returns the violations.
std::vector<std::string> checkFrozenAttributes(std::string_view attributesJson, const ParamRegistry& current);

} // namespace km::engine
