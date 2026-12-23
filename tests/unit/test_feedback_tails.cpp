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
#include "dsp/SimdKernels.h"
#include "dsp/Silence.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <iterator>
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

            // The same last second through the bare SVF bank kernel (no ScopedNoDenormals, D-189),
            // with 32-resonator coefficients: since ResonatorBank::process holds the guard, only
            // this call still sees a residue the disperser leaves (D-175 downstream floor).
            {
                ResonatorSettings s;
                s.noteHz = 55.0f;
                s.count = ResonatorBank::kMaxResonators;
                s.decay = 1.0f;
                auto design = std::make_unique<ResonatorDesign>();
                ResonatorBank::design(s, row.sr, *design, false);
                auto kernel = std::make_unique<simd::SvfBank>();
                kernel->padded = design->padded;
                std::copy(std::begin(design->a1), std::end(design->a1), std::begin(kernel->a1));
                std::copy(std::begin(design->a2), std::end(design->a2), std::begin(kernel->a2));
                std::copy(std::begin(design->a3), std::end(design->a3), std::begin(kernel->a3));
                std::copy(std::begin(design->gain), std::end(design->gain), std::begin(kernel->gain));
                std::vector<float> acc(block * simd::kGroup);
                std::size_t subnormalAcc = 0;
                for (std::size_t i = 0; i < last.size(); i += block) {
                    const std::size_t n = std::min(block, last.size() - i);
                    simd::processSvfBank(p, *kernel, last.data() + i, n, acc.data());
                    subnormalAcc += static_cast<std::size_t>(std::count_if(
                        acc.begin(), acc.begin() + static_cast<std::ptrdiff_t>(n * simd::kGroup),
                        [](float v) { return std::fpclassify(v) == FP_SUBNORMAL; }));
                }
                CHECK(subnormalAcc == 0);
            }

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

namespace {

/// Tail floor of the D-051 flush, seen through the guarded process(): with FTZ/DAZ on (the guard
/// of D-154 / D-189) the hardware only clears values below about 1.2e-38, so without the flush
/// a tail decays through every value down there; with it, the states are multiples of about
/// 8.1e-28 (2^-90) and the tail rests on a limit cycle or on zero. With the flushes, the smallest
/// non-zero tail sample over the settings below is 1.3e-29 (comb) and 8.1e-28 (phaser, whose
/// output is flushed too, D-444). Validated by mutation: each single comb flush removed leaves at
/// least hundreds of samples below 1e-30 in the rows that pin it (the Thiran hand-over state: the
/// dedicated test below). These rows no longer pin the phaser's state flushes (see the test).
constexpr float kTailFloor = 1.0e-30f;

struct TailFloor {
    std::size_t belowFloor = 0; // non-zero samples under kTailFloor
    float smallest = std::numeric_limits<float>::infinity(); // smallest non-zero magnitude
};

TailFloor tailFloor(const std::vector<float>& y, std::size_t from) {
    TailFloor t;
    for (std::size_t i = from; i < y.size(); ++i) {
        const float a = std::abs(y[i]);
        if (a == 0.0f) continue;
        t.smallest = std::min(t.smallest, a);
        t.belowFloor += a < kTailFloor;
    }
    return t;
}

} // namespace

TEST_CASE("Feedback tails: comb and phaser rest on the flush floor while the guard is held", "[numerics][tails]") {
    // D-189 keeps the D-051 flush next to the guard. The guard alone hides subnormals, so the
    // FTZ-off checks above pass without the flush; this one does not: a 0.1 s burst, 12 s of
    // decay through process() (which holds the guard), and no non-zero tail sample under
    // kTailFloor. What the rows pin, by mutation:
    // - Comb at a whole-sample delay (400: Thiran and Lagrange weights 0 and 1), static and
    //   modulated: its output is an exact sum of flushed states. Pins the delay-line write `w` of
    //   process() and of processModulated(). The Thiran state is not read there (a = 0).
    // - Comb at 400.6 samples (Thiran a = 0.25, a power of two, so flushed states stay on a clean
    //   grid of 2^-92), static, and alternating block by block with processModulated() at 400.5
    //   (Lagrange weights -1/16, 9/16, 9/16, -1/16: grid 2^-94). Pins the Thiran state `y1` of
    //   process(): without its flush the all-pass state rings down through the floor at x(-0.25)
    //   per sample whenever the line empties.
    // - Phaser: the output is flushed as well as the states (D-444), so it is 0 or at least about
    //   8.1e-28 whatever the states do, and these rows pass with the stage state flush or the loop
    //   high-pass state flush removed. Those two are pinned by "phaser: states and output rest on
    //   the flush grid at every setting" in test_live_renderer_probes.cpp. What the rows here pin
    //   is the output flush: without it the row at 300 Hz, resonance 0.9, 12 stages nearly cancels
    //   to under kTailFloor (smallest 5.4e-32).
    constexpr std::size_t kBurst = 4800, kLen = 12 * 48000, kBlk = 256;
    auto burst = [] {
        auto x = noise(kLen, 1.0f, 5u);
        std::fill(x.begin() + static_cast<std::ptrdiff_t>(kBurst), x.end(), 0.0f);
        return x;
    };
    enum class CombRun { Static, Modulated, Alternating };
    struct CombRow {
        double delay;
        CombRun run;
        float modulatedDelay;
        const char* name;
    };
    const CombRow combRows[] = {
        {400.0, CombRun::Static, 400.0f, "delay 400 static"},
        {400.0, CombRun::Modulated, 400.0f, "delay 400 modulated"},
        {400.6, CombRun::Static, 400.6f, "delay 400.6 (Thiran a = 0.25) static"},
        {400.6, CombRun::Alternating, 400.5f, "delay 400.6 static alternating with 400.5 modulated"},
    };
    for (const auto& row : combRows) {
        for (float fb : {0.5f, 0.8f, CombFilter::kMaxFeedback}) {
            for (bool negative : {false, true}) {
                CombFilter c;
                c.prepare(kSr, static_cast<int>(kBlk));
                c.setNoteHz(110.0f);
                c.setDelaySamples(row.delay);
                c.setFeedback(fb);
                c.setNegativePolarity(negative);
                c.setMix(0.5f);
                c.reset();
                auto x = burst();
                const std::vector<float> delay(kBlk, row.modulatedDelay);
                std::size_t block = 0;
                for (std::size_t i = 0; i < kLen; i += kBlk, ++block) {
                    const bool modulated = row.run == CombRun::Modulated || (row.run == CombRun::Alternating && block % 2 == 1);
                    if (modulated) c.processModulated(x.data() + i, delay.data(), kBlk);
                    else c.process(x.data() + i, kBlk);
                }
                const auto t = tailFloor(x, kBurst);
                INFO("comb " << row.name << ", feedback " << fb << (negative ? " negative" : " positive") << ": "
                             << t.belowFloor << " tail samples below the floor, smallest " << t.smallest);
                CHECK(t.belowFloor == 0);
                CHECK(t.smallest < 1.0e-20f); // the decay reached the floor region
            }
        }
    }
    struct PhaserRows {
        float hz;
        std::vector<float> resonances;
    };
    const PhaserRows phaserRows[] = {{300.0f, {0.0f, 0.5f, 0.9f}}, {8000.0f, {0.3f, 0.7f}}, {12000.0f, {0.3f, 0.7f}}};
    for (const auto& [hz, resonances] : phaserRows) {
        for (float r : resonances) {
            for (int stages : {2, 6, 12}) {
                Phaser p;
                p.prepare(kSr, static_cast<int>(kBlk));
                p.setStages(stages);
                p.setFrequency(hz);
                p.setResonance(r);
                p.setMix(0.5f);
                p.reset();
                auto x = burst();
                for (std::size_t i = 0; i < kLen; i += kBlk) p.process(x.data() + i, kBlk);
                const auto t = tailFloor(x, kBurst);
                INFO("phaser " << hz << " Hz, resonance " << r << ", stages " << stages << ": " << t.belowFloor
                               << " tail samples below the floor, smallest " << t.smallest);
                CHECK(t.belowFloor == 0);
                CHECK(t.smallest < 1.0e-20f);
            }
        }
    }
}

TEST_CASE("Feedback tails: the comb's Thiran state is flushed when processModulated() hands over to process()",
          "[numerics][tails]") {
    // processModulated() leaves the Thiran all-pass state (thiranY1_) consistent with its last
    // Lagrange output so a switch back to process() is smooth, and flushes it (D-051). Only
    // process() reads that state, in its first sample. Here the last Lagrange output is tiny on
    // purpose: one flushed line sample of about 1e-26 under a Lagrange weight of about -f / 6.
    // With the flush the state is 0 and process() starts from exact silence; without it the
    // first output sample is -s a y1 / 2 (y1 / 8 in size here), about 7e-32 to 2e-30, never 0. Feedback 0 and mix 1 make
    // the output the delay-line read alone; the guard is held throughout (D-189).
    for (float frac : {0.001f, 0.003f, 0.01f}) {
        for (float amp : {1.0e-26f, 3.0e-27f}) {
            for (bool negative : {false, true}) {
                CombFilter c;
                c.prepare(kSr, 64);
                c.setDelaySamples(400.6); // Thiran a = 0.25 for process()
                c.setFeedback(0.0f);
                c.setNegativePolarity(negative);
                c.setMix(1.0f);
                c.reset();
                // Two modulated blocks of 64 at delay 100 + frac: the last sample (position 127) reads
                // positions 28, 27, 26 and 25, and only position 25 holds the impulse, under the
                // weight (1 + f) f (f - 1) / 6.
                std::vector<float> a(64, 0.0f), b(64, 0.0f);
                a[25] = amp;
                const std::vector<float> delay(64, 100.0f + frac);
                c.processModulated(a.data(), delay.data(), 64);
                c.processModulated(b.data(), delay.data(), 64);
                // process() then reads positions 128 - 400 and 127 - 400 first: both empty.
                std::vector<float> y(1024, 0.0f);
                c.process(y.data(), y.size());
                const auto t = tailFloor(y, 0);
                INFO("fraction " << frac << ", impulse " << amp << (negative ? ", negative" : ", positive")
                                 << ": first sample " << y[0] << ", " << t.belowFloor
                                 << " samples below the floor, smallest " << t.smallest);
                CHECK(y[0] == 0.0f);
                CHECK(t.belowFloor == 0);
                CHECK(t.smallest < 1.0e-26f); // the impulse itself came through (from position 25 + 400)
            }
        }
    }
}
