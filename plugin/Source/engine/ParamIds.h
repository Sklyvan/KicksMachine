#pragma once
// Stable parameter IDs (BRIEF 8, feature P3-PAR-001). An ID is never renumbered and never reused:
// old sessions and presets keep loading. New parameters take a free slot in their section and a
// `since` schema version above the frozen one (tests/golden/param_schema_v1.json, P3-PAR-002).
//
// Layout (decimal, one section per thousand):
//   1..999        global and voice
//   1000 + 100*L  oscillator and noise layers (L = Layer), slot < 100
//   2000 + 50*G   shaper groups (G = 0..3, keys shpA..shpD), slot < 50
//   3000 + 10*B   EQ bells (B = 0..19, keys eq01..eq20), slot < 10
//   4000 + 50*N   automation lanes (N = 0..7, keys lane1..lane8), slot < 50
//   5000 + 50*F   effects (F = Fx), slot < 50
//   6000          punch retrigger
//   7000 + M      macros (M = 0..7, keys macro1..macro8)
// The string key (for example "tail.ampHoldBeats") is the host-facing ID (JUCE ParameterID) and the
// preset key; the number orders the canonical snapshot and the cache key. Both are frozen.

#include <cstdint>

namespace km::engine {

using ParamId = std::uint32_t;

/// Upper bound of any ID; sizes the ID-to-index table.
inline constexpr ParamId kMaxParamId = 16384;

namespace pid {

// Global and voice.
inline constexpr ParamId kMasterGain = 1;       ///< playback gain, dB (not part of the render key)
inline constexpr ParamId kVelGainDepth = 2;     ///< velocity to playback gain, 0..1
inline constexpr ParamId kVelTimbreDepth = 3;   ///< velocity to timbre (bucketed), 0..1
inline constexpr ParamId kVelBuckets = 4;       ///< timbre buckets, 2..4 (internal)
inline constexpr ParamId kTuneCents = 5;        ///< global fine tune
inline constexpr ParamId kDeclickMs = 6;        ///< retrigger crossfade, 2..5 ms (internal)
inline constexpr ParamId kVoiceLengthSec = 7;   ///< rendered kick length (internal)

enum class Layer : std::uint32_t { Tok = 0, Tick = 1, Punch = 2, Tail = 3, Rumble = 4, Noise = 5 };
inline constexpr std::uint32_t kNumOscLayers = 5; ///< Tok..Rumble; Noise is separate
inline constexpr std::uint32_t kNumLayers = 6;

enum class LayerSlot : std::uint32_t {
    Enabled = 0,
    Level = 1,
    Waveform = 2,
    StartPhase = 3,
    KeyTrack = 4,
    FixedNote = 5,
    Octave = 6,
    Coarse = 7,
    Fine = 8,
    PitchStart = 9,
    PitchTime = 10,
    PitchTension = 11,
    AmpAttack = 12,
    AmpHold = 13,
    AmpHoldBeats = 14,
    LengthMode = 15,
    AmpDecay = 16,
    AmpTension = 17,
    Repitch = 18,
    // Noise layer only.
    NoiseLowCut = 30,
    NoiseHighCut = 31,
    NoiseSeed = 32,
};

constexpr ParamId layer(Layer l, LayerSlot s) noexcept {
    return 1000u + 100u * static_cast<std::uint32_t>(l) + static_cast<std::uint32_t>(s);
}

inline constexpr std::uint32_t kNumShaperGroups = 4;
enum class ShaperSlot : std::uint32_t {
    Enabled = 0,
    Route = 1,
    Position = 2,
    Type = 3,
    Passes = 4,
    Drive = 5,
    Bias = 6,
    Shape = 7,
    OutGain = 8,
    Mix = 9,
};
constexpr ParamId shaper(std::uint32_t group, ShaperSlot s) noexcept {
    return 2000u + 50u * group + static_cast<std::uint32_t>(s);
}

inline constexpr std::uint32_t kNumEqBells = 20;
enum class BellSlot : std::uint32_t { Enabled = 0, Type = 1, Route = 2, Position = 3, Freq = 4, Gain = 5, Q = 6 };
constexpr ParamId bell(std::uint32_t index, BellSlot s) noexcept {
    return 3000u + 10u * index + static_cast<std::uint32_t>(s);
}

inline constexpr std::uint32_t kNumLanes = 8;
inline constexpr std::uint32_t kMaxLanePoints = 5;
enum class LaneSlot : std::uint32_t {
    Enabled = 0,
    Target = 1,
    Depth = 2,
    SyncMode = 3,
    LengthMs = 4,
    LengthBeats = 5,
    PointCount = 6,
    FirstPoint = 10, ///< point k: time 10 + 3k, value 11 + 3k, tension 12 + 3k
};
constexpr ParamId lane(std::uint32_t index, LaneSlot s) noexcept {
    return 4000u + 50u * index + static_cast<std::uint32_t>(s);
}
/// Breakpoint field: 0 time (0..1 of the lane length), 1 value (0..1), 2 tension (-1..1).
constexpr ParamId lanePoint(std::uint32_t index, std::uint32_t point, std::uint32_t field) noexcept {
    return 4000u + 50u * index + 10u + 3u * point + field;
}

enum class Fx : std::uint32_t {
    Flanger = 0,
    RingMod = 1,
    Disperser = 2,
    Phaser = 3,
    Resonator = 4,
    Vocoder = 5,
    Formant = 6,
    ReverbA = 7,
    ReverbB = 8,
    Multiband = 9,
    Transient = 10,
    Widener = 11,
    MonoBelow = 12,
    BusClip = 13,
    Output = 14, ///< DC blocker and loudness normaliser
};
/// Slot meanings are per effect; slot 0 is always Enabled and slot 1 Route where routable.
constexpr ParamId fx(Fx f, std::uint32_t slot) noexcept {
    return 5000u + 50u * static_cast<std::uint32_t>(f) + slot;
}

enum class RetrigSlot : std::uint32_t { Enabled = 0, Count = 1, OffsetBeats = 2, Level = 3, Pitch = 4 };
constexpr ParamId retrig(RetrigSlot s) noexcept { return 6000u + static_cast<std::uint32_t>(s); }

inline constexpr std::uint32_t kNumMacros = 8;
constexpr ParamId macro(std::uint32_t index) noexcept { return 7000u + index; }

// Effect slots used by engine code (the remaining ones are listed in ParamRegistry.cpp).
inline constexpr std::uint32_t kFxEnabled = 0;
inline constexpr std::uint32_t kFxRoute = 1;
inline constexpr std::uint32_t kFxPosition = 20; ///< schema v2: order inside the route's chain
inline constexpr std::uint32_t kBusClipDrive = 2;
inline constexpr std::uint32_t kBusClipCeiling = 3;
inline constexpr std::uint32_t kWidenerWidth = 2;     ///< Fx::Widener
inline constexpr std::uint32_t kWidenerLowBypass = 3; ///< Fx::Widener
inline constexpr std::uint32_t kWidenerFreq = 4;      ///< Fx::Widener, schema v3
inline constexpr std::uint32_t kMonoBelowFreq = 2;    ///< Fx::MonoBelow
inline constexpr std::uint32_t kOutDcHz = 3; ///< Fx::Output: DC blocker cutoff (5 to 10 Hz)

} // namespace pid
} // namespace km::engine
