// ADAA2 near-region fallback (DECISIONS D-120). For the tanh family (shape::Tanh, shape::Diode, the
// waveshaper's tanh curve), every sample whose three inputs lie within kNear = 1e-3 of
// max(1, |x[n]|, |x[n-1]|, |x[n-2]|) is f at the triangle's centroid, or, where the eager form takes
// its innermost fallback (x[n] close to x[n-2] and their midpoint close to x[n-1], the flat test),
// exactly that fallback. Every other sample, and every sample of every other shaper, is the eager
// ADAA2 bit for bit.
//
// Error bound in the near region (not flat): ADAA2 is the mean of f over the triangle (uniform
// weights on the simplex), so f at the centroid differs from it by at most
// sup|f''| * sum (x_i - c)^2 / 24 <= sup|f''| * span^2 / 36. With span <= kNear * max(1, |x|) that is
// C * kNear^2 / 36 (times (1 + kNear)^2), where C = sup over x of |f''(x)| * max(1, x^2):
// tanh 0.7698 (the maximum of |tanh''| itself, at 0.6585), diode C_tanh / a (a = 0.6 at asymmetry
// 0.5, 0.2 at asymmetry 1). Bounds: tanh 2.2e-8, diode 3.6e-8 and 1.08e-7, all below the 1e-6 of
// the existing ADAA2 near-equal tests (test_adaa2.cpp), and below the eager form's own rounding
// error at the threshold (about 1e-6 for |x| <= 1, 4e-6 above; Shapers.h). Flat samples keep the
// eager fallback bit for bit, and with it the eager error (up to about 1.7e-6 * f' * max(1, |x|)).
#include "dsp/Shapers.h"
#include "dsp/Waveshapers.h"
#include "fixtures/Adaa2NearReference.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kNear = 1.0e-3;
constexpr double kTanhCurvature = 0.7698003582372115; // sup |tanh''| * max(1, x^2), at x = 0.6585

double nearBound(double curvature) {
    return curvature * kNear * kNear / 36.0 * (1.0 + kNear) * (1.0 + kNear) + 1e-14;
}

/// The eager form's innermost fallback test (unchanged by D-120).
bool flatTriple(double x0, double x1, double x2) {
    return adaaIllConditioned(x0, x2) && adaaIllConditioned(0.5 * (x0 + x2), x1);
}
/// The D-120 near region.
bool nearTriple(double x0, double x1, double x2) {
    const double lo = std::min({x0, x1, x2}), hi = std::max({x0, x1, x2});
    const double s = std::max({1.0, std::abs(x0), std::abs(x1), std::abs(x2)});
    return !(hi - lo > kNear * s);
}

/// ADAA2 exactly as before D-022 and D-120: every F2, F and f evaluated at every call.
template <typename Fn>
class EagerAdaa2 {
public:
    explicit EagerAdaa2(const Fn& fn) : fn_(fn) {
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

/// Mean of f over the triangle x0, x1, x2 (the exact ADAA2 output): 8 x 8 Gauss-Legendre on the
/// collapsed square. f is evaluated directly, so there is no cancellation; on these tiny triangles
/// the rule is exact to rounding.
template <typename Fn>
double simplexMean(const Fn& fn, double x0, double x1, double x2) {
    static constexpr std::array<double, 8> node{-0.9602898564975363, -0.7966664774136267, -0.5255324099163290,
                                                -0.1834346424956498, 0.1834346424956498,  0.5255324099163290,
                                                0.7966664774136267,  0.9602898564975363};
    static constexpr std::array<double, 8> weight{0.1012285362903763, 0.2223810344533745, 0.3137066458778873,
                                                  0.3626837833783620, 0.3626837833783620, 0.3137066458778873,
                                                  0.2223810344533745, 0.1012285362903763};
    const double d1 = x1 - x0, d2 = x2 - x0;
    double sum = 0.0;
    for (std::size_t i = 0; i < 8; ++i) {
        const double u = 0.5 * (node[i] + 1.0);
        double inner = 0.0;
        for (std::size_t j = 0; j < 8; ++j) {
            const double t = 0.5 * (node[j] + 1.0);
            inner += weight[j] * fn.f(x0 + u * d1 + (1.0 - u) * t * d2);
        }
        sum += weight[i] * (1.0 - u) * 0.5 * inner;
    }
    return 2.0 * 0.5 * sum;
}

/// Flat tops under a noise floor at the oversampled rate, like the D-022 gate inputs: a clipped
/// sweep at `top` (scaled by `drive`) plus low-passed seeded noise at `noise` (peak, before drive),
/// and a quieter stretch without clipping. Deterministic.
std::vector<double> noisyFlatTops(double top, double drive, double noise) {
    std::vector<double> x(24000);
    std::uint32_t r = 0x2545F491u;
    double lp = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        r ^= r << 13;
        r ^= r >> 17;
        r ^= r << 5;
        const double u = static_cast<double>(r) / 4294967296.0 * 2.0 - 1.0;
        lp += 0.2 * (u - lp); // band-limit the noise, as the up-sampler does
        const double phase = 2.0 * 3.141592653589793 * static_cast<double>(i) / 3000.0;
        const double body = i < 18000 ? top * std::clamp(4.0 * std::sin(phase), -1.0, 1.0) : 0.3 * top * std::sin(phase);
        x[i] = drive * (body + noise * lp);
    }
    return x;
}

struct NearStats {
    std::size_t nearCount = 0, otherCount = 0, mismatches = 0;
    double worstNear = 0.0;
};

/// Feeds `x` to Adaa2 and to the eager copy. Near samples that are not flat must be within `bound`
/// of the exact mean; every other sample must equal the eager form bit for bit.
template <typename Fn>
NearStats compareWithEager(const Fn& fn, const std::vector<double>& x, double bound) {
    Adaa2<Fn> a;
    a.setShaper(fn);
    a.reset();
    EagerAdaa2<Fn> e(fn);
    NearStats s;
    double x1 = 0.0, x2 = 0.0;
    for (double v : x) {
        const double y = a.tick(v), ye = e.tick(v);
        if (nearTriple(v, x1, x2) && !flatTriple(v, x1, x2)) {
            ++s.nearCount;
            const double err = std::abs(y - simplexMean(fn, v, x1, x2));
            s.worstNear = std::max(s.worstNear, err);
            if (!(err <= bound)) {
                INFO("near sample " << v << ", " << x1 << ", " << x2 << ": error " << err << " > " << bound);
                CHECK(err <= bound);
            }
        } else {
            ++s.otherCount;
            if (!(std::bit_cast<std::uint64_t>(y) == std::bit_cast<std::uint64_t>(ye))) ++s.mismatches;
        }
        x2 = x1;
        x1 = v;
    }
    return s;
}

std::vector<std::vector<double>> noisyInputs() {
    std::vector<std::vector<double>> in;
    for (double noise : {1e-5, 3.16e-5, 1e-4, 3.16e-4, 1e-3}) {
        in.push_back(noisyFlatTops(1.0, 16.01, noise));
        in.push_back(noisyFlatTops(0.2, 32.0, noise));
        in.push_back(noisyFlatTops(0.9, 1.0, noise));
    }
    return in;
}

using km::test::adaa2_near_reference::Triple;

template <typename Fn>
void checkFixture(const Fn& fn, std::span<const Triple> table, double curvature, const char* name) {
    INFO(name);
    const double bound = nearBound(curvature);
    std::size_t nearCount = 0, flatCount = 0, otherCount = 0;
    double worstNear = 0.0, worstFlat = 0.0, worstOther = 0.0;
    for (const Triple& t : table) {
        Adaa2<Fn> a;
        a.setShaper(fn);
        a.reset();
        EagerAdaa2<Fn> e(fn);
        (void)a.tick(t.x2);
        (void)a.tick(t.x1);
        (void)e.tick(t.x2);
        (void)e.tick(t.x1);
        const double y = a.tick(t.x0), ye = e.tick(t.x0);
        const double err = std::abs(y - t.y);
        INFO("triple " << t.x0 << ", " << t.x1 << ", " << t.x2 << ": y " << y << ", exact " << t.y);
        if (flatTriple(t.x0, t.x1, t.x2)) {
            // The eager innermost fallback, unchanged: f((xb + x[n-1]) / 2) sits (x[n-1] - xb) / 6 from
            // the centroid, so its error reaches f' * 1.7e-6 * max(1, |x|) at the threshold (the
            // eager precision Shapers.h states: about 1e-6 for |x| <= 1, 4e-6 above).
            ++flatCount;
            worstFlat = std::max(worstFlat, err);
            CHECK(std::bit_cast<std::uint64_t>(y) == std::bit_cast<std::uint64_t>(ye));
            CHECK(err <= 4e-6);
        } else if (nearTriple(t.x0, t.x1, t.x2)) {
            ++nearCount;
            worstNear = std::max(worstNear, err);
            CHECK(err <= bound);
        } else {
            ++otherCount;
            worstOther = std::max(worstOther, err);
            CHECK(std::bit_cast<std::uint64_t>(y) == std::bit_cast<std::uint64_t>(ye)); // eager, unchanged
            CHECK(err <= 1e-8);
        }
    }
    CHECK(nearCount >= 400); // the near region is exercised, not vacuous
    CHECK(flatCount >= 100);
    CHECK(otherCount >= 100);
    WARN(name << ": worst error against mpmath: near region " << worstNear << " (bound " << bound << ", " << nearCount
              << " triples); flat, eager " << worstFlat << " (" << flatCount << "); outside, eager " << worstOther
              << " (" << otherCount << ")");
}

} // namespace

TEST_CASE("ADAA2 near-region fallback matches the mpmath reference within its bound (D-120)", "[shapers][adaa2][near]") {
    namespace ref = km::test::adaa2_near_reference;
    checkFixture(shape::Tanh{}, ref::kTanh, kTanhCurvature, "tanh");
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Tanh);
    checkFixture(w, ref::kTanh, kTanhCurvature, "waveshaper tanh");
    shape::Diode half;
    half.setAsymmetry(0.5);
    checkFixture(half, ref::kDiodeHalf, kTanhCurvature / half.a, "diode asym 0.5");
    shape::Diode full;
    full.setAsymmetry(1.0);
    checkFixture(full, ref::kDiodeFull, kTanhCurvature / full.a, "diode asym 1");
}

TEST_CASE("ADAA2 near region on noisy flat tops: within the bound, eager bits elsewhere (D-120)", "[shapers][adaa2][near]") {
    const auto inputs = noisyInputs();
    const auto run = [&inputs](const auto& fn, double curvature, const char* name) {
        INFO(name);
        NearStats total;
        for (const auto& x : inputs) {
            const NearStats s = compareWithEager(fn, x, nearBound(curvature));
            total.nearCount += s.nearCount;
            total.otherCount += s.otherCount;
            total.mismatches += s.mismatches;
            total.worstNear = std::max(total.worstNear, s.worstNear);
        }
        CHECK(total.mismatches == 0);
        CHECK(total.nearCount >= 10000);
        CHECK(total.otherCount >= 10000);
        WARN(name << ": noisy flat tops, " << total.nearCount << " near samples, worst error " << total.worstNear
                  << " (bound " << nearBound(curvature) << "); " << total.otherCount << " other samples, all eager bits");
    };
    run(shape::Tanh{}, kTanhCurvature, "tanh");
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Tanh);
    run(w, kTanhCurvature, "waveshaper tanh");
    for (double asym : {0.0, 0.5, 1.0}) {
        shape::Diode d;
        d.setAsymmetry(asym);
        run(d, kTanhCurvature / d.a, asym == 0.0 ? "diode asym 0" : (asym == 0.5 ? "diode asym 0.5" : "diode asym 1"));
    }
}

TEST_CASE("ADAA2 near fallback applies only to the tanh family: other shapers keep the eager bits (D-120)", "[shapers][adaa2][near]") {
    const auto inputs = noisyInputs();
    const auto same = [&inputs](const auto& fn, const char* name) {
        INFO(name);
        using Fn = std::remove_cvref_t<decltype(fn)>;
        std::size_t mismatches = 0;
        for (const auto& x : inputs) {
            Adaa2<Fn> a;
            a.setShaper(fn);
            a.reset();
            EagerAdaa2<Fn> e(fn);
            for (double v : x)
                if (std::bit_cast<std::uint64_t>(a.tick(v)) != std::bit_cast<std::uint64_t>(e.tick(v))) ++mismatches;
        }
        CHECK(mismatches == 0);
    };
    same(shape::HardClip{}, "hard clip");
    same(shape::Cubic{}, "cubic");
    same(shape::SineFold{}, "sine fold");
    same(shape::Overdrive{}, "overdrive");
    same(shape::Atan{}, "atan");
    same(shape::Algebraic{}, "algebraic");
    same(shape::HalfSine{}, "half-sine");
    same(shape::Inflator{}, "inflator");
    same(shape::Wavefolder{}, "wavefolder");
    same(shape::Bitcrusher{}, "bitcrusher");
    using C = shape::Waveshaper::Curve;
    for (C c : {C::Atan, C::Algebraic, C::Cubic, C::HardClip}) {
        shape::Waveshaper w;
        w.setCurve(c);
        same(w, "waveshaper curve other than tanh");
    }
}

TEST_CASE("ADAA2 near fallback follows a waveshaper curve change (D-120)", "[shapers][adaa2][near]") {
    // Tanh curve (near fallback on), then atan (off) from the middle of a noisy flat top: after the
    // switch the output equals an eager atan copy switched at the same sample, bit for bit.
    const auto x = noisyFlatTops(1.0, 16.01, 1e-4);
    shape::Waveshaper tanhCurve, atanCurve;
    tanhCurve.setCurve(shape::Waveshaper::Curve::Tanh);
    atanCurve.setCurve(shape::Waveshaper::Curve::Atan);
    Adaa2<shape::Waveshaper> a;
    a.setShaper(tanhCurve);
    a.reset();
    EagerAdaa2<shape::Waveshaper> e(tanhCurve);
    const std::size_t half = 2250; // inside a flat top
    for (std::size_t i = 0; i < half; ++i) {
        (void)a.tick(x[i]);
        (void)e.tick(x[i]);
    }
    a.setShaper(atanCurve);
    e.setShaper(atanCurve);
    std::size_t mismatches = 0;
    for (std::size_t i = half; i < x.size(); ++i)
        if (std::bit_cast<std::uint64_t>(a.tick(x[i])) != std::bit_cast<std::uint64_t>(e.tick(x[i]))) ++mismatches;
    CHECK(mismatches == 0);
    // And back to tanh: the near region is on again (some samples differ from the eager form).
    a.setShaper(tanhCurve);
    e.setShaper(tanhCurve);
    std::size_t differ = 0;
    for (std::size_t i = 0; i < half; ++i)
        if (std::bit_cast<std::uint64_t>(a.tick(x[i])) != std::bit_cast<std::uint64_t>(e.tick(x[i]))) ++differ;
    CHECK(differ > 0);
}

TEST_CASE("ADAA2 block processing equals ticking on noisy flat tops (D-120)", "[shapers][adaa2][near]") {
    const auto x = noisyFlatTops(1.0, 16.01, 1e-4);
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
            const float drive = 1.0f, gain = 0.75f;
            std::vector<float> a(x.size());
            for (std::size_t i = 0; i < x.size(); ++i) a[i] = static_cast<float>(x[i]);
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
    shape::Diode d;
    d.setAsymmetry(1.0);
    check(d, "diode asym 1");
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Tanh);
    check(w, "waveshaper tanh");
    w.setCurve(shape::Waveshaper::Curve::Atan);
    check(w, "waveshaper atan");
    check(shape::HardClip{}, "hard clip");
}
