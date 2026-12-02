// Numerics rules (feature P3-DSP-027) for the reverb blocks (P3-DSP-014 to 017): a decaying 10 s
// tail with FTZ/DAZ switched OFF costs no more than 1.5x the same processing of steady noise, and
// never contains a subnormal. Same method as test_feedback_tails.cpp. BRIEF 6.3, DECISIONS D-051.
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

template <class Make>
void checkTail(const char* label, Make make) {
    ScopedDenormalsOn denormalsOn;
    auto tailIn = noise(kTail, 1.0f, 5u);
    std::fill(tailIn.begin() + 4800, tailIn.end(), 0.0f);
    const auto noiseIn = noise(kTail, 0.5f, 6u);

    auto timeIt = [&](const std::vector<float>& in, std::vector<float>* out) {
        double best = 1e30;
        for (int rep = 0; rep < 5; ++rep) {
            auto b = make();
            auto x = in;
            const auto t0 = std::chrono::steady_clock::now();
            for (std::size_t i = 0; i < x.size(); i += kBlock) b->process(x.data() + i, kBlock);
            const auto t1 = std::chrono::steady_clock::now();
            best = std::min(best, std::chrono::duration<double>(t1 - t0).count());
            if (out != nullptr) *out = x;
        }
        return best;
    };
    std::vector<float> tailOut;
    const double tTail = timeIt(tailIn, &tailOut);
    const double tNoise = timeIt(noiseIn, nullptr);
    INFO(label << ": tail " << tTail * 1e3 << " ms, noise " << tNoise * 1e3 << " ms, ratio " << tTail / tNoise);
    CHECK(tTail <= 1.5 * tNoise);
    CHECK_FALSE(anySubnormal(tailOut));
    CHECK(allFinite(tailOut));
    // The tail ends in exact silence (no DC or noise floor left in the loops).
    CHECK(tailOut.back() == 0.0f);
}

} // namespace

TEST_CASE("Reverb tails: no denormal slowdown with FTZ/DAZ off", "[numerics][tails][reverb]") {
    checkTail("fdn", [] {
        auto r = std::make_unique<FdnReverb>();
        r->prepare(kSr, kBlock);
        r->setDecay(0.8f);
        r->setHfDamping(0.5f);
        r->setMix(1.0f);
        r->reset();
        return r;
    });
    checkTail("plate", [] {
        auto r = std::make_unique<PlateReverb>();
        r->prepare(kSr, kBlock);
        r->setDecay(0.8f);
        r->setHfDamping(0.5f);
        r->setMix(1.0f);
        r->reset();
        return r;
    });
    checkTail("distorted fdn", [] {
        auto r = std::make_unique<DistortedReverb>();
        r->prepare(kSr, kBlock, RenderQuality::Live);
        r->setDecay(0.8f);
        r->setDrive(8.0f);
        r->setMix(1.0f);
        r->reset();
        return r;
    });
    checkTail("gated", [] {
        auto r = std::make_unique<GatedReverb>();
        r->prepare(kSr, kBlock, RenderQuality::Live);
        r->reverb().setDecay(0.8f);
        r->setDrive(4.0f);
        r->setGateGain(1.0f);
        r->reset();
        return r;
    });
}
