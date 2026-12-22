#pragma once
// A minimal host for block-size tests (P1-ENG-006, D-261). It drives one KickVoice the way a plugin
// does: setParams and setTempo once before the first note-on, then a timeline of note-ons cut at the
// event samples, each stretch between events processed in chunks of B (the last one shorter), with
// noteOn called between chunks. "Block size B" in the contract means exactly this. B = 0 ("whole")
// is one call per stretch and is the baseline of every comparison.
//
// The timeline length is lastEvent + voice.lengthSamples() + trailing, known right after the last
// note-on and therefore identical for every B. Tests only; the voice must be fresh (just prepared).
// No Catch2 macros between the first noteOn and the end of runTimeline.

#include "engine/KickVoice.h"
#include "engine/ParamValues.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace km::test {

struct HostEvent {
    std::int64_t sample = 0;
    int note = 29;
    int velocity = 127;
};

enum class HostPath {
    Process, ///< KickVoice::process(): playback gain, retrigger crossfade, runaway clamp
    Timbre,  ///< KickVoice::processTimbre(): the cache product
};

/// How the host cuts the stream: a fixed block size (0 = one call per stretch) or a cycled pattern of
/// sizes (zero-length calls allowed, at least one entry must be above zero).
struct Chunking {
    std::size_t fixed = 0;
    std::vector<std::size_t> pattern;

    static Chunking whole() { return {}; }
    static Chunking of(std::size_t b) { return Chunking{b, {}}; }
    static Chunking cycle(std::vector<std::size_t> p) { return Chunking{0, std::move(p)}; }
};

struct HostRun {
    std::vector<float> out;
    std::int64_t firstEvent = 0;
    std::int64_t lastEvent = 0;
    std::int64_t lengthSamples = 0; ///< the voice's length for the last note-on
};

/// `splitAtEvents` false models a host that cannot place an event inside a block: the note-on is
/// issued at the start of the block that contains its sample (the control of the contract).
inline HostRun runTimeline(km::engine::KickVoice& voice, const km::engine::ParamValues& params, double bpm,
                           std::vector<HostEvent> events, const Chunking& chunking, HostPath path = HostPath::Process,
                           bool splitAtEvents = true, std::size_t trailing = 4096) {
    std::stable_sort(events.begin(), events.end(),
                     [](const HostEvent& a, const HostEvent& b) { return a.sample < b.sample; });
    HostRun run;
    voice.setParams(params);
    voice.setTempo(bpm);
    std::size_t patternIndex = 0;
    std::size_t written = 0;

    auto call = [&](std::size_t n) {
        const std::size_t at = run.out.size();
        run.out.resize(at + n, 0.0f);
        float* p = run.out.data() + at;
        if (path == HostPath::Process) voice.process(p, n);
        else voice.processTimbre(p, n);
        written += n;
    };
    // Processes `count` samples as the host would: chunks of B, or the pattern, or one call.
    auto advance = [&](std::size_t count) {
        if (chunking.fixed == 0 && chunking.pattern.empty()) {
            call(count);
            return;
        }
        while (count > 0) {
            std::size_t b = chunking.fixed;
            if (!chunking.pattern.empty()) b = chunking.pattern[patternIndex++ % chunking.pattern.size()];
            const std::size_t n = std::min(b, count);
            call(n); // n may be 0: a zero-length call
            count -= n;
        }
    };

    for (std::size_t i = 0; i < events.size(); ++i) {
        const HostEvent& e = events[i];
        std::int64_t at = e.sample;
        if (!splitAtEvents && chunking.fixed > 0)
            at = e.sample / static_cast<std::int64_t>(chunking.fixed) * static_cast<std::int64_t>(chunking.fixed);
        if (at > static_cast<std::int64_t>(written)) advance(static_cast<std::size_t>(at) - written);
        voice.noteOn(e.note, e.velocity);
        if (i == 0) run.firstEvent = e.sample;
        run.lastEvent = e.sample;
    }
    run.lengthSamples = voice.lengthSamples();
    const std::int64_t total = run.lastEvent + run.lengthSamples + static_cast<std::int64_t>(trailing);
    if (total > static_cast<std::int64_t>(written)) advance(static_cast<std::size_t>(total) - written);
    return run;
}

/// True when the buffer is not silent: a comparison of two silent buffers proves nothing.
inline bool looksLikeAKick(const std::vector<float>& x, float threshold = 1e-3f) {
    for (const float v : x)
        if (v > threshold || v < -threshold) return true;
    return false;
}

} // namespace km::test
