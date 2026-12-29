// P5-PLG-002: note events, velocity and tempo through the facade (docs/contracts/P5-PLG-002.md,
// D-423). Notes use C4 = 60: F1 = 29, A1 = 33, C2 = 36.

#include "CaseParts.h"
#include "EngineHost.h"
#include "PresetCorpus.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <numbers>
#include <string_view>
#include <vector>

using namespace km::engine;
using namespace km::test;

namespace {

constexpr double kSr = 48000.0;

double noteHz(double note) { return 440.0 * std::pow(2.0, (note - 69.0) / 12.0); }
double cents(double hz, double ref) { return 1200.0 * std::log2(hz / ref); }

struct Pitch {
    double hz = 0.0;
    double presence = 0.0; ///< fundamental amplitude over sqrt(2) x signal RMS; 1 for a pure sine
};

/// The window of `readPitch`, two periods, and its step, in samples.
struct ReadWindow {
    std::size_t len, hop;
    ReadWindow(double sr, double f0) : len(static_cast<std::size_t>(std::llround(2.0 * sr / f0))), hop(std::max<std::size_t>(1, len / 16)) {}
    /// Whether [from, to) holds a window and four steps, the least `readPitch` reads.
    [[nodiscard]] bool fits(std::size_t from, std::size_t to) const { return from + len + 4 * hop <= to; }
};

/// The fundamental near `f0` in x[from, to): the phase slope of the signal demodulated at f0 and
/// averaged over Hann windows of two periods (which null DC, the image and the harmonics, and fit
/// into the shortest kick), fitted with the squared magnitude as weight, so silence does not count.
Pitch readPitch(const std::vector<float>& x, double sr, double f0, std::size_t from, std::size_t to) {
    const ReadWindow shape(sr, f0);
    const std::size_t len = shape.len, hop = shape.hop;
    if (to > x.size() || !shape.fits(from, to)) return {};
    std::vector<double> window(len);
    double windowSum = 0.0;
    for (std::size_t k = 0; k < len; ++k) {
        window[k] = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * (static_cast<double>(k) + 0.5) / static_cast<double>(len));
        windowSum += window[k];
    }
    double sw = 0.0, st = 0.0, sp = 0.0, stt = 0.0, stp = 0.0, energy = 0.0, fundamental = 0.0;
    double previous = 0.0, unwrapped = 0.0;
    bool first = true;
    const double w0 = 2.0 * std::numbers::pi * f0 / sr;
    for (std::size_t at = from; at + len <= to; at += hop) {
        std::complex<double> sum = 0.0;
        double square = 0.0;
        for (std::size_t k = 0; k < len; ++k) {
            const double s = x[at + k];
            const double a = w0 * static_cast<double>(at + k);
            sum += window[k] * s * std::complex<double>(std::cos(a), -std::sin(a));
            square += window[k] * s * s;
        }
        const double amplitude = 2.0 * std::abs(sum) / windowSum;
        const double phase = std::arg(sum);
        if (first) unwrapped = phase;
        else unwrapped += std::remainder(phase - previous, 2.0 * std::numbers::pi);
        previous = phase;
        first = false;
        const double weight = amplitude * amplitude;
        const double t = static_cast<double>(at - from);
        sw += weight;
        st += weight * t;
        sp += weight * unwrapped;
        stt += weight * t * t;
        stp += weight * t * unwrapped;
        energy += 2.0 * square / windowSum;
        fundamental += weight;
    }
    const double det = sw * stt - st * st;
    if (!(det > 0.0) || !(energy > 0.0)) return {};
    const double slope = (sw * stp - st * sp) / det;
    return {f0 + slope * sr / (2.0 * std::numbers::pi), std::sqrt(fundamental / energy)};
}

/// The frequency the tail layer plays for a note: key tracking with its octave, coarse and fine.
double tailHz(const ParamValues& v, int note) {
    using S = pid::LayerSlot;
    auto get = [&](S s) { return static_cast<double>(v.get(pid::layer(pid::Layer::Tail, s))); };
    const double cent = get(S::Fine) + static_cast<double>(v.get(pid::kTuneCents));
    return noteHz(note + 12.0 * get(S::Octave) + get(S::Coarse) + cent / 100.0);
}

bool tailTracksTheKey(const ParamValues& v) {
    return v.getBool(pid::layer(pid::Layer::Tail, pid::LayerSlot::Enabled)) &&
           v.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::KeyTrack)) == 1.0f;
}

/// Where the reading ends, in seconds after the note: 50 ms before the kick's end. A patch with a
/// rumble layer under the tail is read only while the tail holds: once the tail decays, the sum of
/// the two turns from the tail's phase to the rumble's and the fundamental's phase slope is not the
/// note any more (uptempo_01: up to 15 cents on the voice itself, under 0.1 while the tail holds).
double readEndSeconds(const ParamValues& v, std::int64_t len, double sr) {
    using S = pid::LayerSlot;
    double end = static_cast<double>(len) / sr - 0.05;
    if (v.getBool(pid::layer(pid::Layer::Rumble, S::Enabled))) {
        const double hold = 0.001 * (static_cast<double>(v.get(pid::layer(pid::Layer::Tail, S::AmpAttack))) +
                                     static_cast<double>(v.get(pid::layer(pid::Layer::Tail, S::AmpHold))));
        end = std::min(end, hold);
    }
    return end;
}

/// Where the reading starts, in samples after the note, for a kick read up to `to`: 250 ms. Where `readPitch` can read nothing from
/// there it is 150 ms, for every kick that short, which leaves 133 ms to average in a kick of one beat at 180 BPM. A slow slide of
/// a tail can still be under way there; the limit of 5 cents is the same.
std::size_t readStart(double sr, double f0, std::size_t to) {
    const auto late = static_cast<std::size_t>(0.25 * sr);
    return ReadWindow(sr, f0).fits(late, to) ? late : static_cast<std::size_t>(0.15 * sr);
}

/// Renders one note and reads the tail.
Pitch tailPitch(EngineHost& host, const ParamValues& effective, int note, double sr, std::size_t block, double expected) {
    const std::int64_t len = kickLength(effective, note, sr);
    const auto out = host.render(len + 4096, {noteOn(0, note)}, Chunking::of(block));
    const auto latency = static_cast<std::size_t>(host.engine->latencySamples());
    const auto end = static_cast<std::size_t>(readEndSeconds(effective, len, sr) * sr);
    const auto from = latency + readStart(sr, expected, end), to = latency + end;
    return readPitch(out, sr, expected, from, to);
}

/// A long plain sine tail, alone.
void sineTailOnly(EngineHost& h) {
    h.setInternal("punch.enabled", 0.0f);
    h.setInternal("voice.length", 3.0f);
    h.set("tail.ampHold", 2000.0f);
    h.set("tail.ampDecay", 1000.0f);
}

/// Master gain that puts the single default kick at -6 dBFS.
float minus6dbGain() {
    const auto kick = oracle(ParamValues{}, {noteOn(0)}, 48000);
    return std::round(100.0f * 20.0f * std::log10(0.5f / largest(kick.voice))) / 100.0f;
}

double largestStep(const std::vector<float>& x) {
    double m = 0.0;
    for (std::size_t i = 1; i < x.size(); ++i) m = std::max(m, std::abs(static_cast<double>(x[i]) - static_cast<double>(x[i - 1])));
    return m;
}

} // namespace

TEST_CASE("the pitch reader reads the test frequencies and sees an offset", "[p5-plg-002][pitch]") {
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const double f : {43.654, 55.000, 65.406}) {
            INFO(f << " Hz at " << sr);
            std::vector<float> x(static_cast<std::size_t>(sr * 1.5));
            std::vector<float> rich = x;
            for (std::size_t i = 0; i < x.size(); ++i) {
                const double t = static_cast<double>(i) / sr;
                const double a = 2.0 * std::numbers::pi * f * t;
                x[i] = static_cast<float>(0.5 * std::sin(a));
                // A decaying square-like tail with DC, 20 cents sharp.
                const double b = a * std::pow(2.0, 20.0 / 1200.0);
                rich[i] = static_cast<float>(0.05 + std::exp(-3.0 * t) * (std::sin(b) + std::sin(3 * b) / 3 + std::sin(5 * b) / 5));
            }
            const Pitch plain = readPitch(x, sr, f, 0, x.size());
            CHECK(std::abs(cents(plain.hz, f)) < 0.2);
            CHECK(plain.presence > 0.99);
            const Pitch sharp = readPitch(rich, sr, f, 0, rich.size());
            CHECK(std::abs(cents(sharp.hz, f) - 20.0) < 1.0);
            // A wrong octave never passes: below there is nothing to read, above reads the true pitch.
            CHECK(readPitch(x, sr, 0.5 * f, 0, x.size()).presence < 0.05);
            const Pitch above = readPitch(x, sr, 2.0 * f, 0, x.size());
            CHECK((above.presence < 0.2 || std::abs(cents(above.hz, 2.0 * f)) > 100.0));
        }
    }
}

TEST_CASE("the pitch reader reads a kick too short for 250 ms from 150 ms", "[p5-plg-002][pitch]") {
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const double f : {43.654, 55.000, 65.406}) {
            const auto at = [&](double seconds) { return static_cast<std::size_t>(seconds * sr); };
            const std::size_t end = at(0.283); // a kick of one beat at 180 BPM, less the 50 ms
            REQUIRE(readStart(sr, f, end) == at(0.15));
            for (const double planted : {0.0, 4.0, -6.0, 20.0}) {
                INFO(f << " Hz at " << sr << ", " << planted << " cents planted");
                std::vector<float> x(at(0.333));
                for (std::size_t i = 0; i < x.size(); ++i) {
                    const double t = static_cast<double>(i) / sr;
                    const double a = 2.0 * std::numbers::pi * f * std::pow(2.0, planted / 1200.0) * t;
                    x[i] = static_cast<float>(0.05 + std::exp(-3.0 * t) * (std::sin(a) + std::sin(3 * a) / 3 + std::sin(5 * a) / 5));
                }
                const Pitch got = readPitch(x, sr, f, at(0.15), end);
                CHECK(got.presence > 0.2);
                CHECK(std::abs(cents(got.hz, f) - planted) < 1.0);
            }
            // The start moves exactly where there is nothing to read from 250 ms.
            std::vector<float> sine(at(0.5));
            for (std::size_t i = 0; i < sine.size(); ++i) sine[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * f * static_cast<double>(i) / sr));
            for (const double ms : {-20.0, -0.5, 0.5, 1.5, 20.0}) {
                const std::size_t to = at(0.25 + 2.5 / f + 0.001 * ms);
                INFO(f << " Hz at " << sr << ", " << ms << " ms from the edge");
                const bool readable = readPitch(sine, sr, f, at(0.25), to).presence > 0.5;
                CHECK(readable == (ms > 0.0));
                CHECK((readStart(sr, f, to) == at(0.25)) == readable);
            }
        }
    }
}

TEST_CASE("a detuned kick too short for 250 ms is off the note (control)", "[p5-plg-002][pitch]") {
    const CorpusEntry* entry = findEntry("uptempo_09");
    REQUIRE(entry != nullptr);
    for (const float detune : {-20.0f, 20.0f}) {
        Preset p = entry->preset;
        p.values.set(pid::kTuneCents, p.values.get(pid::kTuneCents) + detune);
        ParamValues values;
        applyMacros(p.macros, p.values, values);
        for (const int note : {29, 33, 36}) {
            INFO("note " << note << ", " << detune << " cents");
            EngineHost host(48000.0, 128);
            host.load(p);
            const double right = tailHz(entry->effective, note);
            const Pitch got = tailPitch(host, values, note, 48000.0, 128, right);
            CHECK(got.presence > 0.2);
            CHECK(std::abs(cents(got.hz, right)) > 5.0);
            CHECK(std::signbit(cents(got.hz, right)) == std::signbit(detune));
        }
    }
}

namespace {

/// Readings over the 5 cents that are pinned one by one, with their sign (D-661, D-666). The saw of these kicks slides in pitch while the test reads and
/// turns the phase of the sum; their sub alone has to be on the note. Any other preset, note or rate keeps the plain rule.
struct PinnedTail {
    std::string_view name;
    int note;
    double sr, cents;
};
constexpr std::array<PinnedTail, 27> kPinnedTails{{
    {"uptempo_02", 33, 44100.0, 7.176},
    {"uptempo_02", 33, 48000.0, 7.178},
    {"uptempo_02", 33, 96000.0, 7.105},
    {"uptempo_05", 29, 44100.0, -6.323},
    {"uptempo_05", 29, 48000.0, -6.278},
    {"uptempo_05", 29, 96000.0, -5.992},
    {"uptempo_05", 33, 44100.0, 19.353},
    {"uptempo_05", 33, 48000.0, 19.418},
    {"uptempo_05", 33, 96000.0, 18.804},
    {"uptempo_06", 36, 44100.0, -9.407},
    {"uptempo_06", 36, 48000.0, -9.474},
    {"uptempo_06", 36, 96000.0, -9.493},
    {"uptempo_10", 29, 44100.0, 13.361},
    {"uptempo_10", 29, 48000.0, 13.437},
    {"uptempo_10", 29, 96000.0, 13.358},
    {"uptempo_10", 33, 44100.0, 10.022},
    {"uptempo_10", 33, 48000.0, 10.059},
    {"uptempo_10", 33, 96000.0, 9.97},
    {"uptempo_10", 36, 44100.0, 8.816},
    {"uptempo_10", 36, 48000.0, 8.638},
    {"uptempo_10", 36, 96000.0, 8.955},
    {"uptempo_11", 29, 44100.0, 6.677},
    {"uptempo_11", 29, 48000.0, 6.894},
    {"uptempo_11", 29, 96000.0, 6.668},
    {"uptempo_11", 33, 44100.0, -13.026},
    {"uptempo_11", 33, 48000.0, -12.951},
    {"uptempo_11", 33, 96000.0, -13.28},
}};
constexpr double kPinnedMargin = 1.05;

/// The preset with nothing but its rumble layer.
Preset subAlone(Preset p) {
    for (const auto layer : {pid::Layer::Tok, pid::Layer::Tick, pid::Layer::Punch, pid::Layer::Tail, pid::Layer::Noise})
        p.values.set(pid::layer(layer, pid::LayerSlot::Enabled), 0.0f);
    return p;
}

void checkTailOnNote(const Part& part) {
    std::size_t pinned = 0, listed = 0;
    const std::pair<int, double> notes[] = {{29, 43.654}, {33, 55.000}, {36, 65.406}};
    int presets = 0;
    std::size_t index = 0;
    for (std::size_t p = 0; p <= corpus().size(); ++p) {
        const CorpusEntry* entry = p == 0 ? nullptr : &corpus()[p - 1];
        if (entry && (entry->fixture || !tailTracksTheKey(entry->effective))) continue;
        if (!part.has(index++)) continue; // the default snapshot is entry 0
        presets += entry ? 1 : 0;
        if (entry) listed += static_cast<std::size_t>(std::count_if(kPinnedTails.begin(), kPinnedTails.end(), [&](const PinnedTail& q) { return entry->name == q.name; }));
        const ParamValues effective = entry ? entry->effective : ParamValues{};
        for (const double sr : {44100.0, 48000.0, 96000.0}) {
            for (const std::size_t block : {std::size_t{64}, std::size_t{128}, std::size_t{512}}) {
                for (const auto& [note, hz] : notes) {
                    const double expected = tailHz(effective, note);
                    INFO((entry ? entry->name : "default") << ", note " << note << ", " << sr << " Hz, block " << block);
                    if (!entry) REQUIRE(std::abs(cents(expected, hz)) < 0.05);
                    EngineHost host(sr, static_cast<int>(block));
                    if (entry) host.load(entry->preset);
                    const Pitch got = tailPitch(host, effective, note, sr, block, expected);
                    CHECK(got.presence > 0.2);
                    // Only the three kicks of 180 BPM are that short; every other sound keeps its reading from 250 ms.
                    const auto end = static_cast<std::size_t>(readEndSeconds(effective, kickLength(effective, note, sr), sr) * sr);
                    const bool early = readStart(sr, expected, end) != static_cast<std::size_t>(0.25 * sr);
                    CHECK(early == (entry && (entry->name == "uptempo_09" || entry->name == "uptempo_10" || entry->name == "uptempo_11")));
                    const double off = std::abs(cents(got.hz, expected));
                    const auto pin = std::find_if(kPinnedTails.begin(), kPinnedTails.end(), [&](const PinnedTail& t) {
                        return entry && entry->name == t.name && note == t.note && std::abs(sr - t.sr) < 1.0;
                    });
                    if (pin == kPinnedTails.end()) {
                        CHECK(off < 5.0);
                        continue;
                    }
                    ++pinned;
                    INFO("reads " << cents(got.hz, expected) << ", pinned " << pin->cents);
                    CHECK(cents(got.hz, expected) * pin->cents > 0.0); // off to the same side
                    CHECK(off <= kPinnedMargin * std::abs(pin->cents));
                    CHECK(off > 5.0 / kPinnedMargin); // well inside: take the entry out
                    const Preset sub = subAlone(entry->preset);
                    ParamValues subValues;
                    applyMacros(sub.macros, sub.values, subValues);
                    EngineHost alone(sr, static_cast<int>(block));
                    alone.load(sub);
                    const Pitch low = tailPitch(alone, subValues, note, sr, block, expected);
                    INFO("sub alone " << low.hz << " Hz");
                    CHECK(low.presence > 0.2);
                    CHECK(std::abs(cents(low.hz, expected)) < 5.0);
                }
            }
        }
    }
    CHECK(pinned == 3 * listed); // three block sizes each
    CHECK(presets >= 5);
}

} // namespace

TEST_CASE("the tail sits on the played note, part 1 of 2", "[p5-plg-002][pitch]") { checkTailOnNote(thisPart()); }
TEST_CASE("the tail sits on the played note, part 2 of 2", "[p5-plg-002][pitch]") { checkTailOnNote(thisPart()); }

TEST_CASE("key tracking over the keyboard, and a control that can fail", "[p5-plg-002][pitch]") {
    ParamValues tail;
    tail.set(pid::layer(pid::Layer::Punch, pid::LayerSlot::Enabled), 0.0f);
    tail.set(pid::kVoiceLengthSec, 3.0f);
    tail.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::AmpHold), 2000.0f);
    tail.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::AmpDecay), 1000.0f);

    auto check = [&](int note, double expected, const char* what, float octave, float keyTrack) {
        INFO(what << ", note " << note);
        EngineHost host;
        sineTailOnly(host);
        ParamValues v = tail;
        v.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::Octave), octave);
        v.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::KeyTrack), keyTrack);
        host.setInternal("tail.octave", octave);
        host.setInternal("tail.keyTrack", keyTrack);
        const Pitch got = tailPitch(host, v, note, kSr, 128, expected);
        CHECK(got.presence > 0.5);
        CHECK(std::abs(cents(got.hz, expected)) < 5.0);
    };
    for (int note = 24; note <= 72; ++note) check(note, noteHz(note), "tracked", 0.0f, 1.0f);
    for (const int note : {0, 127})
        if (noteHz(note) < 0.4 * kSr) check(note, noteHz(note), "end of the range", 0.0f, 1.0f);
    for (const int octave : {-1, 1, 2}) check(33, 55.0 * std::pow(2.0, octave), "octave", static_cast<float>(octave), 1.0f);
    // With key tracking off the tail stays on its fixed note (F2): the note reaches the voice.
    for (const int note : {29, 33, 36}) check(note, noteHz(41), "key tracking off", 0.0f, 0.0f);
}

TEST_CASE("a retrigger never clicks", "[p5-plg-002][retrigger]") {
    const float gain = minus6dbGain();
    ParamValues v;
    v.set(pid::kMasterGain, gain);
    const std::int64_t len = kickLength(v);
    const int latency = 75;

    const auto alone = oracle(v, {noteOn(0)}, len + 4096);
    REQUIRE(largest(alone.voice) > 0.45f);
    REQUIRE(largest(alone.voice) < 0.55f);

    // A peak and a zero crossing of the tail near 200 ms, and fixed offsets into a later block.
    constexpr std::int64_t kBase = 20 * 512;
    std::int64_t peakAt = kBase, zeroAt = kBase;
    for (std::int64_t i = kBase; i < kBase + 2000; ++i)
        if (std::abs(alone.voice[static_cast<std::size_t>(i)]) > std::abs(alone.voice[static_cast<std::size_t>(peakAt)])) peakAt = i;
    for (std::int64_t i = kBase + 1; i < kBase + 4000; ++i)
        if ((alone.voice[static_cast<std::size_t>(i - 1)] < 0.0f) != (alone.voice[static_cast<std::size_t>(i)] < 0.0f)) {
            zeroAt = i;
            break;
        }

    for (const float declickMs : {2.0f, 3.0f, 5.0f}) {
        const auto fade = static_cast<std::int64_t>(std::llround(declickMs * 0.001 * kSr));
        for (const std::int64_t t2 : {kBase, kBase + 1, kBase + 31, kBase + 32, kBase + 100, peakAt, zeroAt}) {
            INFO("declick " << declickMs << " ms, second note at " << t2);
            EngineHost host;
            host.set("master.gain", gain);
            host.setInternal("voice.declickMs", declickMs);
            const std::int64_t total = t2 + len + 4096;
            const auto got = host.render(total, {noteOn(0), noteOn(t2, 33)}, Chunking::of(512));
            CHECK(host.engine->maxGainReductionDb() == 0.0); // -6 dBFS: the limiter passes

            const auto fresh = oracle(v, {noteOn(t2, 33)}, total);
            const double own = std::max(largestStep(alone.out), largestStep(fresh.out));
            CHECK(largestStep(got) <= own + 0.1);

            // The old kick is gone declickMs after the second note: from there on the output is that
            // of the second note alone, and just before it is not.
            std::int64_t last = -1;
            for (std::int64_t i = t2 + latency; i < total; ++i)
                if (got[static_cast<std::size_t>(i)] != fresh.out[static_cast<std::size_t>(i)]) last = i;
            CHECK(last >= t2 + latency + fade - 2);
            CHECK(last <= t2 + latency + fade);
        }
    }
}

TEST_CASE("notes stacked inside one fade", "[p5-plg-002][retrigger]") {
    const float gain = minus6dbGain();
    ParamValues v;
    v.set(pid::kMasterGain, gain);
    const std::int64_t len = kickLength(v);
    const std::int64_t total = 9600 + len + 4096;
    auto run = [&](const std::vector<Midi>& notes) {
        EngineHost host;
        host.set("master.gain", gain);
        return host.render(total, notes, Chunking::of(512));
    };
    const auto alone = oracle(v, {noteOn(0)}, total);

    const auto three = run({noteOn(0), noteOn(9600, 33), noteOn(9630, 36), noteOn(9660, 31)});
    CHECK(largestStep(three) <= largestStep(alone.out) + 0.12); // D-235

    // Two note-ons on one sample equal the second alone, idle or in the middle of a kick.
    CHECK(firstMismatch(run({noteOn(77, 36), noteOn(77, 31)}), run({noteOn(77, 31)})) == -1);
    CHECK(firstMismatch(run({noteOn(0), noteOn(9600, 36), noteOn(9600, 31)}), run({noteOn(0), noteOn(9600, 31)})) == -1);
}

TEST_CASE("velocity scales the level and nothing else", "[p5-plg-002][velocity]") {
    const std::int64_t len = kickLength(ParamValues{});
    for (const float depth : {0.0f, 0.5f, 1.0f}) {
        auto run = [&](int velocity) {
            EngineHost host;
            host.set("master.gain", -12.0f);
            host.set("vel.gainDepth", depth);
            const auto out = host.render(len, {noteOn(0, 29, velocity)}, Chunking::of(256));
            CHECK(host.engine->maxGainReductionDb() == 0.0);
            return out;
        };
        const auto full = run(127);
        const double peak = largest(full);
        REQUIRE(peak > 0.05);
        for (const int velocity : {1, 32, 64, 100, 127}) {
            INFO("velocity " << velocity << ", gain depth " << depth);
            const auto got = run(velocity);
            const double g = std::pow(velocity / 127.0, 2.0 * static_cast<double>(depth));
            double worst = 0.0;
            for (std::size_t i = 0; i < got.size(); ++i)
                worst = std::max(worst, std::abs(static_cast<double>(got[i]) - g * static_cast<double>(full[i])));
            CHECK(worst <= 1e-6 * g * peak);
        }
    }
}

TEST_CASE("velocities in one bucket share a timbre", "[p5-plg-002][velocity]") {
    const std::int64_t len = kickLength(ParamValues{});
    auto timbre = [&](int velocity) {
        EngineHost host;
        host.set("master.gain", -12.0f);
        host.set("vel.timbreDepth", 0.5f);
        host.setInternal("vel.buckets", 4.0f);
        auto out = host.render(len, {noteOn(0, 29, velocity)}, Chunking::of(256));
        CHECK(host.engine->maxGainReductionDb() == 0.0);
        const double g = std::pow(velocity / 127.0, 2.0); // gain depth 1 by default
        for (auto& s : out) s = static_cast<float>(static_cast<double>(s) / g);
        return out;
    };
    auto distance = [](const std::vector<float>& a, const std::vector<float>& b) {
        double worst = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i) worst = std::max(worst, std::abs(static_cast<double>(a[i]) - static_cast<double>(b[i])));
        return worst / static_cast<double>(largest(a));
    };
    // Four buckets: 1..32, 33..64, 65..96, 97..127.
    CHECK(distance(timbre(40), timbre(60)) < 2e-6);
    CHECK(distance(timbre(33), timbre(64)) < 2e-6);
    CHECK(distance(timbre(32), timbre(33)) > 1e-3);
    CHECK(distance(timbre(40), timbre(100)) > 1e-3);
}

TEST_CASE("note-off and every other message change nothing", "[p5-plg-002][midi]") {
    const std::int64_t total = kickLength(ParamValues{}) + 4096;
    auto run = [&](std::vector<Midi> extra) {
        extra.push_back(noteOn(10));
        EngineHost host;
        const auto out = host.render(total, extra, Chunking::of(64));
        CHECK(host.engine->droppedNoteOns() == 0);
        return out;
    };
    const auto want = run({});
    REQUIRE(largest(want) > 0.1f);

    CHECK(firstMismatch(run({{58, 0x80, 29, 0}}), want) == -1);   // note-off 1 ms later
    CHECK(firstMismatch(run({{58, 0x80, 29, 127}}), want) == -1); // with a release velocity
    CHECK(firstMismatch(run({{58, 0x90, 29, 0}}), want) == -1);   // velocity 0
    CHECK(firstMismatch(run({{58, 0x90, 41, 0}, {0, 0x90, 41, 0}}), want) == -1);
    std::vector<Midi> everyBlock;
    for (std::int64_t at = 0; at < total; at += 64) {
        everyBlock.push_back({at, 0x80, 29, 0});
        everyBlock.push_back({at + 63, 0x80, 29, 0});
    }
    CHECK(firstMismatch(run(everyBlock), want) == -1);
    const std::vector<Midi> others{
        {500, 0xB0, 120, 0}, {600, 0xB0, 123, 0}, {700, 0xB0, 1, 127}, {800, 0xE0, 0, 127},
        {900, 0xA0, 29, 100}, {1000, 0xD0, 100, 0}, {1100, 0xC0, 5, 0}, {1200, 0xF8, 0, 0},
        {1300, 0xFE, 0, 0},  {1400, 0xFF, 0, 0},   {1500, 0x00, 29, 127}, {1600, 0x45, 29, 127}};
    CHECK(firstMismatch(run(others), want) == -1);
}

TEST_CASE("messages that are not note-ons do not use up the note-on cap", "[p5-plg-002][midi]") {
    EngineHost ref;
    const auto want = ref.render(2048, {noteOn(400)}, Chunking::of(512));
    EngineHost host;
    std::vector<MidiEvent> flood;
    for (int i = 0; i < 1000; ++i) flood.push_back(midiAt(i % 400, 0xB0, 7, 100));
    for (int i = 0; i < 300; ++i) flood.push_back(midiAt(i, 0x90, 40, 0)); // velocity 0
    flood.push_back(noteAt(400));
    auto got = host.block(512, flood);
    const auto rest = host.render(1536, {}, Chunking::of(512));
    got.insert(got.end(), rest.begin(), rest.end());
    CHECK(firstMismatch(got, want) == -1);
    CHECK(host.engine->droppedNoteOns() == 0);
}

TEST_CASE("the next kick follows the host tempo, the sounding one does not", "[p5-plg-002][tempo]") {
    const auto* beats = findEntry("layer_tail_sine_beats");
    REQUIRE(beats != nullptr);
    const ParamValues v = beats->effective;
    const double holdBeats = v.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::AmpHoldBeats));
    REQUIRE(holdBeats == 2.0);
    const std::int64_t len150 = kickLength(v, 29, kSr, 150.0);
    const std::int64_t len90 = kickLength(v, 29, kSr, 90.0);
    REQUIRE(len90 > len150);
    const std::int64_t second = len150 + 9000;
    const std::int64_t total = second + len90 + 4096;
    const std::vector<Midi> notes{noteOn(0), noteOn(second)};

    auto run = [&](double bpm, std::vector<Between> between) {
        EngineHost host;
        host.load(beats->preset);
        host.bpm = bpm;
        return host.render(total, notes, Chunking::of(128), std::move(between));
    };
    const auto constant = run(150.0, {});
    const auto changed = run(150.0, {{2048, [](EngineHost& h) { h.bpm = 90.0; }}});
    CHECK(firstMismatch(slice(changed, 0, second), slice(constant, 0, second)) == -1);

    const auto fresh90 = oracle(v, {noteOn(0)}, len90 + 4096, kSr, 90.0);
    CHECK(firstMismatch(slice(changed, second, len90 + 4096), fresh90.out) == -1);

    // The second kick holds for its beats at 90 BPM: its end moves against the first kick's by
    // exactly the two beats' difference, beats x (60 / 90 - 60 / 150).
    auto lastSounding = [](const std::vector<float>& x) {
        std::int64_t i = static_cast<std::int64_t>(x.size()) - 1;
        while (i >= 0 && x[static_cast<std::size_t>(i)] == 0.0f) --i;
        return i;
    };
    const std::int64_t first = lastSounding(slice(changed, 0, second));
    const std::int64_t after = lastSounding(slice(changed, second, total - second));
    const auto want = static_cast<std::int64_t>(std::llround(holdBeats * (60.0 / 90.0 - 60.0 / 150.0) * kSr));
    CHECK(std::abs((after - first) - want) <= 1);
}

TEST_CASE("tempo values a host can send", "[p5-plg-002][tempo]") {
    constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
    constexpr double kInf = std::numeric_limits<double>::infinity();
    const auto* beats = findEntry("layer_tail_sine_beats");
    REQUIRE(beats != nullptr);
    const std::int64_t total = kickLength(beats->effective, 29, kSr, 20.0) + 4096;
    auto at = [&](double bpm) {
        EngineHost host;
        host.load(beats->preset);
        host.bpm = bpm;
        return host.render(total, {noteOn(0)}, Chunking::of(512));
    };
    for (const double bpm : {kNan, 0.0, -5.0, 1e9, kInf, -kInf}) {
        INFO("bpm " << bpm);
        CHECK(largest(at(bpm)) > 0.1f);
    }
    CHECK(firstMismatch(at(0.0), at(20.0)) == -1);
    CHECK(firstMismatch(at(-5.0), at(20.0)) == -1);
    CHECK(firstMismatch(at(1e9), at(999.0)) == -1);
    CHECK(firstMismatch(at(kNan), at(120.0)) == -1); // 120 before any tempo
    CHECK(firstMismatch(at(150.0004), at(150.0)) == -1);
    CHECK(firstMismatch(at(90.0), at(150.0)) != -1);

    SECTION("NaN keeps the last tempo") {
        EngineHost host;
        host.load(beats->preset);
        host.bpm = 90.0;
        host.render(1024, {}, Chunking::of(512)); // a tempo with no note is remembered too
        host.bpm = kNan;
        CHECK(firstMismatch(host.render(total, {noteOn(0)}, Chunking::of(512)), at(90.0)) == -1);
        host.render(200000, {}, Chunking::of(4096));
        CHECK(firstMismatch(host.render(total, {noteOn(0)}, Chunking::of(512)), at(90.0)) == -1);
    }
    SECTION("a preset with nothing in beats ignores the tempo") {
        auto plain = [](double bpm) {
            EngineHost host;
            host.bpm = bpm;
            return host.render(48000, {noteOn(0)}, Chunking::of(512));
        };
        CHECK(firstMismatch(plain(60.0), plain(999.0)) == -1);
    }
}

TEST_CASE("event offsets outside the block and out of order", "[p5-plg-002][midi]") {
    constexpr int kBlock = 512;
    auto run = [&](const std::vector<MidiEvent>& events) {
        EngineHost host;
        auto out = host.block(kBlock, events);
        const auto rest = host.render(8 * kBlock, {}, Chunking::of(kBlock));
        out.insert(out.end(), rest.begin(), rest.end());
        return out;
    };
    const auto at0 = run({noteAt(0)});
    const auto atLast = run({noteAt(kBlock - 1)});
    REQUIRE(largest(at0) > 0.1f);
    CHECK(firstMismatch(run({noteAt(-1)}), at0) == -1);
    CHECK(firstMismatch(run({noteAt(std::numeric_limits<std::int32_t>::min())}), at0) == -1);
    CHECK(firstMismatch(run({noteAt(kBlock)}), atLast) == -1);
    CHECK(firstMismatch(run({noteAt(kBlock + 1000)}), atLast) == -1);
    CHECK(firstMismatch(run({noteAt(std::numeric_limits<std::int32_t>::max())}), atLast) == -1);
    CHECK(firstMismatch(run({noteAt(300, 36), noteAt(10, 31), noteAt(150, 33)}),
                        run({noteAt(10, 31), noteAt(150, 33), noteAt(300, 36)})) == -1);
}

TEST_CASE("notes on all channels and malformed notes", "[p5-plg-002][midi]") {
    auto run = [&](const std::vector<MidiEvent>& events) {
        EngineHost host;
        auto out = host.block(512, events);
        const auto rest = host.render(20000, {}, Chunking::of(512));
        out.insert(out.end(), rest.begin(), rest.end());
        CHECK(host.engine->droppedNoteOns() == 0);
        return out;
    };
    std::vector<MidiEvent> channels, one;
    for (int c = 0; c < 16; ++c) {
        channels.push_back(noteAt(c * 30, 29 + c, 100, c));
        one.push_back(noteAt(c * 30, 29 + c, 100, 0));
    }
    CHECK(firstMismatch(run(channels), run(one)) == -1);
    std::vector<MidiEvent> together;
    for (int c = 0; c < 16; ++c) together.push_back(noteAt(64, 29 + c, 100, c));
    CHECK(firstMismatch(run(together), run({noteAt(64, 44, 100)})) == -1);

    const auto want = run({noteAt(20)});
    CHECK(firstMismatch(run({noteAt(20), midiAt(100, 0x90, 128, 100), midiAt(101, 0x90, 255, 100),
                             midiAt(102, 0x90, 29, 128), midiAt(103, 0x90, 29, 255)}),
                        want) == -1);
}

TEST_CASE("three hundred note-ons in one block", "[p5-plg-002][midi][realtime]") {
    static_assert(KickEngine::kMaxNoteOnsPerBlock == 256);
    std::vector<MidiEvent> all, first;
    for (int i = 0; i < 300; ++i) all.push_back(noteAt(i, 24 + i % 37));
    first.assign(all.begin(), all.begin() + 256);
    EngineHost ref, host;
    const long allocs = audioThreadAllocations();
    const long frees = audioThreadDeallocations();
    const auto want = ref.block(512, first);
    const auto got = host.block(512, all);
    CHECK(firstMismatch(got, want) == -1);
    CHECK(ref.engine->droppedNoteOns() == 0);
    CHECK(host.engine->droppedNoteOns() == 44);
    CHECK(largest(got) < 1.0f);
    // The cap is per block, the counter keeps counting.
    host.block(512, all);
    CHECK(host.engine->droppedNoteOns() == 88);
    CHECK(largest(host.render(20000, {}, Chunking::of(512))) < 1.0f);
    if (!allocCounterActive()) SKIP("allocation counter compiled out (sanitizer build)");
    CHECK(audioThreadAllocations() - allocs == 0);
    CHECK(audioThreadDeallocations() - frees == 0);
}

TEST_CASE("a note in an empty block starts on the next sample", "[p5-plg-002][engine]") {
    EngineHost direct;
    const auto want = direct.block(512, {noteAt(0)});
    REQUIRE(largest(want) > 0.1f);

    EngineHost host;
    CHECK(host.block(0, {noteAt(0)}).empty());
    CHECK(firstMismatch(host.block(512), want) == -1);
}

TEST_CASE("split cases: the parts in km_facade_tests cover every preset once", "[parts]") {
    std::size_t tracking = 1; // the default snapshot
    for (const CorpusEntry& e : corpus()) tracking += !e.fixture && tailTracksTheKey(e.effective) ? 1 : 0;
    const std::string tail = "the tail sits on the played note", onset = "the onset is at note-on plus the reported latency";
    const auto cases = registeredCases();
    const std::vector<std::string> none;
    CHECK(partProblems(cases, tail, tracking) == none);
    for (const PinnedTail& q : kPinnedTails) {
        const CorpusEntry* e = findEntry(q.name);
        INFO(q.name);
        CHECK((e != nullptr && !e->fixture && tailTracksTheKey(e->effective))); // else no part reads it
    }
    CHECK(partProblems(cases, onset, corpus().size()) == none);
    CHECK(unguardedGroups(cases, {tail, onset}) == none);
}
