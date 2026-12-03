// Numerics rules (feature P3-DSP-027) for the dynamics and bus blocks (P3-DSP-018, 019): a
// decaying 10 s tail with FTZ/DAZ switched OFF contains no subnormal and ends in exact silence,
// and costs no more than 1.5x the same processing of steady noise (the wall-clock part carries
// the tag [perf] and the ctest label "perf"). Same method as test_reverb_tails.cpp. None of these
// blocks has an asymmetric shaper, so the DC rule of P3-DSP-027 has nothing to measure here.
#include "dsp/Denormals.h"
#include "dsp/MultibandDynamics.h"
#include "dsp/Silence.h"
#include "dsp/StereoBus.h"
#include "dsp/TransientShaper.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <memory>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

/// The opposite of ScopedNoDenormals: clears FTZ and DAZ so denormals would cost full price.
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

constexpr double kSr = 48000.0;
constexpr std::size_t kTail = 10 * 48000;
constexpr std::size_t kBlock = 32;

/// Stereo tail input: a 100 ms decaying noise burst, then silence.
std::pair<std::vector<float>, std::vector<float>> tailInput() {
    auto l = noise(kTail, 1.0f, 5u), r = noise(kTail, 1.0f, 6u);
    std::fill(l.begin() + 4800, l.end(), 0.0f);
    std::fill(r.begin() + 4800, r.end(), 0.0f);
    return {l, r};
}

/// Processes both channels in 32-sample blocks with FTZ/DAZ off on entry (like a host that never
/// sets them; the blocks set them inside process(), D-078, and also flush their states with dead
/// zones). Returns the wall-clock time.
template <class Block>
double runOff(Block& b, std::vector<float>& l, std::vector<float>& r) {
    ScopedDenormalsOn denormalsOn;
    const auto t0 = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < l.size(); i += kBlock) b.process(l.data() + i, r.data() + i, kBlock);
    const auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(t1 - t0).count();
}

template <class Make>
void checkTailValues(const char* label, Make make) {
    auto b = make();
    auto [l, r] = tailInput();
    runOff(*b, l, r);
    INFO(label);
    CHECK_FALSE(anySubnormal(l));
    CHECK_FALSE(anySubnormal(r));
    CHECK(allFinite(l));
    CHECK(allFinite(r));
    // The last second is silent, and the last sample exactly zero.
    CHECK(isSilent(l.data() + kTail - 48000, 48000));
    CHECK(isSilent(r.data() + kTail - 48000, 48000));
    CHECK(l.back() == 0.0f);
    CHECK(r.back() == 0.0f);
}

template <class Make>
void checkTailCost(const char* label, Make make) {
    const auto tailIn = tailInput();
    const auto noiseL = noise(kTail, 0.5f, 7u), noiseR = noise(kTail, 0.5f, 8u);
    double tTail = 1e30, tNoise = 1e30;
    for (int rep = 0; rep < 5; ++rep) {
        auto a = make();
        auto l = tailIn.first, r = tailIn.second;
        tTail = std::min(tTail, runOff(*a, l, r));
        auto b = make();
        auto nl = noiseL, nr = noiseR;
        tNoise = std::min(tNoise, runOff(*b, nl, nr));
    }
    INFO(label << ": tail " << tTail * 1e3 << " ms, noise " << tNoise * 1e3 << " ms, ratio " << tTail / tNoise);
    CHECK(tTail <= 1.5 * tNoise);
}

template <class Check>
void forEachBlock(Check check) {
    check("multiband", [] {
        auto d = std::make_unique<MultibandDynamics>();
        d->prepare(kSr, kBlock);
        d->setMode(DynamicsMode::Both);
        d->setTimes(1.0f, 300.0f);
        d->reset();
        return d;
    });
    check("transient", [] {
        auto t = std::make_unique<TransientShaper>();
        t->prepare(kSr, kBlock);
        t->setAttack(0.8f);
        t->setSustain(0.8f);
        t->reset();
        return t;
    });
    check("mono below crossover", [] {
        auto m = std::make_unique<MonoBelowCrossover>();
        m->setCrossoverHz(60.0f);
        m->prepare(kSr, kBlock);
        return m;
    });
    check("widener", [] {
        auto w = std::make_unique<StereoWidener>();
        w->prepare(kSr, kBlock);
        w->setWidth(2.0f);
        w->setSpread(1.0f);
        w->reset();
        return w;
    });
}

} // namespace

TEST_CASE("Dynamics and bus tails: no subnormals with FTZ/DAZ off, exact silence at the end", "[numerics][tails][dynamics]") {
    forEachBlock([](const char* label, auto make) { checkTailValues(label, make); });
}

// Wall clock: tag [perf] and ctest label "perf" (run serially, not in "fast").
TEST_CASE("Dynamics and bus tails: no denormal slowdown with FTZ/DAZ off", "[numerics][tails][dynamics][perf]") {
    forEachBlock([](const char* label, auto make) { checkTailCost(label, make); });
}
