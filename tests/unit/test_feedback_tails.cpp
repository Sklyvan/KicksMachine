// Numerics rules (feature P3-DSP-027) for the P3 feedback blocks: comb, phaser, disperser and
// resonator bank. A decaying 10 s tail with FTZ/DAZ switched OFF must never contain a subnormal
// and must cost no more than 1.5x the same processing of steady noise (wall clock: tag [perf],
// ctest label "perf"). BRIEF 6.3, DECISIONS D-051, D-058.
#include "dsp/AllpassDisperser.h"
#include "dsp/CombFilter.h"
#include "dsp/Denormals.h"
#include "dsp/Phaser.h"
#include "dsp/ResonatorBank.h"
#include "dsp/RingModulator.h"
#include "dsp/Simd.h"
#include "dsp/Silence.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>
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

/// Input for the tail runs: a short burst, then 10 s of silence while the feedback decays.
std::vector<float> tailInput() {
    auto x = noise(kTail, 1.0f, 5u);
    std::fill(x.begin() + 4800, x.end(), 0.0f);
    return x;
}

template <class Make>
std::vector<float> runTail(Make make) {
    auto b = make();
    auto x = tailInput();
    for (std::size_t i = 0; i < x.size(); i += kBlock) b->process(x.data() + i, kBlock);
    return x;
}

/// Numerics part (fast): the decayed tail holds no subnormal and stays finite, with FTZ/DAZ off.
template <class Make>
void checkTailNumerics(const char* label, Make make) {
    ScopedDenormalsOn denormalsOn;
    const auto tailOut = runTail(make);
    INFO(label);
    CHECK_FALSE(anySubnormal(tailOut));
    CHECK(allFinite(tailOut));
    // D-051 (correction): the tail settles on a tiny limit cycle, not on exact zero, and the
    // silence helper calls it silent.
    CHECK(isSilent(tailOut.data() + tailOut.size() - 4800, 4800));
}

/// Wall-clock part ([perf]): a decaying tail costs no more than 1.5x steady noise. `tailIn` is the
/// tail-side input (default: the burst then silence).
template <class Make>
void checkTailTiming(const char* label, Make make, const std::vector<float>& tailIn = tailInput()) {
    ScopedDenormalsOn denormalsOn;
    // Baseline: the same amount of processing on steady noise (never near the denormal range).
    const auto noiseIn = noise(kTail, 0.5f, 6u);

    auto timeOnce = [&](const std::vector<float>& in) {
        auto b = make();
        auto x = in;
        const auto t0 = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < x.size(); i += kBlock) b->process(x.data() + i, kBlock);
        const auto t1 = std::chrono::steady_clock::now();
        return std::chrono::duration<double>(t1 - t0).count();
    };
    // One untimed pass of each, then tail and noise alternate (best of 5 each), so neither side
    // pays for a cold start: the first block timed read 1.54x (macOS arm64, where FTZ is not even
    // toggled) and 1.73x (Linux asan) on CI when its tail ran first and its noise second.
    (void)timeOnce(tailIn);
    (void)timeOnce(noiseIn);
    double tTail = 1e30;
    double tNoise = 1e30;
    for (int rep = 0; rep < 5; ++rep) {
        tTail = std::min(tTail, timeOnce(tailIn));
        tNoise = std::min(tNoise, timeOnce(noiseIn));
    }
    INFO(label << ": tail " << tTail * 1e3 << " ms, noise " << tNoise * 1e3 << " ms, ratio " << tTail / tNoise);
    CHECK(tTail <= 1.5 * tNoise);
}

auto makeComb() {
    auto c = std::make_unique<CombFilter>();
    c->prepare(kSr, kBlock);
    c->setNoteHz(55.0f);
    c->setFeedback(CombFilter::kMaxFeedback);
    c->setMix(0.5f);
    c->reset();
    return c;
}

auto makePhaser() {
    auto p = std::make_unique<Phaser>();
    p->prepare(kSr, kBlock);
    p->setStages(12);
    p->setFrequency(300.0f);
    p->setResonance(Phaser::kMaxResonance);
    p->setMix(0.5f);
    p->reset();
    return p;
}

auto makeDisperser() {
    auto d = std::make_unique<AllpassDisperser>();
    d->prepare(kSr, kBlock);
    d->setStages(32);
    d->setFrequency(300.0f);
    d->setPinch(4.0f);
    d->reset(); // settings apply at note-on (D-058)
    return d;
}

auto makeBank() {
    auto b = std::make_unique<ResonatorBank>();
    b->prepare(kSr, kBlock);
    b->setNoteHz(55.0f);
    b->setCount(32);
    b->setDecay(1.0f);
    b->setMix(1.0f);
    b->reset();
    return b;
}

/// The disperser feeding a resonator bank in place, as one block for the tail runs.
struct DisperserIntoBank {
    std::unique_ptr<AllpassDisperser> disperser = makeDisperser();
    std::unique_ptr<ResonatorBank> bank = makeBank();
    void process(float* x, std::size_t n) noexcept {
        disperser->process(x, n);
        bank->process(x, n);
    }
};

auto makeDisperserIntoBank() { return std::make_unique<DisperserIntoBank>(); }

/// The same chain, but the disperser has already rung out (untimed: a 0.1 s burst and 2 s of
/// decay) while the bank is fresh, so the bank sees only the disperser's residue. A bank excited
/// by the burst itself sits on its own float limit cycle (D-051), which hides the residue; a fresh
/// downstream float block (or a gain stage) does not (PR #6 review probe, D-175).
auto makeDisperserTailIntoBank() {
    auto c = std::make_unique<DisperserIntoBank>();
    auto x = noise(static_cast<std::size_t>(2.1 * kSr), 1.0f, 5u);
    std::fill(x.begin() + 4800, x.end(), 0.0f);
    for (std::size_t i = 0; i + kBlock <= x.size(); i += kBlock) c->disperser->process(x.data() + i, kBlock);
    return c;
}

auto makeRing() {
    auto r = std::make_unique<RingModulator>();
    r->prepare(kSr, kBlock);
    r->setNoteHz(55.0f);
    r->setMix(0.5f);
    r->reset();
    return r;
}

} // namespace

TEST_CASE("Feedback tails: no subnormals with FTZ/DAZ off, silent by the threshold", "[numerics][tails]") {
    checkTailNumerics("comb", makeComb);
    checkTailNumerics("phaser", makePhaser);
    checkTailNumerics("disperser", makeDisperser);
    checkTailNumerics("disperser into resonator bank", makeDisperserIntoBank);
    checkTailNumerics("resonator bank", makeBank);
    checkTailNumerics("ring modulator", makeRing);
}

TEST_CASE("Feedback tails: disperser output never subnormal at 192 kHz and high pinch", "[numerics][tails]") {
    // D-175 runs the cascade in double, where the D-051 flush keeps states above about 7.5e-37
    // instead of 1e-27, so a limit cycle near 1e-36 can round to a float subnormal at the output
    // (found with FTZ/DAZ off at 192 kHz, 1 kHz, pinch 30: thousands per 30 s tail on every path).
    // Every path, 8 and 32 stages, a 0.1 s burst then a long decay.
    ScopedDenormalsOn denormalsOn;
    constexpr double sr = 192000.0;
    const auto len = static_cast<std::size_t>(30.0 * sr);
    for (int stages : {8, 32}) {
        for (auto p : simd::kAllPaths) {
            if (!simd::isAvailable(p)) continue;
            AllpassDisperser d;
            d.prepare(sr, 256);
            d.setSimdPath(p);
            d.setStages(stages);
            d.setFrequency(1000.0f);
            d.setPinch(30.0f);
            d.reset();
            auto x = noise(len, 1.0f, 7u);
            std::fill(x.begin() + static_cast<std::ptrdiff_t>(sr / 10), x.end(), 0.0f);
            for (std::size_t i = 0; i < len; i += 256) d.process(x.data() + i, std::min<std::size_t>(256, len - i));
            INFO("path " << simd::name(p) << " stages " << stages);
            CHECK_FALSE(anySubnormal(x));
            CHECK(allFinite(x));
            CHECK(isSilent(x.data() + len - 4800, 4800));
        }
    }
}

TEST_CASE("Feedback tails: disperser tail reaches exact zero and leaves downstream float blocks normal",
          "[numerics][tails]") {
    // The double cascade (D-175) settles near 1e-36 to 1e-35, far below the float blocks' floor of
    // about 1e-27: any downstream float block scaling that by a small coefficient goes subnormal
    // (PR #6 review: 10x to 15x slower ResonatorBank with FTZ/DAZ off, subnormal bank outputs on
    // AVX2 and at 192 kHz). After a 0.1 s burst and 30 s of decay, on every path, the disperser
    // output must be exactly zero, no output sample may turn subnormal when scaled by 1e-6, and a
    // 32-resonator bank fed by the last second must produce no subnormal.
    ScopedDenormalsOn denormalsOn;
    struct Row {
        double sr;
        int stages;
        float hz;
        float pinch;
    };
    constexpr Row rows[] = {
        {48000.0, 32, 60.0f, 30.0f},    {48000.0, 32, 380.0f, 4.58f}, {48000.0, 8, 380.0f, 4.58f},
        {48000.0, 32, 1000.0f, 2.0f},   {96000.0, 32, 380.0f, 4.58f}, {192000.0, 8, 1000.0f, 30.0f},
    };
    constexpr std::size_t block = 256;
    for (const auto& row : rows) {
        const auto burst = static_cast<std::size_t>(row.sr / 10.0);
        const auto second = static_cast<std::size_t>(row.sr);
        const std::size_t len = burst + 30 * second;
        for (auto p : simd::kAllPaths) {
            if (!simd::isAvailable(p)) continue;
            AllpassDisperser d;
            d.prepare(row.sr, static_cast<int>(block));
            d.setSimdPath(p);
            d.setStages(row.stages);
            d.setFrequency(row.hz);
            d.setPinch(row.pinch);
            d.reset();
            auto x = noise(len, 1.0f, 11u);
            std::fill(x.begin() + static_cast<std::ptrdiff_t>(burst), x.end(), 0.0f);
            for (std::size_t i = 0; i < len; i += block) d.process(x.data() + i, std::min(block, len - i));

            INFO("sr " << row.sr << " stages " << row.stages << " hz " << row.hz << " pinch " << row.pinch
                       << " path " << simd::name(p));
            CHECK(allFinite(x));
            const auto scaledSubnormal = std::count_if(x.begin(), x.end(), [](float v) {
                return std::fpclassify(v * 1.0e-6f) == FP_SUBNORMAL;
            });
            CHECK(scaledSubnormal == 0);
            std::vector<float> last(x.end() - static_cast<std::ptrdiff_t>(second), x.end());
            const auto nonZero = std::count_if(last.begin(), last.end(), [](float v) { return v != 0.0f; });
            CHECK(nonZero == 0);

            ResonatorBank bank;
            bank.prepare(row.sr, static_cast<int>(block));
            bank.setSimdPath(p);
            bank.setNoteHz(55.0f);
            bank.setCount(ResonatorBank::kMaxResonators);
            bank.setDecay(1.0f);
            bank.setMix(1.0f);
            bank.reset();
            for (std::size_t i = 0; i < last.size(); i += block)
                bank.process(last.data() + i, std::min(block, last.size() - i));
            CHECK_FALSE(anySubnormal(last));
            CHECK(allFinite(last));
        }
    }
}

// Wall clock: own tag and ctest label "perf" (run serially, not in "fast"), same 1.5x bound.
TEST_CASE("Feedback tails: no denormal slowdown with FTZ/DAZ off", "[numerics][tails][perf]") {
    checkTailTiming("comb", makeComb);
    checkTailTiming("phaser", makePhaser);
    checkTailTiming("disperser", makeDisperser);
    // The disperser tail into a float block: the downstream floor (PR #6 review, D-175).
    checkTailTiming("disperser into resonator bank", makeDisperserIntoBank);
    checkTailTiming("rung-out disperser into fresh resonator bank", makeDisperserTailIntoBank,
                    std::vector<float>(kTail, 0.0f));
    checkTailTiming("resonator bank", makeBank);
    checkTailTiming("ring modulator", makeRing);
}

TEST_CASE("Silence helper: threshold test, never exact zero (D-051 correction)", "[numerics][silence]") {
    CHECK(kSilenceThreshold == 1.0e-8f); // -160 dBFS
    std::vector<float> x(64, 0.0f);
    CHECK(isSilent(x.data(), x.size()));
    CHECK(isSilent(x.data(), 0));
    x[10] = 3.0e-26f; // the denormal-flush limit cycle level counts as silence
    x[11] = -5.0e-27f;
    CHECK(isSilent(x.data(), x.size()));
    x[20] = -2.0e-8f;
    CHECK_FALSE(isSilent(x.data(), x.size()));
    CHECK(isSilent(x.data(), x.size(), 1.0e-7f));
    x[20] = std::numeric_limits<float>::quiet_NaN();
    CHECK_FALSE(isSilent(x.data(), x.size(), 1.0f));
    x[20] = std::numeric_limits<float>::infinity();
    CHECK_FALSE(isSilent(x.data(), x.size(), 1.0f));
}
