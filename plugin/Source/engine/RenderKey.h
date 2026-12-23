#pragma once
// Render cache key (BRIEF 9b): 64-bit xxHash3 of a canonical snapshot plus the full key stored next
// to the entry so a hash collision can never play a stale render.
//
// Canonical words, in order: DSP version, parameter schema version, note, sample rate (mHz),
// quality, velocity bucket (only when velocity affects timbre, else -1), tempo (mBPM, only when
// something is tempo-synced, else -1, quantised by bpmKeyWord exactly as the voice quantises it),
// the drawn-curve hash, parameter count, then every `keyed` parameter as an integer count of display
// steps, sorted by stable ID. Playback-only parameters (master gain, velocity gain depth, declick)
// and the macro knobs (their mapped parameters are already in the snapshot) are left out. Pass the
// effective values (after macros). makeRenderKey is real-time safe (no allocation) but walks every
// parameter (a few microseconds): call it at note-on or when parameters change, not per block.

#include "dsp/NonlinearStage.h"
#include "dsp/Realtime.h"
#include "engine/ParamValues.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#ifndef KM_DSP_VERSION
#error "KM_DSP_VERSION is not defined: link km::options, which passes set(KM_DSP_VERSION N) of the root CMakeLists.txt (docs/DSP_VERSION.md)"
#endif

namespace km::engine {

/// The DSP version of this build (P1-ENG-011, docs/DSP_VERSION.md): bumped in the root CMakeLists.txt
/// whenever output changes for identical parameters. Word 0 of every render key, so a cache entry of
/// another DSP never matches; also recorded in tests/golden/dsp_version.json. No fallback: a build
/// without the definition stops at the #error above instead of keying renders under a stale version.
inline constexpr std::int64_t kDspVersion = KM_DSP_VERSION;

struct RenderContext {
    int note = 41;
    int velocity = 127;
    double sampleRate = 48000.0;
    dsp::RenderQuality quality = dsp::RenderQuality::Live; ///< hashed as a fixed code (qualityKeyWord)
    double bpm = 150.0;
    std::uint64_t curvesHash = 0; ///< hashCurves() of the preset's drawn shaper curves (0: none)
};

struct RenderKey {
    static constexpr std::size_t kHeaderWords = 9;

    std::uint64_t hash = 0;
    std::uint32_t words = 0;
    std::array<std::int64_t, kMaxParams + kHeaderWords> data{};

    friend bool operator==(const RenderKey& a, const RenderKey& b) noexcept {
        if (a.hash != b.hash || a.words != b.words) return false;
        for (std::uint32_t i = 0; i < a.words; ++i)
            if (a.data[i] != b.data[i]) return false;
        return true;
    }
};

/// Sample rate resolution of the render cache key: 1/1000 Hz. The reference renderer prepares at
/// exactly quantiseSampleRate() and the key hashes exactly sampleRateKeyWord(), so two rates that
/// share a key always render bit-identically (D-069, as quantiseBpm and bpmKeyWord do for the tempo).
inline constexpr double kSampleRateResolution = 1000.0;

/// Integer key word for a sample rate (mHz). Finite rates only: the renderer refuses the others.
inline std::int64_t sampleRateKeyWord(double sampleRate) noexcept KM_REALTIME {
    return std::llround(sampleRate * kSampleRateResolution);
}

/// The rate rendered for that word; a whole number of Hz comes back as the same double. Finite rates only.
inline double quantiseSampleRate(double sampleRate) noexcept KM_REALTIME {
    return static_cast<double>(sampleRateKeyWord(sampleRate)) / kSampleRateResolution;
}

/// The key word for a render quality: fixed codes, independent of the enum's numeric values
/// (Eco 0, Live 1, LiveHq 2, Reference 3).
constexpr std::int64_t qualityKeyWord(dsp::RenderQuality q) noexcept {
    switch (q) {
    case dsp::RenderQuality::Eco: return 0;
    case dsp::RenderQuality::Live: return 1;
    case dsp::RenderQuality::LiveHq: return 2;
    case dsp::RenderQuality::Reference: return 3;
    }
    return -2; // out-of-range value: never equal to a valid quality's word
}

/// The key of this build: makeRenderKey(effective, ctx, out, kDspVersion).
void makeRenderKey(const ParamValues& effective, const RenderContext& ctx, RenderKey& out) noexcept KM_REALTIME;

/// The key under an explicit DSP version (word 0); every other word is the same as above. For tests
/// and tools that reason about keys of another version; the audio path uses the overload above.
void makeRenderKey(const ParamValues& effective, const RenderContext& ctx, RenderKey& out,
                   std::int64_t dspVersion) noexcept KM_REALTIME;

} // namespace km::engine
