// Numerics rules (feature P3-DSP-027) for the reverb blocks (P3-DSP-014 to 017): a decaying 10 s
// tail with FTZ/DAZ switched OFF costs no more than 1.5x the same processing of steady noise, and
// never contains a subnormal (the wall-clock part carries the tag [perf] and the ctest label
// "perf"). Same method as test_feedback_tails.cpp. BRIEF 6.3, DECISIONS D-051, D-058.
#include "dsp/Denormals.h"
#include "dsp/DistortedReverb.h"
#include "dsp/FdnReverb.h"
#include "dsp/GatedReverb.h"
#include "dsp/PlateReverb.h"
#include "dsp/Reverb.h"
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

/// The tail input: a 100 ms noise burst, then silence while the reverb decays.
std::vector<float> tailInput() {
    auto x = noise(kTail, 1.0f, 5u);
    std::fill(x.begin() + 4800, x.end(), 0.0f);
    return x;
}

/// Processes x in 32-sample blocks with FTZ/DAZ off; returns the wall-clock time.
template <class Block>
double runOff(Block& b, std::vector<float>& x) {
    ScopedDenormalsOn denormalsOn;
    const auto t0 = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < x.size(); i += kBlock) b.process(x.data() + i, kBlock);
    const auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(t1 - t0).count();
}

/// Values: no subnormal, finite, and the tail ends in exact silence (no DC or noise floor left in
/// the loops). DistortedReverb sets FTZ/DAZ itself (D-078); the others rely on their flushes.
template <class Make>
void checkTailValues(const char* label, Make make) {
    auto b = make();
    auto x = tailInput();
    runOff(*b, x);
    INFO(label);
    CHECK_FALSE(anySubnormal(x));
    CHECK(allFinite(x));
    CHECK(x.back() == 0.0f);
}

/// Wall clock: tail and noise runs alternate so both see the same machine load; the best of 5 of
/// each is compared. Same 1.5x bound as test_feedback_tails.cpp.
template <class Make>
void checkTailCost(const char* label, Make make) {
    const auto tailIn = tailInput();
    const auto noiseIn = noise(kTail, 0.5f, 6u);
    double tTail = 1e30;
    double tNoise = 1e30;
    for (int rep = 0; rep < 5; ++rep) {
        auto a = make();
        auto x = tailIn;
        tTail = std::min(tTail, runOff(*a, x));
        auto b = make();
        auto y = noiseIn;
        tNoise = std::min(tNoise, runOff(*b, y));
    }
    INFO(label << ": tail " << tTail * 1e3 << " ms, noise " << tNoise * 1e3 << " ms, ratio " << tTail / tNoise);
    CHECK(tTail <= 1.5 * tNoise);
}

/// Calls check(label, make) for every reverb block.
template <class Check>
void forEachReverb(Check check) {
    check("fdn", [] {
        auto r = std::make_unique<FdnReverb>();
        r->prepare(kSr, kBlock);
        r->setDecay(0.8f);
        r->setHfDamping(0.5f);
        r->setMix(1.0f);
        r->reset();
        return r;
    });
    check("plate", [] {
        auto r = std::make_unique<PlateReverb>();
        r->prepare(kSr, kBlock);
        r->setDecay(0.8f);
        r->setHfDamping(0.5f);
        r->setMix(1.0f);
        r->reset();
        return r;
    });
    check("distorted fdn", [] {
        auto r = std::make_unique<DistortedReverb>();
        r->prepare(kSr, kBlock, RenderQuality::Live);
        r->setDecay(0.8f);
        r->setDrive(8.0f);
        r->setMix(1.0f);
        r->reset();
        return r;
    });
    check("gated", [] {
        auto r = std::make_unique<GatedReverb>();
        r->prepare(kSr, kBlock, RenderQuality::Live);
        r->reverb().setDecay(0.8f);
        r->setDrive(4.0f);
        r->setGateGain(1.0f);
        r->reset();
        return r;
    });
}

} // namespace

TEST_CASE("Reverb tails: no subnormals with FTZ/DAZ off, exact silence at the end", "[numerics][tails][reverb]") {
    forEachReverb([](const char* label, auto make) { checkTailValues(label, make); });
}

// Wall clock: tag [perf] and ctest label "perf" (run serially, not in "fast"), bound unchanged.
TEST_CASE("Reverb tails: no denormal slowdown with FTZ/DAZ off", "[numerics][tails][reverb][perf]") {
    forEachReverb([](const char* label, auto make) { checkTailCost(label, make); });
}
