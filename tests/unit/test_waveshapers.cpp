// P3-DSP-004: remaining memoryless shapers (diode, selectable waveshaper curves, inflator, half-sine,
// wavefolder, bitcrusher). Every shaper provides f, F and F2 so it runs under Adaa1, Adaa2 and
// NonlinearStage. Transfer curves are checked against independent analytic references within 1e-4,
// antiderivatives against numerical integration, and the ADAA paths against exact interval means.
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"
#include "TestUtils.h"
#include "fixtures/TanhReference.h"
#include "fixtures/WaveshaperReference.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <utility>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

namespace {

constexpr double kPi = std::numbers::pi;

double sgn(double x) { return x < 0.0 ? -1.0 : 1.0; }

// Independent analytic references (not sharing code with the implementation).
double refDiode(double x, double asym) {
    const double a = 1.0 - 0.8 * asym;
    return x >= 0.0 ? std::tanh(x) : std::tanh(a * x) / a;
}
double refHalfSine(double x) { return std::abs(x) <= 1.0 ? std::sin(0.5 * kPi * x) : sgn(x); }
double refInflator(double x, double curve, double effect) {
    const double xc = std::clamp(x, -1.0, 1.0);
    const double s = std::abs(xc);
    const double A = 1.5 + curve, B = -2.0 * curve, C = curve - 0.5;
    const double D = 0.0625 - 0.25 * curve + 0.25 * curve * curve;
    const double wet = s < 1.0 ? A * s + B * s * s + C * s * s * s - D * (s * s - 2.0 * s * s * s + s * s * s * s) : 1.0;
    return (1.0 - effect) * xc + effect * sgn(xc) * wet;
}
double refFold(double x) {
    // Reflect at +-1 until inside (triangle wavefolder).
    double y = x;
    for (int i = 0; i < 1000 && std::abs(y) > 1.0; ++i) y = sgn(y) * 2.0 - y;
    return y;
}
double refFoldSoft(double x, double h) {
    // Rounded folder = the triangle averaged over [x - h, x + h] (box convolution), by quadrature.
    if (h == 0.0) return refFold(x);
    const int n = 2000;
    double s = 0.0;
    for (int i = 0; i < n; ++i) s += refFold(x - h + (i + 0.5) * (2.0 * h / n));
    return s / n;
}
double refCrush(double x, double bits) {
    const double levels = std::exp2(bits - 1.0);
    return std::round(std::clamp(x, -1.0, 1.0) * levels) / levels;
}
double refAtan(double x) { return 2.0 / kPi * std::atan(0.5 * kPi * x); }
double refAlgebraic(double x) { return x / std::sqrt(1.0 + x * x); }
double refCubic(double x) { return std::abs(x) >= 1.0 ? sgn(x) : 1.5 * x - 0.5 * x * x * x; }

struct Case {
    std::string name;
    std::function<double(double)> f, F, F2, ref;
    bool smooth;     // f continuous (central-difference check on F applies everywhere)
    bool asymmetric; // expected kAsymmetric
};

template <typename Fn>
Case makeCase(const std::string& name, Fn fn, std::function<double(double)> ref, bool smooth) {
    return {name,
            [fn](double x) { return fn.f(x); },
            [fn](double x) { return fn.F(x); },
            [fn](double x) { return fn.F2(x); },
            std::move(ref),
            smooth,
            shaperIsAsymmetric<Fn>()};
}

std::vector<Case> allCases() {
    std::vector<Case> c;
    for (double asym : {0.0, 0.5, 1.0}) {
        shape::Diode d;
        d.setAsymmetry(asym);
        c.push_back(makeCase("Diode asym " + std::to_string(asym), d, [asym](double x) { return refDiode(x, asym); }, true));
    }
    c.push_back(makeCase("HalfSine", shape::HalfSine{}, refHalfSine, true));
    // Sine fold: reference written independently of the implementation, as a shifted cosine.
    c.push_back(makeCase("SineFold", shape::SineFold{}, [](double x) { return std::cos(x - 0.5 * kPi); }, true));
    for (double curve : {-0.5, 0.0, 0.3, 0.5}) {
        for (double effect : {0.0, 0.5, 1.0}) {
            shape::Inflator inf;
            inf.setCurve(curve);
            inf.setEffect(effect);
            c.push_back(makeCase("Inflator c " + std::to_string(curve) + " e " + std::to_string(effect), inf,
                                 [curve, effect](double x) { return refInflator(x, curve, effect); }, true));
        }
    }
    c.push_back(makeCase("Wavefolder default", shape::Wavefolder{}, [](double x) { return refFoldSoft(x, 0.5); }, true));
    for (double h : {0.25, 0.75, 1.0}) {
        shape::Wavefolder wf;
        wf.setSoftness(h);
        c.push_back(makeCase("Wavefolder softness " + std::to_string(h), wf, [h](double x) { return refFoldSoft(x, h); }, true));
    }
    for (double bits : {1.0, 2.0, 3.0, 4.5, 8.0, 12.0}) {
        shape::Bitcrusher b;
        b.setBits(bits);
        c.push_back(makeCase("Bitcrusher " + std::to_string(bits), b, [bits](double x) { return refCrush(x, bits); }, false));
    }
    using C = shape::Waveshaper::Curve;
    const std::pair<C, std::function<double(double)>> curves[] = {
        {C::Tanh, [](double x) { return std::tanh(x); }},
        {C::Atan, refAtan},
        {C::Algebraic, refAlgebraic},
        {C::Cubic, refCubic},
        {C::HardClip, [](double x) { return std::clamp(x, -1.0, 1.0); }},
    };
    for (const auto& [curve, ref] : curves) {
        shape::Waveshaper w;
        w.setCurve(curve);
        c.push_back(makeCase("Waveshaper " + std::to_string(static_cast<int>(curve)), w, ref, true));
    }
    return c;
}

/// Midpoint-rule integral of g over [a, b].
double integrate(const std::function<double(double)>& g, double a, double b, int n = 4000) {
    const double h = (b - a) / n;
    double s = 0.0;
    for (int i = 0; i < n; ++i) s += g(a + (i + 0.5) * h);
    return s * h;
}

} // namespace

TEST_CASE("P3 shaper transfer curves match analytic references within 1e-4", "[shapers][p3]") {
    for (const auto& c : allCases()) {
        INFO(c.name);
        double worst = 0.0;
        for (double x = -6.0; x <= 6.0; x += 0.0037) worst = std::max(worst, std::abs(c.f(x) - c.ref(x)));
        INFO("max |f - ref| = " << worst);
        CHECK(worst < 1e-4);
    }
}

TEST_CASE("P3 shaper known values", "[shapers][p3]") {
    shape::Inflator inf; // curve 0, effect 1: 1.5 s - 0.5 s^3 - 0.0625 (s^2 - 2 s^3 + s^4)
    CHECK(inf.f(0.5) == Approx(0.68359375).margin(1e-12));
    CHECK(inf.f(1.0) == Approx(1.0).margin(1e-12));
    CHECK(inf.f(-1.0) == Approx(-1.0).margin(1e-12));
    CHECK(inf.f(3.0) == Approx(1.0).margin(1e-12));
    shape::HalfSine hs;
    CHECK(hs.f(0.5) == Approx(std::sqrt(0.5)).margin(1e-12));
    CHECK(hs.f(2.0) == Approx(1.0).margin(1e-12));
    shape::Wavefolder wf;
    CHECK(wf.f(1.0) == Approx(0.75).margin(1e-12)); // default softness 0.5: peaks at 1 - h/2
    wf.setSoftness(0.0);                            // clamped to the floor 0.25
    CHECK(wf.f(0.5) == Approx(0.5).margin(1e-12));  // linear between the rounded corners
    CHECK(wf.f(1.5) == Approx(0.5).margin(1e-12));
    CHECK(wf.f(3.0) == Approx(-0.875).margin(1e-12));
    CHECK(wf.f(-2.5) == Approx(0.5).margin(1e-12));
    CHECK(wf.f(1.0) == Approx(0.875).margin(1e-12));
    shape::Bitcrusher bc;
    bc.setBits(2.0); // levels at multiples of 0.5
    CHECK(bc.f(0.2) == Approx(0.0).margin(1e-12));
    CHECK(bc.f(0.3) == Approx(0.5).margin(1e-12));
    CHECK(bc.f(-0.8) == Approx(-1.0).margin(1e-12));
    CHECK(bc.f(5.0) == Approx(1.0).margin(1e-12));
    // D-020: the generic Character parameter (0..1) maps linearly to 8..16 bits, clamped.
    CHECK(shape::Bitcrusher::bitsForCharacter(0.0) == 8.0);
    CHECK(shape::Bitcrusher::bitsForCharacter(0.5) == 12.0);
    CHECK(shape::Bitcrusher::bitsForCharacter(1.0) == 16.0);
    CHECK(shape::Bitcrusher::bitsForCharacter(-3.0) == 8.0);
    CHECK(shape::Bitcrusher::bitsForCharacter(7.0) == 16.0);
    CHECK(shape::Bitcrusher::bitsForCharacter(std::nan("")) == 8.0);
    for (double c : {0.0, 0.3, 0.5, 1.0}) {
        shape::Bitcrusher byChar, byBits;
        byChar.setCharacter(c);
        byBits.setBits(8.0 + 8.0 * c);
        for (double x = -1.2; x <= 1.2; x += 0.0137) {
            CHECK(byChar.f(x) == byBits.f(x));
            CHECK(byChar.F(x) == byBits.F(x));
            CHECK(byChar.F2(x) == byBits.F2(x));
        }
    }
    shape::Diode d;
    d.setAsymmetry(1.0); // negative half saturates at -1 / 0.2 = -5
    CHECK(d.f(100.0) == Approx(1.0).margin(1e-12));
    CHECK(d.f(-100.0) == Approx(-5.0).margin(1e-9));
}

TEST_CASE("P3 shaper antiderivatives match numerical integration", "[shapers][p3][adaa]") {
    for (const auto& c : allCases()) {
        INFO(c.name);
        double worstF = 0.0, worstF2 = 0.0;
        for (double a = -5.0; a < 5.0; a += 0.05) {
            const double b = a + 0.05;
            worstF = std::max(worstF, std::abs((c.F(b) - c.F(a)) - integrate(c.f, a, b)));
            worstF2 = std::max(worstF2, std::abs((c.F2(b) - c.F2(a)) - integrate(c.F, a, b)));
        }
        INFO("F error " << worstF << ", F2 error " << worstF2);
        CHECK(worstF < 1e-5);
        CHECK(worstF2 < 1e-5);
        if (c.smooth) {
            for (double x = -4.0; x <= 4.0; x += 0.37) {
                const double h = 1e-5;
                CHECK((c.F(x + h) - c.F(x - h)) / (2 * h) == Approx(c.f(x)).margin(1e-6));
                CHECK((c.F2(x + h) - c.F2(x - h)) / (2 * h) == Approx(c.F(x)).margin(1e-6));
            }
        }
    }
}

TEST_CASE("P3 shaper antiderivatives are continuous at their breakpoints", "[shapers][p3][adaa]") {
    for (const auto& c : allCases()) {
        INFO(c.name);
        for (double x0 : {-4.0, -3.0, -2.0, -1.0, -0.75, -0.5, -0.25, 0.0, 0.25, 0.5, 0.75, 1.0, 2.0, 3.0, 4.0}) {
            const double e = 1e-10;
            CHECK(std::abs(c.F(x0 + e) - c.F(x0 - e)) < 1e-8);
            CHECK(std::abs(c.F2(x0 + e) - c.F2(x0 - e)) < 1e-8);
        }
    }
}

TEST_CASE("tanh antiderivative fast paths for heavy drive match an extended-precision reference", "[shapers][p3][adaa]") {
    // D-019: from |x| = 2 to 4 F and F2 come from the Taylor tables, from 4 to 20 they use power
    // series in u = exp(-2|x|), above 20 they drop the u terms. Reference in long double: F = a + log1p(u) - ln 2, F2 = pi^2/24 - a ln 2 + a^2/2 +
    // Li2(-u)/2 with Li2(-u) = sum (-u)^k / k^2 summed to convergence.
    const auto refF = [](long double a) { return a + std::log1p(std::exp(-2.0L * a)) - std::numbers::ln2_v<long double>; };
    const auto refF2 = [](long double a) {
        const long double u = std::exp(-2.0L * a);
        long double li2 = 0.0L, p = 1.0L;
        for (int k = 1; k < 400; ++k) {
            p *= -u;
            li2 += p / (static_cast<long double>(k) * k);
        }
        const long double pi = std::numbers::pi_v<long double>;
        return pi * pi / 24.0L - a * std::numbers::ln2_v<long double> + 0.5L * a * a + 0.5L * li2;
    };
    double worstF = 0.0, worstF2 = 0.0;
    // Heavy drive only (|x| >= 2); below, see the table test below and test_adaa2.
    for (double a = 2.0; a <= 40.0; a += 0.00731) {
        for (double x : {a, -a}) {
            const auto rF = static_cast<double>(refF(static_cast<long double>(a)));
            const auto rF2 = static_cast<double>(refF2(static_cast<long double>(a))) * (x < 0.0 ? -1.0 : 1.0);
            worstF = std::max(worstF, std::abs(shape::Tanh::F(x) - rF) / std::abs(rF));
            worstF2 = std::max(worstF2, std::abs(shape::Tanh::F2(x) - rF2) / std::abs(rF2));
        }
    }
    INFO("worst relative error: F " << worstF << ", F2 " << worstF2);
    CHECK(worstF < 4.0 * std::numeric_limits<double>::epsilon());
    CHECK(worstF2 < 4.0 * std::numeric_limits<double>::epsilon());
    // Continuous across the switch points (no step an ADAA divided difference could amplify).
    for (double s : {shape::Tanh::kPowerSeriesAbs, shape::Tanh::kSaturatedAbs}) {
        const double lo = std::nextafter(s, 0.0), hi = std::nextafter(s, 100.0);
        CHECK(std::abs(shape::Tanh::F(hi) - shape::Tanh::F(lo)) < 8.0 * std::numeric_limits<double>::epsilon() * s);
        CHECK(std::abs(shape::Tanh::F2(hi) - shape::Tanh::F2(lo)) < 8.0 * std::numeric_limits<double>::epsilon() * s * s);
    }
}

TEST_CASE("tanh antiderivatives on 0.125 <= |x| < 4 are accurate to a few ulp and continuous", "[shapers][p3][adaa]") {
    // D-019: the mid range uses Taylor tables (tools/dsp_design/design_tanh_tables.py), the range
    // a sub-full-scale input spends most of its time in. ADAA2 amplifies F2 rounding by about
    // 4 / (dx01 dx02), so F2 must stay near-ulp. Reference (D-049): log cosh and its integral from
    // mpmath rounded once to double, at exactly the sweep points below (tests/fixtures/TanhReference.h
    // from tools/dsp_design/design_tanh_reference.py). A long-double quadrature at test time is not
    // extended precision under MSVC, where long double is double.
    namespace ref = km::test::tanh_reference;
    double worstF = 0.0, worstF2 = 0.0, atF = 0.0, atF2 = 0.0;
    std::size_t midIdx = 0;
    for (double a = 0.125; a < 4.0; a += 0.000731, ++midIdx) {
        REQUIRE(midIdx < std::size(ref::kMid));
        REQUIRE(ref::kMid[midIdx].a == a); // the fixture holds exactly these sweep points
        const double rF = ref::kMid[midIdx].F;
        const double rF2 = ref::kMid[midIdx].F2;
        const double eF = std::abs(shape::Tanh::F(a) - rF) / rF;
        const double eF2 = std::abs(shape::Tanh::F2(a) - rF2) / rF2;
        if (eF > worstF) worstF = eF, atF = a;
        if (eF2 > worstF2) worstF2 = eF2, atF2 = a;
        CHECK(shape::Tanh::F(-a) == shape::Tanh::F(a));   // even
        CHECK(shape::Tanh::F2(-a) == -shape::Tanh::F2(a)); // odd
    }
    REQUIRE(midIdx == std::size(ref::kMid));
    INFO("worst relative error: F " << worstF / std::numeric_limits<double>::epsilon() << " eps at " << atF << ", F2 "
                                    << worstF2 / std::numeric_limits<double>::epsilon() << " eps at " << atF2);
    CHECK(worstF < 4.0 * std::numeric_limits<double>::epsilon());
    CHECK(worstF2 < 4.0 * std::numeric_limits<double>::epsilon());
    // Below 0.125 F is its Taylor series (it meets the table at 0.125), also near-ulp.
    double worstSmallF = 0.0, worstSmallF2 = 0.0;
    std::size_t smallIdx = 0;
    for (double a = 1e-3; a < 0.125; a += 0.0001237, ++smallIdx) {
        REQUIRE(smallIdx < std::size(ref::kSmall));
        REQUIRE(ref::kSmall[smallIdx].a == a);
        const double rF = ref::kSmall[smallIdx].F;
        const double rF2 = ref::kSmall[smallIdx].F2;
        worstSmallF = std::max(worstSmallF, std::abs(shape::Tanh::F(a) - rF) / rF);
        worstSmallF2 = std::max(worstSmallF2, std::abs(shape::Tanh::F2(a) - rF2) / rF2);
    }
    REQUIRE(smallIdx == std::size(ref::kSmall));
    INFO("below 0.125: F " << worstSmallF / std::numeric_limits<double>::epsilon() << " eps, F2 "
                           << worstSmallF2 / std::numeric_limits<double>::epsilon() << " eps");
    CHECK(worstSmallF < 4.0 * std::numeric_limits<double>::epsilon());
    CHECK(worstSmallF2 < 4.0 * std::numeric_limits<double>::epsilon());
    // Every join (0.125, the table interval edges, 4): the values on both sides differ by a few ulp.
    static_assert(km::dsp::tanh_tables::kHi == 4.0 && shape::Tanh::kPowerSeriesAbs == 4.0);
    for (double j = 0.125; j <= 4.0; j += 1.0 / 16.0) {
        const double lo = std::nextafter(j, 0.0), hi = j;
        INFO("join " << j);
        CHECK(std::abs(shape::Tanh::F2(hi) - shape::Tanh::F2(lo)) <= 4.0 * std::numeric_limits<double>::epsilon() * shape::Tanh::F2(hi));
        CHECK(std::abs(shape::Tanh::F(hi) - shape::Tanh::F(lo)) <= 4.0 * std::numeric_limits<double>::epsilon() * shape::Tanh::F(hi));
        CHECK(shape::Tanh::F2(hi) >= shape::Tanh::F2(lo)); // monotone across the join
        CHECK(shape::Tanh::F(hi) >= shape::Tanh::F(lo));
    }
}

namespace {

/// Atan and Algebraic F and F2 (series, binade tables, closed form; D-022) against mpmath values
/// rounded once to double (tests/fixtures/WaveshaperReference.h from
/// tools/dsp_design/design_waveshaper_reference.py).
template <typename Fn, std::size_t NS, std::size_t NJ>
void checkOddCurveAccuracy(const char* name, const km::test::waveshaper_reference::Point (&sweep)[NS],
                           const km::test::waveshaper_reference::Point (&joins)[NJ]) {
    INFO(name);
    constexpr double eps = std::numeric_limits<double>::epsilon();
    double worstF = 0.0, worstF2 = 0.0, atF = 0.0, atF2 = 0.0;
    const auto check = [&](const km::test::waveshaper_reference::Point& p) {
        const double eF = std::abs(Fn::F(p.a) - p.F) / p.F;
        const double eF2 = std::abs(Fn::F2(p.a) - p.F2) / p.F2;
        if (eF > worstF) worstF = eF, atF = p.a;
        if (eF2 > worstF2) worstF2 = eF2, atF2 = p.a;
        CHECK(Fn::F(-p.a) == Fn::F(p.a));   // even
        CHECK(Fn::F2(-p.a) == -Fn::F2(p.a)); // odd
    };
    std::size_t i = 0;
    for (double a = 1e-3; a < 4096.0; a *= 1.0137, ++i) {
        REQUIRE(i < NS);
        REQUIRE(sweep[i].a == a); // the fixture holds exactly these sweep points
        check(sweep[i]);
    }
    REQUIRE(i == NS);
    INFO("sweep worst relative error: F " << worstF / eps << " eps at " << atF << ", F2 " << worstF2 / eps << " eps at " << atF2);
    CHECK(worstF < 4.0 * eps);
    CHECK(worstF2 < 4.0 * eps);
    // Every join of the tables (and the series and closed-form switches), approached from below and
    // taken exactly: both sides near-ulp bounds the jump an ADAA2 divided difference would amplify.
    worstF = worstF2 = 0.0;
    for (const auto& p : joins) check(p);
    INFO("joins worst relative error: F " << worstF / eps << " eps at " << atF << ", F2 " << worstF2 / eps << " eps at " << atF2);
    CHECK(worstF < 4.0 * eps);
    CHECK(worstF2 < 4.0 * eps);
    for (std::size_t j = 0; j + 1 < NJ; j += 2) {
        const double lo = joins[j].a, hi = joins[j + 1].a;
        REQUIRE(lo == std::nextafter(hi, 0.0));
        INFO("join " << hi);
        // The jump across a join is a few ulp of the value (each side is near-ulp). Not checked for
        // monotonicity: at 1024 the table and the closed form are each within 1 ulp, so F can step
        // down by an ulp there, which no divided difference notices.
        CHECK(std::abs(Fn::F2(hi) - Fn::F2(lo)) <= 4.0 * eps * Fn::F2(hi));
        CHECK(std::abs(Fn::F(hi) - Fn::F(lo)) <= 4.0 * eps * Fn::F(hi));
    }
}

} // namespace

TEST_CASE("atan and algebraic antiderivatives are near-ulp and continuous at every table join", "[shapers][p3][adaa]") {
    namespace ref = km::test::waveshaper_reference;
    checkOddCurveAccuracy<shape::Atan>("atan", ref::kAtanSweep, ref::kAtanJoins);
    checkOddCurveAccuracy<shape::Algebraic>("algebraic", ref::kAlgebraicSweep, ref::kAlgebraicJoins);
    // The closed forms the tables replace agree with them to near-ulp inside the table range too
    // (above 2^-6, where the closed forms do not cancel much), so the switch at 1024 is seamless.
    for (double a = 0.1; a < 1024.0; a *= 1.37) {
        INFO("a = " << a);
        CHECK(shape::Atan::F2(a) == Approx(shape::Atan::F2Closed(a)).epsilon(1e-13));
        CHECK(shape::Algebraic::F2(a) == Approx(shape::Algebraic::F2Closed(a)).epsilon(1e-13));
    }
}

namespace {

/// Every processing path given the same nominal drive must apply the same effective drive.
template <typename Fn>
void checkDriveMappingIsPathIndependent(const char* name) {
    INFO(name);
    std::vector<float> in(512);
    for (std::size_t i = 0; i < in.size(); ++i) in[i] = 0.9f * static_cast<float>(std::sin(0.037 * static_cast<double>(i)));
    for (float d : {0.5f, 2.0f, 3.98f, 8.0f, 63.1f, 251.2f}) {
        INFO("drive " << d);
        for (AdaaOrder order : {AdaaOrder::None, AdaaOrder::First, AdaaOrder::Second}) {
            ShaperStage<Fn> st;
            st.setOrder(order);
            st.setDrive(d);
            st.reset();
            std::vector<float> viaStage = in, direct = in;
            st.process(viaStage.data(), viaStage.size());
            Adaa1<Fn> a1;
            Adaa2<Fn> a2;
            switch (order) {
            case AdaaOrder::None: processNaiveWith(Fn{}, direct.data(), direct.size(), d); break;
            case AdaaOrder::First: a1.process(direct.data(), direct.size(), d); break;
            case AdaaOrder::Second: a2.process(direct.data(), direct.size(), d); break;
            }
            CHECK(viaStage == direct);
        }
        // process() applies effectiveDrive<Fn> (boundedFoldDrive for the folders, identity for the
        // rest); tick() takes the already-driven input. Bitwise against an explicit tick loop.
        std::vector<float> mapped = in, expected(in.size());
        Adaa1<Fn> a, ref;
        a.process(mapped.data(), mapped.size(), d);
        const auto eff = static_cast<float>(effectiveDrive<Fn>(d));
        for (std::size_t i = 0; i < in.size(); ++i) expected[i] = static_cast<float>(ref.tick(static_cast<double>(in[i]) * eff));
        CHECK(mapped == expected);
        if (shaperHasBoundedDrive<Fn>()) CHECK((d > 4.0f) == (eff != d));
    }
}

} // namespace

TEST_CASE("fold drive mapping is the same on every processing path", "[shapers][p3]") {
    // PR #7 review round 2: boundedFoldDrive used to apply only through ShaperStage::setDrive, so
    // Adaa1/Adaa2::process(data, n, drive) and processNaiveWith gave folders the raw drive. The
    // mapping now lives in those processing functions, which every path goes through (D-019).
    checkDriveMappingIsPathIndependent<shape::SineFold>("SineFold");
    checkDriveMappingIsPathIndependent<shape::Wavefolder>("Wavefolder");
    checkDriveMappingIsPathIndependent<shape::Tanh>("Tanh");
    checkDriveMappingIsPathIndependent<shape::HardClip>("HardClip");
}

TEST_CASE("P3 shaper symmetry flags", "[shapers][p3]") {
    for (const auto& c : allCases()) {
        INFO(c.name);
        double oddErr = 0.0;
        for (double x = 0.013; x < 5.0; x += 0.051) oddErr = std::max(oddErr, std::abs(c.f(x) + c.f(-x)));
        const bool odd = oddErr < 1e-12;
        // Shapers flagged symmetric must be odd; asymmetric ones get a DC blocker in NonlinearStage.
        if (!c.asymmetric) CHECK(odd);
    }
    shape::Diode d;
    d.setAsymmetry(0.5);
    CHECK(std::abs(d.f(2.0) + d.f(-2.0)) > 0.1);
    CHECK(shaperIsAsymmetric<shape::Diode>());
    CHECK_FALSE(shaperIsAsymmetric<shape::Tanh>());
    CHECK_FALSE(shaperIsAsymmetric<shape::Inflator>());
}

TEST_CASE("P3 shapers under ADAA1 output the exact interval mean of f", "[shapers][p3][adaa]") {
    // ADAA1 y[n] = (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1]) is the mean of f over [x[n-1], x[n]].
    auto check = [](auto fn, const std::string& name) {
        INFO(name);
        Adaa1<decltype(fn)> a;
        a.setShaper(fn);
        a.reset();
        double prev = 0.0, worst = 0.0;
        const std::function<double(double)> f = [fn](double x) { return fn.f(x); };
        for (int i = 0; i < 400; ++i) {
            const double x = 3.0 * std::sin(0.031 * i) + 0.2 * std::sin(0.71 * i);
            const double y = a.tick(x);
            const double exact = std::abs(x - prev) > 1e-6 ? integrate(f, prev, x, 20000) / (x - prev) : fn.f(0.5 * (x + prev));
            worst = std::max(worst, std::abs(y - exact));
            prev = x;
        }
        INFO("worst " << worst);
        CHECK(worst < 1e-4);
    };
    shape::Diode d;
    d.setAsymmetry(0.7);
    check(d, "Diode");
    check(shape::HalfSine{}, "HalfSine");
    shape::Inflator inf;
    inf.setCurve(0.2);
    inf.setEffect(0.8);
    check(inf, "Inflator");
    check(shape::Wavefolder{}, "Wavefolder");
    shape::Bitcrusher bc;
    bc.setBits(4.0);
    check(bc, "Bitcrusher");
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Atan);
    check(w, "Waveshaper Atan");
    w.setCurve(shape::Waveshaper::Curve::Algebraic);
    check(w, "Waveshaper Algebraic");
}

TEST_CASE("P3 shapers under ADAA2 track the transfer curve on slow input", "[shapers][p3][adaa2]") {
    // A slow ramp (step 1e-4) through ADAA2 returns f at the delayed input within 1e-4 for the
    // continuous shapers (ADAA2 has one sample of delay).
    auto check = [](auto fn, const std::string& name) {
        INFO(name);
        Adaa2<decltype(fn)> a;
        a.setShaper(fn);
        a.reset();
        double worst = 0.0;
        double xm1 = 0.0;
        for (int i = 0; i < 60000; ++i) {
            const double x = -3.0 + 1e-4 * i;
            const double y = a.tick(x);
            if (i >= 2) worst = std::max(worst, std::abs(y - fn.f(xm1)));
            xm1 = x;
        }
        INFO("worst " << worst);
        CHECK(worst < 1e-4);
    };
    shape::Diode d;
    d.setAsymmetry(0.5);
    check(d, "Diode");
    check(shape::HalfSine{}, "HalfSine");
    check(shape::Inflator{}, "Inflator");
    check(shape::Wavefolder{}, "Wavefolder");
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Atan);
    check(w, "Waveshaper Atan");
    w.setCurve(shape::Waveshaper::Curve::Algebraic);
    check(w, "Waveshaper Algebraic");
}

TEST_CASE("P3 shapers handle ill-conditioned and extreme input", "[shapers][p3][adaa]") {
    auto check = [](auto fn, const std::string& name, double bound) {
        INFO(name);
        Adaa1<decltype(fn)> a1;
        Adaa2<decltype(fn)> a2;
        a1.setShaper(fn);
        a2.setShaper(fn);
        a1.reset();
        a2.reset();
        // Identical consecutive inputs: the midpoint fallback must return f(x).
        for (int i = 0; i < 4; ++i) {
            const double y1 = a1.tick(0.6);
            const double y2 = a2.tick(0.6);
            if (i >= 2) {
                CHECK(y1 == Approx(fn.f(0.6)).margin(1e-9));
                CHECK(y2 == Approx(fn.f(0.6)).margin(1e-6));
            }
        }
        const double extremes[] = {1e6, -1e6, 0.0, 1e-30, -1e-30, std::numeric_limits<double>::denorm_min(), 3.0, -3.0,
                                   1e6, 1e6 + 1e-3, -7.5, -7.5};
        for (double x : extremes) {
            const double y1 = a1.tick(x);
            const double y2 = a2.tick(x);
            CHECK(std::isfinite(y1));
            CHECK(std::isfinite(y2));
            CHECK(std::abs(y1) <= bound + 1e-9);
            CHECK(std::abs(y2) <= bound * 3.0 + 1e-6); // ADAA2 may overshoot on a full-scale jump, but stays bounded
        }
    };
    shape::Diode d;
    d.setAsymmetry(1.0);
    check(d, "Diode", 5.0);
    check(shape::HalfSine{}, "HalfSine", 1.0);
    check(shape::Inflator{}, "Inflator", 1.0);
    check(shape::Wavefolder{}, "Wavefolder", 1.0);
    shape::Bitcrusher bc;
    bc.setBits(3.0);
    check(bc, "Bitcrusher", 1.0);
    shape::Waveshaper w;
    for (auto curve : {shape::Waveshaper::Curve::Tanh, shape::Waveshaper::Curve::Atan, shape::Waveshaper::Curve::Algebraic,
                       shape::Waveshaper::Curve::Cubic, shape::Waveshaper::Curve::HardClip}) {
        w.setCurve(curve);
        check(w, "Waveshaper", 1.0);
    }
}

TEST_CASE("changing shaper parameters keeps the ADAA state consistent", "[shapers][p3][adaa]") {
    // After setShaper() the next ADAA1 output is the mean of the NEW curve over the last interval.
    shape::Inflator a, b;
    a.setCurve(-0.5);
    b.setCurve(0.5);
    Adaa1<shape::Inflator> s;
    s.setShaper(a);
    s.reset();
    (void)s.tick(0.2);
    (void)s.tick(0.4);
    s.setShaper(b);
    const double y = s.tick(0.7);
    const std::function<double(double)> fb = [b](double x) { return b.f(x); };
    CHECK(y == Approx(integrate(fb, 0.4, 0.7) / 0.3).margin(1e-9));

    // ADAA1 and ADAA2: after the switch the output equals a stage that always ran the new curve
    // on the same input history (no state left over from the old curve).
    Adaa1<shape::Inflator> s1, r1;
    Adaa2<shape::Inflator> s2, r2;
    s1.setShaper(a);
    s2.setShaper(a);
    r1.setShaper(b);
    r2.setShaper(b);
    s1.reset();
    s2.reset();
    r1.reset();
    r2.reset();
    for (double x : {0.1, 0.2, 0.3, 0.3}) {
        (void)s1.tick(x);
        (void)s2.tick(x);
        (void)r1.tick(x);
        (void)r2.tick(x);
    }
    s1.setShaper(b);
    s2.setShaper(b);
    for (double x : {0.301, 0.9, -0.4, -0.4, 0.2}) {
        CHECK(s1.tick(x) == Approx(r1.tick(x)).margin(1e-12));
        CHECK(s2.tick(x) == Approx(r2.tick(x)).margin(1e-9));
    }
}

TEST_CASE("P3 shapers run inside a NonlinearStage in every quality", "[shapers][p3][nonlinear-stage]") {
    for (auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
        NonlinearStage<ShaperStage<shape::Inflator>, ShaperStage<shape::Wavefolder>, ShaperStage<shape::Bitcrusher>> chain;
        shape::Bitcrusher bc;
        bc.setBits(6.0);
        chain.stage<2>().setShaper(bc);
        chain.stage<1>().setDrive(2.0f);
        chain.prepare(48000.0, 64, q);
        std::vector<float> x(4800);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(1.5 * std::sin(2.0 * kPi * 55.0 * static_cast<double>(i) / 48000.0));
        chain.process(x.data(), x.size());
        CHECK(km::test::allFinite(x));
        CHECK(km::test::peakAbs(x) <= 1.25f); // shapers bound to 1; margin for half-band overshoot
    }
}
