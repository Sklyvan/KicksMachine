// FormantShifter, the reference LPC envelope warp (P3-DSP-012,
// docs/contracts/P3-DSP-012.md, D-501, D-502, D-503, D-506). Signals and
// estimators are in tests/FormantFixtures.h. The thresholds below are frozen
// (rule 8): tests/golden is evaluator-owned, so they live here (D-503).
//
// Rows that a pass-through meets by itself (determinism, bypass, bounds, silence) also require that
// the block really processes a vowel, so none of them can pass on a block that does nothing.

#include "FormantFixtures.h"
#include "dsp/FormantShifter.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

using namespace km::test;
using namespace km::test::formant;
using km::dsp::FormantShifter;

namespace {

constexpr double kShiftToleranceSt = 0.5;
constexpr double kDryToleranceSt = 0.15;
constexpr double kPitchToleranceCents = 1.0;
constexpr double kWidthRatioMin = 0.5, kWidthRatioMax = 2.0;
constexpr float kPeakGain = 4.0f,
                kPeakGainExtreme = 8.0f; // times the input peak
constexpr double kSpuriousLimitDb = -50.0;
constexpr float kSilentBelow = 1e-8f;
constexpr double kDcDrift = 1e-4;
constexpr float kClickRatio = 1.5f, kConvergeError = 1e-3f;
constexpr double kConvergeSeconds = 0.25;
constexpr double kLevelToleranceDb = 2.0;
constexpr double kMaxLatencySeconds = 0.0107;
constexpr int kMaxLatencyAt192k = 2048;

constexpr double kRates[] = {44100.0, 48000.0, 96000.0, 192000.0};

std::unique_ptr<FormantShifter> make(double sr, float shift, float mix = 1.0f, int maxBlock = 512) {
    return makeBlock<FormantShifter>(sr, shift, mix, maxBlock);
}

struct Run {
    std::vector<float> y;
    std::size_t latency;
};

Run run(double sr, float shift, const std::vector<float>& x, float mix = 1.0f) {
    auto f = make(sr, shift, mix);
    const auto latency = static_cast<std::size_t>(std::max(0, f->latency()));
    return {processChunked(*f, x, 512), latency};
}

bool processed(const std::vector<float>& x, const Run& r) { return changeDb(x, r.y, r.latency) > kProcessedChangeDb; }

/// Non-vacuity guard: any working shifter changes a vowel a lot. Flat noise and a kick may come out
/// nearly unchanged from a correct envelope warp, so the guard never uses them.
bool processesVowel(double sr, float shift) {
    const auto x = sawVowelA(110.0, sr, samples(0.3, sr)).render();
    return processed(x, run(sr, shift, x));
}

// Noise estimator: Welch spectrum over 4 s after latency + 200 ms, search
// within +-window semitones.
constexpr double kNoiseSeconds = 4.25;
constexpr double kF1Window = 5.0, kF2Window = 4.0;

double noisePeak(const NoiseSpectrum& s, double centre, double window) {
    return noisePeakHz(s, centre * ratio(-window), centre * ratio(window));
}

/// Measured formant shift (st) of one noise fixture at `centre` for the set
/// shift.
double noiseShift(const NoiseSpectrum& dry, const std::vector<float>& x, double sr, float shift, double centre, double window) {
    const auto r = run(sr, shift, x);
    const auto wet = noiseSpectrum(r.y, r.latency + samples(0.2, sr), sr);
    return semitonesBetween(noisePeak(wet, centre * ratio(shift), window), noisePeak(dry, centre, window));
}

// Harmonic estimator: 1 s after latency + 200 ms.
constexpr double kHarmonicSeconds = 1.3;

double harmonicF1Shift(const FormantPair& dry, const std::vector<float>& x, double sr, double f0, float shift) {
    const auto r = run(sr, shift, x);
    const auto wet = harmonicFormantsHz(r.y, r.latency + samples(0.2, sr), sr, f0, Harmonics::Saw, 700.0 * ratio(shift),
                                        1220.0 * ratio(shift));
    return semitonesBetween(wet.f1, dry.f1);
}

/// Determinism signal: kicks and a vowel saw, with shift and mix changes at
/// fixed samples.
struct Automated {
    std::vector<float> x;
    std::vector<Change> changes;
};

Automated automated(double sr) {
    const std::size_t n = samples(0.6, sr);
    Automated a{kickLoop(sr, n), {}};
    const auto saw = sawVowelA(110.0, sr, n).render();
    for (std::size_t i = 0; i < n; ++i) a.x[i] = 0.5f * a.x[i] + 0.5f * saw[i];
    a.changes = {{samples(0.21, sr) + 37, -7.0f, 1.0f}, {samples(0.40, sr) + 1, -7.0f, 0.5f}, {samples(0.50, sr), 12.0f, 0.5f}};
    return a;
}

} // namespace

// ---- estimator self-checks (independent of the block under test) ----

TEST_CASE("Formant fixtures: the peak estimators find the dry formants", "[formant]") {
    for (const double sr : kRates) {
        INFO("sr " << sr);
        const auto dry = noiseSpectrum(whisperA(sr, samples(kNoiseSeconds, sr)).render(), samples(0.2, sr), sr);
        const double n1 = semitonesBetween(noisePeak(dry, 700.0, kF1Window), 700.0);
        const double n2 = semitonesBetween(noisePeak(dry, 1220.0, kF2Window), 1220.0);
        INFO("whisper_a: F1 " << n1 << " st, F2 " << n2 << " st");
        CHECK(std::abs(n1) <= kDryToleranceSt);
        CHECK(std::abs(n2) <= kDryToleranceSt);
        for (const double f0 : {110.0, 55.0}) {
            const auto x = sawVowelA(f0, sr, samples(kHarmonicSeconds, sr)).render();
            const auto p = harmonicFormantsHz(x, samples(0.2, sr), sr, f0, Harmonics::Saw, 700.0, 1220.0);
            const double h1 = semitonesBetween(p.f1, 700.0), h2 = semitonesBetween(p.f2, 1220.0);
            INFO("saw_a_" << f0 << ": F1 " << h1 << " st, F2 " << h2 << " st");
            CHECK(std::abs(h1) <= kDryToleranceSt);
            CHECK(std::abs(h2) <= kDryToleranceSt);
        }
    }
}

TEST_CASE("Formant fixtures: an ideal shifter meets the peak rows and the dry "
          "signal does not",
          "[formant]") {
    // The ideal shifter for a fixture is the same source through its bells moved
    // by the shift.
    const double sr = 48000.0;
    const auto noise = whisperA(sr, samples(kNoiseSeconds, sr));
    const auto saw = sawVowelA(110.0, sr, samples(kHarmonicSeconds, sr));
    const auto dryNoise = noiseSpectrum(noise.render(), samples(0.2, sr), sr);
    const auto drySaw = harmonicFormantsHz(saw.render(), samples(0.2, sr), sr, 110.0, Harmonics::Saw, 700.0, 1220.0);
    for (const double st : {3.0, -3.0, 7.0, -12.0}) {
        INFO("shift " << st);
        const double r = ratio(st);
        const auto wet = noiseSpectrum(noise.render(st), samples(0.2, sr), sr);
        const double ideal = semitonesBetween(noisePeak(wet, 700.0 * r, kF1Window), noisePeak(dryNoise, 700.0, kF1Window));
        const double pass = semitonesBetween(noisePeak(dryNoise, 700.0 * r, kF1Window), noisePeak(dryNoise, 700.0, kF1Window));
        const auto y = saw.render(st);
        const auto wetSaw = harmonicFormantsHz(y, samples(0.2, sr), sr, 110.0, Harmonics::Saw, 700.0 * r, 1220.0 * r);
        const auto passSaw =
            harmonicFormantsHz(saw.render(), samples(0.2, sr), sr, 110.0, Harmonics::Saw, 700.0 * r, 1220.0 * r);
        const double idealH = semitonesBetween(wetSaw.f1, drySaw.f1), passH = semitonesBetween(passSaw.f1, drySaw.f1);
        INFO("noise: ideal " << ideal << ", dry " << pass << "; saw: ideal " << idealH << ", dry " << passH);
        CHECK(std::abs(ideal - st) <= kShiftToleranceSt);
        CHECK(std::abs(idealH - st) <= kShiftToleranceSt);
        CHECK(std::abs(pass - st) > kShiftToleranceSt);
        CHECK(std::abs(passH - st) > kShiftToleranceSt);
    }
}

// ---- envelope peak ----

TEST_CASE("FormantShifter: +3 st moves the envelope peak by 3 st within 0.5 st", "[formant]") {
    for (const double sr : kRates) {
        INFO("sr " << sr);
        const auto x = whisperA(sr, samples(kNoiseSeconds, sr)).render();
        const auto dry = noiseSpectrum(x, samples(0.2, sr), sr);
        const double noise = noiseShift(dry, x, sr, 3.0f, 700.0, kF1Window);
        INFO("whisper_a: " << noise << " st");
        CHECK(std::abs(noise - 3.0) <= kShiftToleranceSt);
        for (const double f0 : {110.0, 55.0}) {
            const auto saw = sawVowelA(f0, sr, samples(kHarmonicSeconds, sr)).render();
            const auto d = harmonicFormantsHz(saw, samples(0.2, sr), sr, f0, Harmonics::Saw, 700.0, 1220.0);
            const double st = harmonicF1Shift(d, saw, sr, f0, 3.0f);
            INFO("saw_a_" << f0 << ": " << st << " st");
            CHECK(std::abs(st - 3.0) <= kShiftToleranceSt);
        }
    }
}

TEST_CASE("FormantShifter: -3, +7 and -12 st within 0.5 st at every rate", "[formant]") {
    for (const double sr : kRates) {
        const auto x = whisperA(sr, samples(kNoiseSeconds, sr)).render();
        const auto dry = noiseSpectrum(x, samples(0.2, sr), sr);
        const auto saw = sawVowelA(110.0, sr, samples(kHarmonicSeconds, sr)).render();
        const auto d = harmonicFormantsHz(saw, samples(0.2, sr), sr, 110.0, Harmonics::Saw, 700.0, 1220.0);
        for (const float st : {-3.0f, 7.0f, -12.0f}) {
            const double noise = noiseShift(dry, x, sr, st, 700.0, kF1Window);
            const double harmonic = harmonicF1Shift(d, saw, sr, 110.0, st);
            INFO("sr " << sr << " shift " << st << ": whisper_a " << noise << " st, saw_a_110 " << harmonic << " st");
            CHECK(std::abs(noise - st) <= kShiftToleranceSt);
            CHECK(std::abs(harmonic - st) <= kShiftToleranceSt);
        }
    }
}

TEST_CASE("FormantShifter: the second formant moves too", "[formant]") {
    for (const double sr : {48000.0, 96000.0}) {
        const auto x = whisperA(sr, samples(kNoiseSeconds, sr)).render();
        const auto dry = noiseSpectrum(x, samples(0.2, sr), sr);
        for (const float st : {3.0f, -3.0f}) {
            const double f2 = noiseShift(dry, x, sr, st, 1220.0, kF2Window);
            INFO("sr " << sr << " shift " << st << ": F2 " << f2 << " st");
            CHECK(std::abs(f2 - st) <= kShiftToleranceSt);
        }
    }
}

TEST_CASE("FormantShifter: single formants from 400 Hz to 5 kHz", "[formant]") {
    const double sr = 48000.0;
    for (const double hz : {400.0, 1000.0, 2500.0, 5000.0}) {
        for (const double q : {4.0, 8.0}) {
            const auto x = bellNoise(hz, q, sr, samples(kNoiseSeconds, sr)).render();
            const auto dry = noiseSpectrum(x, samples(0.2, sr), sr);
            for (const float st : {3.0f, -3.0f}) {
                const double got = noiseShift(dry, x, sr, st, hz, kF1Window);
                INFO("bell " << hz << " Hz Q " << q << " shift " << st << ": " << got << " st");
                CHECK(std::abs(got - st) <= kShiftToleranceSt);
            }
        }
    }
}

// ---- pitch and bandwidth ----

TEST_CASE("FormantShifter: the fundamental does not move", "[formant]") {
    for (const double sr : {48000.0, 96000.0}) {
        for (const double f0 : {110.0, 55.0}) {
            const auto x = sawVowelA(f0, sr, samples(2.4, sr)).render();
            const double dry = fundamentalHz(x, samples(0.2, sr), samples(2.0, sr), f0, sr);
            for (const float st : {7.0f, -12.0f}) {
                const auto r = run(sr, st, x);
                const double wet = fundamentalHz(r.y, r.latency + samples(0.2, sr), samples(2.0, sr), f0, sr);
                const double cents = 1200.0 * std::log2(wet / dry);
                INFO("sr " << sr << " saw_a_" << f0 << " shift " << st << ": " << cents << " cents");
                CHECK(std::abs(cents) <= kPitchToleranceCents);
                CHECK(processed(x, r));
            }
        }
    }
}

TEST_CASE("FormantShifter: formant bandwidth is not grossly changed", "[formant]") {
    const double sr = 48000.0;
    const auto x = whisperA(sr, samples(kNoiseSeconds, sr)).render();
    const auto dry = noiseSpectrum(x, samples(0.2, sr), sr);
    const double dryWidth = noiseWidthOctaves(dry, 700.0 * ratio(-3.0), 700.0 * ratio(3.0));
    for (const float st : {3.0f, -3.0f, 7.0f}) {
        const auto r = run(sr, st, x);
        const auto wet = noiseSpectrum(r.y, r.latency + samples(0.2, sr), sr);
        const double f1 = 700.0 * ratio(st);
        // The width is that of the moved F1: an unmoved signal has no F1 to measure
        // there.
        const double moved = semitonesBetween(noisePeak(wet, f1, kF1Window), noisePeak(dry, 700.0, kF1Window));
        INFO("shift " << st << ": F1 moved " << moved << " st");
        REQUIRE(std::abs(moved - st) <= kShiftToleranceSt);
        const double q = noiseWidthOctaves(wet, f1 * ratio(-3.0), f1 * ratio(3.0)) / dryWidth;
        INFO("width " << q << " x dry (" << dryWidth << " oct)");
        CHECK(q >= kWidthRatioMin);
        CHECK(q <= kWidthRatioMax);
    }
}

// ---- determinism, latency, bypass ----

TEST_CASE("FormantShifter: bit-identical across instances, reset and block sizes", "[formant]") {
    for (const double sr : {48000.0, 192000.0}) {
        INFO("sr " << sr);
        const auto a = automated(sr);
        auto first = make(sr, 5.0f);
        const auto ref = runAutomated(*first, a.x, {512}, a.changes);
        CHECK(changeDb(a.x, ref, static_cast<std::size_t>(first->latency())) > kProcessedChangeDb);
        auto second = make(sr, 5.0f);
        CHECK(firstBitDifference(ref, runAutomated(*second, a.x, {512}, a.changes)) == -1);
        first->setShift(5.0f);
        first->setMix(1.0f);
        first->reset();
        CHECK(firstBitDifference(ref, runAutomated(*first, a.x, {512}, a.changes)) == -1);
        for (const std::vector<std::size_t>& blocks :
             {std::vector<std::size_t>{1}, {17}, {64}, {1031}, {1, 0, 63, 511, 512, 513, 2048, 7}}) {
            auto f = make(sr, 5.0f);
            INFO("block " << blocks.front() << " (" << blocks.size() << " sizes)");
            CHECK(firstBitDifference(ref, runAutomated(*f, a.x, blocks, a.changes)) == -1);
        }
    }
}

TEST_CASE("FormantShifter: output does not depend on heap contents", "[formant]") {
    if (!heapFillActive())
        WARN("heap fill is compiled out in this build (sanitizer): only the repeat "
             "run is checked");
    for (const double sr : {48000.0, 192000.0}) {
        const auto a = automated(sr);
        auto clean = make(sr, 5.0f);
        const auto ref = runAutomated(*clean, a.x, {64}, a.changes);
        CHECK(changeDb(a.x, ref, static_cast<std::size_t>(clean->latency())) > kProcessedChangeDb);
        for (const std::uint8_t byte : {std::uint8_t{0xFF}, std::uint8_t{0x5A}}) {
            std::vector<float> y;
            {
                const HeapFillScope fill(byte);
                auto f = make(sr, 5.0f);
                y = runAutomated(*f, a.x, {64}, a.changes);
            }
            INFO("sr " << sr << " fill " << static_cast<int>(byte));
            CHECK(firstBitDifference(ref, y) == -1);
        }
    }
}

TEST_CASE("FormantShifter: latency is constant and inside the alignment budget", "[formant]") {
    for (const double sr : kRates) {
        INFO("sr " << sr);
        auto f = make(sr, 0.0f);
        const int latency = f->latency();
        INFO("latency " << latency);
        REQUIRE(latency >= 0);
        CHECK(static_cast<double>(latency) <= kMaxLatencySeconds * sr);
        if (sr == 192000.0) CHECK(latency <= kMaxLatencyAt192k);
        std::vector<float> buffer = noise(4096, 0.5f);
        for (const float st : {-24.0f, 0.0f, 24.0f, 7.0f}) {
            f->setShift(st);
            f->setMix(st > 0.0f ? 1.0f : 0.0f);
            for (const std::size_t n : {std::size_t{0}, std::size_t{1}, std::size_t{64}, std::size_t{4096}}) {
                f->process(buffer.data(), n);
                CHECK(f->latency() == latency);
            }
        }
        f->reset();
        CHECK(f->latency() == latency);
        for (const int maxBlock : {16, 4096}) CHECK(make(sr, -5.0f, 0.3f, maxBlock)->latency() == latency);

        std::vector<float> impulse(static_cast<std::size_t>(latency) + 256, 0.0f);
        impulse[0] = 1.0f;
        std::vector<float> expected(impulse.size(), 0.0f);
        expected[static_cast<std::size_t>(latency)] = 1.0f;
        CHECK(run(sr, 7.0f, impulse, 0.0f).y == expected);
        const auto x = sawVowelA(110.0, sr, samples(0.3, sr)).render();
        CHECK(processed(x, run(sr, 7.0f, x)));
    }
}

TEST_CASE("FormantShifter: mix 0 and settled shift 0 return the delayed input "
          "bit for bit",
          "[formant]") {
    for (const double sr : {44100.0, 48000.0, 192000.0}) {
        auto x = noise(samples(0.6, sr), 0.7f, 21u);
        for (std::size_t i = 5; i < x.size(); i += 97) x[i] = -0.0f;
        for (std::size_t i = 11; i < x.size(); i += 1009) x[i] = 1e-41f; // a subnormal is a bit pattern too
        const auto delayed = [&](std::size_t latency) {
            std::vector<float> d(x.size(), 0.0f);
            std::copy(x.begin(), x.end() - static_cast<std::ptrdiff_t>(latency),
                      d.begin() + static_cast<std::ptrdiff_t>(latency));
            return d;
        };
        struct Setting {
            float shift, mix;
        };
        for (const Setting s : {Setting{7.0f, 0.0f}, Setting{0.0f, 1.0f}, Setting{0.0f, 0.5f}, Setting{-0.0f, 1.0f}}) {
            for (const std::vector<std::size_t>& blocks : {std::vector<std::size_t>{64}, {1, 511, 2000}}) {
                auto f = make(sr, s.shift, s.mix);
                const auto latency = static_cast<std::size_t>(f->latency());
                const auto y = runAutomated(*f, x, blocks);
                INFO("sr " << sr << " shift " << s.shift << " mix " << s.mix << " block " << blocks.front());
                CHECK(firstBitDifference(y, delayed(latency)) == -1);
            }
        }
        // Back to a settled bypass after processing: shift to 0, then (separately) mix to 0.
        const auto v = sawVowelA(110.0, sr, samples(0.6, sr)).render();
        for (const Change back : {Change{samples(0.2, sr), 0.0f, 1.0f}, Change{samples(0.2, sr), 7.0f, 0.0f}}) {
            auto f = make(sr, 7.0f);
            const auto latency = static_cast<std::size_t>(f->latency());
            const auto y = runAutomated(*f, v, {64}, {back});
            const auto from = back.at + samples(0.25, sr);
            INFO("sr " << sr << " back to shift " << back.shift << " mix " << back.mix);
            CHECK(firstBitDifference({y.begin() + static_cast<std::ptrdiff_t>(from), y.end()},
                                     {v.begin() + static_cast<std::ptrdiff_t>(from - latency),
                                      v.end() - static_cast<std::ptrdiff_t>(latency)}) == -1);
            // Non-vacuity: before the change the block was processing.
            const std::vector<float> head(y.begin(), y.begin() + static_cast<std::ptrdiff_t>(back.at));
            CHECK(changeDb(v, head, latency) > kProcessedChangeDb);
        }
    }
}

// ---- time behaviour ----

TEST_CASE("FormantShifter: nothing before the onset", "[formant]") {
    for (const double sr : {48000.0, 192000.0}) {
        const std::size_t half = samples(0.5, sr), n = samples(1.0, sr);
        for (const std::size_t onset : {half, half + 37, half + 101}) {
            std::vector<float> burst(n, 0.0f);
            const auto hiss = noise(samples(0.2, sr), 0.6f, 8u);
            std::copy(hiss.begin(), hiss.end(), burst.begin() + static_cast<std::ptrdiff_t>(onset));
            for (const auto& x : {burst, kickAt(sr, n, onset)}) {
                for (const float st : {-12.0f, 3.0f, 12.0f}) {
                    const auto r = run(sr, st, x);
                    const std::size_t first = onset + r.latency;
                    INFO("sr " << sr << " onset " << onset << " shift " << st);
                    CHECK(peakIn(r.y, 0, first) == 0.0f);
                    CHECK(allFinite(r.y));
                    CHECK(processesVowel(sr, st));
                }
            }
        }
    }
}

TEST_CASE("FormantShifter: kick-like input stays finite and bounded, tail goes "
          "silent",
          "[formant]") {
    for (const double sr : {48000.0, 96000.0}) {
        const auto x = kickAt(sr, samples(kKickBurstSeconds + 0.75, sr));
        std::size_t last = 0;
        for (std::size_t i = 0; i < x.size(); ++i)
            if (x[i] != 0.0f) last = i;
        const float in = peakAbs(x);
        for (const float st : {-24.0f, -12.0f, -3.0f, 3.0f, 7.0f, 12.0f, 24.0f}) {
            const auto r = run(sr, st, x);
            INFO("sr " << sr << " shift " << st << ": peak " << peakAbs(r.y) << " for input " << in);
            REQUIRE(allFinite(r.y));
            CHECK(peakAbs(r.y) <= (std::abs(st) <= 12.0f ? kPeakGain : kPeakGainExtreme) * in);
            CHECK(peakIn(r.y, last + samples(0.5, sr), r.y.size()) < kSilentBelow);
            CHECK(processesVowel(sr, st));
        }
    }
}

// ---- moving and out-of-band tones ----

namespace {

/// Exponential sweep from f0 to f1 at `octavesPerSecond`, then f1 held for 0.25 s, level 0.5: a sine
/// or a tanh-driven sine (drive 4), sustained or decaying with a time constant of 0.1 s.
std::vector<float> sweptTone(double sr, double f0, double f1, double octavesPerSecond, bool driven, bool decaying) {
    const double glide = std::abs(std::log2(f1 / f0)) / octavesPerSecond, direction = f1 < f0 ? -1.0 : 1.0;
    std::vector<float> x(samples(glide + 0.25, sr));
    double phase = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double t = static_cast<double>(i) / sr;
        const double v = driven ? std::tanh(4.0 * std::sin(phase)) / std::tanh(4.0) : std::sin(phase);
        x[i] = static_cast<float>(0.5 * v * (decaying ? std::exp(-t / 0.1) : 1.0));
        const double f = t < glide ? f0 * std::exp2(direction * octavesPerSecond * t) : f1;
        phase = std::fmod(phase + 2.0 * std::numbers::pi * f / sr, 2.0 * std::numbers::pi);
    }
    return x;
}

/// The largest output peak over input peak of a group of cells.
struct WorstGain {
    double gain = 0.0;
    std::string cell = "none";
    int cells = 0, over = 0;

    void add(double sr, float shift, const std::vector<float>& x, const std::string& name) {
        const auto r = run(sr, shift, x);
        const double g = allFinite(r.y) ? static_cast<double>(peakAbs(r.y)) / peakAbs(x) : 1e30;
        ++cells;
        if (g > kPeakGain) ++over;
        if (g > gain) {
            gain = g;
            cell = name + ", shift " + std::to_string(static_cast<int>(shift)) + ", " + std::to_string(static_cast<int>(sr)) + " Hz";
        }
    }
};

std::string sweepName(double f0, double f1, double rate, bool driven, bool decaying) {
    return std::to_string(static_cast<int>(f0)) + " to " + std::to_string(static_cast<int>(f1)) + " Hz at " +
           std::to_string(static_cast<int>(rate)) + " oct/s, " + (driven ? "tanh" : "sine") + (decaying ? ", decaying" : ", sustained");
}

} // namespace

namespace {

/// The 48 kHz grid: log sweeps down to a held 50 Hz from five starts at four rates, and one upward.
void sweepGrid(WorstGain& worst, bool decaying) {
    for (const bool driven : {false, true}) {
        const auto add = [&](double f0, double f1, double rate) {
            const auto x = sweptTone(48000.0, f0, f1, rate, driven, decaying);
            for (const float st : {-12.0f, -7.0f, -4.0f, -3.0f, 3.0f, 7.0f, 12.0f})
                worst.add(48000.0, st, x, sweepName(f0, f1, rate, driven, decaying));
        };
        for (const double f0 : {300.0, 500.0, 800.0, 1500.0, 3000.0})
            for (const double rate : {4.0, 10.0, 20.0, 40.0}) add(f0, 50.0, rate);
        add(50.0, 800.0, 10.0);
    }
}

void checkBounded(const char* group, const WorstGain& w) {
    INFO(group << ": " << w.over << " of " << w.cells << " cells over " << kPeakGain << "x; worst " << w.gain << "x in " << w.cell);
    CHECK(w.gain <= kPeakGain);
}

} // namespace

TEST_CASE("FormantShifter: sweeps stay bounded while the envelope moves", "[formant]") {
    WorstGain sweeps, tones;
    sweepGrid(sweeps, false);
    // Steady tones far from any formant: sine and square at a quarter of the rate, and Nyquist.
    for (const double sr : {48000.0, 96000.0}) {
        std::vector<float> sineQuarter(samples(0.5, sr)), squareQuarter(sineQuarter.size()), nyquist(sineQuarter.size());
        for (std::size_t i = 0; i < sineQuarter.size(); ++i) {
            constexpr float kQuarter[4] = {0.0f, 0.5f, 0.0f, -0.5f};
            sineQuarter[i] = kQuarter[i % 4];
            squareQuarter[i] = i % 4 < 2 ? 0.5f : -0.5f;
            nyquist[i] = i % 2 == 0 ? 0.5f : -0.5f;
        }
        for (const float st : {-7.0f, -3.0f, 3.0f, 7.0f}) {
            tones.add(sr, st, sineQuarter, "sine at sr/4");
            tones.add(sr, st, squareQuarter, "square at sr/4");
            tones.add(sr, st, nyquist, "Nyquist tone");
        }
    }
    checkBounded("sustained sweeps at 48 kHz", sweeps);
    checkBounded("steady out-of-band tones", tones);
    CHECK(processesVowel(48000.0, -3.0f));
    CHECK(processesVowel(48000.0, 3.0f));
}

TEST_CASE("FormantShifter: sweeps stay bounded while the envelope moves, decaying and at other rates", "[formant]") {
    WorstGain sweeps, rates;
    sweepGrid(sweeps, true);
    for (const double sr : {44100.0, 96000.0, 192000.0}) {
        for (const double f0 : {500.0, 800.0}) {
            for (const double rate : {10.0, 20.0}) {
                const auto x = sweptTone(sr, f0, 50.0, rate, false, false);
                for (const float st : {-3.0f, 3.0f}) rates.add(sr, st, x, sweepName(f0, 50.0, rate, false, false));
            }
        }
    }
    checkBounded("decaying sweeps at 48 kHz", sweeps);
    checkBounded("sustained sweeps at the other rates", rates);
    CHECK(processesVowel(48000.0, -3.0f));
    CHECK(processesVowel(48000.0, 3.0f));
}

namespace {

void tenSecondTail(double sr) {
    const std::size_t head = samples(1.0, sr);
    auto x = whisperA(sr, head).render();
    x.resize(head + samples(10.0, sr), 0.0f);
    const CallerDenormalsOn on;
    for (const float st : {-12.0f, 3.0f, 12.0f}) {
        const auto r = run(sr, st, x);
        INFO("sr " << sr << " shift " << st);
        CHECK(allFinite(r.y));
        CHECK_FALSE(anySubnormal(r.y));
        CHECK(peakIn(r.y, r.y.size() - 4800, r.y.size()) < kSilentBelow);
        CHECK(processed(x, r));
    }
}

} // namespace

TEST_CASE("FormantShifter: 10 s tail without subnormals", "[formant]") { tenSecondTail(48000.0); }

TEST_CASE("FormantShifter: 10 s tail without subnormals at 96 and 192 kHz", "[formant][slow]") {
    tenSecondTail(96000.0);
    tenSecondTail(192000.0);
}

TEST_CASE("FormantShifter: a steady low sine gets no spurious components", "[formant]") {
    const double sr = 48000.0;
    for (const double hz : {50.0, 43.7}) {
        const auto x = sine(hz, sr, samples(2.6, sr), 0.5);
        for (const float st : {3.0f, -3.0f, 12.0f}) {
            const auto r = run(sr, st, x);
            const double db = spuriousDb(r.y, r.latency + samples(0.5, sr), samples(2.0, sr), hz, sr);
            INFO(hz << " Hz shift " << st << ": " << db << " dB");
            CHECK(db <= kSpuriousLimitDb);
            // A filter changes at least a few bits of a tone; a block that does
            // nothing changes none.
            std::vector<float> d(x.size(), 0.0f);
            std::copy(x.begin(), x.end() - static_cast<std::ptrdiff_t>(r.latency),
                      d.begin() + static_cast<std::ptrdiff_t>(r.latency));
            CHECK(firstBitDifference(r.y, d) != -1);
        }
    }
}

TEST_CASE("FormantShifter: 60 dB level steps stay bounded", "[formant]") {
    const double sr = 48000.0;
    const std::size_t segment = samples(0.25, sr);
    const auto x = levelSteps(sawVowelA(110.0, sr, 8 * segment).render(), segment);
    const float loud = peakIn(x, segment, 2 * segment), quiet = peakIn(x, 2 * segment, 3 * segment);
    // The contract names no shift. Downward shifts stop at -7 st: lowered
    // formants ring longer, and an ideal time-invariant shifter is already at 8x
    // the quiet peak 50 ms after the step at -12 st.
    for (const float st : {-7.0f, 3.0f, 12.0f}) {
        const auto r = run(sr, st, x);
        INFO("shift " << st);
        REQUIRE(allFinite(r.y));
        CHECK(peakAbs(r.y) <= kPeakGain * loud);
        for (std::size_t k = 2; k < 8; k += 2) { // quiet segments that follow a loud one
            const float after = peakIn(r.y, k * segment + samples(0.05, sr) + r.latency, (k + 1) * segment + r.latency);
            INFO("step down at segment " << k << ": " << after << " for quiet input " << quiet);
            CHECK(after <= kPeakGain * quiet);
        }
        CHECK(processed(x, r));
    }
}

TEST_CASE("FormantShifter: no drift on DC over 10 s", "[formant]") {
    const double sr = 48000.0;
    const std::size_t n = samples(10.0, sr), second = samples(1.0, sr);
    // The noise repeats every second: with fresh noise the one-second means of
    // the input itself differ by about 1e-3, ten times the limit.
    auto mixed = whisperA(sr, n, second).render();
    for (float& v : mixed) v += 0.5f;
    const std::vector<float> flat(n, 0.5f);
    for (const float st : {3.0f, -12.0f}) {
        for (const auto* x : {&flat, &std::as_const(mixed)}) {
            const auto r = run(sr, st, *x);
            INFO("shift " << st << (x == &flat ? " DC" : " DC + whisper_a"));
            REQUIRE(allFinite(r.y));
            CHECK(peakAbs(r.y) <= kPeakGain * peakAbs(*x));
            double lo = 1e9, hi = -1e9;
            for (std::size_t s = 2; s < 10; ++s) {
                double m = 0.0;
                for (std::size_t i = s * second; i < (s + 1) * second; ++i) m += r.y[i];
                m /= static_cast<double>(second);
                lo = std::min(lo, m);
                hi = std::max(hi, m);
            }
            INFO("one-second means from " << lo << " to " << hi);
            CHECK(hi - lo <= kDcDrift);
            if (x != &flat) CHECK(processed(*x, r));
        }
    }
}

// ---- parameters and input ----

TEST_CASE("FormantShifter: shift and mix steps do not click", "[formant]") {
    const double sr = 48000.0;
    const auto x = softA55(sr, samples(1.2, sr)).render();
    struct Step {
        Change from, to;
    };
    for (const Step s : {Step{{0, 0.0f, 1.0f}, {0, 7.0f, 1.0f}}, Step{{0, 7.0f, 1.0f}, {0, -12.0f, 1.0f}},
                         Step{{0, 7.0f, 0.0f}, {0, 7.0f, 1.0f}}, Step{{0, 7.0f, 1.0f}, {0, 7.0f, 0.0f}},
                         Step{{0, 7.0f, 1.0f}, {0, 0.0f, 1.0f}}}) {
        const auto g = glide<FormantShifter>(sr, x, s.from, s.to, kConvergeSeconds);
        INFO("shift " << s.from.shift << " to " << s.to.shift << ", mix " << s.from.mix << " to " << s.to.mix << ": step "
                      << g.step << " settled " << g.settled << " error " << g.error << " change " << g.change);
        REQUIRE(g.change > 0.01f);
        CHECK(g.step <= kClickRatio * g.settled);
        CHECK(g.error <= kConvergeError);
    }
}

TEST_CASE("FormantShifter: the return to shift 0 fades into the bypass", "[formant]") {
    // Once the shift is back at 0 the block hands over from its filter to the plain delay with a
    // crossfade over one hop. On a low sine the two still differ then: without the fade the output
    // jumps at the hand-over. Read as the largest step of the difference from the plain delay (which
    // the sine's own slope does not hide), against the sine's largest step.
    const double sr = 48000.0;
    const std::size_t c = samples(0.5, sr);
    const auto x = sine(50.0, sr, samples(1.2, sr), 0.5);
    auto f = make(sr, 7.0f);
    const auto latency = static_cast<std::size_t>(f->latency());
    const auto y = runAutomated(*f, x, {64}, {Change{c, 0.0f, 1.0f}});
    REQUIRE(allFinite(y));
    std::vector<float> extra(y.size(), 0.0f);
    for (std::size_t i = latency; i < y.size(); ++i) extra[i] = y[i] - x[i - latency];
    const float own = maxStep(x, 1, x.size());
    const float step = maxStep(extra, c + samples(0.02, sr), extra.size());
    INFO("extra step " << step / own << " of the sine's " << own << ", while shifted " << maxStep(extra, c - samples(0.1, sr), c) / own);
    CHECK(peakIn(extra, c - samples(0.1, sr), c) > 0.01f);          // the shift was heard before
    CHECK(peakIn(extra, y.size() - samples(0.1, sr), y.size()) == 0.0f); // and the bypass is reached
    CHECK(step <= 0.25f * own); // 0.02 with the fade, 0.86 without it
}

TEST_CASE("FormantShifter: non-finite and out-of-range parameters", "[formant]") {
    const double sr = 48000.0;
    const auto x = sawVowelA(110.0, sr, samples(0.3, sr)).render();
    const auto reference = [&](float shift, float mix) {
        auto f = make(sr, shift, mix);
        return processChunked(*f, x, 64);
    };
    const auto ref = reference(3.0f, 0.8f);
    auto bad = make(sr, 3.0f, 0.8f);
    for (const float v : {kNaN, kInf, -kInf}) {
        bad->setShift(v);
        bad->setMix(v);
    }
    bad->reset();
    auto y = x;
    for (std::size_t i = 0; i < y.size(); i += 64) {
        for (const float v : {kNaN, kInf, -kInf}) {
            bad->setShift(v);
            bad->setMix(v);
        }
        bad->process(y.data() + i, std::min<std::size_t>(64, y.size() - i));
    }
    CHECK(firstBitDifference(ref, y) == -1);
    CHECK(firstBitDifference(reference(100.0f, 1.0f), reference(24.0f, 1.0f)) == -1);
    CHECK(firstBitDifference(reference(-100.0f, 1.0f), reference(-24.0f, 1.0f)) == -1);
    CHECK(firstBitDifference(reference(3.0f, 7.0f), reference(3.0f, 1.0f)) == -1);
    CHECK(firstBitDifference(reference(3.0f, -2.0f), reference(3.0f, 0.0f)) == -1);
    const auto latency = static_cast<std::size_t>(make(sr, 0.0f)->latency());
    CHECK(changeDb(x, reference(24.0f, 1.0f), latency) > kProcessedChangeDb);
}

TEST_CASE("FormantShifter: non-finite and extreme input does not latch", "[formant]") {
    const double sr = 48000.0;
    const auto poisoned = poisonedNoise(8192);
    auto zeroed = poisoned;
    for (const std::size_t i : {std::size_t{100}, std::size_t{200}, std::size_t{300}}) zeroed[i] = 0.0f;
    for (const float mix : {1.0f, 0.5f}) {
        const auto a = run(sr, 3.0f, poisoned, mix);
        const auto b = run(sr, 3.0f, zeroed, mix);
        INFO("mix " << mix);
        CHECK(allFinite(a.y));
        CHECK(firstBitDifference(a.y, b.y) == -1);
        CHECK(processesVowel(sr, 3.0f));
    }
    for (const float amplitude : {1e6f, 1e-30f, 1e-40f}) {
        const auto x = noise(8192, amplitude, 31u);
        for (const float st : {-12.0f, 3.0f}) {
            const auto r = run(sr, st, x);
            INFO("amplitude " << amplitude << " shift " << st << ": peak " << peakAbs(r.y));
            CHECK(allFinite(r.y));
            if (amplitude > 1.0f)
                CHECK(peakAbs(r.y) <= 4e6f);
            else
                CHECK_FALSE(anySubnormal(r.y));
        }
    }
}

TEST_CASE("FormantShifter: no allocation after prepare", "[formant][rt]") {
    if (!allocCounterActive()) SKIP("the allocation counter is compiled out (sanitizer build)");
    const double sr = 48000.0;
    constexpr int kMaxBlock = 256;
    const auto x = sawVowelA(110.0, sr, 4 * kMaxBlock).render();
    auto f = make(sr, 3.0f, 1.0f, kMaxBlock);
    auto buffer = x;
    const long before = audioThreadAllocations();
    {
        const AudioThreadScope audio;
        f->reset();
        for (int pass = 0; pass < 12; ++pass) {
            f->setShift(pass % 3 == 0 ? 0.0f : static_cast<float>(pass - 6) * 3.0f);
            f->setMix(pass % 4 == 0 ? 0.0f : 0.75f);
            for (const std::size_t n :
                 {std::size_t{0}, std::size_t{1}, std::size_t{64}, std::size_t{kMaxBlock}, std::size_t{4 * kMaxBlock}}) {
                std::copy(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(n), buffer.begin());
                f->process(buffer.data(), n);
            }
        }
        f->reset();
    }
    CHECK(audioThreadAllocations() == before);
    const auto y = sawVowelA(110.0, sr, samples(0.2, sr)).render();
    CHECK(processed(y, run(sr, 7.0f, y)));
}

// ---- gaps the evaluation found ----

TEST_CASE("FormantShifter: huge input samples do not latch", "[formant]") {
    // A float above 2^126 has no normal reciprocal: a level taken as 1 / peak flushes to 0.
    const double sr = 48000.0;
    const std::size_t at = samples(0.1, sr) + 7, again = samples(2.0, sr);
    const auto x = sawVowelA(110.0, sr, samples(2.5, sr)).render();
    for (const float mix : {1.0f, 0.5f}) {
        const auto clean = processChunked(*make(sr, 3.0f, mix), x, 128);
        CHECK(changeDb(x, clean, static_cast<std::size_t>(make(sr, 3.0f)->latency())) > kProcessedChangeDb);
        for (const Garbage& g : kGarbage) {
            const auto y = processChunked(*make(sr, 3.0f, mix), withGarbage(x, g, at), 128);
            float error = 0.0f;
            for (std::size_t i = again; i < y.size(); ++i) error = worse(error, std::abs(y[i] - clean[i]));
            INFO(g.name << ", mix " << mix << ": error " << error << " from 1.9 s after it");
            CHECK(allFinite(y));
            CHECK(error <= kConvergeError);
        }
    }
    // The bypass copies every finite input, also this one.
    auto top = x;
    for (std::size_t i = at; i < top.size(); i += 997) top[i] = i % 2 == 0 ? std::numeric_limits<float>::max() : -1e38f;
    for (const Change s : {Change{0, 7.0f, 0.0f}, Change{0, 0.0f, 1.0f}}) {
        auto f = make(sr, s.shift, s.mix);
        const auto latency = static_cast<std::ptrdiff_t>(f->latency());
        const auto y = processChunked(*f, top, 128);
        CHECK(firstBitDifference({y.begin() + latency, y.end()}, {top.begin(), top.end() - latency}) == -1);
    }
}

TEST_CASE("FormantShifter: non-finite input around the bypass", "[formant]") {
    const double sr = 48000.0;
    const std::size_t c = samples(0.3, sr) + 11;
    const auto x = sawVowelA(110.0, sr, samples(0.8, sr)).render();
    const auto poison = poisonAt(x, {c - 2400, c - 700, c - 330, c - 12, c - 1, c, c + 1, c + 13, c + 321, c + 600});
    // Into the bypass by shift and by mix, and out of it.
    for (const auto& [from, to] : {std::pair{Change{0, 0.0f, 1.0f}, Change{c, 7.0f, 1.0f}}, {Change{0, 7.0f, 0.0f}, Change{c, 7.0f, 1.0f}},
                                   {Change{0, 7.0f, 1.0f}, Change{c, 0.0f, 1.0f}}, {Change{0, 7.0f, 1.0f}, Change{c, 7.0f, 0.0f}}}) {
        INFO("shift " << from.shift << " to " << to.shift << ", mix " << from.mix << " to " << to.mix);
        const auto a = runAutomated(*make(sr, from.shift, from.mix), poison.bad, {64}, {to});
        const auto b = runAutomated(*make(sr, from.shift, from.mix), poison.zeroed, {64}, {to});
        CHECK(allFinite(a));
        CHECK(firstBitDifference(a, b) == -1);
    }
}

TEST_CASE("FormantShifter: reset and prepare forget everything", "[formant]") {
    // The lengths end inside a hop, a tick and every ring buffer, and the rates change their sizes.
    const auto forget = [](double rate, std::size_t length, double sr, bool prepareAgain) {
        const auto x = automated(sr);
        auto f = make(rate, -5.0f);
        (void)processChunked(*f, noise(length, 0.7f, 3u), 128);
        if (prepareAgain) f->prepare(sr, 128);
        f->setShift(5.0f);
        f->reset();
        return firstBitDifference(runAutomated(*make(sr, 5.0f), x.x, {128}, x.changes), runAutomated(*f, x.x, {128}, x.changes));
    };
    for (const std::size_t length : {std::size_t{1}, std::size_t{37}, std::size_t{7020}, std::size_t{12345}}) {
        INFO("after " << length << " samples");
        CHECK(forget(48000.0, length, 48000.0, false) == -1);
        CHECK(forget(192000.0, length, 44100.0, true) == -1);
        CHECK(forget(44100.0, length, 192000.0, true) == -1);
    }
}

TEST_CASE("FormantShifter: no allocation on the way into and out of the bypass", "[formant][rt]") {
    if (!allocCounterActive()) SKIP("the allocation counter is compiled out (sanitizer build)");
    const double sr = 48000.0;
    const auto x = sawVowelA(110.0, sr, samples(0.3, sr)).render();
    auto f = make(sr, 3.0f, 1.0f, 128);
    const auto latency = static_cast<std::size_t>(f->latency());
    // Each setting is held until it has settled: the output proves that the block got there.
    for (const Change s : {Change{0, 0.0f, 1.0f}, Change{0, 5.0f, 1.0f}, Change{0, 5.0f, 0.0f}, Change{0, 5.0f, 1.0f}}) {
        auto y = x;
        const long before = audioThreadAllocations();
        {
            const AudioThreadScope audio;
            f->setShift(s.shift);
            f->setMix(s.mix);
            for (std::size_t i = 0; i < y.size(); i += 128) f->process(y.data() + i, std::min<std::size_t>(128, y.size() - i));
        }
        INFO("to shift " << s.shift << ", mix " << s.mix);
        CHECK(audioThreadAllocations() == before);
        const auto tail = static_cast<std::ptrdiff_t>(samples(0.05, sr)), delay = static_cast<std::ptrdiff_t>(latency);
        const bool bypassed = firstBitDifference({y.end() - tail, y.end()}, {x.end() - tail - delay, x.end() - delay}) == -1;
        CHECK(bypassed == (s.shift == 0.0f || s.mix == 0.0f));
    }
}

TEST_CASE("FormantShifter: the level follows the moved envelope", "[formant]") {
    // Noise through a one-pole low-pass at 1 kHz. The ideal shifter moves the corner: the plateau
    // below it keeps its level, the slope above it moves up or down.
    const double sr = 48000.0, corner = 1000.0;
    const std::size_t n = samples(4.5, sr);
    auto source = noiseSource(n, 3u);
    std::vector<float> x(n);
    const double g = 1.0 - std::exp(-2.0 * std::numbers::pi * corner / sr);
    double s = 0.0;
    for (std::size_t i = 0; i < n; ++i) x[i] = static_cast<float>(0.2 * (s += g * (source[i] - s)));
    const auto dry = noiseSpectrum(x, samples(0.2, sr), sr);
    for (const float st : {-12.0f, 12.0f}) {
        const auto r = run(sr, st, x);
        const auto wet = noiseSpectrum(r.y, r.latency + samples(0.2, sr), sr);
        const auto slope = [&](double f) { return -10.0 * std::log10(1.0 + (f / corner) * (f / corner)); };
        for (const double f : {150.0, 5000.0}) {
            const double got = wet.levelDb(f, 1.0) - dry.levelDb(f, 1.0), ideal = slope(f / ratio(st)) - slope(f);
            INFO("shift " << st << " at " << f << " Hz: " << got << " dB, ideal " << ideal << " dB");
            CHECK(std::abs(got - ideal) <= kLevelToleranceDb);
        }
    }
}
