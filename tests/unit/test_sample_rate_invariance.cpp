// The same kick from 44.1 to 192 kHz (P1-ENG-007, D-630 to D-632, contract docs/contracts/P1-ENG-007.md).
//
// These cases hold what is true of the engine today, against its own 48 kHz render, for every bundled
// preset over the notes it is made for: the level of each band from 25 Hz to 4 kHz, the first 60 ms,
// the tail pitch, the onset, where the kick ends and the peak of a stored kick.
// "The live voice" is KickVoice::processTimbre at Live quality, before the playback gain and the engine's
// limiter; Eco and LiveHq are not read. "Stored" is what ReferenceRenderer delivers.
// NOT covered, because it does not hold (D-631): the treble above 4 kHz, the overall level of a stored
// kick above 48 kHz beyond a ratchet, a noise layer on its own, and the spectral distance of the contract.
// A pass here is therefore not the acceptance of P1-ENG-007.
#include "CaseParts.h"
#include "PresetCorpus.h"
#include "TestUtils.h"
#include "engine/KickVoice.h"
#include "engine/ReferenceRenderer.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <memory>
#include <numbers>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

using namespace km;
using namespace km::engine;

namespace {

constexpr double kAnchor = 48000.0;
constexpr std::array<double, 5> kRates{44100.0, 88200.0, 96000.0, 176400.0, 192000.0};
constexpr std::array<double, 8> kEdges{25.0, 60.0, 120.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0};
constexpr std::size_t kBands = kEdges.size() - 1;
constexpr double kAttackSeconds = 0.060;

constexpr double kBandDb = 1.0;             // largest accepted move of a band
// Ratchets: these hold today's difference from growing and do not say that it is small (D-631).
constexpr double kNoiseAttackDb = 2.0;      // first 60 ms with a noise layer: worst today 1.5 dB
constexpr double kAttackSubDb = 2.0;        // first 60 ms under 60 Hz: worst today 1.4 dB (raw_01, 192 kHz)
constexpr double kStoredShapeDb = 2.0;      // balance of a stored kick above 48 kHz: worst today 1.5 dB (raw_01)
constexpr double kStoredOffsetDb = 2.0;     // a stored kick above 48 kHz as a whole
constexpr double kPitchCents = 5.0;         // the acceptance text of P1-ENG-007
constexpr double kOnsetSeconds = 1.0 / kAnchor; // stricter than the 0.05 ms of the contract's timing row
constexpr double kEndSeconds = 0.005;       // the last moment above -60 dB; worst today 2.4 ms
constexpr double kPeakDb = 0.05;            // delivered true peak of a stored kick
/// The one preset over it, by up to 0.071 dB on notes 29 to 36. Accepted by Joan for this kick alone (D-661).
constexpr std::string_view kPeakListed = "uptempo_03";
constexpr double kPeakListedDb = 0.075;

struct Range { int low, high; };
struct Use { std::string_view prefix; Range notes; double bpm; };
/// The notes and the tempo each bundled preset is made for. A new preset has to be added here.
constexpr std::array<Use, 18> kUses{{{"euphoric_01", {29, 36}, 150.0}, {"raw_01", {29, 36}, 160.0},
                                    {"zaag_01", {29, 36}, 160.0}, {"zaag_02", {29, 36}, 150.0},
                                    {"zaag_03", {29, 36}, 150.0}, {"gabber_01", {29, 36}, 175.0},
                                    {"frenchcore_01", {29, 36}, 200.0}, {"uptempo_01", {38, 46}, 200.0},
                                     {"uptempo_02", {29, 36}, 200.0}, {"uptempo_03", {29, 36}, 200.0},
                                     {"uptempo_04", {29, 36}, 200.0}, {"uptempo_05", {29, 36}, 200.0},
                                     {"uptempo_06", {29, 36}, 200.0}, {"uptempo_07", {28, 36}, 160.0},
                                     {"uptempo_08", {28, 36}, 160.0},
                                     {"uptempo_09", {30, 37}, 180.0},
                                     {"uptempo_10", {30, 37}, 180.0},
                                     {"uptempo_11", {30, 37}, 180.0}}};
const Use* useOf(const std::string& name) {
    const auto it = std::find_if(kUses.begin(), kUses.end(), [&](const Use& u) { return u.prefix == name; });
    return it != kUses.end() ? &*it : nullptr;
}

struct Reading {
    std::array<double, kBands> whole{}, attack{}; // dB
    double onset = 0.0, end = 0.0;
};

/// 0 below `edge`, 1 above, a raised cosine a sixth of an octave wide between. The bands overlap and add up to
/// one. With hard edges a partial next to an edge falls into another band at 44.1 kHz, where the
/// bins lie elsewhere: 0.3 to 3 dB on a signal that is the same at both rates.
double above(double f, double edge) {
    const double d = std::clamp(6.0 * std::log2(f / edge), -0.5, 0.5);
    return 0.5 + 0.5 * std::sin(std::numbers::pi * d);
}

/// Energy per band in dB of the first `seconds` of x (0: all), at the signal's own rate, so no resampler
/// can colour the result. A cut start fades out over 10 ms.
std::array<double, kBands> bandLevels(const std::vector<float>& x, double sr, double seconds) {
    std::size_t n = x.size();
    std::size_t fade = 0;
    if (seconds > 0.0) {
        n = std::min(n, static_cast<std::size_t>(std::lround(seconds * sr)));
        fade = std::min(n, static_cast<std::size_t>(std::lround(0.010 * sr)));
    }
    std::size_t size = 1;
    while (static_cast<double>(size) < sr || size < n) size *= 2; // bins of 1 Hz or finer
    std::vector<std::complex<double>> a(size);
    for (std::size_t i = 0; i < n; ++i) {
        double g = 1.0;
        if (i + fade >= n && fade > 0)
            g = 0.5 + 0.5 * std::cos(std::numbers::pi * static_cast<double>(i + fade - n) / static_cast<double>(fade));
        a[i] = g * static_cast<double>(x[i]);
    }
    test::fftInPlace(a);
    std::array<double, kBands> e{};
    for (std::size_t k = 1; k < size / 2; ++k) {
        const double f = static_cast<double>(k) * sr / static_cast<double>(size);
        const double power = std::norm(a[k]);
        for (std::size_t b = 0; b < kBands; ++b) e[b] += power * (above(f, kEdges[b]) - above(f, kEdges[b + 1]));
    }
    // Energy over time: sum |X|^2 / (size * sr) does not depend on the rate.
    for (double& v : e) v = 10.0 * std::log10(v / (static_cast<double>(size) * sr) + 1e-20);
    return e;
}

/// Level of `hz` between t0 and t1 against everything in that window, in dB (a pure tone reads 0).
double shareDb(const std::vector<float>& x, double sr, double hz, double t0, double t1) {
    std::complex<double> z{};
    double power = 0.0, weight = 0.0;
    for (auto i = static_cast<std::size_t>(std::ceil(t0 * sr)); i < x.size(); ++i) {
        const double t = static_cast<double>(i) / sr;
        if (t >= t1) break;
        const double s = std::sin(std::numbers::pi * (t - t0) / (t1 - t0));
        const double w = s * s, v = static_cast<double>(x[i]);
        z += w * v * std::polar(1.0, -2.0 * std::numbers::pi * hz * t);
        power += w * v * v;
        weight += w;
    }
    return 10.0 * std::log10(2.0 * std::norm(z) / (weight * power + 1e-30) + 1e-30);
}

/// Frequency near `hz` between t0 and t1: the phase step between two Hann-weighted halves.
double pitchNear(const std::vector<float>& x, double sr, double hz, double t0, double t1) {
    const double half = 0.5 * (t1 - t0);
    std::array<std::complex<double>, 2> z{};
    for (std::size_t h = 0; h < 2; ++h) {
        const double from = t0 + static_cast<double>(h) * half;
        for (auto i = static_cast<std::size_t>(std::ceil(from * sr)); i < x.size(); ++i) {
            const double t = static_cast<double>(i) / sr;
            if (t >= from + half) break;
            const double w = std::sin(std::numbers::pi * (t - from) / half);
            z[h] += w * w * static_cast<double>(x[i]) * std::polar(1.0, -2.0 * std::numbers::pi * hz * t);
        }
    }
    return hz + std::arg(z[1] * std::conj(z[0])) / (2.0 * std::numbers::pi * half);
}

double cents(double a, double b) { return 1200.0 * std::log2(a / b); }

/// 4x true peak in dB, the renderer's own meter left out on
/// purpose: a windowed sinc, read only where a sample next to it reaches 0.7 of the largest one.
double truePeakDb(const std::vector<float>& x) {
    constexpr int kHalf = 24;
    const float loud = 0.7f * test::peakAbs(x);
    double peak = test::peakAbs(x);
    const auto n = static_cast<std::ptrdiff_t>(x.size());
    for (int phase = 1; phase < 4; ++phase) {
        std::array<double, 2 * kHalf> h{};
        for (int k = 0; k < 2 * kHalf; ++k) {
            const double d = static_cast<double>(k - kHalf + 1) - 0.25 * phase;
            const double w = 0.5 + 0.5 * std::cos(std::numbers::pi * d / (kHalf + 1));
            h[static_cast<std::size_t>(k)] = std::abs(d) < 1e-12 ? 1.0 : w * std::sin(std::numbers::pi * d) / (std::numbers::pi * d);
        }
        for (std::ptrdiff_t i = 0; i + 1 < n; ++i) {
            if (std::max(std::abs(x[static_cast<std::size_t>(i)]), std::abs(x[static_cast<std::size_t>(i + 1)])) < loud) continue;
            double y = 0.0;
            for (int k = 0; k < 2 * kHalf; ++k) {
                const std::ptrdiff_t j = i + k - kHalf + 1;
                if (j >= 0 && j < n) y += h[static_cast<std::size_t>(k)] * static_cast<double>(x[static_cast<std::size_t>(j)]);
            }
            peak = std::max(peak, std::abs(y));
        }
    }
    return 20.0 * std::log10(peak + 1e-20);
}

double onsetSeconds(const std::vector<float>& x, double sr) {
    const float limit = 0.05f * test::peakAbs(x);
    const auto it = std::find_if(x.begin(), x.end(), [&](float v) { return std::abs(v) > limit; });
    return static_cast<double>(it - x.begin()) / sr;
}

double endSeconds(const std::vector<float>& x, double sr) {
    const float limit = 1e-3f * test::peakAbs(x);
    std::size_t last = x.size();
    while (last > 0 && std::abs(x[last - 1]) <= limit) --last;
    return static_cast<double>(last) / sr;
}

Reading read(const std::vector<float>& x, double sr) {
    Reading r;
    r.whole = bandLevels(x, sr, 0.0);
    r.attack = bandLevels(x, sr, kAttackSeconds);
    r.onset = onsetSeconds(x, sr);
    r.end = endSeconds(x, sr);
    return r;
}

double bpmOf(const std::string& name) {
    const Use* u = useOf(name);
    return u != nullptr ? u->bpm : 150.0;
}

/// What the tail of a key-tracked preset sounds at `note`.
double tailHz(const test::CorpusEntry& e, int note) {
    const auto semis = 12.0 * static_cast<double>(e.effective.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::Octave))) +
                       static_cast<double>(e.effective.get(pid::layer(pid::Layer::Tail, pid::LayerSlot::Coarse)));
    return 440.0 * std::exp2((note + semis - 69.0) / 12.0);
}

std::vector<float> live(const test::CorpusEntry& e, int note, double sr, std::size_t block = 512) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, static_cast<int>(block), dsp::RenderQuality::Live);
    voice->setParams(e.effective);
    voice->setTempo(bpmOf(e.name));
    voice->noteOn(note, 127);
    std::vector<float> x(static_cast<std::size_t>(voice->lengthSamples()));
    for (std::size_t i = 0; i < x.size(); i += block) voice->processTimbre(x.data() + i, std::min(block, x.size() - i));
    return x;
}

std::vector<float> stored(const test::CorpusEntry& e, int note, double sr, std::size_t block = 0) {
    ReferenceRenderer renderer;
    std::vector<float> x;
    RenderRequest q;
    q.note = note;
    q.velocity = 127;
    q.bpm = bpmOf(e.name);
    q.sampleRate = sr;
    RenderOptions options;
    options.blockSize = block; // 0 takes the default
    REQUIRE(renderer.render(e.effective, q, x, nullptr, options));
    return x;
}

bool noiseOn(const test::CorpusEntry& e) { return e.effective.getBool(pid::layer(pid::Layer::Noise, pid::LayerSlot::Enabled)); }

/// The window for the tail pitch, from the 48 kHz kick: the last 250 ms before 30 ms from where it falls
/// under -60 dB, but nothing before 120 ms. Empty (t1 <= t0) when less than 80 ms is left.
struct Window { double t0 = 0.0, t1 = 0.0; };
Window tailWindow(const std::vector<float>& x) {
    Window w;
    w.t1 = endSeconds(x, kAnchor) - 0.030;
    w.t0 = std::max(0.120, w.t1 - 0.250);
    if (w.t1 - w.t0 < 0.080) w = {};
    return w;
}

double worst(const std::array<double, kBands>& a, const std::array<double, kBands>& b, std::size_t from = 0) {
    double d = 0.0;
    for (std::size_t i = from; i < kBands; ++i) d = std::max(d, std::abs(a[i] - b[i]));
    return d;
}

/// The largest move of a band once the move of the kick as a whole is taken out, and that move.
struct Shape { double offset = 0.0, shape = 0.0; };
Shape shapeOf(const std::array<double, kBands>& a, const std::array<double, kBands>& b) {
    double ea = 0.0, eb = 0.0;
    for (std::size_t i = 0; i < kBands; ++i) {
        ea += std::pow(10.0, 0.1 * a[i]);
        eb += std::pow(10.0, 0.1 * b[i]);
    }
    Shape s;
    s.offset = 10.0 * std::log10(eb / ea);
    for (std::size_t i = 0; i < kBands; ++i) s.shape = std::max(s.shape, std::abs(b[i] - a[i] - s.offset));
    return s;
}

std::vector<const test::CorpusEntry*> bundled() {
    std::vector<const test::CorpusEntry*> v;
    for (const auto& e : test::corpus())
        if (!e.fixture) v.push_back(&e);
    return v;
}

/// The bundled presets of a part at the notes given by step, `sound` at each rate against 48 kHz.
void checkBundled(bool reference, int step, const test::Part& part = {}) {
    const auto presets = bundled();
    REQUIRE(presets.size() == kUses.size());
    std::size_t index = 0;
    for (const auto* e : presets) {
        if (!part.has(index++)) continue;
        const double peakLimit = e->name == kPeakListed ? kPeakListedDb : kPeakDb;
        double worstPeak = 0.0;
        INFO(e->name << (reference ? ", stored" : ", live voice"));
        REQUIRE(e->load.ok);
        const Use* use = useOf(e->name);
        REQUIRE(use != nullptr);
        for (int note = use->notes.low; note <= use->notes.high; note += step) {
            INFO("note " << note);
            const auto x = reference ? stored(*e, note, kAnchor) : live(*e, note, kAnchor);
            const Reading a = read(x, kAnchor);
            const Window w = tailWindow(x);
            REQUIRE(w.t1 > w.t0);
            // The strongest of the first harmonics: on some notes tail and rumble nearly cancel the first one
            // (uptempo_01 at D2), and the phase of what is left says nothing about pitch.
            double hz = tailHz(*e, note);
            for (const double k : {2.0, 3.0, 4.0})
                if (shareDb(x, kAnchor, k * tailHz(*e, note), w.t0, w.t1) > shareDb(x, kAnchor, hz, w.t0, w.t1)) hz = k * tailHz(*e, note);
            const double pitch = pitchNear(x, kAnchor, hz, w.t0, w.t1);
            // The reading is of a tone that is there. Some tails still slide in the window, so half a semitone.
            CHECK(shareDb(x, kAnchor, hz, w.t0, w.t1) > -15.0);
            CHECK(std::abs(cents(pitch, hz)) < 50.0);
            const double peak = reference ? truePeakDb(x) : 0.0;
            for (const double sr : kRates) {
                INFO(sr << " Hz");
                const auto y = reference ? stored(*e, note, sr) : live(*e, note, sr);
                const Reading b = read(y, sr);
                CHECK(std::abs(b.end - a.end) <= kEndSeconds);
                CHECK(std::abs(b.onset - a.onset) <= kOnsetSeconds);
                CHECK(std::abs(cents(pitchNear(y, sr, hz, w.t0, w.t1), pitch)) <= kPitchCents);
                // The noise layer is another random sequence at each rate (D-631).
                const double attackDb = noiseOn(*e) ? kNoiseAttackDb : kBandDb;
                if (!reference || sr < kAnchor) {
                    CHECK(worst(a.whole, b.whole) <= kBandDb);
                    CHECK(std::abs(a.attack[0] - b.attack[0]) <= std::max(attackDb, kAttackSubDb));
                    CHECK(worst(a.attack, b.attack, 1) <= attackDb);
                } else { // louder or quieter as a whole (D-631), but not another balance
                    const Shape whole = shapeOf(a.whole, b.whole), attack = shapeOf(a.attack, b.attack);
                    CHECK(std::abs(whole.offset) <= kStoredOffsetDb);
                    CHECK(whole.shape <= kStoredShapeDb);
                    CHECK(std::abs(attack.offset) <= kStoredOffsetDb);
                    CHECK(attack.shape <= kStoredShapeDb);
                }
                if (!reference) continue;
                const double moved = std::abs(truePeakDb(y) - peak);
                CHECK(moved <= peakLimit);
                worstPeak = std::max(worstPeak, moved);
            }
        }
        if (reference && e->name == kPeakListed) CHECK(worstPeak > kPeakDb); // inside the limit again: take the entry out
    }
}

/// Live voice and stored kick of these presets at 44.1, 88.2 and 192 kHz, the same bits for every host block.
void checkBlocks(const std::vector<const test::CorpusEntry*>& presets) {
    // test_block_independence.cpp asks this of every quality and corpus entry, at 48 kHz only.
    const auto sameBits = [](const std::vector<float>& a, const std::vector<float>& b) {
        return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
    };
    for (const auto* e : presets) {
        const Use* use = useOf(e->name);
        REQUIRE(use != nullptr);
        const int note = use->notes.low + 4;
        for (const double sr : {44100.0, 88200.0, 192000.0}) {
            INFO(e->name << " at " << sr << " Hz");
            const auto a = live(*e, note, sr), b = stored(*e, note, sr);
            CHECK(test::peakAbs(a) > 0.1f);
            CHECK(test::peakAbs(b) > 0.1f);
            for (const std::size_t block : {std::size_t{1}, std::size_t{32}, std::size_t{509}, std::size_t{4096}}) {
                INFO("blocks of " << block);
                CHECK(sameBits(a, live(*e, note, sr, block)));
                CHECK(sameBits(b, stored(*e, note, sr, block)));
            }
        }
    }
}

} // namespace

TEST_CASE("sample rate: the live voice keeps body, attack, pitch and timing of the bundled presets, part 1 of 2", "[p1-eng-007][fast]") { checkBundled(false, 7, test::thisPart()); }
TEST_CASE("sample rate: the live voice keeps body, attack, pitch and timing of the bundled presets, part 2 of 2", "[p1-eng-007][fast]") { checkBundled(false, 7, test::thisPart()); }

TEST_CASE("sample rate: stored kicks of the bundled presets keep balance, pitch, timing and peak, part 1 of 3", "[p1-eng-007][fast]") { checkBundled(true, 7, test::thisPart()); }
TEST_CASE("sample rate: stored kicks of the bundled presets keep balance, pitch, timing and peak, part 2 of 3", "[p1-eng-007][fast]") { checkBundled(true, 7, test::thisPart()); }
TEST_CASE("sample rate: stored kicks of the bundled presets keep balance, pitch, timing and peak, part 3 of 3", "[p1-eng-007][fast]") { checkBundled(true, 7, test::thisPart()); }

TEST_CASE("sample rate: every note the bundled presets are made for, live voice", "[p1-eng-007][slow]") {
    checkBundled(false, 1);
}

TEST_CASE("sample rate: every note the bundled presets are made for, stored", "[p1-eng-007][slow]") {
    checkBundled(true, 1);
}

TEST_CASE("sample rate: the host block does not change a bit at 44.1, 88.2 and 192 kHz", "[p1-eng-007][fast]") {
    const auto* e = test::findEntry("zaag_02"); // noise, lanes, four groups, phaser and ring
    REQUIRE(e != nullptr);
    checkBlocks({e});
}

TEST_CASE("sample rate: the host block does not change a bit, every bundled preset", "[p1-eng-007][slow]") {
    checkBlocks(bundled());
}

TEST_CASE("sample rate: plain tails keep their pitch and level", "[p1-eng-007][fast]") {
    for (const char* name : {"layer_tail_sine_beats", "layer_rumble_fixed_c1"}) {
        const auto* e = test::findEntry(name);
        REQUIRE(e != nullptr);
        for (const int note : {29, 36}) {
            const double hz = 440.0 * std::exp2(((e->name == "layer_rumble_fixed_c1" ? 24 : note) - 69) / 12.0);
            const auto x = live(*e, note, kAnchor);
            const Window w = tailWindow(x);
            REQUIRE(w.t1 > w.t0);
            const double pitch = pitchNear(x, kAnchor, hz, w.t0, w.t1);
            CHECK(shareDb(x, kAnchor, hz, w.t0, w.t1) > -3.0);
            const auto levels = bandLevels(x, kAnchor, 0.0);
            const std::size_t band = hz < kEdges[1] ? 0 : 1; // the one the tone lies in
            for (const double sr : kRates) {
                INFO(name << " note " << note << " at " << sr << " Hz");
                const auto y = live(*e, note, sr);
                CHECK(std::abs(cents(pitchNear(y, sr, hz, w.t0, w.t1), pitch)) <= 0.5);
                CHECK(std::abs(bandLevels(y, sr, 0.0)[band] - levels[band]) <= 0.1);
            }
        }
    }
}

TEST_CASE("sample rate: the readings are the same at every rate and see a planted change", "[p1-eng-007][fast]") {
    // A decaying tone with a partial in every band, sampled exactly at each rate.
    const auto tone = [](double sr, double hz, double gain, double delay) {
        std::vector<float> x(static_cast<std::size_t>(std::lround(0.6 * sr)));
        for (std::size_t i = 0; i < x.size(); ++i) {
            const double t = static_cast<double>(i) / sr - delay;
            if (t < 0.0) continue;
            const double env = gain * std::min(1.0, t / 0.001) * std::exp(-t / 0.4);
            double s = 0.0;
            for (const double k : {1.0, 2.0, 4.0, 8.0, 16.0, 31.0, 64.0}) s += std::sin(2.0 * std::numbers::pi * hz * k * t) / k;
            x[i] = static_cast<float>(0.3 * env * s);
        }
        return x;
    };
    const auto x = tone(kAnchor, 45.0, 1.0, 0.0);
    const Reading a = read(x, kAnchor);
    const double pitch = pitchNear(x, kAnchor, 45.0, 0.2, 0.45);
    CHECK(std::abs(cents(pitch, 45.0)) < 0.2);
    for (const double sr : kRates) {
        INFO(sr << " Hz");
        const auto same = tone(sr, 45.0, 1.0, 0.0);
        const Reading b = read(same, sr);
        CHECK(worst(a.whole, b.whole) < 0.05);
        CHECK(worst(a.attack, b.attack) < 0.05);
        CHECK(std::abs(truePeakDb(same) - truePeakDb(x)) < 0.02);
        CHECK(std::abs(a.onset - b.onset) <= 1.0 / std::min(sr, kAnchor));
        CHECK(std::abs(cents(pitchNear(same, sr, 45.0, 0.2, 0.45), pitch)) < 0.2);
        // Planted: 1.1 dB, 6 cents, 0.03 ms, 0.1 dB of peak, an end 6 ms early. Each is over the limit used above.
        CHECK(worst(a.whole, read(tone(sr, 45.0, 1.135, 0.0), sr).whole) > kBandDb);
        CHECK(std::abs(cents(pitchNear(tone(sr, 45.0 * std::exp2(6.0 / 1200.0), 1.0, 0.0), sr, 45.0, 0.2, 0.45), pitch)) > kPitchCents);
        CHECK(std::abs(read(tone(sr, 45.0, 1.0, 3e-5 + 1.0 / sr), sr).onset - a.onset) > kOnsetSeconds);
        CHECK(std::abs(truePeakDb(tone(sr, 45.0, 1.0116, 0.0)) - truePeakDb(x)) > kPeakDb);
        auto cut = same;
        cut.resize(cut.size() - static_cast<std::size_t>(std::lround(0.006 * sr)));
        CHECK(std::abs(read(cut, sr).end - a.end) > kEndSeconds);
        CHECK(shareDb(same, sr, 60.0, 0.2, 0.45) < -15.0); // no tone there
    }
}
