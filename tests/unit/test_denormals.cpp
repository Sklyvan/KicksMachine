// P1-DSP-002: scoped FTZ/DAZ guard (dsp/Denormals.h, BRIEF 6.3, D-154).
//
// 1. A decaying 1e-38 feedback tail processed under the guard costs at most 10x a run on a normal
//    signal. Timing is the median of several interleaved runs over a generous sample count, and
//    each run is far longer than the clock resolution, so the gate does not flake on CI.
// 2. The guard restores the previous MXCSR (x86) or FPCR (arm64) state on scope exit, from a
//    clean state, from an FTZ-only state and with nested guards. Each starting state clears the
//    sticky exception flags, and an inexact division inside the scope changes the register, so a
//    destructor that restored only the flush bits, or restored only when they differ, fails.
//    The no-flush-bits, already-flushed and nested sections also start with one sticky flag other
//    than inexact already set (ZE, divide by zero, bit 2), so a destructor that drops the flags
//    that were set before the guard (writes previous & ~0x3F) fails the exit check too.
//    x86: MXCSR holds both control and sticky flags; the inexact flag (PE, bit 5) is asserted set
//    inside the scope and cleared again after exit, and the preset ZE flag is asserted set inside
//    the scope and still set after exit. arm64: the flags live in FPSR, which the guard neither
//    saves nor restores (it promises FPCR only, D-154), so there is no flag to preset and an
//    inexact operation cannot change FPCR; there the test asserts the FPCR word, which is what
//    the guard promises.
// 3. Every block process() call holds the guard itself (D-154): a subnormal input never reaches a
//    block's feedback state, even when the caller holds no guard.

#include "dsp/CombFilter.h"
#include "dsp/DcBlocker.h"
#include "dsp/Denormals.h"
#include "dsp/Envelope.h"
#include "dsp/Phaser.h"
#include "dsp/ResonatorBank.h"
#include "dsp/RingModulator.h"
#include "dsp/Shapers.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

using namespace km::dsp;

// Every supported target (x86-64 SSE, arm64) has a flush control register; a new target without
// one must extend Denormals.h rather than pass these tests vacuously.
static_assert(fpenv::kAvailable, "no FTZ/DAZ control register on this target");

namespace {

#if KM_HAS_SSE_CSR
constexpr fpenv::Word kStickyFlags = 0x003Fu; // MXCSR IE DE ZE OE UE PE (bits 0 to 5)
constexpr fpenv::Word kInexactFlag = 0x0020u; // MXCSR PE (bit 5)
constexpr fpenv::Word kPresetFlag = 0x0004u;  // MXCSR ZE (bit 2): set before the guard, must survive
#else
constexpr fpenv::Word kStickyFlags = 0; // arm64: sticky flags live in FPSR, not in FPCR
constexpr fpenv::Word kPresetFlag = 0;
#endif

/// The start state for a restore section: `w` with every sticky exception flag cleared, so a flag
/// raised inside the guard's scope shows up as a change of the whole word.
fpenv::Word withoutFlags(fpenv::Word w) { return w & ~kStickyFlags; }

/// The start state for a section that also checks flags set before the guard survive it: `w` with
/// every sticky flag cleared except ZE (x86). ZE is not raised by anything inside the scope, so
/// only a destructor that writes back the saved flags keeps it.
fpenv::Word withPresetFlag(fpenv::Word w) { return withoutFlags(w) | kPresetFlag; }

/// An inexact float division the compiler cannot fold (volatile operands and result). Raises the
/// x86 inexact flag; on arm64 it raises FPSR.IXC, outside the guarded register.
void raiseInexact() {
    volatile float one = 1.0f;
    volatile float three = 3.0f;
    volatile float q = one / three;
    (void)q;
}

/// Asserts the inexact operation above changed the register inside the guard's scope, and that
/// the flag preset before the guard is still set there (x86).
void checkInexactRaised() {
#if KM_HAS_SSE_CSR
    const fpenv::Word w = fpenv::read();
    CHECK((w & kInexactFlag) == kInexactFlag);
    CHECK((w & kPresetFlag) == kPresetFlag);
#endif
}

// A bank of one-pole feedback lines y = a * y + x with no input after the seed: the generic
// "decaying feedback tail". Eight independent lines keep the loop long enough to time and give
// the compiler no reason to treat the two cases differently.
constexpr std::size_t kLines = 8;
constexpr float kPole = 0.9999f; // 1e-38 stays subnormal for about 159k samples at this decay

float runFeedbackTail(float seed, std::size_t samples) {
    std::array<float, kLines> y{};
    for (std::size_t k = 0; k < kLines; ++k) y[k] = seed * (1.0f + 0.01f * static_cast<float>(k));
    for (std::size_t i = 0; i < samples; ++i)
        for (std::size_t k = 0; k < kLines; ++k) y[k] = kPole * y[k];
    float sum = 0.0f;
    for (const float v : y) sum += v;
    return sum;
}

template <typename Fn>
double medianSeconds(Fn&& fn, int runs) {
    std::vector<double> t;
    for (int r = 0; r < runs; ++r) {
        const auto start = std::chrono::steady_clock::now();
        fn();
        const auto stop = std::chrono::steady_clock::now();
        t.push_back(std::chrono::duration<double>(stop - start).count());
    }
    std::sort(t.begin(), t.end());
    return t[t.size() / 2];
}

volatile float gSink = 0.0f; // keeps every timed result observable

/// Median time of `tail` over median time of `normal`, runs interleaved so drift hits both.
template <typename Tail, typename Normal>
double medianRatio(Tail&& tail, Normal&& normal, int runs) {
    std::vector<double> ratios;
    for (int r = 0; r < runs; ++r) {
        const double tn = medianSeconds(normal, 3);
        const double tt = medianSeconds(tail, 3);
        ratios.push_back(tt / std::max(tn, 1e-9));
    }
    std::sort(ratios.begin(), ratios.end());
    return ratios[ratios.size() / 2];
}

} // namespace

TEST_CASE("denormal guard: a 1e-38 feedback tail costs at most 10x a normal signal", "[denormals][perf]") {
    constexpr std::size_t kSamples = std::size_t{1} << 17; // x 8 lines: about 1M multiplies per run
    REQUIRE(std::fpclassify(1.0e-38f) == FP_SUBNORMAL);   // the seed is a denormal, not a normal tiny

    double guarded = 0.0;
    {
        const ScopedNoDenormals noDenormals;
        guarded = medianRatio([] { gSink = runFeedbackTail(1.0e-38f, kSamples); },
                              [] { gSink = runFeedbackTail(1.0f, kSamples); }, 5);
    }
    // For the log only: the same pair without the guard (no assertion: arm64 cores handle
    // subnormals at full speed, so the unguarded slowdown is platform dependent).
    const double unguarded = medianRatio([] { gSink = runFeedbackTail(1.0e-38f, kSamples); },
                                         [] { gSink = runFeedbackTail(1.0f, kSamples); }, 3);
    INFO("guarded tail / normal = " << guarded << ", unguarded tail / normal = " << unguarded);
    CHECK(guarded <= 10.0);
}

TEST_CASE("denormal guard: DcBlocker tail costs at most 10x a normal signal without a caller guard",
          "[denormals][perf][dc]") {
    // The block holds the guard itself (D-154), so no ScopedNoDenormals here. The tail: one
    // 1e-38 sample then silence, which the feedback y = x - x1 + r y1 would carry as a subnormal
    // for about 100k samples at 48 kHz without FTZ/DAZ.
    constexpr std::size_t kSamples = std::size_t{1} << 16;
    std::vector<float> tailIn(kSamples, 0.0f), normalIn(kSamples), buf(kSamples);
    tailIn[0] = 1.0e-38f;
    std::uint32_t s = 1u;
    for (float& v : normalIn) {
        s = s * 1664525u + 1013904223u;
        v = static_cast<float>(static_cast<double>(s >> 8) / 16777216.0 - 0.5);
    }
    DcBlocker dc;
    dc.prepare(48000.0, 128);
    auto run = [&](const std::vector<float>& in) {
        dc.reset();
        std::copy(in.begin(), in.end(), buf.begin());
        for (std::size_t i = 0; i < kSamples; i += 128) dc.process(buf.data() + i, 128);
        gSink = buf.back();
    };
    const double ratio = medianRatio([&] { run(tailIn); }, [&] { run(normalIn); }, 5);
    INFO("DcBlocker tail / normal = " << ratio);
    CHECK(ratio <= 10.0);
}

TEST_CASE("denormal guard sets the flush bits and restores the previous state", "[denormals][fpenv]") {
    const fpenv::Word original = fpenv::read();

    SECTION("from a state with no flush bits") {
        const fpenv::Word clean = withPresetFlag(original & ~fpenv::kFlushBits);
        fpenv::write(clean);
        {
            const ScopedNoDenormals guard;
            CHECK((fpenv::read() & fpenv::kFlushBits) == fpenv::kFlushBits);
            CHECK(denormalsFlushed());
            volatile float tiny = 1.0e-38f;
            volatile float r = tiny * 0.5f; // subnormal operand: DAZ / FZ reads it as zero
            CHECK(r == 0.0f);               // exact zero, so this alone raises no flag
            raiseInexact();
            checkInexactRaised();
        }
        CHECK(fpenv::read() == clean); // the whole word: flush bits, the preset flag, no inexact
        CHECK_FALSE(denormalsFlushed());
    }

#if KM_HAS_SSE_CSR
    SECTION("from an FTZ-only state (DAZ clear)") {
        const fpenv::Word ftzOnly = withoutFlags(original & ~fpenv::kFlushBits) | 0x8000u;
        fpenv::write(ftzOnly);
        {
            const ScopedNoDenormals guard;
            CHECK((fpenv::read() & 0x8040u) == 0x8040u);
        }
        CHECK(fpenv::read() == ftzOnly);
    }
    SECTION("from a DAZ-only state (FTZ clear)") {
        const fpenv::Word dazOnly = withoutFlags(original & ~fpenv::kFlushBits) | 0x0040u;
        fpenv::write(dazOnly);
        {
            const ScopedNoDenormals guard;
            CHECK((fpenv::read() & 0x8040u) == 0x8040u);
        }
        CHECK(fpenv::read() == dazOnly);
    }
    SECTION("other control bits survive (rounding mode toward zero)") {
        const fpenv::Word rz = withoutFlags(original & ~fpenv::kFlushBits) | 0x6000u; // RC = 11
        fpenv::write(rz);
        {
            const ScopedNoDenormals guard;
            CHECK((fpenv::read() & 0x6000u) == 0x6000u);
        }
        CHECK(fpenv::read() == rz);
    }
#endif

    SECTION("from an already flushed state") {
        const fpenv::Word flushed = withPresetFlag(original) | fpenv::kFlushBits;
        fpenv::write(flushed);
        {
            const ScopedNoDenormals guard;
            CHECK(fpenv::read() == flushed); // nothing to set: the guard did not write
            raiseInexact();
            checkInexactRaised();
        }
        CHECK(fpenv::read() == flushed); // inexact gone, preset flag kept: the guard restored
    }

    SECTION("nested guards restore in order") {
        const fpenv::Word clean = withPresetFlag(original & ~fpenv::kFlushBits);
        fpenv::write(clean);
        {
            const ScopedNoDenormals outer;
            const fpenv::Word insideOuter = fpenv::read();
            CHECK((insideOuter & fpenv::kFlushBits) == fpenv::kFlushBits);
            {
                const ScopedNoDenormals inner;
                CHECK((fpenv::read() & fpenv::kFlushBits) == fpenv::kFlushBits);
                raiseInexact();
                checkInexactRaised();
            }
            // The inner guard keeps the outer's flush bits and drops the flag raised inside it.
            CHECK(fpenv::read() == insideOuter);
            CHECK(denormalsFlushed());
        }
        CHECK(fpenv::read() == clean);
    }

    fpenv::write(original);
}

TEST_CASE("every block process() holds the guard itself", "[denormals][blocks]") {
    // D-154: the caller holds no guard here. With the block's own guard a subnormal input reads as
    // zero (x86 DAZ, arm64 FZ), so the output is exactly zero instead of a decaying subnormal.
    // Oscillator::process holds the guard too, but has no feedback state in which a subnormal
    // could be observed (its phase is a double near 0.25 to 1), so it is not probed here.
    // AllpassDisperser::process holds it as well, but its only path is the double cascade, whose
    // output is flushed in double and again in float (D-175), so even without the guard a
    // subnormal never reaches its output: not observable, not probed. The P3 blocks below are
    // probed through their dry path at mix 0.5 (0.7 for the bank): without the guard the dry
    // term (1 - mix) * 1e-38 is a non-zero subnormal; with it the input reads as zero.
    const fpenv::Word original = fpenv::read();
    fpenv::write(original & ~fpenv::kFlushBits);
    REQUIRE_FALSE(denormalsFlushed());

    SECTION("DcBlocker") {
        DcBlocker dc;
        dc.prepare(48000.0, 64);
        std::vector<float> x(64, 0.0f);
        x[0] = 1.0e-38f;
        dc.process(x.data(), x.size());
        for (const float v : x) CHECK(v == 0.0f);
    }
    SECTION("Adaa1 and Adaa2") {
        Adaa1<shape::Tanh> a1;
        a1.reset();
        Adaa2<shape::Cubic> a2;
        a2.reset();
        std::vector<float> x(8, 1.0e-38f), y(8, 1.0e-38f);
        a1.process(x.data(), x.size());
        a2.process(y.data(), y.size());
        for (const float v : x) CHECK(std::fpclassify(v) != FP_SUBNORMAL);
        for (const float v : y) CHECK(std::fpclassify(v) != FP_SUBNORMAL);
    }
    SECTION("Envelope landing on a subnormal target outputs zero") {
        Envelope e;
        e.prepare(48000.0, 64);
        e.setStart(1.0e-38f);
        const EnvSegment segs[] = {{0.001, 1.0e-38f, 0.5f}};
        e.setSegments(segs, 1);
        e.noteOn();
        std::vector<float> out(64);
        e.process(out.data(), out.size());
        for (const float v : out) CHECK(std::fpclassify(v) != FP_SUBNORMAL);
    }
    SECTION("CombFilter, static and modulated delay") {
        CombFilter c;
        c.prepare(48000.0, 64);
        c.setFeedback(0.8f);
        c.setMix(0.5f);
        c.reset();
        std::vector<float> x(64, 1.0e-38f);
        c.process(x.data(), x.size());
        for (const float v : x) CHECK(v == 0.0f);
        std::vector<float> y(64, 1.0e-38f), delays(64, 100.5f);
        c.processModulated(y.data(), delays.data(), y.size());
        for (const float v : y) CHECK(v == 0.0f);
    }
    SECTION("Phaser") {
        Phaser p;
        p.prepare(48000.0, 64);
        p.setStages(6);
        p.setFrequency(700.0f);
        p.setResonance(0.5f);
        p.setMix(0.5f);
        p.reset();
        std::vector<float> x(64, 1.0e-38f);
        p.process(x.data(), x.size());
        for (const float v : x) CHECK(v == 0.0f);
    }
    SECTION("ResonatorBank") {
        ResonatorBank b;
        b.setNoteHz(55.0f);
        b.setCount(8);
        b.setMix(0.7f);
        b.prepare(48000.0, 64);
        b.reset();
        std::vector<float> x(64, 1.0e-38f);
        b.process(x.data(), x.size());
        for (const float v : x) CHECK(v == 0.0f);
    }
    SECTION("RingModulator") {
        RingModulator r;
        r.prepare(48000.0, 64);
        r.setNoteHz(55.0f);
        r.setMix(0.5f);
        r.reset();
        std::vector<float> x(64, 1.0e-38f);
        r.process(x.data(), x.size());
        for (const float v : x) CHECK(v == 0.0f);
    }
    // The block restored the caller's mode on return.
    CHECK_FALSE(denormalsFlushed());
    fpenv::write(original);
}
