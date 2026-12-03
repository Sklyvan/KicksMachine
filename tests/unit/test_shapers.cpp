#include "dsp/Shapers.h"
#include "TestUtils.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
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

namespace {
template <typename Fn>
void checkAdaa1Ramp(const char* name) {
    // 1e-9 steps are far below the relative epsilon, so every sample takes the midpoint branch:
    // y[n] = f((x[n] + x[n-1]) / 2), the half-sample-delayed centre of the 2-sample window.
    Adaa1<Fn> s;
    s.reset();
    const double x0 = 0.4;
    (void)s.tick(x0);
    double xPrev = x0;
    for (int i = 1; i < 1000; ++i) {
        const double x = x0 + i * 1e-9;
        const double y = s.tick(x);
        INFO(name << ", ramp sample " << i);
        CHECK(std::isfinite(y));
        CHECK(y == Approx(Fn::f(x0 + (i - 0.5) * 1e-9)).margin(1e-6));
        // Discriminating: the ramp moves only 1e-6 in total, so the 1e-6 margin above also passes a
        // broken fallback (the divided difference, about 1e-8 off here, or f(x), 5e-10 off). The
        // midpoint branch computes exactly Fn::f(0.5 * (x + xPrev)) in double.
        CHECK(y == Fn::f(0.5 * (x + xPrev)));
        xPrev = x;
    }
}
} // namespace

TEST_CASE("ADAA1 on a 1e-9-step ramp equals f at the midpoint", "[shapers][adaa]") {
    // P1-DSP-012: the ramp starts at 0.4, in the unsaturated region of every shaper.
    checkAdaa1Ramp<shape::Tanh>("Tanh");
    checkAdaa1Ramp<shape::HardClip>("HardClip");
    checkAdaa1Ramp<shape::Cubic>("Cubic");
    checkAdaa1Ramp<shape::SineFold>("SineFold");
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

// ---------------------------------------------------------------------------------------------
// P1-DSP-011 (D-026): DC equality for every shaper through the float32 process(), and the
// square-ish shape::Overdrive, f(x) = sign(x) (1 - exp(-4 |x|)).

namespace {
template <typename Fn>
void checkDcEquality(const char* name) {
    for (float dc : {-3.0f, -1.0f, -0.5f, 0.0f, 0.001f, 0.3f, 1.0f, 2.5f}) {
        for (float drive : {1.0f, 4.0f}) {
            for (float gain : {1.0f, 0.5f}) {
                Adaa1<Fn> s;
                s.reset();
                std::vector<float> buf(64, dc);
                s.process(buf.data(), buf.size(), drive, gain);
                const double expected = static_cast<double>(gain) * Fn::f(static_cast<double>(dc) * drive);
                INFO(name << ": dc " << dc << ", drive " << drive << ", gain " << gain);
                CHECK(std::isfinite(buf[0]));
                for (std::size_t i = 1; i < buf.size(); ++i) {
                    INFO("sample " << i);
                    CHECK(static_cast<double>(buf[i]) == Approx(expected).margin(1e-6));
                }
                // tick in double: within 1e-9 from the second sample on.
                Adaa1<Fn> t;
                t.reset();
                const double xd = static_cast<double>(dc) * drive;
                (void)t.tick(xd);
                for (int i = 1; i < 64; ++i) CHECK(t.tick(xd) == Approx(Fn::f(xd)).margin(1e-9));
            }
        }
    }
}
} // namespace

TEST_CASE("ADAA1 equals direct evaluation for DC input", "[shapers][adaa]") {
    checkDcEquality<shape::HardClip>("HardClip");
    checkDcEquality<shape::Tanh>("Tanh");
    checkDcEquality<shape::Cubic>("Cubic");
    checkDcEquality<shape::SineFold>("SineFold");
    checkDcEquality<shape::Overdrive>("Overdrive");
}

TEST_CASE("overdrive is odd, bounded, monotone and square-ish", "[shapers][overdrive]") {
    using Od = shape::Overdrive;
    double prev = -2.0;
    for (int i = -8000; i <= 8000; ++i) {
        const double x = i * 1e-3;
        const double y = Od::f(x);
        CHECK(Od::f(-x) == -y);
        CHECK(std::abs(y) <= 1.0);
        CHECK(y >= prev);
        prev = y;
    }
    CHECK(Od::f(0.0) == 0.0);
    CHECK(Od::f(1e6) == 1.0);
    CHECK(Od::f(-1e6) == -1.0);
    // Slope 4 at the origin.
    CHECK((Od::f(1e-7) - Od::f(-1e-7)) / 2e-7 == Approx(4.0).margin(1e-6));

    // Squareness: mean |y| / peak |y| of a 0 dBFS sine at drive 1 (a sine reads 0.64, a square 1).
    auto squareness = [](auto shaper) {
        using Fn = decltype(shaper);
        auto x = sine(1000.0, 48000.0, 48000, 1.0f);
        processNaive<Fn>(x.data(), x.size());
        double sum = 0.0, peak = 0.0;
        for (float v : x) {
            sum += std::abs(static_cast<double>(v));
            peak = std::max(peak, std::abs(static_cast<double>(v)));
        }
        return sum / static_cast<double>(x.size()) / peak;
    };
    const double od = squareness(shape::Overdrive{});
    const double th = squareness(shape::Tanh{});
    INFO("squareness: overdrive " << od << ", tanh " << th);
    CHECK(od >= 0.80);
    CHECK(od >= th + 0.10);
}

TEST_CASE("overdrive antiderivatives are consistent", "[shapers][overdrive][adaa]") {
    using Od = shape::Overdrive;
    for (double x = -4.0; x <= 4.0; x += 0.0137) {
        const double h = 1e-5;
        INFO("x = " << x);
        CHECK((Od::F(x + h) - Od::F(x - h)) / (2 * h) == Approx(Od::f(x)).margin(1e-6));
        CHECK((Od::F2(x + h) - Od::F2(x - h)) / (2 * h) == Approx(Od::F(x)).margin(1e-6));
        CHECK(Od::F(-x) == Od::F(x));    // F even
        CHECK(Od::F2(-x) == -Od::F2(x)); // F2 odd
    }
    CHECK(Od::F(0.0) == 0.0);
    CHECK(Od::F2(0.0) == 0.0);
    // F2 against composite Simpson quadrature of F from 0 to x.
    for (double x : {1e-4, 0.01, 0.1, 0.124, 0.126, 0.3, 0.5, 1.0, 2.0, 4.0, 10.0, 20.0}) {
        const int intervals = 20000;
        const double hq = x / intervals;
        double s = Od::F(0.0) + Od::F(x);
        for (int i = 1; i < intervals; ++i) s += (i % 2 ? 4.0 : 2.0) * Od::F(i * hq);
        INFO("x = " << x);
        CHECK(Od::F2(x) == Approx(s * hq / 3.0).margin(1e-11));
    }
    // Near zero, for x > 0: F2 = sum_{k >= 3} (-1)^(k+1) 4^(k-2) x^k / k! = (2/3) x^3 - (2/3) x^4
    // + (8/15) x^5 - ... (independent reference, summed term by term to k = 40): relative accuracy.
    for (double x : {1e-8, 1e-5, 1e-3, 0.05}) {
        double term = 4.0 * x * x * x / 6.0; // k = 3: 4^1 x^3 / 3!
        double ref = 0.0;
        for (int k = 3; k <= 40; ++k) {
            ref += term;
            term *= -4.0 * x / (k + 1);
        }
        INFO("x = " << x);
        CHECK(Od::F2(x) == Approx(ref).epsilon(1e-12));
    }
    // Continuous at the series switch.
    const double sw = Od::kF2SeriesLimit;
    CHECK(std::abs(Od::F2(std::nextafter(sw, 0.0)) - Od::F2(sw)) < 1e-15);
}

TEST_CASE("overdrive ADAA1 and ADAA2 stay finite and bounded on extreme and near-equal input",
          "[shapers][overdrive][adaa]") {
    Adaa1<shape::Overdrive> a1;
    Adaa2<shape::Overdrive> a2;
    a1.reset();
    a2.reset();
    std::vector<float> x = {1e6f, -1e6f, 0.0f, 1e-30f, -3.0f, 3.0f, 1e-40f, 0.5f, 0.5f, 0.5f};
    auto y = x;
    a1.process(x.data(), x.size(), 10.0f);
    a2.process(y.data(), y.size(), 10.0f);
    CHECK(km::test::allFinite(x));
    CHECK(km::test::allFinite(y));
    CHECK(km::test::peakAbs(x) <= 1.0f);
    CHECK(km::test::peakAbs(y) <= 1.001f);
    // Near-equal steps take the midpoint branch: finite and on the curve.
    checkAdaa1Ramp<shape::Overdrive>("Overdrive");
}
