// Second-order ADAA (reference renderer only): second antiderivatives, ill-conditioning fallbacks,
// tracking, boundedness, and the lazy evaluation of flat runs. BRIEF 6.2, DECISIONS D-016, D-022.
#include "dsp/Shapers.h"
#include "dsp/Waveshapers.h"
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <random>
#include <utility>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {

template <typename Fn>
void checkSecondAntiderivative() {
    for (double x = -6.0; x <= 6.0; x += 0.37) {
        const double h = 1e-5;
        const double d = (Fn::F2(x + h) - Fn::F2(x - h)) / (2 * h);
        CHECK(d == Approx(Fn::F(x)).margin(1e-6 * std::max(1.0, std::abs(Fn::F(x)))));
        CHECK(Fn::F2(-x) == Approx(-Fn::F2(x)).margin(1e-14)); // odd: F even with F2(0) = 0
    }
    CHECK(Fn::F2(0.0) == 0.0);
}

/// Composite Simpson integral of the first antiderivative from 0 to x.
template <typename Fn>
double integrateF(double x, int intervals = 20000) {
    const double h = x / intervals;
    double s = Fn::F(0.0) + Fn::F(x);
    for (int i = 1; i < intervals; ++i) s += (i % 2 ? 4.0 : 2.0) * Fn::F(i * h);
    return s * h / 3.0;
}

template <typename Fn>
std::vector<double> run(Adaa2<Fn>& s, std::initializer_list<double> xs) {
    std::vector<double> y;
    for (double x : xs) y.push_back(s.tick(x));
    return y;
}

} // namespace

TEST_CASE("second antiderivatives are consistent with the first", "[shapers][adaa2]") {
    checkSecondAntiderivative<shape::HardClip>();
    checkSecondAntiderivative<shape::Tanh>();
    checkSecondAntiderivative<shape::Cubic>();
    checkSecondAntiderivative<shape::SineFold>();
}

TEST_CASE("second antiderivatives match numerical integration of the first", "[shapers][adaa2]") {
    for (double x : {0.01, 0.1, 0.124, 0.126, 0.5, 0.9, 1.0, 1.3, 2.0, 5.0, 10.0, 20.0}) {
        INFO("x = " << x);
        CHECK(shape::HardClip::F2(x) == Approx(integrateF<shape::HardClip>(x)).margin(1e-11));
        CHECK(shape::Cubic::F2(x) == Approx(integrateF<shape::Cubic>(x)).margin(1e-11));
        CHECK(shape::SineFold::F2(x) - shape::SineFold::F2(0.0) ==
              Approx(integrateF<shape::SineFold>(x)).margin(1e-11));
        // Tanh: closed form via the dilogarithm (Bernoulli series), Taylor series near zero.
        CHECK(shape::Tanh::F2(x) == Approx(integrateF<shape::Tanh>(x)).margin(1e-12));
    }
}

TEST_CASE("tanh second antiderivative is accurate near zero and continuous at the series switch",
          "[shapers][adaa2]") {
    // Near zero F2 = x^3/6 - x^5/60 + x^7/315: the closed form would cancel catastrophically there.
    for (double x : {1e-8, 1e-5, 1e-3, 0.05}) {
        const double ref = x * x * x / 6.0 - std::pow(x, 5) / 60.0 + std::pow(x, 7) / 315.0 - 17.0 * std::pow(x, 9) / 22680.0;
        CHECK(shape::Tanh::F2(x) == Approx(ref).epsilon(1e-13));
    }
    const double s = shape::Tanh::kF2SeriesLimit;
    // The original bound (commit 9f1aa6c loosened it to 1e-15; restored in PR #3 review round 6).
    // 1 ulp of F2(s) = 3.25e-4 is 5.4e-20, so 1e-16 is attainable; the closed form's cancelling
    // terms (about 0.41) leave a gap of 4.41e-17 on clang and MSVC.
    CHECK(std::abs(shape::Tanh::F2(std::nextafter(s, 0.0)) - shape::Tanh::F2(s)) < 1e-16);
    // Large |x|: F2 = x^2/2 - |x| ln 2 + pi^2/24 once exp(-2|x|) underflows.
    const double big = 400.0;
    CHECK(shape::Tanh::F2(big) ==
          Approx(0.5 * big * big - big * std::numbers::ln2 + std::numbers::pi * std::numbers::pi / 24.0).epsilon(1e-15));
}

TEST_CASE("ADAA2 falls back safely on ill-conditioned input", "[shapers][adaa2]") {
    SECTION("identical consecutive inputs give f(x) exactly") {
        Adaa2<shape::Tanh> s;
        s.reset();
        const auto y = run(s, {0.7, 0.7, 0.7, 0.7});
        for (double v : y) CHECK(std::isfinite(v));
        CHECK(y[2] == Approx(std::tanh(0.7)).margin(1e-12));
        CHECK(y[3] == Approx(std::tanh(0.7)).margin(1e-12));
    }
    SECTION("nearly identical consecutive inputs") {
        Adaa2<shape::Tanh> s;
        s.reset();
        const auto y = run(s, {0.7, 0.7 + 1e-9, 0.7 + 2e-9, 0.7 + 3e-9});
        CHECK(y[3] == Approx(std::tanh(0.7)).margin(1e-6));
    }
    SECTION("nearly identical large inputs use the relative epsilon") {
        Adaa2<shape::Tanh> t;
        Adaa2<shape::HardClip> c;
        t.reset();
        c.reset();
        const auto yt = run(t, {1000.0, 1000.0 + 1e-9, 1000.0 + 2e-9, 1000.0 + 3e-9});
        const auto yc = run(c, {1000.0, 1000.0 + 1e-9, 1000.0 + 2e-9, 1000.0 + 3e-9});
        CHECK(yt[3] == Approx(1.0).margin(1e-9));
        CHECK(yc[3] == Approx(1.0).margin(1e-9));
    }
    SECTION("x[n] equal to x[n-2] with a different x[n-1] uses the limit form") {
        // The output is continuous in x[n]; the fallback must agree with a nearby regular evaluation.
        Adaa2<shape::Cubic> s;
        s.reset();
        (void)s.tick(0.3);
        (void)s.tick(0.9);
        const double fallback = s.tick(0.3); // x[n] == x[n-2]
        Adaa2<shape::Cubic> r;
        r.reset();
        (void)r.tick(0.3);
        (void)r.tick(0.9);
        const double regular = r.tick(0.3 + 1e-4);
        CHECK(std::isfinite(fallback));
        CHECK(fallback == Approx(regular).margin(1e-3));
    }
    SECTION("all three inputs nearly equal") {
        Adaa2<shape::SineFold> s;
        s.reset();
        const auto y = run(s, {0.0, 1.2, 1.2 + 1e-8, 1.2 - 1e-8, 1.2});
        CHECK(y[4] == Approx(std::sin(1.2)).margin(1e-6));
    }
}

TEST_CASE("ADAA2 on a 1e-9-step ramp equals f at the centre sample", "[shapers][adaa2]") {
    Adaa2<shape::Tanh> s;
    s.reset();
    double x = 0.4;
    (void)s.tick(x);
    (void)s.tick(x + 1e-9);
    double x2 = x, x1 = x + 1e-9;
    for (int i = 2; i < 1000; ++i) {
        const double x0 = x + i * 1e-9;
        const double y = s.tick(x0);
        CHECK(std::isfinite(y));
        CHECK(y == Approx(std::tanh(x + (i - 1) * 1e-9)).margin(1e-6)); // centre of the 3-sample window
        // Discriminating: the 1e-6 margin is wider than the whole 1e-6 ramp. Every pair is
        // ill-conditioned, so ADAA2 takes its innermost fallback, f((xb + x[n-1]) / 2) with
        // xb = (x[n] + x[n-2]) / 2, computed exactly like this in double.
        CHECK(y == shape::Tanh::f(0.5 * (0.5 * (x0 + x2) + x1)));
        x2 = x1;
        x1 = x0;
    }
}

TEST_CASE("ADAA1 and ADAA2 stay finite across 1e6 random near-equal inputs", "[shapers][adaa2]") {
    auto check = [](auto shaper) {
        using Fn = decltype(shaper);
        Adaa1<Fn> a1;
        Adaa2<Fn> a2;
        a1.reset();
        a2.reset();
        std::mt19937 rng(1234);
        std::uniform_real_distribution<double> base(-50.0, 50.0), rel(-1e-5, 1e-5);
        std::uniform_int_distribution<int> pick(0, 3);
        bool finite = true;
        double x = 0.0;
        for (int i = 0; i < 1000000; ++i) {
            // Mostly near-equal steps (around the relative epsilon), sometimes a jump, sometimes a repeat.
            const int p = pick(rng);
            if (p == 0) x = base(rng);
            else if (p == 1) x = x * (1.0 + rel(rng)) + rel(rng);
            else if (p == 2) x = x + rel(rng) * 1e-6;
            const double y1 = a1.tick(x), y2 = a2.tick(x);
            // Every shaper here is bounded by 1; ADAA output is an average of f, so it must be too
            // (the margin covers rounding amplified near the epsilon threshold).
            finite = finite && std::isfinite(y1) && std::isfinite(y2) && std::abs(y1) <= 1.001 && std::abs(y2) <= 1.001;
        }
        CHECK(finite);
    };
    check(shape::HardClip{});
    check(shape::Tanh{});
    check(shape::Cubic{});
    check(shape::SineFold{});
    check(shape::Overdrive{});
}

TEST_CASE("ADAA2 tracks f with one sample of delay on slowly varying input", "[shapers][adaa2]") {
    auto check = [](auto shaper, double margin) {
        using Fn = decltype(shaper);
        Adaa2<Fn> s;
        s.reset();
        double prev = -3.0;
        (void)s.tick(prev);
        for (int i = 1; i < 6000; ++i) {
            const double x = -3.0 + i * 1e-3;
            const double y = s.tick(x);
            if (i > 2) CHECK(y == Approx(Fn::f(prev)).margin(margin));
            prev = x;
        }
    };
    check(shape::Tanh{}, 1e-6);
    check(shape::Cubic{}, 1e-6);
    check(shape::SineFold{}, 1e-6);
    check(shape::HardClip{}, 1e-3); // kinks at +-1 are smoothed over one sample
}

TEST_CASE("ADAA2 output is bounded and finite for extreme input", "[shapers][adaa2]") {
    auto check = [](auto shaper) {
        using Fn = decltype(shaper);
        Adaa2<Fn> s;
        s.reset();
        std::vector<float> x = {1e6f, -1e6f, 0.0f, 1e-30f, -3.0f, 3.0f, 3.0f, -1e-38f, 0.0f, 0.0f, 1e6f, 1e6f};
        s.process(x.data(), x.size(), 10.0f);
        CHECK(km::test::allFinite(x));
        CHECK(km::test::peakAbs(x) <= 1.0f + 1e-6f);
    };
    check(shape::HardClip{});
    check(shape::Tanh{});
    check(shape::Cubic{});
    check(shape::SineFold{});
}

TEST_CASE("ADAA2 is deterministic after reset and aliases less than ADAA1", "[shapers][adaa2]") {
    const double sr = 48000.0, f0 = 1979.0;
    std::vector<float> x(16384);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * f0 * static_cast<double>(i) / sr));

    Adaa1<shape::HardClip> a1;
    a1.reset();
    auto y1 = x;
    a1.process(y1.data(), y1.size(), 4.0f);

    Adaa2<shape::HardClip> a2;
    a2.reset();
    auto y2 = x;
    a2.process(y2.data(), y2.size(), 4.0f);
    a2.reset();
    auto y2b = x;
    a2.process(y2b.data(), y2b.size(), 4.0f);
    CHECK(y2 == y2b);

    const double alias1 = km::test::aliasingDb(y1, f0, sr);
    const double alias2 = km::test::aliasingDb(y2, f0, sr);
    INFO("ADAA1 " << alias1 << " dB, ADAA2 " << alias2 << " dB");
    CHECK(alias2 < alias1 - 3.0);
}

namespace {

/// ADAA2 exactly as it was before the memoised evaluations (D-022): every F2, F and f is computed
/// at every call. The memoised Adaa2 must reproduce it bit for bit.
template <typename Fn>
class UncachedAdaa2 {
public:
    explicit UncachedAdaa2(const Fn& fn) : fn_(fn) {
        F2x1_ = fn_.F2(0.0);
        d12_ = fn_.F(0.0);
    }
    void setShaper(const Fn& fn) {
        fn_ = fn;
        F2x1_ = fn_.F2(x1_);
        d12_ = adaaIllConditioned(x1_, x2_) ? fn_.F(0.5 * (x1_ + x2_)) : (F2x1_ - fn_.F2(x2_)) / (x1_ - x2_);
    }
    double tick(double x) {
        const double F2x = fn_.F2(x);
        const double d01 = adaaIllConditioned(x, x1_) ? fn_.F(0.5 * (x + x1_)) : (F2x - F2x1_) / (x - x1_);
        double y;
        if (!adaaIllConditioned(x, x2_)) {
            y = 2.0 * (d01 - d12_) / (x - x2_);
        } else {
            const double xb = 0.5 * (x + x2_);
            const double d = xb - x1_;
            y = adaaIllConditioned(xb, x1_) ? fn_.f(0.5 * (xb + x1_))
                                            : 2.0 / d * (fn_.F(xb) + (F2x1_ - fn_.F2(xb)) / d);
        }
        x2_ = x1_;
        x1_ = x;
        F2x1_ = F2x;
        d12_ = d01;
        return y;
    }

private:
    Fn fn_;
    double x1_ = 0.0, x2_ = 0.0, F2x1_ = 0.0, d12_ = 0.0;
};

/// Inputs full of repeats: a ramp into a long constant (a saturated flat top), short cycles of
/// exactly repeating values (what a half-band cascade makes of a constant), nearly equal values,
/// x[n] == x[n-2] with a different x[n-1], a quantised random walk (repeats at random) and
/// values in every evaluation range of the tanh family (|x| > 20, 4 to 20, the tables, the series).
std::vector<double> repeatHeavyInput() {
    std::vector<double> x;
    for (int i = 0; i < 200; ++i) x.push_back(-3.0 + 8.0 * i / 199.0); // ramp to 5
    for (int i = 0; i < 100; ++i) x.push_back(5.0);                     // flat top
    for (int i = 0; i < 60; ++i) x.push_back(i % 2 ? 16.0 : 15.999999999); // period 2, ill-conditioned
    for (int i = 0; i < 60; ++i) x.push_back(i % 3 == 0 ? 25.0 : (i % 3 == 1 ? 24.5 : 25.0000001)); // period 3
    for (int i = 0; i < 40; ++i) x.push_back(i % 2 ? 0.3 : 0.9);       // x[n] == x[n-2]
    for (int i = 0; i < 40; ++i) x.push_back(0.0);
    for (int i = 0; i < 40; ++i) x.push_back(i % 2 ? 0.05 : -0.05);
    std::mt19937 rng(7);
    std::uniform_int_distribution<int> step(-1, 1);
    double w = 0.0;
    for (int i = 0; i < 4000; ++i) {
        w += 0.125 * step(rng);
        w = std::clamp(w, -24.0, 24.0);
        x.push_back(w);
    }
    for (int i = 0; i < 100; ++i) x.push_back(-7.25); // a second flat top after the walk
    return x;
}

template <typename Fn>
void checkSameAsUncached(const Fn& fn, const char* name) {
    INFO(name);
    Adaa2<Fn> cached;
    cached.setShaper(fn);
    cached.reset();
    UncachedAdaa2<Fn> plain(fn);
    const auto x = repeatHeavyInput();
    std::size_t mismatches = 0;
    for (double v : x) {
        const double a = cached.tick(v), b = plain.tick(v);
        if (!sameBits(a, b)) ++mismatches;
    }
    CHECK(mismatches == 0);
    // A flat top converges to the exact interval mean of a constant: f(c), bit for bit.
    for (int i = 0; i < 3; ++i) (void)cached.tick(5.0);
    CHECK(sameBits(cached.tick(5.0), fn.f(5.0)));
}

} // namespace

TEST_CASE("ADAA2 memoised evaluations give the same bits as evaluating every call (D-022)", "[shapers][adaa2]") {
    checkSameAsUncached(shape::HardClip{}, "hard clip");
    checkSameAsUncached(shape::Tanh{}, "tanh");
    checkSameAsUncached(shape::Cubic{}, "cubic");
    checkSameAsUncached(shape::SineFold{}, "sine fold");
    shape::Diode diode;
    diode.setAsymmetry(1.0);
    checkSameAsUncached(diode, "diode");
    checkSameAsUncached(shape::HalfSine{}, "half-sine");
    checkSameAsUncached(shape::Inflator{}, "inflator");
    checkSameAsUncached(shape::Wavefolder{}, "wavefolder");
    checkSameAsUncached(shape::Bitcrusher{}, "bitcrusher");
    using C = shape::Waveshaper::Curve;
    const std::pair<C, const char*> curves[] = {{C::Tanh, "waveshaper tanh"}, {C::Atan, "waveshaper atan"},
                                                {C::Algebraic, "waveshaper algebraic"}, {C::Cubic, "waveshaper cubic"},
                                                {C::HardClip, "waveshaper hard clip"}};
    for (const auto& [c, name] : curves) {
        shape::Waveshaper w;
        w.setCurve(c);
        checkSameAsUncached(w, name);
    }
}

TEST_CASE("ADAA2 cached and pending values follow a curve change (D-022)", "[shapers][adaa2]") {
    // Same constant before and after setShaper: the f memo and the pending F2 and D of the old
    // curve must not leak into the new one.
    struct Scaled {
        double k = 1.0;
        double f(double x) const noexcept { return k * std::tanh(x); }
        double F(double x) const noexcept { return k * shape::Tanh::F(x); }
        double F2(double x) const noexcept { return k * shape::Tanh::F2(x); }
    };
    Adaa2<Scaled> cached;
    cached.reset();
    UncachedAdaa2<Scaled> plain(Scaled{});
    for (int i = 0; i < 50; ++i) CHECK(sameBits(cached.tick(0.8), plain.tick(0.8)));
    cached.setShaper(Scaled{0.5});
    plain.setShaper(Scaled{0.5});
    for (int i = 0; i < 50; ++i) CHECK(sameBits(cached.tick(0.8), plain.tick(0.8)));
    CHECK(cached.tick(0.8) == 0.5 * std::tanh(0.8));
    // A curve change in the middle of a flat run (F2 and D pending), then a ramp out of it.
    for (int i = 0; i < 20; ++i) CHECK(sameBits(cached.tick(3.0), plain.tick(3.0)));
    cached.setShaper(Scaled{2.0});
    plain.setShaper(Scaled{2.0});
    for (int i = 0; i < 20; ++i) {
        const double v = 3.0 - 0.1 * i;
        CHECK(sameBits(cached.tick(v), plain.tick(v)));
    }
}

TEST_CASE("ADAA2 block processing equals ticking sample by sample (D-022)", "[shapers][adaa2]") {
    // process() runs two passes per 64-sample chunk (F2 of every non-flat sample first, then the
    // recursion); the output must be the same bits as tick() for every block size, including
    // blocks that split a flat run or end in the middle of a chunk.
    const auto x = repeatHeavyInput();
    const auto check = [&x](auto shaper, const char* name) {
        INFO(name);
        using Fn = decltype(shaper);
        for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{64}, std::size_t{65}, std::size_t{1031}}) {
            INFO("block " << block);
            Adaa2<Fn> ticked, blocked;
            ticked.setShaper(shaper);
            blocked.setShaper(shaper);
            ticked.reset();
            blocked.reset();
            const float drive = 1.5f, gain = 0.75f;
            std::vector<float> a(x.size());
            for (std::size_t i = 0; i < x.size(); ++i) a[i] = static_cast<float>(x[i] / 24.0);
            std::vector<float> b = a;
            for (float& v : a) v = static_cast<float>(ticked.tick(static_cast<double>(v) * drive) * gain);
            for (std::size_t i = 0; i < b.size(); i += block) blocked.process(b.data() + i, std::min(block, b.size() - i), drive, gain);
            std::size_t mismatches = 0;
            for (std::size_t i = 0; i < a.size(); ++i)
                if (std::bit_cast<std::uint32_t>(a[i]) != std::bit_cast<std::uint32_t>(b[i])) ++mismatches;
            CHECK(mismatches == 0);
        }
    };
    check(shape::Tanh{}, "tanh");
    check(shape::HardClip{}, "hard clip");
    check(shape::Diode{}, "diode");
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Atan);
    check(w, "waveshaper atan");
}
