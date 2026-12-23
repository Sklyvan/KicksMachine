#pragma once
// Host simulator for the engine facade (contracts P5-PLG-001, P5-PAR-001, P5-PLG-002, D-421 to
// D-423): it owns a KickEngine and does what the JUCE glue does around it, and what a bad host does
// to it. It keeps the host parameter array and the tempo, cuts the stream into blocks of any size
// (zero-length blocks included), gives note events their offset inside the block, and delivers
// parameter, tempo, preset and reset changes between blocks. Reused later by P4-CI-001 and
// P4-PRF-001.
//
// The API these tests fix (the implementer writes it; nothing here is optional):
//
//   // engine/HostParams.h
//   namespace km::engine {
//   struct HostParam {
//       std::size_t index;   // registry index of the entry
//       std::string id;      // host ParameterID: the registry key
//       std::string name;    // the registry display name
//       std::string unit;    // unit label ("dB" for Decibels, "Hz" for Hertz; empty for None)
//       int numSteps;        // Int, Bool, Choice: max - min + 1 values; Float: 0
//   };
//   std::span<const HostParam> hostParams();   // automatable entries in ID order; built once
//   float hostToNormalised(const HostParam&, float plain) noexcept;
//   float hostFromNormalised(const HostParam&, float normalised) noexcept; // snapped to the step
//   }
//
//   // engine/KickEngine.h
//   namespace km::engine {
//   struct MidiEvent { std::int32_t offset; std::uint8_t status, data1, data2; }; // one short MIDI message
//   class KickEngine {
//   public:
//       static constexpr std::size_t kMaxNoteOnsPerBlock = 256;
//       KickEngine();
//       bool prepare(double sampleRate, int maxBlock);      // false outside 44.1 to 192 kHz
//       void publish(const EngineSnapshot& snapshot);       // any non-audio thread
//       int latencySamples() const noexcept;
//       // mono: numSamples outputs. hostValues: hostParams().size() plain values in that order.
//       void processBlock(float* mono, std::size_t numSamples, const float* hostValues, double bpm,
//                         const MidiEvent* events, std::size_t numEvents) noexcept KM_REALTIME;
//       void reset() noexcept KM_REALTIME;
//       // Diagnostics, read on the audio thread.
//       bool isIdle() const noexcept;                        // no voice and no limiter work pending
//       const ParamValues& effectiveValues() const noexcept; // after macros, as of the last block
//       std::uint64_t subBlocksRendered() const noexcept;    // the voice's counter
//       std::uint64_t setParamsCalls() const noexcept;       // KickVoice::setParams calls
//       std::uint64_t droppedNoteOns() const noexcept;       // note-ons beyond the per-block cap
//       double maxGainReductionDb() const noexcept;          // of the output limiter
//   };
//   }

#include "AllocCounter.h"
#include "HostSim.h" // km::test::Chunking

#include "dsp/TruePeak.h"
#include "engine/HostParams.h"
#include "engine/KickEngine.h"
#include "engine/KickVoice.h"
#include "engine/ParamRegistry.h"
#include "engine/Preset.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace km::test {

/// A MIDI message at an absolute sample of the stream.
struct Midi {
    std::int64_t at = 0;
    std::uint8_t status = 0x90;
    std::uint8_t data1 = 29;
    std::uint8_t data2 = 127;
};

inline Midi noteOn(std::int64_t at, int note = 29, int velocity = 127, int channel = 0) {
    return Midi{at, static_cast<std::uint8_t>(0x90 | channel), static_cast<std::uint8_t>(note),
                static_cast<std::uint8_t>(velocity)};
}

inline km::engine::MidiEvent midiAt(int offset, std::uint8_t status, std::uint8_t data1, std::uint8_t data2) {
    km::engine::MidiEvent e{};
    e.offset = offset;
    e.status = status;
    e.data1 = data1;
    e.data2 = data2;
    return e;
}

inline km::engine::MidiEvent noteAt(int offset, int note = 29, int velocity = 127, int channel = 0) {
    return midiAt(offset, static_cast<std::uint8_t>(0x90 | channel), static_cast<std::uint8_t>(note),
                  static_cast<std::uint8_t>(velocity));
}

class EngineHost;

/// Something the host does between two blocks: the stream is cut so that a block starts at `at`.
struct Between {
    std::int64_t at = 0;
    std::function<void(EngineHost&)> apply;
};

/// Index of a key in the host parameter list; throws for a key the host does not have.
inline std::size_t hostSlot(std::string_view key) {
    const auto list = km::engine::hostParams();
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].id == key) return i;
    throw std::runtime_error("not a host parameter: " + std::string(key));
}

class EngineHost {
public:
    static constexpr std::size_t kGuard = 32;
    static constexpr float kGuardValue = 12345.0f;

    /// Prepares at once; `prepared` is what prepare() returned. The executor outlives the host object.
    explicit EngineHost(double sampleRate = 48000.0, int maxBlock = 512,
                        km::engine::RenderExecutor* executor = nullptr)
        : EngineHost(Unprepared{}, executor) {
        prepared = engine->prepare(sampleRate, maxBlock);
    }
    struct Unprepared {};
    explicit EngineHost(Unprepared, km::engine::RenderExecutor* executor = nullptr)
        : engine(std::make_unique<km::engine::KickEngine>(executor)) {
        const auto& reg = km::engine::ParamRegistry::instance();
        const auto list = km::engine::hostParams();
        values.assign(std::max<std::size_t>(list.size(), km::engine::kMaxAutomatable), 0.0f);
        for (std::size_t i = 0; i < list.size(); ++i) values[i] = reg[list[i].index].def;
    }

    bool prepare(double sampleRate, int maxBlock) {
        prepared = engine->prepare(sampleRate, maxBlock);
        return prepared;
    }

    /// Sets one host (automatable) parameter, seen by the engine at the next block.
    void set(std::string_view key, float value) { values[hostSlot(key)] = value; }

    /// Changes one value of the preset side (internal parameters) and publishes the snapshot.
    void setInternal(std::string_view key, float value) {
        const auto& reg = km::engine::ParamRegistry::instance();
        const auto i = reg.indexOf(key);
        if (!i) throw std::runtime_error("unknown parameter: " + std::string(key));
        if (reg[*i].automatable) throw std::runtime_error("automatable, use set(): " + std::string(key));
        snapshot.values.setAt(*i, value);
        engine->publish(snapshot);
    }

    /// What a preset load does: the host array gets the preset's base values, the engine the snapshot.
    void load(const km::engine::Preset& p) {
        const auto list = km::engine::hostParams();
        for (std::size_t i = 0; i < list.size(); ++i) values[i] = p.values.at(list[i].index);
        snapshot.values = p.values;
        snapshot.macros = p.macros;
        snapshot.curves = p.curves;
        engine->publish(snapshot);
    }

    /// One host block. Returns its output. Only processBlock runs inside the audio-thread scope.
    /// Throws when a sample was left unwritten or non-finite, or written past the block.
    std::vector<float> block(std::size_t n, const std::vector<km::engine::MidiEvent>& events = {}) {
        buffer_.assign(n + kGuard, kGuardValue);
        std::fill_n(buffer_.begin(), n, std::numeric_limits<float>::quiet_NaN());
        {
            const AudioThreadScope audio;
            engine->processBlock(buffer_.data(), n, values.data(), bpm, events.data(), events.size());
        }
        for (std::size_t i = 0; i < n; ++i)
            if (!std::isfinite(buffer_[i]))
                throw std::runtime_error("sample " + std::to_string(i) + " of a block of " + std::to_string(n) +
                                         " was not written or is not finite");
        for (std::size_t i = n; i < n + kGuard; ++i)
            if (buffer_[i] != kGuardValue)
                throw std::runtime_error("wrote past a block of " + std::to_string(n));
        return std::vector<float>(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(n));
    }

    /// `total` samples of a timeline, cut by `chunking` (0 = as large as possible), with `between`
    /// applied at its samples. Events at or past the end are not delivered.
    std::vector<float> render(std::int64_t total, std::vector<Midi> events = {},
                              const Chunking& chunking = Chunking::of(128), std::vector<Between> between = {}) {
        std::stable_sort(events.begin(), events.end(), [](const Midi& a, const Midi& b) { return a.at < b.at; });
        std::stable_sort(between.begin(), between.end(),
                         [](const Between& a, const Between& b) { return a.at < b.at; });
        std::vector<float> out;
        out.reserve(static_cast<std::size_t>(total));
        std::int64_t pos = 0;
        std::size_t nextEvent = 0, nextChange = 0, pattern = 0;
        std::vector<km::engine::MidiEvent> inBlock;
        while (pos < total) {
            while (nextChange < between.size() && between[nextChange].at <= pos) between[nextChange++].apply(*this);
            std::int64_t n = total - pos;
            if (!chunking.pattern.empty())
                n = std::min<std::int64_t>(n, static_cast<std::int64_t>(chunking.pattern[pattern++ % chunking.pattern.size()]));
            else if (chunking.fixed > 0)
                n = std::min<std::int64_t>(n, static_cast<std::int64_t>(chunking.fixed));
            if (nextChange < between.size()) n = std::min(n, between[nextChange].at - pos);
            inBlock.clear();
            while (nextEvent < events.size() && events[nextEvent].at < pos + n) {
                const Midi& m = events[nextEvent++];
                inBlock.push_back(midiAt(static_cast<int>(m.at - pos), m.status, m.data1, m.data2));
            }
            const auto part = block(static_cast<std::size_t>(n), inBlock);
            out.insert(out.end(), part.begin(), part.end());
            pos += n;
        }
        return out;
    }

    std::unique_ptr<km::engine::KickEngine> engine;
    std::vector<float> values;                 ///< host parameter array, in hostParams() order
    km::engine::EngineSnapshot snapshot{};     ///< what was last published through this host
    double bpm = 150.0;
    bool prepared = false;

private:
    std::vector<float> buffer_;
};

// ---- The oracle: what the contract says the facade is made of (voice at Live, then the limiter) ----

struct Oracle {
    std::vector<float> out;           ///< `total` samples, limiter latency included
    std::vector<float> voice;         ///< the voice stream alone, on the stream's own time axis
    std::int64_t lengthSamples = 0;   ///< the voice's length for the last note
    int latency = 0;                  ///< the limiter's
    double gainReductionDb = 0.0;
};

/// Notes (sorted by time) on a fresh voice and a fresh limiter that starts at the first note. Right
/// for notes that all arrive while the previous kick still sounds (no idle reset in between).
/// It models one limiter shared by all notes, after the playback gain (D-421). Since the limiter split
/// (D-452) the engine limits per note, so this oracle is exact only for a kick that is not limited (and
/// for a lone one at a gain of 1 or more); tests/LimiterSplitStages.h has the oracle for the others.
inline Oracle oracle(const km::engine::ParamValues& effective, const std::vector<Midi>& notes, std::int64_t total,
                     double sampleRate = 48000.0, double bpm = 150.0) {
    Oracle r;
    r.out.assign(static_cast<std::size_t>(total), 0.0f);
    r.voice = r.out;
    km::dsp::TruePeakLimiter limiter;
    limiter.prepare(sampleRate, 512);
    r.latency = limiter.latencySamples();
    if (notes.empty()) return r;
    auto voice = std::make_unique<km::engine::KickVoice>();
    voice->prepare(sampleRate, 512, km::dsp::RenderQuality::Live);
    voice->setParams(effective);
    voice->setTempo(bpm);
    std::int64_t pos = std::min(notes.front().at, total);
    std::size_t next = 0;
    while (pos < total) {
        while (next < notes.size() && notes[next].at <= pos) {
            voice->noteOn(notes[next].data1, notes[next].data2);
            r.lengthSamples = voice->lengthSamples();
            ++next;
        }
        std::int64_t end = next < notes.size() ? std::min(notes[next].at, total) : total;
        const auto n = static_cast<std::size_t>(std::min<std::int64_t>(end - pos, 512));
        voice->process(r.voice.data() + pos, n);
        pos += static_cast<std::int64_t>(n);
    }
    const auto first = static_cast<std::size_t>(std::min(notes.front().at, total));
    std::copy(r.voice.begin() + static_cast<std::ptrdiff_t>(first), r.voice.end(),
              r.out.begin() + static_cast<std::ptrdiff_t>(first));
    for (std::size_t i = first; i < r.out.size(); i += 512)
        limiter.process(r.out.data() + i, std::min<std::size_t>(512, r.out.size() - i));
    r.gainReductionDb = limiter.maxGainReductionDb();
    return r;
}

/// The kick length of one note in samples.
inline std::int64_t kickLength(const km::engine::ParamValues& effective, int note = 29, double sampleRate = 48000.0,
                               double bpm = 150.0) {
    auto voice = std::make_unique<km::engine::KickVoice>();
    voice->prepare(sampleRate, 512, km::dsp::RenderQuality::Live);
    voice->setParams(effective);
    voice->setTempo(bpm);
    voice->noteOn(note, 127);
    return voice->lengthSamples();
}

/// Index of the first sample whose bytes differ, or -1; a size mismatch reports the shorter size.
inline std::int64_t firstMismatch(const std::vector<float>& a, const std::vector<float>& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i)
        if (std::memcmp(&a[i], &b[i], sizeof(float)) != 0) return static_cast<std::int64_t>(i);
    return a.size() == b.size() ? -1 : static_cast<std::int64_t>(n);
}

inline std::vector<float> slice(const std::vector<float>& x, std::int64_t from, std::int64_t count) {
    return std::vector<float>(x.begin() + static_cast<std::ptrdiff_t>(from),
                              x.begin() + static_cast<std::ptrdiff_t>(from + count));
}

inline float largest(const std::vector<float>& x, std::size_t from = 0, std::size_t to = static_cast<std::size_t>(-1)) {
    float p = 0.0f;
    for (std::size_t i = from; i < std::min(to, x.size()); ++i) p = std::max(p, std::abs(x[i]));
    return p;
}

inline bool isSilent(const std::vector<float>& x, std::size_t from = 0) { return largest(x, from) == 0.0f; }

} // namespace km::test
