// The same kick from 44.1 to 192 kHz (P1-ENG-007, D-630 to D-632, contract docs/contracts/P1-ENG-007.md).
//
// These cases hold what is true of the engine today, against its own 48 kHz render, for every bundled
// preset over the notes it is made for: the level of each band from 60 Hz to 4 kHz, the first 60 ms,
// the tail pitch, the onset, the length and the delivered peak.
// NOT covered, because it does not hold (D-631): the treble above 4 kHz, the level of a stored kick above
// 48 kHz, a noise layer on its own, and the spectral distance of the contract. A pass here is
// therefore not the acceptance of P1-ENG-007.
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
#include <string>
#include <vector>

using namespace km;
using namespace km::engine;

namespace {

constexpr double kAnchor = 48000.0;
constexpr std::array<double, 5> kRates{44100.0, 88200.0, 96000.0, 176400.0, 192000.0};
constexpr std::array<double, 7> kEdges{60.0, 120.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0};
constexpr std::size_t kBands = kEdges.size() - 1;
constexpr double kAttackSeconds = 0.060;

constexpr double kBandDb = 1.0;         // largest accepted move of a band
constexpr double kPitchCents = 5.0;     // the acceptance text of P1-ENG-007
constexpr double kOnsetSeconds = 5e-5;  // the contract's timing row
constexpr double kPeakDb = 0.05;        // delivered true peak of a stored kick

struct Range { int low, high; };
/// The notes a preset is made for: F1 to C2, the Uptempo preset D2 to A#2.
Range notesOf(const std::string& name) { return name.rfind("uptempo", 0) == 0 ? Range{38, 46} : Range{29, 36}; }

struct Reading {
    std::array<double, kBands> whole{}, attack{}; // dB
    double onset = 0.0, seconds = 0.0, peakDb = 0.0;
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

Reading read(const std::vector<float>& x, double sr) {
    Reading r;
    r.whole = bandLevels(x, sr, 0.0);
    r.attack = bandLevels(x, sr, kAttackSeconds);
    r.onset = onsetSeconds(x, sr);
    r.seconds = static_cast<double>(x.size()) / sr;
    return r;
}

double bpmOf(const std::string& name) {
    if (name.rfind("euphoric", 0) == 0 || name == "zaag_02" || name == "zaag_03") return 150.0;
    if (name.rfind("gabber", 0) == 0) return 175.0;
    if (name.rfind("frenchcore", 0) == 0 || name.rfind("uptempo", 0) == 0) return 200.0;
    return 160.0;
}

std::vector<float> live(const test::CorpusEntry& e, int note, double sr) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512, dsp::RenderQuality::Live);
    voice->setParams(e.effective);
    voice->setTempo(bpmOf(e.name));
    voice->noteOn(note, 127);
    std::vector<float> x(static_cast<std::size_t>(voice->lengthSamples()));
    for (std::size_t i = 0; i < x.size(); i += 512) voice->processTimbre(x.data() + i, std::min<std::size_t>(512, x.size() - i));
    return x;
}

std::vector<float> stored(const test::CorpusEntry& e, int note, double sr) {
    ReferenceRenderer renderer;
    std::vector<float> x;
    RenderRequest q;
    q.note = note;
    q.velocity = 127;
    q.bpm = bpmOf(e.name);
    q.sampleRate = sr;
    REQUIRE(renderer.render(e.effective, q, x));
    return x;
}

bool noiseOn(const test::CorpusEntry& e) { return e.effective.getBool(pid::layer(pid::Layer::Noise, pid::LayerSlot::Enabled)); }

/// The window for the tail pitch, from the 48 kHz kick: the last 250 ms before 30 ms from where it falls
/// under -60 dB, but nothing before 120 ms. Empty (t1 <= t0) when less than 80 ms is left.
struct Window { double t0 = 0.0, t1 = 0.0; };
Window tailWindow(const std::vector<float>& x) {
    const float limit = 1e-3f * test::peakAbs(x);
    std::size_t last = x.size();
    while (last > 0 && std::abs(x[last - 1]) <= limit) --last;
    Window w;
    w.t1 = static_cast<double>(last) / kAnchor - 0.030;
    w.t0 = std::max(0.120, w.t1 - 0.250);
    if (w.t1 - w.t0 < 0.080) w = {};
    return w;
}

double worst(const std::array<double, kBands>& a, const std::array<double, kBands>& b) {
    double d = 0.0;
    for (std::size_t i = 0; i < kBands; ++i) d = std::max(d, std::abs(a[i] - b[i]));
    return d;
}

std::vector<const test::CorpusEntry*> bundled() {
    std::vector<const test::CorpusEntry*> v;
    for (const auto& e : test::corpus())
        if (!e.fixture) v.push_back(&e);
    return v;
}

/// Every bundled preset at the notes given by step, `sound` at each rate against 48 kHz.
void checkBundled(bool reference, int step) {
    const auto presets = bundled();
    REQUIRE(presets.size() >= 8);
    for (const auto* e : presets) {
        REQUIRE(e->load.ok);
        const Range range = notesOf(e->name);
        int tails = 0;
        for (int note = range.low; note <= range.high; note += step) {
            const auto x = reference ? stored(*e, note, kAnchor) : live(*e, note, kAnchor);
            const Reading a = read(x, kAnchor);
            const Window w = tailWindow(x);
            // The tail of the Uptempo preset sounds an octave under the note.
            const double hz = 440.0 * std::exp2((note - 69) / 12.0) * (e->name.rfind("uptempo", 0) == 0 ? 0.5 : 1.0);
            const double pitch = w.t1 > w.t0 ? pitchNear(x, kAnchor, hz, w.t0, w.t1) : 0.0;
            tails += w.t1 > w.t0 ? 1 : 0;
            const double peak = reference ? truePeakDb(x) : 0.0;
            for (const double sr : kRates) {
                const auto y = reference ? stored(*e, note, sr) : live(*e, note, sr);
                const Reading b = read(y, sr);
                INFO(e->name << " note " << note << " at " << sr << " Hz, " << (reference ? "stored" : "live"));
                CHECK(std::abs(b.seconds - a.seconds) <= 1.0 / std::min(sr, kAnchor));
                CHECK(std::abs(b.onset - a.onset) <= kOnsetSeconds);
                if (w.t1 > w.t0) CHECK(std::abs(cents(pitchNear(y, sr, hz, w.t0, w.t1), pitch)) <= kPitchCents);
                // Above 48 kHz a stored kick may be louder as a whole (D-631): only live is held there.
                if (!reference || sr < kAnchor) {
                    CHECK(worst(a.whole, b.whole) <= kBandDb);
                    // The noise layer is another random sequence at each rate (D-631).
                    if (!noiseOn(*e)) CHECK(worst(a.attack, b.attack) <= kBandDb);
                }
                if (reference) CHECK(std::abs(truePeakDb(y) - peak) <= kPeakDb);
            }
        }
        INFO(e->name);
        CHECK(tails > 0); // the pitch check ran
    }
}

} // namespace

TEST_CASE("sample rate: the bundled presets played live keep body, attack, pitch and timing", "[p1-eng-007][fast]") {
    checkBundled(false, 7);
}

TEST_CASE("sample rate: the bundled presets as stored kicks keep pitch, timing and peak", "[p1-eng-007][fast]") {
    checkBundled(true, 7);
}

TEST_CASE("sample rate: every note the bundled presets are made for, live", "[p1-eng-007][slow]") {
    checkBundled(false, 1);
}

TEST_CASE("sample rate: every note the bundled presets are made for, stored", "[p1-eng-007][slow]") {
    checkBundled(true, 1);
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
            const auto levels = bandLevels(x, kAnchor, 0.0);
            for (const double sr : kRates) {
                INFO(name << " note " << note << " at " << sr << " Hz");
                const auto y = live(*e, note, sr);
                CHECK(std::abs(cents(pitchNear(y, sr, hz, w.t0, w.t1), pitch)) <= 0.5);
                CHECK(std::abs(bandLevels(y, sr, 0.0)[0] - levels[0]) <= 0.1);
            }
        }
    }
}

TEST_CASE("sample rate: the readings are the same at every rate and see a planted change", "[p1-eng-007][fast]") {
    // A decaying tone with two overtones, sampled exactly at each rate.
    const auto tone = [](double sr, double hz, double gain, double delay) {
        std::vector<float> x(static_cast<std::size_t>(std::lround(0.6 * sr)));
        for (std::size_t i = 0; i < x.size(); ++i) {
            const double t = static_cast<double>(i) / sr - delay;
            if (t < 0.0) continue;
            const double env = gain * std::min(1.0, t / 0.001) * std::exp(-t / 0.4);
            double s = 0.0;
            for (const double k : {1.0, 5.0, 31.0}) s += std::sin(2.0 * std::numbers::pi * hz * k * t) / k;
            x[i] = static_cast<float>(0.4 * env * s);
        }
        return x;
    };
    const auto x = tone(kAnchor, 55.0, 1.0, 0.0);
    const Reading a = read(x, kAnchor);
    const double pitch = pitchNear(x, kAnchor, 55.0, 0.2, 0.45);
    CHECK(std::abs(cents(pitch, 55.0)) < 0.2);
    for (const double sr : kRates) {
        INFO(sr << " Hz");
        const auto same = tone(sr, 55.0, 1.0, 0.0);
        const Reading b = read(same, sr);
        CHECK(worst(a.whole, b.whole) < 0.05);
        CHECK(worst(a.attack, b.attack) < 0.05);
        CHECK(std::abs(truePeakDb(same) - truePeakDb(x)) < 0.02);
        CHECK(std::abs(a.onset - b.onset) <= 1.0 / std::min(sr, kAnchor));
        CHECK(std::abs(cents(pitchNear(same, sr, 55.0, 0.2, 0.45), pitch)) < 0.2);
        // Planted: 1.1 dB, 6 cents, 0.1 ms. Each is over the limit used above.
        CHECK(worst(a.whole, read(tone(sr, 55.0, 1.135, 0.0), sr).whole) > kBandDb);
        CHECK(std::abs(cents(pitchNear(tone(sr, 55.0 * std::exp2(6.0 / 1200.0), 1.0, 0.0), sr, 55.0, 0.2, 0.45), pitch)) > kPitchCents);
        CHECK(std::abs(read(tone(sr, 55.0, 1.0, 1e-4), sr).onset - a.onset) > kOnsetSeconds);
    }
}
