// Second-order ADAA (reference renderer only): second antiderivatives, ill-conditioning fallbacks,
// tracking, boundedness. BRIEF 6.2, DECISIONS D-016.
#include "dsp/Shapers.h"
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>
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
