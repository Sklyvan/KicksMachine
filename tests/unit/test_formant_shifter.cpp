// FormantShifter (feature P3-DSP-012): reference-quality formant shift by LPC envelope warping
// in an STFT. The envelope peak of a synthetic vowel moves by the requested semitones, the
// result is deterministic, and the block is transparent at 0 semitones. DECISIONS D-092, D-093.
#include "dsp/FormantShifter.h"
#include "ResponseUtils.h"
#include "SpectralEnvelope.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

std::unique_ptr<FormantShifter> make(double sr, float semis) {
    auto f = std::make_unique<FormantShifter>();
    f->prepare(sr, 512);
    f->setShift(semis);
    f->reset();
    return f;
}

/// Runs x plus latency samples of zeros through the shifter and drops the latency.
std::vector<float> render(FormantShifter& f, const std::vector<float>& x, std::size_t block = 512) {
    std::vector<float> y(x);
    y.resize(x.size() + static_cast<std::size_t>(f.latency()), 0.0f);
    y = processChunked(f, y, block);
    return {y.begin() + f.latency(), y.end()};
}

/// Whispered vowel: noise through Klatt formants (a dense source, so the envelope is visible
/// everywhere and its peak is not quantised to harmonics).
std::vector<float> whisperedVowel(double sr, std::size_t n, const std::vector<std::pair<double, double>>& fq, unsigned seed) {
    return klattFormants(gaussNoise(n, seed), sr, fq);
}

double semis(double f, double ref) { return 12.0 * std::log2(f / ref); }

} // namespace

TEST_CASE("Formant shifter: +3 semitones moves the envelope peak by 3 within 0.5", "[formant]") {
    const double sr = 48000.0;
    const std::size_t n = static_cast<std::size_t>(1.5 * sr);
    struct Vowel {
        std::vector<std::pair<double, double>> fq;
        unsigned seed;
    };
    const Vowel vowels[] = {{{{800.0, 6.0}, {2500.0, 8.0}}, 3u}, {{{1000.0, 8.0}, {2600.0, 10.0}}, 4u}, {{{700.0, 5.0}, {1200.0, 7.0}, {2600.0, 9.0}}, 5u}};
    for (const auto& v : vowels) {
        const auto x = whisperedVowel(sr, n, v.fq, v.seed);
        const double p0 = envelopePeakHz(x, sr, 200.0, 5000.0);
        for (float st : {3.0f, -3.0f}) {
            auto f = make(sr, st);
            const auto y = render(*f, x);
            REQUIRE(allFinite(y));
            const double p1 = envelopePeakHz(y, sr, 200.0, 5000.0);
            INFO("formant " << v.fq[0].first << " shift " << st << ": peak " << p0 << " to " << p1 << " Hz, " << semis(p1, p0) << " st");
            CHECK(std::abs(semis(p1, p0) - st) <= 0.5);
        }
    }
}

TEST_CASE("Formant shifter: works at 44.1 and 96 kHz", "[formant]") {
    for (double sr : {44100.0, 96000.0}) {
        const auto x = whisperedVowel(sr, static_cast<std::size_t>(1.5 * sr), {{900.0, 7.0}, {2500.0, 8.0}}, 6u);
        auto f = make(sr, 3.0f);
        const auto y = render(*f, x);
        const double p0 = envelopePeakHz(x, sr, 200.0, 5000.0), p1 = envelopePeakHz(y, sr, 200.0, 5000.0);
        INFO("sr " << sr << " peak " << p0 << " to " << p1);
        CHECK(std::abs(semis(p1, p0) - 3.0) <= 0.5);
    }
}

TEST_CASE("Formant shifter: deterministic across runs and block sizes", "[formant]") {
    const double sr = 48000.0;
    const auto x = klattFormants(additiveSaw(110.0, sr, 30000), sr, {{700.0, 6.0}, {1220.0, 8.0}});
    auto a = make(sr, 3.0f);
    const auto ya = render(*a, x, 512);
    auto b = make(sr, 3.0f);
    CHECK(maxAbsDiff(ya, render(*b, x, 512)) == 0.0f);
    for (std::size_t block : {1u, 37u, 4096u}) {
        auto c = make(sr, 3.0f);
        INFO("block " << block);
        CHECK(maxAbsDiff(ya, render(*c, x, block)) == 0.0f);
    }
    a->reset(); // reset gives a fresh run
    CHECK(maxAbsDiff(ya, render(*a, x, 512)) == 0.0f);
}

TEST_CASE("Formant shifter: 0 semitones is transparent after the reported latency", "[formant]") {
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        auto f = make(sr, 0.0f);
        CHECK(f->latency() == f->fftSize());
        const auto x = noise(20000, 0.5f, 2u);
        const auto y = render(*f, x);
        INFO("sr " << sr << " latency " << f->latency());
        CHECK(maxAbsDiff(x, y) < 1e-5f);
    }
}

TEST_CASE("Formant shifter: non-finite input and parameters do not latch", "[formant][robust]") {
    const auto x = noise(8192, 0.5f, 3u);
    auto ref = make(48000.0, 2.0f);
    const auto yr = render(*ref, x);
    auto bad = make(48000.0, 2.0f);
    bad->setShift(kNaN);
    bad->setShift(kInf);
    bad->reset();
    CHECK(maxAbsDiff(yr, render(*bad, x)) == 0.0f);

    auto f = make(48000.0, 2.0f);
    CHECK(allFinite(render(*f, poisonedNoise(8192))));
    f->reset();
    CHECK(maxAbsDiff(yr, render(*f, x)) == 0.0f);

    auto silent = make(48000.0, 5.0f);
    const auto z = render(*silent, std::vector<float>(8192, 0.0f));
    CHECK(peakAbs(z) == 0.0f);
}
