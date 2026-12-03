// LiveFormant (feature P3-DSP-013): three moving resonant band-passes that approximate the
// reference formant shifter. Spectral-envelope distance to the reference (tests/SpectralEnvelope.h)
// below a frozen tolerance for 5 test signals, and always closer than the unprocessed input.
// BRIEF 6.1, DECISIONS D-094, D-095.
#include "dsp/Denormals.h"
#include "dsp/FormantShifter.h"
#include "dsp/LiveFormant.h"
#include "dsp/Silence.h"
#include "ResponseUtils.h"
#include "SpectralEnvelope.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

constexpr double kSr = 48000.0;

// Frozen tolerance (D-095): spectral-envelope distance of the live result to the reference, dB.
constexpr double kLiveToleranceDb = 4.0;

std::unique_ptr<LiveFormant> makeLive(double sr, float semis) {
    auto f = std::make_unique<LiveFormant>();
    f->prepare(sr, 256);
    f->setShift(semis);
    f->setMix(1.0f);
    f->reset();
    return f;
}

std::vector<float> reference(const std::vector<float>& x, double sr, float semis) {
    FormantShifter f;
    f.prepare(sr, 512);
    f.setShift(semis);
    f.reset();
    std::vector<float> y(x);
    y.resize(x.size() + static_cast<std::size_t>(f.latency()), 0.0f);
    y = processChunked(f, y, 512);
    return {y.begin() + f.latency(), y.end()};
}

struct Signal {
    std::string name;
    std::vector<float> x;
};

/// The 5 test signals (D-095): two vowels, a kick-like low saw with one broad formant, a
/// low-passed pulse with two formants and formant-filtered noise.
std::vector<Signal> testSignals(double sr) {
    const std::size_t n = static_cast<std::size_t>(0.6 * sr);
    auto pulse = additiveSaw(80.0, sr, n);
    double s = 0.0;
    for (auto& v : pulse) v = s = v + 0.9 * s; // one-pole low-pass, as in the prototype
    return {
        {"a_110", klattFormants(additiveSaw(110.0, sr, n), sr, {{700.0, 6.0}, {1220.0, 8.0}, {2600.0, 10.0}})},
        {"i_150", klattFormants(additiveSaw(150.0, sr, n), sr, {{300.0, 5.0}, {2300.0, 10.0}, {3000.0, 12.0}})},
        {"punch_55", klattFormants(additiveSaw(55.0, sr, n), sr, {{1500.0, 3.0}})},
        {"pulse_80", klattFormants(pulse, sr, {{500.0, 5.0}, {1500.0, 6.0}})},
        {"noise", klattFormants(gaussNoise(n, 1u), sr, {{900.0, 6.0}, {2400.0, 8.0}})},
    };
}

} // namespace

TEST_CASE("Live formant: spectral-envelope distance to the reference below the frozen tolerance", "[formant][live]") {
    for (const auto& sig : testSignals(kSr)) {
        for (float st : {3.0f, -4.0f}) {
            const auto ref = reference(sig.x, kSr, st);
            auto live = makeLive(kSr, st);
            const auto y = processChunked(*live, sig.x, 128);
            REQUIRE(allFinite(y));
            const double dLive = envelopeDistanceDb(y, ref, kSr);
            const double dDry = envelopeDistanceDb(sig.x, ref, kSr);
            INFO(sig.name << " shift " << st << ": live " << dLive << " dB, dry " << dDry << " dB");
            CHECK(dLive < kLiveToleranceDb);
            CHECK(dLive < dDry);
        }
    }
}

TEST_CASE("Live formant: tracks a single formant", "[formant][live]") {
    const auto x = klattFormants(additiveSaw(55.0, kSr, 24000), kSr, {{1500.0, 3.0}});
    auto live = makeLive(kSr, 3.0f);
    (void)processChunked(*live, x, 128);
    REQUIRE(live->formantCount() >= 1);
    double best = 1e9;
    for (int i = 0; i < live->formantCount(); ++i) best = std::min(best, std::abs(std::log2(live->formantHz(i) / 1500.0)));
    INFO("closest formant " << best * 12.0 << " st from 1500 Hz");
    CHECK(best * 12.0 < 2.0);
}

TEST_CASE("Live formant: 0 semitones is transparent", "[formant][live]") {
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        const auto x = klattFormants(additiveSaw(110.0, sr, 20000), sr, {{700.0, 6.0}, {1220.0, 8.0}});
        auto live = makeLive(sr, 0.0f);
        INFO("sr " << sr);
        CHECK(maxAbsDiff(x, processChunked(*live, x, 64)) < 1e-5f);
    }
}

TEST_CASE("Live formant: block-size independence and determinism", "[formant][live]") {
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        const auto x = klattFormants(additiveSaw(73.0, sr, 30000), sr, {{900.0, 5.0}, {2000.0, 8.0}});
        auto ref = makeLive(sr, 2.5f);
        ref->setMix(0.8f);
        const auto yr = processChunked(*ref, x, 128);
        for (std::size_t block : {1u, 17u, 128u, 1031u}) {
            auto live = makeLive(sr, 2.5f);
            live->setMix(0.8f);
            INFO("sr " << sr << " block " << block);
            CHECK(maxAbsDiff(yr, processChunked(*live, x, block)) == 0.0f);
        }
    }
}

TEST_CASE("Live formant: shift and mix ramp mid-note, non-finite values do not latch", "[formant][live][robust]") {
    const auto x = klattFormants(additiveSaw(110.0, kSr, 20000), kSr, {{700.0, 6.0}, {1220.0, 8.0}});
    auto ref = makeLive(kSr, 3.0f);
    const auto yr = processChunked(*ref, x, 64);
    auto bad = makeLive(kSr, 3.0f);
    for (float v : {kNaN, kInf, -kInf}) {
        bad->setShift(v);
        bad->setMix(v);
    }
    CHECK(maxAbsDiff(yr, processChunked(*bad, x, 64)) == 0.0f);

    auto live = makeLive(kSr, 3.0f);
    CHECK(allFinite(processChunked(*live, poisonedNoise(4096), 64)));
    live->reset();
    CHECK(maxAbsDiff(yr, processChunked(*live, x, 64)) == 0.0f);

    // A shift jump mid-note glides: the largest sample step stays near the steady one.
    auto glide = makeLive(kSr, 0.0f);
    std::vector<float> y(x);
    glide->process(y.data(), 10000);
    glide->setShift(6.0f);
    glide->process(y.data() + 10000, y.size() - 10000);
    REQUIRE(allFinite(y));
    float steady = 0.0f, change = 0.0f;
    for (std::size_t i = 1000; i < 10000; ++i) steady = std::max(steady, std::abs(y[i] - y[i - 1]));
    for (std::size_t i = 10000; i < 11000; ++i) change = std::max(change, std::abs(y[i] - y[i - 1]));
    INFO("steady step " << steady << ", step after the change " << change);
    CHECK(change < 3.0f * steady);
}

namespace {
class ScopedDenormalsOn {
public:
    ScopedDenormalsOn() noexcept {
#if KM_HAS_SSE_CSR
        previous_ = _mm_getcsr();
        _mm_setcsr(previous_ & ~0x8040u);
#endif
    }
    ~ScopedDenormalsOn() noexcept {
#if KM_HAS_SSE_CSR
        _mm_setcsr(previous_);
#endif
    }
    ScopedDenormalsOn(const ScopedDenormalsOn&) = delete;
    ScopedDenormalsOn& operator=(const ScopedDenormalsOn&) = delete;

private:
    unsigned int previous_ = 0;
};

std::vector<float> tailInput() {
    auto x = klattFormants(additiveSaw(55.0, kSr, 10 * 48000), kSr, {{1500.0, 3.0}});
    std::fill(x.begin() + 9600, x.end(), 0.0f);
    return x;
}
} // namespace

TEST_CASE("Live formant: decaying tail has no subnormals and ends silent (P3-DSP-027)", "[formant][live][numerics][tails]") {
    ScopedDenormalsOn on;
    auto live = makeLive(kSr, 4.0f);
    const auto y = processChunked(*live, tailInput(), 32);
    CHECK_FALSE(anySubnormal(y));
    CHECK(allFinite(y));
    CHECK(isSilent(y.data() + y.size() - 4800, 4800));
}

TEST_CASE("Live formant: no DC from an offset input (P3-DSP-027)", "[formant][live][numerics]") {
    auto x = klattFormants(additiveSaw(55.0, kSr, 96000), kSr, {{1500.0, 3.0}});
    for (auto& v : x) v = 0.6f * v + 0.3f; // strongly asymmetric input
    auto live = makeLive(kSr, 4.0f);
    const auto y = processChunked(*live, x, 128);
    // The sections pass DC at unity (low-pass weight 1): the shift adds no offset of its own.
    CHECK(std::abs(mean(y, 9600) - mean(x, 9600)) < 1e-3);
}

TEST_CASE("Live formant: tail and CPU budget", "[formant][live][perf]") {
    {
        ScopedDenormalsOn on;
        const auto tailIn = tailInput();
        const auto noiseIn = noise(tailIn.size(), 0.5f, 6u);
        auto timeIt = [](const std::vector<float>& in) {
            double best = 1e30;
            for (int rep = 0; rep < 3; ++rep) {
                auto live = makeLive(kSr, 4.0f);
                auto x = in;
                const auto t0 = std::chrono::steady_clock::now();
                for (std::size_t i = 0; i < x.size(); i += 32) live->process(x.data() + i, 32);
                best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
            return best;
        };
        const double tTail = timeIt(tailIn), tNoise = timeIt(noiseIn);
        INFO("tail " << tTail * 1e3 << " ms, noise " << tNoise * 1e3 << " ms");
        CHECK(tTail <= 1.5 * tNoise);
    }
    // Under 1% of one core at 48 kHz / 128: 26.7 us per block (best of 5 runs, 2 s of a vowel).
    const auto x = klattFormants(additiveSaw(110.0, kSr, 96000), kSr, {{700.0, 6.0}, {1220.0, 8.0}, {2600.0, 10.0}});
    double best = 1e30;
    for (int rep = 0; rep < 5; ++rep) {
        auto live = makeLive(kSr, 3.0f);
        auto y = x;
        const auto t0 = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i + 128 <= y.size(); i += 128) live->process(y.data() + i, 128);
        best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    }
    const double usPerBlock = best * 1e6 / static_cast<double>(x.size() / 128);
    INFO("live formant: " << usPerBlock << " us per 128-sample block");
    CHECK(usPerBlock < 26.7);
}
