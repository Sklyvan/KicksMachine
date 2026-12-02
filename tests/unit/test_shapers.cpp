#include "dsp/Shapers.h"
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {
std::vector<float> sine(double hz, double sr, std::size_t n, float amp) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr));
    return x;
}

template <typename Fn>
void checkAntiderivative() {
    // F' must equal f: central difference check.
    for (double x = -4.0; x <= 4.0; x += 0.37) {
        const double h = 1e-5;
        const double d = (Fn::F(x + h) - Fn::F(x - h)) / (2 * h);
        CHECK(d == Approx(Fn::f(x)).margin(1e-6));
    }
}
} // namespace

TEST_CASE("antiderivatives are consistent with the shaper", "[shapers][adaa]") {
    checkAntiderivative<shape::HardClip>();
    checkAntiderivative<shape::Tanh>();
    checkAntiderivative<shape::Cubic>();
    checkAntiderivative<shape::SineFold>();
}

TEST_CASE("ADAA1 falls back to the midpoint on ill-conditioned input", "[shapers][adaa]") {
    Adaa1<shape::Tanh> s;
    s.reset();
    (void)s.tick(0.7);
    // Identical consecutive inputs: dx = 0 must not produce NaN.
    const double y = s.tick(0.7);
    CHECK(std::isfinite(y));
    CHECK(y == Approx(std::tanh(0.7)).margin(1e-9));
    // Nearly identical large inputs: relative epsilon, still finite and correct.
    (void)s.tick(1000.0);
    const double y2 = s.tick(1000.0 + 1e-9);
    CHECK(y2 == Approx(1.0).margin(1e-9));
}

TEST_CASE("ADAA1 hard clip aliases less than naive", "[shapers][adaa][aliasing]") {
    const double sr = 48000.0, f0 = 1979.0;
    auto x = sine(f0, sr, 16384, 1.0f);
    auto naive = x;
    processNaive<shape::HardClip>(naive.data(), naive.size(), 4.0f);
    Adaa1<shape::HardClip> adaa;
    adaa.reset();
    auto anti = x;
    adaa.process(anti.data(), anti.size(), 4.0f);
    const double aNaive = km::test::aliasingDb(naive, f0, sr);
    const double aAdaa = km::test::aliasingDb(anti, f0, sr);
    CHECK(aAdaa < aNaive - 6.0);
}

TEST_CASE("shapers are bounded for extreme input", "[shapers]") {
    Adaa1<shape::Tanh> t;
    t.reset();
    std::vector<float> x = {1e6f, -1e6f, 0.0f, 1e-30f, -3.0f, 3.0f};
    t.process(x.data(), x.size(), 10.0f);
    CHECK(km::test::allFinite(x));
    CHECK(km::test::peakAbs(x) <= 1.0f);
}
