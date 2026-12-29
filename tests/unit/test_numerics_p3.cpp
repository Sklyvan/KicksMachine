// P3-DSP-027 numerics rules, applied to the P3 blocks of this branch (shapers, drawn curve,
// parametric EQ, automation lanes):
//  - a decaying 10 s tail costs at most 1.5x the CPU of the same tail with denormals impossible
//    (every block with feedback state sets FTZ/DAZ itself; the baseline forces it from outside);
//  - DC after each asymmetric shaper, measured at the group output, is below 1e-3 (each asymmetric
//    stage runs its own DC blocker at the high rate, before any later clipper of the group);
//  - no virtual dispatch: blocks are not polymorphic, and each has prepare / reset / process.
#include "dsp/AutomationLane.h"
#include "dsp/Denormals.h"
#include "dsp/DrawnCurve.h"
#include "dsp/NonlinearStage.h"
#include "dsp/ParametricEq.h"
#include "dsp/Waveshapers.h"
#include "AllocCounter.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <functional>
#include <new>
#include <numbers>
#include <string>
#include <type_traits>
#include <vector>

using namespace km::dsp;

namespace {

void* volatile gAllocSink = nullptr; // see the allocation counter self-test

template <typename B>
concept DspBlock = requires(B b, float* p, std::size_t n) {
    b.prepare(48000.0, 64);
    b.reset();
    b.process(p, n);
};

template <typename B>
concept LaneBlock = requires(B b, float* p, std::size_t n) {
    b.prepare(48000.0, 64);
    b.reset();
    { b.process(p, n) } -> std::same_as<bool>;
};

using LiveDiode = NonlinearStage<ShaperStage<shape::Diode>>;
using LiveDrawn = NonlinearStage<DrawnShaperStage>;

static_assert(!std::is_polymorphic_v<ParametricEq>);
static_assert(!std::is_polymorphic_v<AutomationLane>);
static_assert(!std::is_polymorphic_v<CurveTable>);
static_assert(!std::is_polymorphic_v<DrawnShaperStage>);
static_assert(!std::is_polymorphic_v<LiveDiode>);
static_assert(!std::is_polymorphic_v<shape::Waveshaper>);
static_assert(!std::is_polymorphic_v<shape::Inflator>);
static_assert(!std::is_polymorphic_v<shape::Wavefolder>);
static_assert(!std::is_polymorphic_v<shape::Bitcrusher>);
static_assert(DspBlock<ParametricEq>);
static_assert(LaneBlock<AutomationLane>);
static_assert(requires(LiveDiode s, float* p, std::size_t n) {
    s.prepare(48000.0, 64, RenderQuality::Live);
    s.reset();
    s.process(p, n);
});
static_assert(LiveDiode::kHasDcBlocker && LiveDrawn::kHasDcBlocker);
static_assert(!NonlinearStage<ShaperStage<shape::Inflator>>::kHasDcBlocker);

/// Seconds for `run` (min of reps), with or without an outer FTZ/DAZ guard.
double timeIt(const std::function<void()>& run, bool outerGuard, int reps = 3) {
    double best = 1e30;
    for (int r = 0; r < reps; ++r) {
        const auto t0 = std::chrono::steady_clock::now();
        if (outerGuard) {
            const ScopedNoDenormals guard;
            run();
        } else {
            run();
        }
        const auto t1 = std::chrono::steady_clock::now();
        best = std::min(best, std::chrono::duration<double>(t1 - t0).count());
    }
    return best;
}

/// 10 s at 48 kHz in 128-sample blocks into a freshly reset block.
/// Tail: one impulse of 0.9, then silence (the literal decaying tail).
/// Stress: a 1e-36 impulse every block, which keeps float feedback states in the subnormal range
/// for the whole run (a plain decay only passes through it), so a missing guard shows up.
template <typename Block>
std::function<void()> tailRun(Block& block, bool stress) {
    return [&block, stress] {
        block.reset();
        std::array<float, 128> buf{};
        for (int b = 0; b < 3750; ++b) {
            buf.fill(0.0f);
            if (b == 0) buf[0] = 0.9f;
            if (stress) buf[0] = 1.0e-36f;
            block.process(buf.data(), buf.size());
        }
    };
}

template <typename Block>
void checkTail(const std::string& name, Block& block) {
    for (bool stress : {false, true}) {
        auto run = tailRun(block, stress);
        run(); // warm-up
        // Interleave the two measurements so frequency scaling affects both alike.
        double own = 1e30, flushed = 1e30;
        for (int i = 0; i < 3; ++i) {
            own = std::min(own, timeIt(run, false, 1));
            flushed = std::min(flushed, timeIt(run, true, 1));
        }
        const double ratio = own / flushed;
        INFO(name << (stress ? " (subnormal stress)" : " (decaying tail)") << ": " << own * 1e3 << " ms, flushed baseline "
                  << flushed * 1e3 << " ms, ratio " << ratio);
        CHECK(ratio < 1.5);
        WARN(name << (stress ? " stress" : " tail") << " ratio " << ratio);
    }
}

} // namespace

// Runs serially under ctest (tests/CMakeLists.txt, D-128): it compares timings.
TEST_CASE("decaying 10 s tails cost at most 1.5x the denormal-free baseline", "[numerics][p3][denormal][timing]") {
    {
        ParametricEq eq;
        eq.prepare(48000.0, 128);
        for (std::size_t i = 0; i < ParametricEq::kMaxBells; ++i) {
            BellSettings b;
            b.enabled = true;
            b.freqHz = 30.0f * static_cast<float>(i + 1);
            b.gainDb = 9.0f;
            b.q = 8.0f;
            eq.setBell(i, b);
        }
        checkTail("EQ 20 static bells", eq);
        for (std::size_t i = 0; i < ParametricEq::kMaxBells; ++i) {
            BellSettings b = eq.bell(i);
            b.automated = true;
            eq.setBell(i, b);
        }
        checkTail("EQ 20 automated bells", eq);
    }
    {
        LiveDiode st;
        st.stage<0>().setDrive(4.0f);
        st.prepare(48000.0, 128, RenderQuality::Live);
        checkTail("NonlinearStage diode live", st);
        st.prepare(48000.0, 128, RenderQuality::Reference);
        checkTail("NonlinearStage diode reference", st);
    }
    {
        NonlinearStage<ShaperStage<shape::Inflator>, ShaperStage<shape::Wavefolder>, ShaperStage<shape::Bitcrusher>,
                       ShaperStage<shape::HalfSine>, ShaperStage<shape::Waveshaper>>
            st;
        st.prepare(48000.0, 128, RenderQuality::LiveHq);
        checkTail("NonlinearStage five P3 shapers live HQ", st);
    }
    {
        DrawnCurve curve;
        LiveDrawn st;
        st.stage<0>().setSource(&curve);
        st.prepare(48000.0, 128, RenderQuality::Live);
        checkTail("NonlinearStage drawn curve live", st);
    }
}

TEST_CASE("the allocation counter sees plain and over-aligned allocations", "[numerics][p3][rt]") {
    if (!km::test::allocCounterActive())
        SKIP("allocation counter compiled out (sanitizer build: ASan, TSan or RTSan intercept allocation)");
    struct alignas(64) Wide {
        float v[16];
    };
    // Each pointer escapes through a volatile store. A new-expression whose result is only deleted
    // may be elided ([expr.new]/10), and Apple clang does elide all four pairs at -O3 (the replaced
    // operator new is then never called and the counter reads 0). Real audio-path allocations
    // escape into object state, so this is the case the counter has to see.
    const auto escape = [](auto* p) noexcept {
        gAllocSink = p;
        return p;
    };
    const long before = km::test::audioThreadAllocations();
    {
        km::test::AudioThreadScope audio;
        delete escape(new int(1));
        delete escape(new Wide{});      // operator new(size, align_val_t)
        delete[] escape(new Wide[3]{}); // operator new[](size, align_val_t)
        auto* p = escape(new (std::nothrow) Wide{});
        delete p;
    }
    CHECK(km::test::audioThreadAllocations() - before == 4);
    delete escape(new Wide{}); // outside the scope: not counted
    CHECK(km::test::audioThreadAllocations() - before == 4);
}

namespace {

/// Time of a lane's 2 s and the 8 s behind it over the same with denormals impossible. `pairs`
/// measurements of each in turn, each over 40 notes, so that a pause of the machine cannot decide it.
template <typename Lane>
double laneCost(const char* name, Lane& lane, int pairs) {
    std::array<float, 128> buf{};
    auto run = [&] {
        for (int note = 0; note < 40; ++note) {
            lane.noteOn();
            for (int b = 0; b < 3750; ++b)
                if (!lane.process(buf.data(), buf.size())) buf[0] = lane.value();
        }
    };
    run();
    double own = 1e30, flushed = 1e30;
    for (int i = 0; i < pairs; ++i) {
        own = std::min(own, timeIt(run, false, 1));
        flushed = std::min(flushed, timeIt(run, true, 1));
    }
    WARN(name << ": " << own * 1e3 << " ms vs " << flushed * 1e3 << " ms, ratio " << own / flushed);
    return own / flushed;
}

/// A lane with the planted defect: its recursion runs in float, stays among the subnormal numbers, and nothing
/// flushes them.
struct SubnormalLane {
    float u = 0.0f;
    int left = 0;
    void noteOn() noexcept {
        u = 4.0e-39f;
        left = 750;
    }
    bool process(float* out, std::size_t n) noexcept {
        if (left == 0) return false;
        --left;
        for (std::size_t i = 0; i < n; ++i) {
            out[i] = u;
            u = u * 0.999f + 4.0e-42f;
        }
        return true;
    }
    [[nodiscard]] float value() const noexcept { return u; }
};

} // namespace

// Runs serially under ctest (D-392): it compares timings.
TEST_CASE("automation lane tail has no denormal cost", "[numerics][p3][denormal][timing]") {
    // Lanes carry no feedback state; the envelope recursion decays at most to e^-10 of its range. It runs in double, so
    // breakpoints, which are floats, cannot take it to a subnormal number.
    const std::array<LaneBreakpoint, 3> bps{{{0.0f, 1.0f, 1.0f}, {0.5f, 1.0e-30f, -1.0f}, {1.0f, 0.0f, 0.0f}}};
    AutomationLane lane;
    lane.prepare(48000.0, 128);
    REQUIRE(lane.setBreakpoints(bps));
    lane.setLengthSeconds(2.0);
    CHECK(laneCost("lane", lane, 100) < 1.5);
}

#if defined(__x86_64__) || defined(_M_X64)
// The measurement above does see denormals. Only on x86-64: other processors may take no longer for them.
TEST_CASE("the denormal cost of a lane is measured: a lane with subnormal state is over the bound", "[numerics][p3][denormal][timing]") {
    SubnormalLane lane;
    CHECK(laneCost("lane with subnormal state", lane, 5) > 1.5);
}
#endif

TEST_CASE("the DC blocker runs before a following clipper: the clip ceiling holds", "[numerics][p3][dc]") {
    // BRIEF 6.3: DC blocker after the asymmetric stage and BEFORE the final clipper. A diode at
    // +12 dB followed by a hard clip in the same group must never exceed the clip ceiling, from the
    // first sample on (the review measured 1.157, and 1.29 in the first 100 ms, with the blocker at
    // the group output).
    // The ceiling is 1 at the high rate, where the clipper runs. Band-limiting that clipped signal
    // back to the base rate overshoots slightly with ANY clipper in a group: HardClip alone on a
    // DC-free sine measures 1.0013 (live), 1.0023 (live HQ), 1.0005 (reference) at drive 4 and up to
    // 1.0086 at drive 16. The bound below is that down-sampler overshoot, not DC (D-047 correction).
    constexpr float kDownsamplerOvershoot = 0.005f;
    for (auto q : {RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
        for (double asym : {0.5, 1.0}) {
            NonlinearStage<ShaperStage<shape::Diode>, ShaperStage<shape::HardClip>> chain;
            shape::Diode d;
            d.setAsymmetry(asym);
            chain.stage<0>().setShaper(d);
            chain.stage<0>().setDrive(4.0f);
            chain.prepare(48000.0, 128, q);
            std::vector<float> x(96000);
            for (std::size_t i = 0; i < x.size(); ++i)
                x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * 50.0 * static_cast<double>(i) / 48000.0));
            for (std::size_t i = 0; i < x.size(); i += 128) chain.process(x.data() + i, 128);
            const float firstPeak = km::test::peakAbs(std::vector<float>(x.begin(), x.begin() + 4800));
            INFO("quality " << static_cast<int>(q) << ", asymmetry " << asym << ": peak " << km::test::peakAbs(x)
                            << ", first 100 ms peak " << firstPeak);
            CHECK(km::test::peakAbs(x) <= 1.0f + kDownsamplerOvershoot);
            CHECK(firstPeak <= 1.0f + kDownsamplerOvershoot);
        }
    }
}

TEST_CASE("DC after each asymmetric shaper is below 1e-3 at the group output", "[numerics][p3][dc]") {
    DrawnCurve asymCurve;
    const std::array<CurvePoint, 3> pts{{{-1.0f, -0.3f, 0.2f}, {0.0f, 0.0f, 0.6f}, {1.0f, 1.0f, 0.0f}}};
    REQUIRE(asymCurve.setPoints(pts));

    const auto sine = [](std::size_t n) {
        std::vector<float> x(n);
        for (std::size_t i = 0; i < n; ++i) x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * 50.0 * static_cast<double>(i) / 48000.0));
        return x;
    };
    // Mean over the last second (50 whole periods of 50 Hz) after 2 s of settling.
    const auto lastSecondMean = [](const std::vector<float>& y) { return km::test::mean(y, y.size() - 48000); };

    for (auto q : {RenderQuality::Live, RenderQuality::Reference}) {
        for (float drive : {1.0f, 4.0f}) {
            for (double asym : {0.5, 1.0}) {
                LiveDiode st;
                shape::Diode d;
                d.setAsymmetry(asym);
                st.stage<0>().setShaper(d);
                st.stage<0>().setDrive(drive);
                st.prepare(48000.0, 512, q);
                auto y = sine(3 * 48000);
                st.process(y.data(), y.size());
                // The shaper alone is clearly asymmetric (its own output carries DC).
                auto raw = sine(48000);
                processNaiveWith(d, raw.data(), raw.size(), drive);
                INFO("diode asym " << asym << ", drive " << drive << ": raw DC " << km::test::mean(raw) << ", output DC "
                                   << lastSecondMean(y));
                CHECK(std::abs(km::test::mean(raw)) > 1e-2);
                CHECK(std::abs(lastSecondMean(y)) < 1e-3);
            }
            LiveDrawn st;
            st.stage<0>().setSource(&asymCurve);
            st.stage<0>().setDrive(drive);
            st.prepare(48000.0, 512, q);
            auto y = sine(3 * 48000);
            st.process(y.data(), y.size());
            auto raw = sine(48000);
            processNaiveWith(shape::LutCurve{&asymCurve.acquire()}, raw.data(), raw.size(), drive);
            INFO("drawn curve, drive " << drive << ": raw DC " << km::test::mean(raw) << ", output DC " << lastSecondMean(y));
            CHECK(std::abs(km::test::mean(raw)) > 1e-2);
            CHECK(std::abs(lastSecondMean(y)) < 1e-3);
        }
    }
}
