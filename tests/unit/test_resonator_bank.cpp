// ResonatorBank (feature P3-DSP-010): tuning to harmonics and scales, impulse-response peaks within
// 1 cent, SIMD paths against the scalar reference, robustness. BRIEF 6.1, DECISIONS D-055.
#include "dsp/ResonatorBank.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <memory>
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
    // Whole bank at once. Neighbouring skirts pull composite peaks (D-055): with the ring time
    // as the damping control the harmonic bank stays within 1 cent for T60 of 1 s and more at A2
    // and 2 s and more at F1.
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

TEST_CASE("Resonator bank: mix 0 passes the input", "[resonator]") {
    auto b = make(48000.0, 55.0, 32, 0.5f);
    b->setMix(0.0f);
    b->reset();
    const auto in = noise(4096, 1.0f, 3u);
    CHECK(maxAbsDiff(in, processChunked(*b, in, 64)) == 0.0f);
}
