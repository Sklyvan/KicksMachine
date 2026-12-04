// ResonatorBank (feature P3-DSP-010): tuning to harmonics and scales, impulse-response peaks within
// 1 cent, SIMD paths against the scalar reference, robustness. BRIEF 6.1, DECISIONS D-055.
#include "dsp/ResonatorBank.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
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
    // The whole-bank solve runs off the audio path (D-165): an engine calls updateCoefficients()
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

std::unique_ptr<ResonatorBank> makeTuned(double sr, double f0, ResonatorTuning tuning, ResonatorScale scale, float t60) {
    auto b = make(sr, f0, 32, t60);
    b->setTuning(tuning);
    b->setScale(scale);
    b->updateCoefficients(); // non-real-time solve (D-165)
    b->reset();
    return b;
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

TEST_CASE("Resonator bank: resolvable boundary, spacing at least 0.75 bandwidths", "[resonator][tuning]") {
    // Every tuning, F1 to C3, T60 0.1 to 1 s: when neighbours are at least 0.75 bandwidths
    // apart the compensation resolves every peak (D-059, BLOCKERS NOTE P3-DSP-010).
    const ResonatorScale scales[] = {ResonatorScale::Chromatic, ResonatorScale::Major, ResonatorScale::NaturalMinor,
                                     ResonatorScale::HarmonicMinor, ResonatorScale::Phrygian, ResonatorScale::MinorPentatonic,
                                     ResonatorScale::MajorPentatonic, ResonatorScale::WholeTone};
    int checked = 0;
    for (int note : {29, 35, 40, 45, 48}) {
        for (float t60 : {0.1f, 0.2f, 0.3f, 0.5f, 0.75f, 1.0f}) {
            auto check = [&](ResonatorTuning tuning, ResonatorScale scale) {
                auto b = makeTuned(48000.0, midiHz(note), tuning, scale, t60);
                const double ratio = spacingOverBandwidth(*b, 48000.0, t60);
                if (ratio < 0.75) return;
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

TEST_CASE("Resonator bank: whole-bank peaks within 1 cent whenever neighbours are at least 0.75 bandwidths apart",
          "[resonator][tuning]") {
    // Acceptance as reworded in the P3-DSP-010 contract (D-165, BLOCKERS NOTE P3-DSP-010): the
    // impulse-response peaks of the whole bank sit within 1 cent of the tuned frequencies
    // whenever neighbouring resonators are at least 0.75 bandwidths apart (bandwidth
    // ln(1000) / (pi T60) Hz). Measured on the impulse response, every tuning, F1 to C3.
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
                if (ratio < 0.75) {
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
    CHECK(checked >= 60);
}

TEST_CASE("Resonator bank: no tuning solve on the audio path", "[resonator][rt]") {
    // The whole-bank solve took up to 132 us inside process() (evaluator, PR #6). Now setters,
    // reset() and process() only apply the plain tuning (bounded: one tan, pow and exp2 per
    // resonator) or a design that a non-real-time thread published; the solve itself runs in
    // updateCoefficients() or ResonatorBank::design() (D-165).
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
          "[resonator][rt]") {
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

TEST_CASE("Resonator bank: designs published while the audio thread runs", "[resonator][rt]") {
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
