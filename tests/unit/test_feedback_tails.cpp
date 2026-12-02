// Numerics rules (feature P3-DSP-027) for the P3 feedback blocks: comb, phaser, disperser and
// resonator bank. A decaying 10 s tail with FTZ/DAZ switched OFF must cost no more than 1.5x the
// same processing of steady noise, and must never contain a subnormal. BRIEF 6.3, DECISIONS D-051.
#include "dsp/AllpassDisperser.h"
#include "dsp/CombFilter.h"
#include "dsp/Denormals.h"
#include "dsp/Phaser.h"
#include "dsp/ResonatorBank.h"
#include "dsp/RingModulator.h"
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
    // Tail: a short burst, then 10 s of silence while the feedback decays.
    auto tailIn = noise(kTail, 1.0f, 5u);
    std::fill(tailIn.begin() + 4800, tailIn.end(), 0.0f);
    // Baseline: the same amount of processing on steady noise (never near the denormal range).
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
}

} // namespace

TEST_CASE("Feedback tails: no denormal slowdown with FTZ/DAZ off", "[numerics][tails]") {
    checkTail("comb", [] {
        auto c = std::make_unique<CombFilter>();
        c->prepare(kSr, kBlock);
        c->setNoteHz(55.0f);
        c->setFeedback(CombFilter::kMaxFeedback);
        c->setMix(0.5f);
        c->reset();
        return c;
    });
    checkTail("phaser", [] {
        auto p = std::make_unique<Phaser>();
        p->prepare(kSr, kBlock);
        p->setStages(12);
        p->setFrequency(300.0f);
        p->setResonance(Phaser::kMaxResonance);
        p->setMix(0.5f);
        p->reset();
        return p;
    });
    checkTail("disperser", [] {
        auto d = std::make_unique<AllpassDisperser>();
        d->prepare(kSr, kBlock);
        d->setStages(32);
        d->setFrequency(300.0f);
        d->setPinch(4.0f);
        return d;
    });
    checkTail("resonator bank", [] {
        auto b = std::make_unique<ResonatorBank>();
        b->prepare(kSr, kBlock);
        b->setNoteHz(55.0f);
        b->setCount(32);
        b->setDecay(1.0f);
        b->setMix(1.0f);
        b->reset();
        return b;
    });
    checkTail("ring modulator", [] {
        auto r = std::make_unique<RingModulator>();
        r->prepare(kSr, kBlock);
        r->setNoteHz(55.0f);
        r->setMix(0.5f);
        r->reset();
        return r;
    });
}
