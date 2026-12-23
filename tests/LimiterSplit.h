#pragma once
// Shared helpers of the limiter split tests (docs/contracts/limiter-per-note.md, D-452): the states
// under test, the voice's timbre, NaN-safe comparison and the note mixer of the contract.
//
// The mixer is written from the contract's rules 1 and 4 and from D-235, never from KickEngine code:
// a note is a stream that starts at its note-on, enters the mix a fixed number of samples later, and
// takes the declick weights at the entry. There are three players. When none is free the one that is
// quietest when the new note enters is taken.

#include "EngineHost.h"
#include "PresetCorpus.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace km::test::split {

inline constexpr double kSr = 48000.0;
inline constexpr double kBoundDb = -0.1 + 0.001; ///< the ceiling plus the contract's 0.001 dB
inline constexpr std::int64_t kLatency = 75;     ///< at 48 kHz (rule 3)
inline constexpr std::int64_t kEntry = 36;       ///< a note enters the mix this long after its note-on (rule 1)
inline constexpr std::int64_t kSumDelay = kLatency - kEntry; ///< the verification stage's share

/// The presets of acceptance row 3. All of them are limited at the timbre.
inline constexpr std::array<const char*, 4> kRollPresets{"raw_01", "euphoric_01", "zaag_01", "frenchcore_01"};
/// The same and a fixture with a heavily driven chain, also limited.
inline constexpr std::array<const char*, 5> kLimitedPresets{"raw_01", "euphoric_01", "zaag_01", "frenchcore_01",
                                                            "heavy_drive_chain"};

/// A patch as the host would set it. The preset "default" is the default snapshot (not limited).
struct State {
    std::string preset = "default";
    float master = 0.0f;
    float declickMs = 3.0f;
};

inline const km::engine::Preset& presetOf(const std::string& name) {
    static const km::engine::Preset plain{};
    if (name == "default") return plain;
    for (const auto& e : corpus())
        if (e.name == name && e.load.ok) return e.preset;
    throw std::runtime_error("no preset " + name);
}

/// Host values written over the preset, then the macros: what the engine gives the voice.
inline km::engine::ParamValues effectiveOf(const State& s) {
    const auto& p = presetOf(s.preset);
    km::engine::ParamValues base = p.values;
    base.set(km::engine::pid::kMasterGain, s.master);
    base.set(km::engine::pid::kDeclickMs, s.declickMs);
    km::engine::ParamValues effective;
    km::engine::applyMacros(p.macros, base, effective);
    return effective;
}

/// A patch of the same state in a host.
inline void setUp(EngineHost& h, const State& s) {
    h.load(presetOf(s.preset));
    h.set("master.gain", s.master);
    h.setInternal("voice.declickMs", s.declickMs);
}

struct Timbre {
    std::vector<float> samples; ///< KickVoice::processTimbre from the note-on sample
    float gain = 1.0f;          ///< KickVoice::playbackGain of the note
    std::int64_t length = 0;    ///< KickVoice::lengthSamples
};

/// `n` samples of the timbre of one note on a fresh voice.
inline Timbre timbreOf(const km::engine::ParamValues& effective, int note, int velocity, std::int64_t n,
                       double sr = kSr, double bpm = 150.0) {
    auto voice = std::make_unique<km::engine::KickVoice>();
    voice->prepare(sr, 512, km::dsp::RenderQuality::Live);
    voice->setParams(effective);
    voice->setTempo(bpm);
    voice->noteOn(note, velocity);
    Timbre t;
    t.gain = voice->playbackGain();
    t.length = voice->lengthSamples();
    t.samples.assign(static_cast<std::size_t>(n), 0.0f);
    voice->processTimbre(t.samples.data(), t.samples.size());
    return t;
}

/// True when the limiter turns this note's timbre down.
inline bool isLimited(const km::engine::ParamValues& effective, int note = 29, double sr = kSr) {
    const std::int64_t len = kickLength(effective, note, sr);
    auto t = timbreOf(effective, note, 127, len, sr);
    km::dsp::TruePeakLimiter limiter;
    limiter.prepare(sr, 512);
    limiter.process(t.samples.data(), t.samples.size());
    return limiter.maxGainReductionDb() > 0.0;
}

/// The 4x true peak; -150 dB for silence. The meter counts a non-finite sample as 0, so callers check
/// finiteness themselves (EngineHost::block does).
inline double truePeakDb(const float* x, std::size_t n, double sr = kSr) {
    km::dsp::TruePeakMeter meter;
    meter.prepare(sr, 512);
    meter.process(x, n);
    return meter.peakDb();
}
inline double truePeakDb(const std::vector<float>& x, double sr = kSr) { return truePeakDb(x.data(), x.size(), sr); }

/// Same bytes, or both zero (a zero's sign depends on the order of the additions in a mix). A NaN is
/// never the same as anything that is not the very same NaN.
inline bool sameSample(float a, float b) { return std::memcmp(&a, &b, sizeof(float)) == 0 || (a == 0.0f && b == 0.0f); }

struct Difference {
    std::int64_t samples = 0; ///< how many differ by more than the tolerance
    std::int64_t first = -1;  ///< index from the start of the compared range
    double peak = 0.0;        ///< largest finite |a - b|
    bool nonFinite = false;
    [[nodiscard]] double peakDbfs() const { return peak > 0.0 ? 20.0 * std::log10(peak) : -999.0; }
};

/// a[aFrom + i] against b[bFrom + i] for i < count, decided per sample. tolerance 0: the same sample.
inline Difference compare(const std::vector<float>& a, std::int64_t aFrom, const std::vector<float>& b,
                          std::int64_t bFrom, std::int64_t count, double tolerance = 0.0) {
    if (aFrom < 0 || bFrom < 0 || count < 0 || aFrom + count > static_cast<std::int64_t>(a.size()) ||
        bFrom + count > static_cast<std::int64_t>(b.size()))
        throw std::out_of_range("compare: range outside a buffer");
    Difference d;
    for (std::int64_t i = 0; i < count; ++i) {
        const float x = a[static_cast<std::size_t>(aFrom + i)], y = b[static_cast<std::size_t>(bFrom + i)];
        const double e = std::abs(static_cast<double>(x) - static_cast<double>(y));
        const bool ok = tolerance > 0.0 ? e <= tolerance : sameSample(x, y);
        if (!std::isfinite(x) || !std::isfinite(y)) d.nonFinite = true;
        else if (e > d.peak) d.peak = e;
        if (!ok) {
            if (d.first < 0) d.first = i;
            ++d.samples;
        }
    }
    return d;
}

/// The declick fade in samples, as D-235 defines it.
inline std::size_t declickSamples(float declickMs, double sr = kSr) {
    const double s = 0.001 * std::clamp(static_cast<double>(declickMs), 2.0, 5.0);
    return std::max<std::size_t>(1, static_cast<std::size_t>(std::lround(s * sr)));
}

/// One note for the mixer: stream[i] belongs to mix time at + i and is heard from `entry` on.
struct Layered {
    std::int64_t at = 0;    ///< note-on
    std::int64_t entry = 0; ///< at + the smoothing latency
    std::size_t fade = 144; ///< the declick samples in force at this note-on
    std::vector<float> stream;
};

/// Which player is taken when none is free. AtEntry is the contract's rule 4; AtNoteOn is the wrong
/// reading (quietest at the note-on), kept so a test can show that its pattern tells the two apart.
enum class Take { AtEntry, AtNoteOn };

/// The sum of the notes over mix times [0, total). Notes sorted by `at`, no two on one sample.
inline std::vector<float> mixNotes(const std::vector<Layered>& notes, std::int64_t total, Take take = Take::AtEntry) {
    enum class Fade { Steady, In, Out };
    struct Player {
        const Layered* note = nullptr;
        Fade fade = Fade::Steady;
        std::size_t pos = 0, len = 1;
        float start = 1.0f;
    };
    std::array<Player, 3> players{};
    auto weight = [](const Player& p) {
        const float inv = 1.0f / static_cast<float>(p.len + 1);
        if (p.fade == Fade::Steady) return 1.0f;
        if (p.fade == Fade::In) return static_cast<float>(p.pos) * inv;
        return p.pos == 0 ? p.start : p.start * (1.0f - static_cast<float>(p.pos) * inv);
    };
    std::vector<std::array<float, 3>> atNoteOn(notes.size(), {0.0f, 0.0f, 0.0f});
    std::vector<float> out(static_cast<std::size_t>(total), 0.0f);
    const km::dsp::ScopedNoDenormals noDenormals;
    std::size_t nextOn = 0, nextEntry = 0;
    for (std::int64_t m = 0; m < total; ++m) {
        for (auto& p : players)
            if (p.note && m - p.note->at >= static_cast<std::int64_t>(p.note->stream.size())) p.note = nullptr;
        for (; nextOn < notes.size() && notes[nextOn].at <= m; ++nextOn)
            for (std::size_t i = 0; i < players.size(); ++i) atNoteOn[nextOn][i] = players[i].note ? weight(players[i]) : -1.0f;
        for (; nextEntry < notes.size() && notes[nextEntry].entry <= m; ++nextEntry) {
            const Layered& n = notes[nextEntry];
            bool others = false;
            for (auto& p : players) {
                if (!p.note) continue;
                others = true;
                if (p.fade == Fade::Out && p.len == n.fade) continue; // keeps its schedule (D-235)
                p.start = weight(p);
                p.fade = Fade::Out;
                p.pos = 0;
                p.len = n.fade;
            }
            std::size_t best = 0;
            float quietest = 2.0f;
            for (std::size_t i = 0; i < players.size(); ++i) {
                if (!players[i].note) {
                    best = i;
                    break;
                }
                const float w = take == Take::AtEntry ? weight(players[i]) : atNoteOn[nextEntry][i];
                if (w < quietest) {
                    quietest = w;
                    best = i;
                }
            }
            players[best] = Player{&n, others ? Fade::In : Fade::Steady, 0, n.fade, 1.0f};
        }
        float sum = 0.0f;
        for (auto& p : players) {
            if (!p.note) continue;
            float w = 1.0f;
            const float inv = 1.0f / static_cast<float>(p.len + 1);
            if (p.fade == Fade::In) {
                w = static_cast<float>(p.pos + 1) * inv;
                if (++p.pos >= p.len) p.fade = Fade::Steady;
            } else if (p.fade == Fade::Out) {
                w = p.start * (1.0f - static_cast<float>(p.pos + 1) * inv);
                ++p.pos;
            }
            sum += p.note->stream[static_cast<std::size_t>(m - p.note->at)] * w;
            if (p.fade == Fade::Out && p.pos >= p.len) p.note = nullptr;
        }
        out[static_cast<std::size_t>(m)] = sum;
    }
    return out;
}

} // namespace km::test::split
