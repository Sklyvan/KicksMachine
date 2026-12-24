// ResonatorBank (feature P3-DSP-010): tuning to harmonics and scales, impulse-response peaks within
// 1 cent, SIMD paths against the scalar reference, robustness. BRIEF 6.1, DECISIONS D-055.
#include "dsp/ResonatorBank.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <string>
#include <cstddef>
#include <atomic>
#include <memory>
#include <numbers>
#include <thread>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

std::unique_ptr<ResonatorBank> make(double sr, double f0, int count, float decay, simd::Path p = simd::best()) {
    auto b = std::make_unique<ResonatorBank>();
    b->prepare(sr, 256);
    b->setNoteHz(static_cast<float>(f0));
    b->setCount(count);
    b->setDecay(decay);
    b->setMix(1.0f);
    b->setSimdPath(p);
    // The whole-bank solve runs off the audio path (D-176): an engine calls updateCoefficients()
    // (or publishes a design) from a non-real-time thread; reset() and process() never solve.
    b->updateCoefficients();
    b->reset();
    return b;
}

double cents(double f, double ref) { return 1200.0 * std::log2(f / ref); }

/// Worst deviation (cents) of the impulse-response peaks from the tuned frequencies.
double worstPeakCents(ResonatorBank& b, double sr, std::size_t len) {
    const auto h = impulseResponse(b, len, 256);
    double worst = 0.0;
    for (int i = 0; i < b.count(); ++i) {
        const double f = b.resonatorHz(i);
        if (f >= 0.45 * sr) continue;
        const double pk = refinePeakHz(h, sr, f * 0.99, f * 1.01);
        UNSCOPED_INFO("resonator " << i << " tuned " << f << " Hz, peak " << pk << " Hz, " << cents(pk, f) << " cents");
        worst = std::max(worst, std::abs(cents(pk, f)));
    }
    return worst;
}

} // namespace

TEST_CASE("Resonator bank: harmonic and scale tuning", "[resonator]") {
    ResonatorBank b;
    b.prepare(48000.0, 64);
    b.setNoteHz(55.0f);
    b.setCount(32);
    b.setTuning(ResonatorTuning::Harmonic);
    for (int i = 0; i < 32; ++i) CHECK(b.resonatorHz(i) == 55.0 * (i + 1));

    b.setTuning(ResonatorTuning::Scale);
    b.setScale(ResonatorScale::NaturalMinor); // 0 2 3 5 7 8 10
    const int minor[] = {0, 2, 3, 5, 7, 8, 10};
    for (int i = 0; i < 32; ++i) {
        const double semis = 12.0 * (i / 7) + minor[i % 7];
        CHECK(std::abs(cents(b.resonatorHz(i), 55.0 * std::pow(2.0, semis / 12.0))) < 1e-9);
    }
    b.setScale(ResonatorScale::Chromatic);
    CHECK(std::abs(cents(b.resonatorHz(13), 55.0 * std::pow(2.0, 13.0 / 12.0))) < 1e-9);
    b.setScale(ResonatorScale::MinorPentatonic); // 0 3 5 7 10
    CHECK(std::abs(cents(b.resonatorHz(6), 55.0 * std::pow(2.0, 15.0 / 12.0))) < 1e-9);
}

TEST_CASE("Resonator bank: a single resonator peaks at its tuned frequency within 1 cent", "[resonator]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (int note : {29, 36, 45, 57, 69, 84, 100}) {
            const double f = midiHz(note);
            auto b = make(sr, f, 1, 0.5f);
            const auto h = impulseResponse(*b, static_cast<std::size_t>(1.2 * sr), 256);
            const double pk = refinePeakHz(h, sr, f * 0.98, f * 1.02);
            INFO("sr " << sr << " note " << note << " peak " << pk << " tuned " << f);
            CHECK(std::abs(cents(pk, f)) <= 1.0);
        }
    }
}

TEST_CASE("Resonator bank: impulse response peaks at the tuned frequencies within 1 cent", "[resonator]") {
    // Whole bank at once. Neighbouring skirts pull composite peaks (D-055); the centres are
    // pre-compensated for that (D-059). The hard settings are in the whole-bank test below.
    SECTION("32 harmonics of A2, T60 1 s, 48 kHz") {
        auto b = make(48000.0, 110.0, 32, 1.0f);
        CHECK(worstPeakCents(*b, 48000.0, 2 * 48000) <= 1.0);
    }
    SECTION("16 harmonics of F1, T60 2 s, 48 kHz") {
        auto b = make(48000.0, midiHz(29), 16, 2.0f);
        CHECK(worstPeakCents(*b, 48000.0, 4 * 48000) <= 1.0);
    }
    SECTION("24 harmonics of C3, T60 1 s, 96 kHz") {
        auto b = make(96000.0, midiHz(48), 24, 1.0f);
        CHECK(worstPeakCents(*b, 96000.0, 2 * 96000) <= 1.0);
    }
}

TEST_CASE("Resonator bank: SIMD result equals scalar reference within 1e-6", "[resonator][simd]") {
    const auto in = noise(16384, 1.0f, 31u);
    for (int count : {1, 5, 16, 27, 32}) {
        for (auto tuning : {ResonatorTuning::Harmonic, ResonatorTuning::Scale}) {
            auto ref = make(48000.0, 55.0, count, 0.4f, simd::Path::Scalar);
            ref->setTuning(tuning);
            ref->setTilt(-3.0f);
            const auto yr = processChunked(*ref, in, 128);
            REQUIRE(allFinite(yr));
            for (auto p : simd::kAllPaths) {
                if (!simd::isAvailable(p)) continue;
                auto b = make(48000.0, 55.0, count, 0.4f, p);
                REQUIRE(b->simdPath() == p);
                b->setTuning(tuning);
                b->setTilt(-3.0f);
                INFO("path " << simd::name(p) << " count " << count);
                CHECK(maxAbsDiff(yr, processChunked(*b, in, 128)) <= 1e-6f);
            }
        }
    }
}

TEST_CASE("Resonator bank: block-size independence across sample rates", "[resonator]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        const auto in = noise(20000, 0.5f, 4u);
        auto ref = make(sr, 73.4, 32, 0.3f);
        ref->setMix(0.7f);
        const auto yr = processChunked(*ref, in, 64);
        REQUIRE(allFinite(yr));
        for (std::size_t block : {1u, 17u, 64u, 1031u}) {
            auto b = make(sr, 73.4, 32, 0.3f);
            b->setMix(0.7f);
            INFO("sr " << sr << " block " << block);
            CHECK(maxAbsDiff(yr, processChunked(*b, in, block)) == 0.0f);
        }
    }
}

TEST_CASE("Resonator bank: extreme inputs, muted top resonators, no DC drift", "[resonator]") {
    for (float v : {1.0e6f, 1.0e-30f, 1.0e-40f, 0.0f}) {
        auto b = make(48000.0, 55.0, 32, ResonatorBank::kMaxDecay);
        std::vector<float> x(48000, v);
        x[0] = -v;
        const auto y = processChunked(*b, x, 256);
        INFO("value " << v);
        CHECK(allFinite(y));
        if (std::fpclassify(v) != FP_SUBNORMAL) CHECK_FALSE(anySubnormal(y)); // a subnormal input may pass the dry path
    }
    // 32 harmonics of 2 kHz at 44.1 kHz: everything above 0.45 fs is muted, nothing blows up.
    auto hi = make(44100.0, 2000.0, 32, 1.0f);
    const auto yh = processChunked(*hi, noise(44100, 1.0f, 6u), 128);
    CHECK(allFinite(yh));
    CHECK(peakAbs(yh) < 50.0f);

    auto b = make(48000.0, 55.0, 32, 0.5f);
    const auto y = processChunked(*b, noise(480000, 0.5f, 12u), 32);
    CHECK(allFinite(y));
    CHECK(peakAbs(y) < 50.0f);
    CHECK(std::abs(mean(y)) < 1e-3);
}

namespace {

/// Smallest spacing (Hz) between neighbouring audible resonators over their bandwidth in Hz,
/// ln(1000) / (pi T60), which is the same for every resonator (D-055, D-059).
double spacingOverBandwidth(const ResonatorBank& b, double sr, double t60) {
    double smin = 1e300;
    for (int i = 1; i < b.count(); ++i) {
        if (b.resonatorHz(i) >= 0.45 * sr) break;
        smin = std::min(smin, b.resonatorHz(i) - b.resonatorHz(i - 1));
    }
    return smin / (std::log(1000.0) / (std::numbers::pi * t60));
}

std::unique_ptr<ResonatorBank> makeTuned(double sr, double f0, ResonatorTuning tuning, ResonatorScale scale, float t60,
                                         float tilt = 0.0f, int count = 32) {
    auto b = make(sr, f0, count, t60);
    b->setTuning(tuning);
    b->setScale(scale);
    b->setTilt(tilt);
    b->updateCoefficients(); // non-real-time solve (D-176)
    b->reset();
    return b;
}

/// Q of the lowest resonator, pi f T60 / ln(1000): the lowest Q of the bank (Q grows with f).
double lowestQ(const ResonatorBank& b, double t60) { return std::numbers::pi * b.resonatorHz(0) * t60 / std::log(1000.0); }

/// The resolvable region of the acceptance as amended (D-176, contract P3-DSP-010): neighbours at
/// least 0.6 bandwidths apart, tilt within +-6 dB/oct and the lowest resonator's Q at least 1.4;
/// or, without tilt, neighbours at least 0.75 bandwidths apart (any Q). Outside it a resonator's
/// peak can lack a maximum of its own (merged into a neighbour's skirt), and an independent
/// solver does not resolve it either (checked in the slow test "whole-bank peaks within 1 cent
/// with tilt, inside the resolvable region").
bool inResolvableRegion(double spacing, double tilt, double q0) {
    if (tilt == 0.0 && spacing >= 0.75) return true;
    return spacing >= 0.6 && std::abs(tilt) <= 6.0 && q0 >= 1.4;
}

} // namespace

TEST_CASE("Resonator bank: whole-bank peaks within 1 cent at the hard settings (compensated)", "[resonator][tuning]") {
    // Neighbouring skirts pull the composite peaks off the resonator centres (1.6 cents for 32
    // harmonics of F1 at T60 1 s before D-059). The bank pre-compensates its centres so the peaks
    // of the whole impulse response land on the tuned frequencies.
    struct Case { const char* name; double sr, f0; ResonatorTuning tuning; ResonatorScale scale; float t60; };
    const auto H = ResonatorTuning::Harmonic, S = ResonatorTuning::Scale;
    for (const auto c : {Case{"32 harmonics of F1, T60 1 s", 48000.0, midiHz(29), H, ResonatorScale::Chromatic, 1.0f},
                         Case{"32 harmonics of F1, T60 0.1 s", 48000.0, midiHz(29), H, ResonatorScale::Chromatic, 0.1f},
                         Case{"chromatic from F1, T60 1 s", 48000.0, midiHz(29), S, ResonatorScale::Chromatic, 1.0f},
                         Case{"natural minor from A1, T60 0.5 s", 48000.0, midiHz(33), S, ResonatorScale::NaturalMinor, 0.5f},
                         Case{"whole tone from F1, T60 0.5 s", 48000.0, midiHz(29), S, ResonatorScale::WholeTone, 0.5f},
                         Case{"minor pentatonic from A2, T60 0.25 s", 48000.0, midiHz(45), S, ResonatorScale::MinorPentatonic, 0.25f},
                         Case{"chromatic from C3, T60 0.3 s, 96 kHz", 96000.0, midiHz(48), S, ResonatorScale::Chromatic, 0.3f}}) {
        auto b = makeTuned(c.sr, c.f0, c.tuning, c.scale, c.t60);
        INFO(c.name << ": spacing / bandwidth " << spacingOverBandwidth(*b, c.sr, c.t60));
        REQUIRE(spacingOverBandwidth(*b, c.sr, c.t60) >= 0.75);
        CHECK(b->peaksResolved());
        const auto len = static_cast<std::size_t>(std::max(2.5 * c.t60, 0.3) * c.sr);
        CHECK(worstPeakCents(*b, c.sr, len) <= 1.0);
    }
}

TEST_CASE("Resonator bank: resolvable boundary, spacing at least 0.6 bandwidths", "[resonator][tuning]") {
    // Every tuning, F1 to C3, T60 0.1 to 1 s: when neighbours are at least 0.6 bandwidths apart
    // (the lowest Q is 2 or more here) the compensation resolves every peak (D-059, D-176
    // amended; 0.75 before the bracketed peak search).
    const ResonatorScale scales[] = {ResonatorScale::Chromatic, ResonatorScale::Major, ResonatorScale::NaturalMinor,
                                     ResonatorScale::HarmonicMinor, ResonatorScale::Phrygian, ResonatorScale::MinorPentatonic,
                                     ResonatorScale::MajorPentatonic, ResonatorScale::WholeTone};
    int checked = 0;
    for (int note : {29, 35, 40, 45, 48}) {
        for (float t60 : {0.1f, 0.2f, 0.3f, 0.5f, 0.75f, 1.0f}) {
            auto check = [&](ResonatorTuning tuning, ResonatorScale scale) {
                auto b = makeTuned(48000.0, midiHz(note), tuning, scale, t60);
                const double ratio = spacingOverBandwidth(*b, 48000.0, t60);
                if (!inResolvableRegion(ratio, 0.0, lowestQ(*b, t60))) return;
                ++checked;
                INFO("note " << note << " T60 " << t60 << " scale " << static_cast<int>(scale) << " ratio " << ratio);
                CHECK(b->peaksResolved());
            };
            check(ResonatorTuning::Harmonic, ResonatorScale::Chromatic);
            for (auto s : scales) check(ResonatorTuning::Scale, s);
        }
    }
    CHECK(checked > 100);
    // Below the boundary neighbouring peaks merge into one: no compensation can separate them,
    // and the bank says so (and keeps the plain tuning).
    auto merged = makeTuned(48000.0, midiHz(29), ResonatorTuning::Scale, ResonatorScale::Chromatic, 0.25f);
    CHECK(spacingOverBandwidth(*merged, 48000.0, 0.25) < 0.4);
    CHECK_FALSE(merged->peaksResolved());
    CHECK(allFinite(processChunked(*merged, noise(48000, 0.5f, 3u), 128)));
}

TEST_CASE("Resonator bank: non-finite parameters are ignored, NaN input does not latch", "[resonator][robust]") {
    const auto in = noise(8192, 0.5f, 19u);
    auto ref = make(48000.0, 55.0, 32, 0.5f);
    const auto yr = processChunked(*ref, in, 64);
    auto bad = make(48000.0, 55.0, 32, 0.5f);
    for (float v : {kNaN, kInf, -kInf}) {
        bad->setNoteHz(v);
        bad->setDecay(v);
        bad->setTilt(v);
        bad->setMix(v);
    }
    bad->reset();
    CHECK(bad->resonatorHz(0) == ref->resonatorHz(0));
    const auto yb = processChunked(*bad, in, 64);
    CHECK(allFinite(yb));
    CHECK(maxAbsDiff(yr, yb) == 0.0f);

    // Extreme finite tilt is limited, so no resonator gain overflows.
    auto steep = make(48000.0, 55.0, 32, 0.5f);
    steep->setTilt(1.0e30f);
    CHECK(allFinite(processChunked(*steep, in, 64)));

    auto b = make(48000.0, 55.0, 32, 0.5f);
    (void)processChunked(*b, poisonedNoise(2048), 64);
    b->reset();
    auto fresh = make(48000.0, 55.0, 32, 0.5f);
    CHECK(maxAbsDiff(processChunked(*fresh, in, 64), processChunked(*b, in, 64)) == 0.0f);
}

TEST_CASE("Resonator bank: mix 0 passes the input", "[resonator]") {
    auto b = make(48000.0, 55.0, 32, 0.5f);
    b->setMix(0.0f);
    b->reset();
    const auto in = noise(4096, 1.0f, 3u);
    CHECK(maxAbsDiff(in, processChunked(*b, in, 64)) == 0.0f);
}

namespace {

/// worstPeakCents with a shorter golden search (24 steps over 2%: about 0.002 cents).
double worstPeakCentsFast(ResonatorBank& b, double sr, std::size_t len) {
    const auto h = impulseResponse(b, len, 256);
    double worst = 0.0;
    for (int i = 0; i < b.count(); ++i) {
        const double f = b.resonatorHz(i);
        if (f >= 0.45 * sr) continue;
        const double pk = goldenMin([&](double hz) { return -dtftMag(h, hz, sr); }, f * 0.99, f * 1.01, 24);
        worst = std::max(worst, std::abs(cents(pk, f)));
    }
    return worst;
}

} // namespace

TEST_CASE("Resonator bank: whole-bank peaks within 1 cent whenever neighbours are at least 0.6 bandwidths apart",
          "[resonator][tuning]") {
    // Acceptance as reworded in the P3-DSP-010 contract (D-176 amended, BLOCKERS NOTE P3-DSP-010):
    // the impulse-response peaks of the whole bank sit within 1 cent of the tuned frequencies
    // whenever neighbouring resonators are at least 0.6 bandwidths apart (bandwidth
    // ln(1000) / (pi T60) Hz) and the lowest Q is at least 1.4 (2 or more on this grid). Measured
    // on the impulse response, every tuning, F1 to C3, no tilt; the tilted grid is the [slow]
    // case below. The boundary was 0.75 until the peak search bracketed each peak in its window.
    const ResonatorScale scales[] = {ResonatorScale::Chromatic, ResonatorScale::Major, ResonatorScale::NaturalMinor,
                                     ResonatorScale::HarmonicMinor, ResonatorScale::Phrygian, ResonatorScale::MinorPentatonic,
                                     ResonatorScale::MajorPentatonic, ResonatorScale::WholeTone};
    int checked = 0, below = 0;
    double worstAll = 0.0;
    for (int note : {29, 40, 48}) {
        for (float t60 : {0.1f, 0.2f, 0.3f, 0.5f, 1.0f}) {
            auto check = [&](ResonatorTuning tuning, ResonatorScale scale) {
                auto b = makeTuned(48000.0, midiHz(note), tuning, scale, t60);
                const double ratio = spacingOverBandwidth(*b, 48000.0, t60);
                if (!inResolvableRegion(ratio, 0.0, lowestQ(*b, t60))) {
                    ++below;
                    return;
                }
                const auto len = static_cast<std::size_t>(std::max(2.5 * t60, 0.3) * 48000.0);
                const double worst = worstPeakCentsFast(*b, 48000.0, len);
                worstAll = std::max(worstAll, worst);
                INFO("note " << note << " T60 " << t60 << " tuning " << static_cast<int>(tuning) << " scale "
                             << static_cast<int>(scale) << " spacing / bandwidth " << ratio << " worst " << worst << " cents");
                CHECK(worst <= 1.0);
                ++checked;
            };
            check(ResonatorTuning::Harmonic, ResonatorScale::Chromatic);
            for (auto s : scales) check(ResonatorTuning::Scale, s);
        }
    }
    INFO("checked " << checked << ", below the boundary " << below << ", worst " << worstAll << " cents");
    CHECK(checked >= 90); // 83 settings at 0.75 and up before; 94 from 0.6
}

TEST_CASE("Resonator bank: no tuning solve on the audio path", "[resonator][rt]") {
    // The whole-bank solve took up to 132 us inside process() (evaluator, PR #6). Now setters,
    // reset() and process() only apply the plain tuning (bounded: one tan, pow and exp2 per
    // resonator) or a design that a non-real-time thread published; the solve itself runs in
    // updateCoefficients() or ResonatorBank::design() (D-176).
    auto b = make(48000.0, midiHz(29), 32, 1.0f);
    CHECK(b->compensated());
    const auto solves = b->solveCount();
    b->setNoteHz(static_cast<float>(midiHz(33)));
    b->setDecay(0.5f);
    b->setTuning(ResonatorTuning::Scale);
    b->setScale(ResonatorScale::NaturalMinor);
    b->setTilt(-3.0f);
    b->reset();
    const auto y = processChunked(*b, noise(4096, 0.5f, 5u), 64);
    CHECK(allFinite(y));
    CHECK(b->solveCount() == solves);
    CHECK_FALSE(b->compensated()); // plain tuning until a design for these settings arrives

    // The plain tuning puts every resonator, on its own, on its tuned frequency.
    auto single = make(48000.0, 440.0, 1, 0.5f);
    single->setNoteHz(523.25f);
    single->reset();
    const auto h = impulseResponse(*single, 48000, 256);
    CHECK(std::abs(cents(refinePeakHz(h, 48000.0, 523.25 * 0.98, 523.25 * 1.02), 523.25)) <= 1.0);
}

TEST_CASE("Resonator bank: a published design is picked up at the next block, equal to the synchronous solve",
          "[resonator][rt][threads]") {
    const auto in = noise(8192, 0.5f, 23u);
    auto sync = make(48000.0, 55.0, 32, 0.4f);
    sync->setTuning(ResonatorTuning::Scale);
    sync->setScale(ResonatorScale::Chromatic);
    sync->updateCoefficients();
    sync->reset();
    const auto ys = processChunked(*sync, in, 64);

    auto bank = make(48000.0, 55.0, 32, 0.4f);
    bank->setTuning(ResonatorTuning::Scale);
    bank->setScale(ResonatorScale::Chromatic);
    const ResonatorSettings wanted = bank->settings();
    // The engine's non-real-time thread computes and publishes the design (single producer).
    std::thread producer([&] {
        auto d = std::make_unique<ResonatorDesign>();
        ResonatorBank::design(wanted, 48000.0, *d);
        bank->publishDesign(*d);
    });
    producer.join();
    bank->reset(); // note-on: picks the published design up, no solve
    CHECK(bank->compensated());
    CHECK(maxAbsDiff(ys, processChunked(*bank, in, 64)) == 0.0f);
    CHECK(bank->peaksResolved() == sync->peaksResolved());
}

TEST_CASE("Resonator bank: a stale design is never applied", "[resonator][rt]") {
    // A design for other settings (or another sample rate) is ignored: the bank keeps the plain
    // tuning for its current settings, exactly as with no design at all.
    const auto in = noise(4096, 0.5f, 29u);
    auto plain = make(48000.0, 55.0, 32, 0.4f);
    plain->setNoteHz(60.0f);
    plain->reset();
    const auto yp = processChunked(*plain, in, 64);
    REQUIRE_FALSE(plain->compensated());

    for (bool wrongRate : {false, true}) {
        auto b = make(48000.0, 55.0, 32, 0.4f);
        ResonatorSettings s = b->settings(); // 55 Hz: other settings
        if (wrongRate) s.noteHz = 60.0f;     // the right settings for another sample rate
        auto d = std::make_unique<ResonatorDesign>();
        ResonatorBank::design(s, wrongRate ? 96000.0 : 48000.0, *d);
        b->setNoteHz(60.0f);
        b->publishDesign(*d);
        b->reset();
        INFO((wrongRate ? "design for 96 kHz" : "design for 55 Hz"));
        CHECK_FALSE(b->compensated());
        CHECK(maxAbsDiff(yp, processChunked(*b, in, 64)) == 0.0f);
    }
}

TEST_CASE("Resonator bank: a published plain design replaces the solve of prepare()", "[resonator][rt]") {
    // D-553: a kick played before prepare() leaves its settings, prepare() solves for them, and the next
    // note with the same settings publishes the plain tuning. It must sound like a bank that starts there.
    const auto in = noise(4096, 0.5f, 31u);
    auto note = [&](ResonatorBank& b) {
        b.setNoteHz(43.65f);
        b.setDecay(0.4f);
        auto d = std::make_unique<ResonatorDesign>();
        ResonatorBank::design(b.settings(), 48000.0, *d, false);
        b.publishDesign(*d);
        b.reset();
        return processChunked(b, in, 64);
    };
    auto fresh = std::make_unique<ResonatorBank>();
    fresh->prepare(48000.0, 64);
    const auto want = note(*fresh);
    CHECK_FALSE(fresh->compensated());
    CHECK(maxAbsDiff(want, note(*fresh)) == 0.0f); // the same note again
    fresh->prepare(48000.0, 64);
    REQUIRE(fresh->compensated());
    CHECK(maxAbsDiff(want, note(*fresh)) == 0.0f);
    CHECK_FALSE(fresh->compensated());
}

TEST_CASE("Resonator bank: designs published while the audio thread runs", "[resonator][rt][threads]") {
    // A producer thread publishes designs for two settings while the audio thread processes and
    // switches between them. Wait-free on both sides (triple buffer); the output stays finite and,
    // once the matching design is published, the bank is compensated.
    auto b = make(48000.0, 55.0, 32, 0.4f);
    const ResonatorSettings s1 = b->settings();
    ResonatorSettings s2 = s1;
    s2.noteHz = 61.74f;
    std::atomic<bool> stop{false};
    std::thread producer([&] {
        auto d = std::make_unique<ResonatorDesign>();
        for (int i = 0; i < 40 && !stop.load(); ++i) {
            ResonatorBank::design(i % 2 == 0 ? s1 : s2, 48000.0, *d);
            b->publishDesign(*d);
        }
    });
    std::vector<float> blk(64);
    bool finite = true;
    for (int i = 0; i < 2000; ++i) {
        if (i % 50 == 0) b->setNoteHz((i / 50) % 2 == 0 ? s2.noteHz : s1.noteHz);
        for (std::size_t j = 0; j < blk.size(); ++j) blk[j] = (j == 0 && i % 100 == 0) ? 1.0f : 0.0f;
        b->process(blk.data(), blk.size());
        finite = finite && allFinite(blk);
    }
    stop.store(true);
    producer.join();
    CHECK(finite);
    auto d = std::make_unique<ResonatorDesign>();
    ResonatorBank::design(b->settings(), 48000.0, *d);
    b->publishDesign(*d);
    b->process(blk.data(), blk.size());
    CHECK(b->compensated());
}

TEST_CASE("Resonator bank: whole-bank peaks within 1 cent at the reviewed settings (spacing 0.6 to 1, tilt)",
          "[resonator][tuning]") {
    // PR #6 evaluator: below 0.75 bandwidths, and with tilt above it, the Newton peak search
    // (from the target, gated on d2 < 0) lost peaks that an independent solver resolved, e.g.
    // minor pentatonic from C1 at T60 0.3 s (spacing 0.650): 14.0 cents against 0.018; natural
    // minor from F1 at T60 0.5 s (0.663): 17.2 against 0.011; harmonics of F1 at T60 0.05 s and
    // -6 dB/oct (0.99): 8.3 against 0.012. The bracketed search and the damped rounds (D-176
    // amended) resolve them; measured on the impulse response through the kernel.
    struct Case {
        const char* name;
        int note;
        ResonatorTuning tuning;
        ResonatorScale scale;
        float t60, tilt;
        int count;
    };
    const auto H = ResonatorTuning::Harmonic, S = ResonatorTuning::Scale;
    const Case cases[] = {
        {"minor pentatonic from C1, T60 0.3 s", 24, S, ResonatorScale::MinorPentatonic, 0.3f, 0.0f, 32},
        {"natural minor from F1, T60 0.5 s", 29, S, ResonatorScale::NaturalMinor, 0.5f, 0.0f, 32},
        {"harmonics of F1, T60 0.05 s, -6 dB/oct", 29, H, ResonatorScale::Chromatic, 0.05f, -6.0f, 32},
        {"minor pentatonic from C1, T60 0.3 s, +6 dB/oct", 24, S, ResonatorScale::MinorPentatonic, 0.3f, 6.0f, 32},
        {"natural minor from F1, T60 0.5 s, -6 dB/oct", 29, S, ResonatorScale::NaturalMinor, 0.5f, -6.0f, 32},
        {"whole tone from F1, 8 resonators, T60 0.5 s, -6 dB/oct", 29, S, ResonatorScale::WholeTone, 0.5f, -6.0f, 8},
        {"phrygian from E2, T60 0.3 s, +6 dB/oct", 40, S, ResonatorScale::Phrygian, 0.3f, 6.0f, 32},
        {"major from C2, T60 0.3 s, +6 dB/oct", 36, S, ResonatorScale::Major, 0.3f, 6.0f, 32},
    };
    for (const auto& c : cases) {
        auto b = makeTuned(48000.0, midiHz(c.note), c.tuning, c.scale, c.t60, c.tilt, c.count);
        const double ratio = spacingOverBandwidth(*b, 48000.0, c.t60);
        const auto len = static_cast<std::size_t>(std::max(2.5 * c.t60, 0.3) * 48000.0);
        const double worst = worstPeakCentsFast(*b, 48000.0, len);
        INFO(c.name << ": spacing / bandwidth " << ratio << ", predicted " << b->peakErrorCents() << " cents, measured "
                    << worst << " cents");
        CHECK(ratio >= 0.6);
        CHECK(b->peaksResolved());
        CHECK(worst <= 1.0);
    }
}

namespace {

/// Independent whole-bank solver used as an oracle (D-176 amended). It shares no code with
/// ResonatorBank::design: the response comes straight from the TPT band-pass transfer function of
/// each resonator, H_j(z) = gain_j a2_j (1 - z^-2) / (1 - (2 a1_j - 2 a3_j) z^-1 + det_j z^-2) with
/// det_j = (2 a1_j - 1)(1 - 2 a3_j) + 4 a2_j^2, evaluated on the unit circle in Hz; peaks are found
/// by a 96-point scan of the window half-way to each neighbour plus a golden refinement (the
/// window edge when there is no interior maximum); the centres follow a plain fixed point damped
/// by 0.5 for up to 80 rounds. Returns the best worst-peak error in cents over the rounds in
/// which every peak was interior (infinite if none).
double independentSolveCents(const ResonatorSettings& s, double sr) {
    std::vector<double> tgt, cen, k, c;
    const double f0 = static_cast<double>(s.noteHz);
    const double tiltExp = static_cast<double>(s.tilt) / (20.0 * std::log10(2.0));
    ResonatorBank probe; // only for the tuned frequencies (resonatorHz)
    probe.setNoteHz(s.noteHz);
    probe.setCount(s.count);
    probe.setTuning(s.tuning);
    probe.setScale(s.scale);
    for (int i = 0; i < s.count; ++i) {
        const double f = probe.resonatorHz(i);
        if (f >= 0.45 * sr) break;
        tgt.push_back(f);
        cen.push_back(f);
        k.push_back(1.0 / std::max(0.5, std::numbers::pi * f * static_cast<double>(s.decay) / std::log(1000.0)));
        c.push_back(std::pow(f / f0, tiltExp));
    }
    const std::size_t m = tgt.size();
    if (m < 2) return 0.0;
    struct Coef {
        double a1, a2, a3, gain;
    };
    std::vector<Coef> cf(m);
    auto mag = [&](double hz) {
        const std::complex<double> z1 = std::polar(1.0, -2.0 * std::numbers::pi * hz / sr), z2 = z1 * z1;
        std::complex<double> h = 0.0;
        for (const auto& q : cf) {
            const double det = (2.0 * q.a1 - 1.0) * (1.0 - 2.0 * q.a3) + 4.0 * q.a2 * q.a2;
            h += q.gain * q.a2 * (1.0 - z2) / (1.0 - (2.0 * q.a1 - 2.0 * q.a3) * z1 + det * z2);
        }
        return std::abs(h);
    };
    auto peak = [&](std::size_t i, bool& interior) {
        const double lo = i > 0 ? 0.5 * (tgt[i - 1] + tgt[i]) : 0.5 * tgt[i];
        const double hi = i + 1 < m ? 0.5 * (tgt[i] + tgt[i + 1]) : 1.5 * tgt[i];
        constexpr int kScan = 96;
        std::vector<double> xs(kScan + 1), ys(kScan + 1);
        for (int j = 0; j <= kScan; ++j) {
            xs[j] = lo + (hi - lo) * j / kScan;
            ys[j] = mag(xs[j]);
        }
        int bestJ = -1;
        for (int j = 1; j < kScan; ++j)
            if (ys[j] >= ys[j - 1] && ys[j] >= ys[j + 1] &&
                (bestJ < 0 || std::abs(xs[j] - tgt[i]) < std::abs(xs[bestJ] - tgt[i])))
                bestJ = j;
        interior = bestJ >= 0;
        if (!interior) return ys[0] > ys[kScan] ? lo : hi;
        return goldenMin([&](double hz) { return -mag(hz); }, xs[bestJ - 1], xs[bestJ + 1], 70);
    };
    double best = std::numeric_limits<double>::infinity();
    for (int round = 0; round < 80; ++round) {
        for (std::size_t i = 0; i < m; ++i) {
            const double g = std::tan(std::numbers::pi * cen[i] / sr);
            const double a1 = 1.0 / (1.0 + g * (g + k[i]));
            cf[i] = {a1, g * a1, g * g * a1, k[i] * c[i]};
        }
        double worst = 0.0;
        bool all = true;
        std::vector<double> pk(m);
        for (std::size_t i = 0; i < m; ++i) {
            bool interior = false;
            pk[i] = peak(i, interior);
            all = all && interior;
            worst = std::max(worst, std::abs(1200.0 * std::log2(pk[i] / tgt[i])));
        }
        if (all) best = std::min(best, worst);
        if (all && worst < 0.005) break;
        for (std::size_t i = 0; i < m; ++i) cen[i] *= std::pow(tgt[i] / pk[i], 0.5);
    }
    return best;
}

} // namespace

TEST_CASE("Resonator bank: the independent solver agrees at the reviewed settings", "[resonator][tuning]") {
    // The oracle itself, checked on two of the evaluator's cases (both resolvable) and on a merged
    // case (chromatic from F1 at T60 0.25 s, spacing 0.30: no solver resolves it).
    ResonatorSettings s;
    s.count = 32;
    s.tuning = ResonatorTuning::Scale;
    s.scale = ResonatorScale::MinorPentatonic;
    s.noteHz = static_cast<float>(midiHz(24));
    s.decay = 0.3f;
    CHECK(independentSolveCents(s, 48000.0) <= 0.05);
    s.tuning = ResonatorTuning::Harmonic;
    s.noteHz = static_cast<float>(midiHz(29));
    s.decay = 0.05f;
    s.tilt = -6.0f;
    CHECK(independentSolveCents(s, 48000.0) <= 0.05);
    s.tuning = ResonatorTuning::Scale;
    s.scale = ResonatorScale::Chromatic;
    s.decay = 0.25f;
    s.tilt = 0.0f;
    CHECK(independentSolveCents(s, 48000.0) > 1.0);
}

TEST_CASE("Resonator bank: whole-bank peaks within 1 cent with tilt, inside the resolvable region",
          "[resonator][tuning][slow]") {
    // Tilt -6 to +6 dB/oct over F1, E2 and C3, T60 0.05 to 1 s, every tuning, spacing from 0.6
    // bandwidths. Inside the resolvable region (inResolvableRegion) the bank must resolve and
    // measure within 1 cent on the impulse response. Outside it, a resolved flag must still be
    // honest (measured within 1 cent): the flag is decided on the published float coefficients
    // (D-176 amended), and the fast test "peaksResolved() and peakErrorCents() describe the
    // published float coefficients" checks it on the settings near spacing 0.5 where float
    // rounding alone moves a peak by more than 1 cent; this grid has only a few resolved settings
    // outside the region. An unresolved setting must be unresolvable for the independent solver
    // too, so the bank never gives up on a setting that can be tuned.
    const ResonatorScale scales[] = {ResonatorScale::Chromatic, ResonatorScale::Major, ResonatorScale::NaturalMinor,
                                     ResonatorScale::HarmonicMinor, ResonatorScale::Phrygian, ResonatorScale::MinorPentatonic,
                                     ResonatorScale::MajorPentatonic, ResonatorScale::WholeTone};
    const float tilts[] = {-6.0f, -3.0f, 0.0f, 3.0f, 6.0f};
    constexpr const char* kBuckets[] = {"0.60-0.75", "0.75-1.00", "1.00-2.00", "2.00 up"};
    struct Cell {
        int n = 0;
        double worst = 0.0;
    };
    Cell table[4][5];
    int inRegion = 0, outResolved = 0, outUnresolved = 0, below = 0;
    for (int note : {29, 40, 48}) {
        for (float t60 : {0.05f, 0.15f, 0.3f, 0.6f}) {
            for (int ti = 0; ti < 5; ++ti) {
                const float tilt = tilts[ti];
                auto check = [&](ResonatorTuning tuning, ResonatorScale scale) {
                    auto b = makeTuned(48000.0, midiHz(note), tuning, scale, t60, tilt);
                    const double ratio = spacingOverBandwidth(*b, 48000.0, t60);
                    if (ratio < 0.6) {
                        ++below;
                        return;
                    }
                    const double q0 = lowestQ(*b, t60);
                    const bool region = inResolvableRegion(ratio, tilt, q0);
                    INFO("note " << note << " T60 " << t60 << " tilt " << tilt << " tuning " << static_cast<int>(tuning)
                                 << " scale " << static_cast<int>(scale) << " spacing / bandwidth " << ratio
                                 << " lowest Q " << q0);
                    if (region) CHECK(b->peaksResolved());
                    if (b->peaksResolved()) {
                        const auto len = static_cast<std::size_t>(std::max(2.5 * t60, 0.3) * 48000.0);
                        const double worst = worstPeakCentsFast(*b, 48000.0, len);
                        INFO("measured " << worst << " cents");
                        CHECK(worst <= 1.0);
                        const int bucket = ratio < 0.75 ? 0 : ratio < 1.0 ? 1 : ratio < 2.0 ? 2 : 3;
                        table[bucket][ti].n += 1;
                        table[bucket][ti].worst = std::max(table[bucket][ti].worst, worst);
                        (region ? inRegion : outResolved) += 1;
                    } else {
                        ++outUnresolved;
                        const double oracle = independentSolveCents(b->settings(), 48000.0);
                        INFO("independent solver " << oracle << " cents");
                        CHECK(oracle > 1.0);
                    }
                };
                check(ResonatorTuning::Harmonic, ResonatorScale::Chromatic);
                for (auto s : scales) check(ResonatorTuning::Scale, s);
            }
        }
    }
    std::string summary = "measured worst cents (settings) by spacing / bandwidth x tilt -6, -3, 0, +3, +6:";
    for (int bkt = 0; bkt < 4; ++bkt) {
        summary += std::string("\n  ") + kBuckets[bkt] + ":";
        for (int ti = 0; ti < 5; ++ti)
            summary += " " + std::to_string(table[bkt][ti].worst).substr(0, 6) + " (" + std::to_string(table[bkt][ti].n) + ")";
    }
    INFO(summary << "\nin region " << inRegion << ", resolved outside " << outResolved << ", unresolved (oracle agrees) "
                 << outUnresolved << ", below 0.6 " << below);
    CHECK(inRegion >= 300);
}

namespace {

/// Worst whole-bank peak error (cents) of a published design, measured on its float coefficients:
/// the transfer function of the kernel's state update, H_j(z) = gain_j a2_j (1 - z^-2) /
/// (1 - (2 a1_j - 2 a3_j) z^-1 + det_j z^-2) with det_j = (2 a1_j - 1)(1 - 2 a3_j) + 4 a2_j^2, which
/// holds for any a1, a2, a3 (not only for a consistent set), in double. Near DC at high sample
/// rates the plain form cancels (terms of order 1, a sum of order 1e-8), so it is evaluated around
/// z = 1: with e = z^-1 - 1 = -2 sin^2(w / 2) - j sin(w), the numerator is -gain a2 e (2 + e) and
/// the denominator D(1) + (2 det - tr) e + det e^2, where D(1) = 1 - tr + det =
/// 4 (a3 - a1 a3 + a2^2) and tr = 2 a1 - 2 a3. Each peak is the local maximum nearest the target in
/// the window half-way to the neighbouring targets (a 400-point scan, then a golden refinement).
/// Infinite when a resonator has no interior maximum.
double publishedPeakCents(const ResonatorDesign& d, double sr) {
    ResonatorBank probe; // only for the tuned frequencies (resonatorHz)
    probe.setNoteHz(d.settings.noteHz);
    probe.setCount(d.settings.count);
    probe.setTuning(d.settings.tuning);
    probe.setScale(d.settings.scale);
    std::vector<double> tgt;
    for (int i = 0; i < d.settings.count; ++i) {
        const double f = probe.resonatorHz(i);
        if (f >= 0.45 * sr) break;
        tgt.push_back(f);
    }
    const std::size_t m = tgt.size();
    if (m < 2) return 0.0;
    struct Section {
        double num, d0, d1, d2; // -gain a2; D(1), 2 det - tr, det
    };
    std::vector<Section> sec(m);
    for (std::size_t j = 0; j < m; ++j) {
        const double a1 = d.a1[j], a2 = d.a2[j], a3 = d.a3[j], gain = d.gain[j];
        const double tr = 2.0 * a1 - 2.0 * a3;
        const double det = (2.0 * a1 - 1.0) * (1.0 - 2.0 * a3) + 4.0 * a2 * a2;
        sec[j] = {-gain * a2, 4.0 * (a3 - a1 * a3 + a2 * a2), 2.0 * det - tr, det};
    }
    // Plain real arithmetic: std::complex products and quotients go through the NaN-checking
    // helpers without fast-math, which makes this oracle several times slower.
    auto mag = [&](double hz) {
        const double w = 2.0 * std::numbers::pi * hz / sr, sh = std::sin(0.5 * w);
        const double er = -2.0 * sh * sh, ei = -std::sin(w); // e = z^-1 - 1
        const double e2r = er * er - ei * ei, e2i = 2.0 * er * ei;
        const double pr = 2.0 * er + e2r, pi = 2.0 * ei + e2i; // e (2 + e)
        double hr = 0.0, hi = 0.0;
        for (const auto& q : sec) {
            const double nr = q.num * pr, ni = q.num * pi;
            const double dr = q.d0 + q.d1 * er + q.d2 * e2r, di = q.d1 * ei + q.d2 * e2i;
            const double den = dr * dr + di * di;
            hr += (nr * dr + ni * di) / den;
            hi += (ni * dr - nr * di) / den;
        }
        return std::sqrt(hr * hr + hi * hi);
    };
    double worst = 0.0;
    for (std::size_t i = 0; i < m; ++i) {
        const double lo = i > 0 ? 0.5 * (tgt[i - 1] + tgt[i]) : 0.5 * tgt[i];
        const double hi = i + 1 < m ? 0.5 * (tgt[i] + tgt[i + 1]) : 1.5 * tgt[i];
        constexpr int kScan = 400;
        std::vector<double> xs(kScan + 1), ys(kScan + 1);
        for (int j = 0; j <= kScan; ++j) {
            xs[j] = lo + (hi - lo) * j / kScan;
            ys[j] = mag(xs[j]);
        }
        int bestJ = -1;
        for (int j = 1; j < kScan; ++j)
            if (ys[j] >= ys[j - 1] && ys[j] >= ys[j + 1] &&
                (bestJ < 0 || std::abs(xs[j] - tgt[i]) < std::abs(xs[bestJ] - tgt[i])))
                bestJ = j;
        if (bestJ < 0) return std::numeric_limits<double>::infinity();
        const double pk = goldenMin([&](double hz) { return -mag(hz); }, xs[bestJ - 1], xs[bestJ + 1], 80);
        worst = std::max(worst, std::abs(cents(pk, tgt[i])));
    }
    return worst;
}

/// Worst peak error (cents) on the impulse response through the kernel, for settings whose peaks
/// may sit next to a neighbour's skirt: the local maximum of the DTFT nearest each target within
/// +-2% (a 40-point scan, then a golden refinement), not the maximum over that interval
/// (worstPeakCentsFast), which can run to the edge of the interval. Infinite when a resonator
/// has no local maximum there.
double kernelPeakCents(ResonatorBank& b, double sr, std::size_t len) {
    const auto h = impulseResponse(b, len, 256);
    // dtftMag in plain real arithmetic (std::complex products go through the NaN-checking helper
    // without fast-math, about ten times slower over 100,000 samples).
    auto dtftMag = [&](const std::vector<float>& x, double hz, double rate) {
        const double w = 2.0 * std::numbers::pi * hz / rate, cr = std::cos(w), ci = -std::sin(w);
        double accR = 0.0, accI = 0.0, zr = 1.0, zi = 0.0;
        for (std::size_t n = 0; n < x.size(); ++n) {
            const double v = x[n];
            accR += v * zr;
            accI += v * zi;
            const double nr = zr * cr - zi * ci;
            zi = zr * ci + zi * cr;
            zr = nr;
            if ((n & 1023) == 1023) {
                const double norm = std::sqrt(zr * zr + zi * zi);
                zr /= norm;
                zi /= norm;
            }
        }
        return std::sqrt(accR * accR + accI * accI);
    };
    double worst = 0.0;
    for (int i = 0; i < b.count(); ++i) {
        const double f = b.resonatorHz(i);
        if (f >= 0.45 * sr) continue;
        constexpr int kScan = 40;
        double xs[kScan + 1], ys[kScan + 1];
        for (int j = 0; j <= kScan; ++j) {
            xs[j] = f * (0.98 + 0.04 * j / kScan);
            ys[j] = dtftMag(h, xs[j], sr);
        }
        int bestJ = -1;
        for (int j = 1; j < kScan; ++j)
            if (ys[j] >= ys[j - 1] && ys[j] >= ys[j + 1] && (bestJ < 0 || std::abs(xs[j] - f) < std::abs(xs[bestJ] - f)))
                bestJ = j;
        if (bestJ < 0) return std::numeric_limits<double>::infinity();
        const double pk = goldenMin([&](double hz) { return -dtftMag(h, hz, sr); }, xs[bestJ - 1], xs[bestJ + 1], 30);
        worst = std::max(worst, std::abs(cents(pk, f)));
    }
    return worst;
}

} // namespace

TEST_CASE("Resonator bank: peaksResolved() and peakErrorCents() describe the published float coefficients",
          "[resonator][tuning]") {
    // PR #6 review 3: the solve converges in double, then a1, a2 and a3 are rounded to float. Near
    // spacing 0.5 bandwidths (outside the resolvable region) that rounding alone can move a peak
    // by more than 1 cent, so a flag decided on the double prediction could say "resolved" for
    // coefficients that miss. The reviewer's settings below were predicted at 0.004 to 0.92 cents
    // and measured at 1.02 to 1.93 cents (one with no maximum of its own). The flag and the error
    // must describe the coefficients that are published (D-176 amended): resolved implies the
    // measured error is within 1 cent, and the reported error matches the measured one.
    struct Case {
        double sr;
        float noteHz;
        int count;
        float t60, tilt;
        ResonatorScale scale;
    };
    const Case cases[] = {
        {384000.0, 16.4749f, 4, 0.54767f, 3.0f, ResonatorScale::MajorPentatonic},  // predicted 0.0067, measured 1.93
        {48000.0, 24.1504f, 32, 0.82854f, 0.0f, ResonatorScale::Phrygian},         // 0.918, 1.09
        {88200.0, 29.747f, 32, 0.70182f, 4.21f, ResonatorScale::Phrygian},         // 0.447, no maximum
        {192000.0, 50.084f, 32, 0.42591f, 6.0f, ResonatorScale::Phrygian},         // 0.588, 1.06
        {384000.0, 24.3105f, 32, 0.69901f, 0.0f, ResonatorScale::Chromatic},       // 0.903, 1.10
        {384000.0, 123.39f, 13, 0.15694f, 0.0f, ResonatorScale::Phrygian},         // 0.885, 1.14
        {192000.0, 20.7585f, 32, 0.75387f, -1.5f, ResonatorScale::HarmonicMinor},  // 0.0078, 1.21
        {384000.0, 34.7246f, 32, 0.45439f, 1.5f, ResonatorScale::NaturalMinor},    // 0.196, 1.21
        {192000.0, 25.1093f, 32, 0.83775f, 4.5f, ResonatorScale::Phrygian},        // 0.616, 1.42
        {384000.0, 23.6694f, 32, 0.38431f, 5.08f, ResonatorScale::WholeTone},      // 0.0055, 1.02
        {384000.0, 27.5904f, 32, 0.57762f, -1.85f, ResonatorScale::HarmonicMinor}, // 0.0036, 1.06
        {88200.0, 21.1297f, 16, 0.93053f, 3.16f, ResonatorScale::Phrygian},        // 0.640, 1.19
    };
    int above = 0;
    for (const auto& c : cases) {
        ResonatorSettings s;
        s.noteHz = c.noteHz;
        s.count = c.count;
        s.decay = c.t60;
        s.tilt = c.tilt;
        s.tuning = ResonatorTuning::Scale;
        s.scale = c.scale;
        ResonatorDesign d;
        ResonatorBank::design(s, c.sr, d, true);
        const double measured = publishedPeakCents(d, c.sr);
        INFO(c.sr << " Hz, scale " << static_cast<int>(c.scale) << " from " << c.noteHz << " Hz, " << c.count
                  << " resonators, T60 " << c.t60 << " s, tilt " << c.tilt << ": resolved " << d.resolved
                  << ", reported " << d.peakErrorCents << " cents, measured " << measured << " cents");
        above += measured > 1.0;
        CHECK((!d.resolved || measured <= 1.0));
        CHECK(std::isfinite(d.peakErrorCents) == std::isfinite(measured));
        if (std::isfinite(measured) && std::isfinite(d.peakErrorCents)) CHECK(std::abs(d.peakErrorCents - measured) <= 0.01);
    }
    CHECK(above >= 6); // most of them miss on the published coefficients (the solve itself is unchanged)

    // The same through the kernel itself (impulse response), at 48 kHz: phrygian from 24.15 Hz.
    auto b = makeTuned(48000.0, 24.1504, ResonatorTuning::Scale, ResonatorScale::Phrygian, 0.82854f);
    const double kernel = kernelPeakCents(*b, 48000.0, static_cast<std::size_t>(2.5 * 0.82854 * 48000.0));
    INFO("48 kHz phrygian through the kernel: resolved " << b->peaksResolved() << ", reported " << b->peakErrorCents()
                                                         << " cents, impulse response " << kernel << " cents");
    CHECK((!b->peaksResolved() || kernel <= 1.0));
    CHECK(std::abs(b->peakErrorCents() - kernel) <= 0.02);
}
