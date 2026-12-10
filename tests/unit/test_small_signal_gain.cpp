// Small-signal gain of the P3 shapers (D-089 rule, D-122): every shaper declares kSmallSignalGain,
// its slope at the origin (for a parameterised shaper the largest over its parameter range), and a
// parameterised shaper reports the slope for its current parameters through smallSignalGain().
// ShaperStage, DrawnShaperStage and NonlinearStage count that slope in the live 4x to 8x switch.
// Every shaper also declares peak(a), the exact largest |f(x)| for |x| <= a (Shape concept), which
// carries the level through a group.
#include "dsp/DcBlocker.h"
#include "dsp/DrawnCurve.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <numbers>

using namespace km::dsp;
using Catch::Approx;

namespace {

constexpr double kSr = 48000.0;

/// Central difference at the origin (the curves are C1 at 0, so this is the slope there).
template <typename Fn>
double slopeAtOrigin(const Fn& fn) {
    return (fn.f(1e-7) - fn.f(-1e-7)) / 2e-7;
}

template <typename Fn>
constexpr bool declaresGain() {
    return requires { Fn::kSmallSignalGain; };
}

} // namespace

TEST_CASE("every P3 shaper declares its small-signal gain (D-089, D-122)", "[nonlinear-stage][quality-rule]") {
    STATIC_REQUIRE(declaresGain<shape::Atan>());
    STATIC_REQUIRE(declaresGain<shape::Algebraic>());
    STATIC_REQUIRE(declaresGain<shape::Waveshaper>());
    STATIC_REQUIRE(declaresGain<shape::Diode>());
    STATIC_REQUIRE(declaresGain<shape::HalfSine>());
    STATIC_REQUIRE(declaresGain<shape::Inflator>());
    STATIC_REQUIRE(declaresGain<shape::Wavefolder>());
    STATIC_REQUIRE(declaresGain<shape::Bitcrusher>());
    STATIC_REQUIRE(declaresGain<shape::LutCurve>());

    CHECK(smallSignalGain<shape::Atan>() == 1.0);
    CHECK(smallSignalGain<shape::Algebraic>() == 1.0);
    CHECK(smallSignalGain<shape::Diode>() == 1.0);
    CHECK(smallSignalGain<shape::HalfSine>() == 0.5 * std::numbers::pi); // +3.92 dB
    CHECK(smallSignalGain<shape::Wavefolder>() == 1.0);
    CHECK(smallSignalGain<shape::Bitcrusher>() == 1.0);
    CHECK(smallSignalGain<shape::Waveshaper>() == 1.5);  // steepest curve: cubic
    CHECK(smallSignalGain<shape::Inflator>() == 2.0);    // curve +50 %, effect 100 %
    CHECK(smallSignalGain<shape::LutCurve>() == 8.0 / CurveTable::kStep); // a full-range step in one interval

    // The constants are the slopes at the origin (parameterless shapers and shapers whose slope at
    // the origin does not depend on their parameters).
    CHECK(slopeAtOrigin(shape::Atan{}) == Approx(1.0).epsilon(1e-6));
    CHECK(slopeAtOrigin(shape::Algebraic{}) == Approx(1.0).epsilon(1e-6));
    CHECK(slopeAtOrigin(shape::HalfSine{}) == Approx(0.5 * std::numbers::pi).epsilon(1e-6));
    for (double asym : {0.0, 0.5, 1.0}) {
        shape::Diode d;
        d.setAsymmetry(asym);
        CHECK(slopeAtOrigin(d) == Approx(1.0).epsilon(1e-6));
        CHECK(smallSignalGain(d) == 1.0);
    }
    for (double soft : {0.25, 0.5, 1.0}) {
        shape::Wavefolder w;
        w.setSoftness(soft);
        CHECK(slopeAtOrigin(w) == Approx(1.0).epsilon(1e-6));
        CHECK(smallSignalGain(w) == 1.0);
    }
    // The bitcrusher is a staircase: zero slope inside the first step, so its gain is the chord
    // slope over whole steps, which is exactly 1 at every depth.
    for (double bits : {8.0, 10.4, 12.0, 16.0}) {
        shape::Bitcrusher b;
        b.setBits(bits);
        const double q = 1.0 / std::exp2(bits - 1.0);
        for (int k = 1; k <= 8; ++k) CHECK(b.f(k * q) / (k * q) == Approx(1.0).epsilon(1e-12));
        CHECK(smallSignalGain(b) == 1.0);
    }
}

TEST_CASE("parameterised shapers report the slope of their current parameters (D-122)", "[nonlinear-stage][quality-rule]") {
    using C = shape::Waveshaper::Curve;
    for (C c : {C::Tanh, C::Atan, C::Algebraic, C::Cubic, C::HardClip}) {
        shape::Waveshaper w;
        w.setCurve(c);
        INFO("curve " << static_cast<int>(c));
        CHECK(smallSignalGain(w) == Approx(slopeAtOrigin(w)).epsilon(1e-6));
        CHECK(smallSignalGain(w) <= smallSignalGain<shape::Waveshaper>());
    }
    for (double curve : {-0.5, -0.2, 0.0, 0.3, 0.5}) {
        for (double effect : {0.0, 0.4, 1.0}) {
            shape::Inflator inf;
            inf.setCurve(curve);
            inf.setEffect(effect);
            INFO("curve " << curve << ", effect " << effect);
            CHECK(smallSignalGain(inf) == Approx(slopeAtOrigin(inf)).epsilon(1e-6));
            CHECK(smallSignalGain(inf) <= smallSignalGain<shape::Inflator>());
        }
    }
    // A drawn curve reports the steeper of the two table intervals at the origin; with no table
    // it is the identity.
    CHECK(smallSignalGain(shape::LutCurve{}) == 1.0);
    DrawnCurve smooth;
    const std::array<CurvePoint, 3> pts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    REQUIRE(smooth.setPoints(pts));
    const CurveTable& t = smooth.acquire();
    const shape::LutCurve lut{&t};
    const double left = (t.f(0.0) - t.f(-CurveTable::kStep)) / CurveTable::kStep;
    const double right = (t.f(CurveTable::kStep) - t.f(0.0)) / CurveTable::kStep;
    CHECK(smallSignalGain(lut) == Approx(std::max(std::abs(left), std::abs(right))).epsilon(1e-12));
    CHECK(smallSignalGain(lut) > 2.0); // both segments leave 0 with slope about 2.08
    CHECK(smallSignalGain(lut) <= smallSignalGain<shape::LutCurve>());
}

TEST_CASE("stages and groups count the current slope in the live 8x switch (D-089, D-122)", "[nonlinear-stage][quality-rule]") {
    // Inflator: slope 1.5 at its defaults, 2 at curve +50 %, 1 at curve -50 % (and at effect 0).
    NonlinearStage<ShaperStage<shape::Inflator>> inf;
    shape::Inflator gentle;
    gentle.setCurve(-0.5);
    inf.stage<0>().setShaper(gentle);
    inf.stage<0>().setDrive(1.0f);
    CHECK(inf.stage<0>().smallSignalGain() == Approx(1.0).epsilon(1e-12));
    CHECK(inf.liveQuality() == RenderQuality::Live);
    shape::Inflator hot;
    hot.setCurve(0.5);
    inf.stage<0>().setShaper(hot);
    CHECK(inf.stage<0>().smallSignalGain() == Approx(2.0).epsilon(1e-12));
    CHECK(inf.liveQuality() == RenderQuality::LiveHq);
    inf.stage<0>().setDrive(0.7f); // 1.4, +2.9 dB
    CHECK(inf.liveQuality() == RenderQuality::Live);

    // Folding shapers count their bounded effective drive (D-019).
    ShaperStage<shape::Wavefolder> fold;
    fold.setDrive(251.0f);
    CHECK(fold.smallSignalGain() == Approx(boundedFoldDrive(251.0)).epsilon(1e-6));
    fold.setDrive(-251.0f);
    CHECK(fold.smallSignalGain() == Approx(boundedFoldDrive(251.0)).epsilon(1e-6));

    // A drawn-curve stage forwards the slope of its table times its drive.
    DrawnCurve smooth;
    const std::array<CurvePoint, 3> pts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    REQUIRE(smooth.setPoints(pts));
    NonlinearStage<DrawnShaperStage> drawn;
    drawn.stage<0>().setSource(&smooth);
    drawn.stage<0>().setDrive(0.5f);
    const double lutSlope = smallSignalGain(shape::LutCurve{&smooth.acquire(&drawn.stage<0>())});
    CHECK(drawn.stage<0>().smallSignalGain() == Approx(0.5 * lutSlope).epsilon(1e-12));
    CHECK(drawn.liveQuality() == RenderQuality::Live); // about 1.04
    drawn.stage<0>().setDrive(1.0f);
    CHECK(drawn.liveQuality() == RenderQuality::LiveHq); // about 2.08
}

TEST_CASE("the slope-aware drive settings count the steepest shaper slope for live 8x (D-089, D-122)", "[nonlinear-stage][quality-rule]") {
    // Half-sine (slope pi/2, +3.9 dB): live 8x already at unity drive.
    NonlinearStage<ShaperStage<shape::HalfSine>> hs;
    CHECK(hs.qualitySettingsFor(RenderQuality::Live, 1.0).factor == 8);
    CHECK(hs.qualitySettingsFor(RenderQuality::Live, 0.89).factor == 4); // 1.398, +2.9 dB
    CHECK(hs.qualitySettingsFor(RenderQuality::Live, 0.9).factor == 8);  // 1.414, +3.01 dB
    // prepare(sampleRate, maxBlock, settings) applies them, ADAA order included.
    hs.prepare(kSr, 64, hs.qualitySettingsFor(RenderQuality::Live, 1.0));
    CHECK(hs.oversampler().factor() == 8);
    CHECK(hs.oversampler().filter() == OversamplingFilter::LiveIir);
    CHECK(hs.stage<0>().order() == AdaaOrder::First);
    // prepare(sampleRate, maxBlock, quality, maxDrive) stays the drive-only D-019 policy
    // (test_aliasing_kick_band.cpp pins it to qualitySettings(quality, maxDrive)).
    hs.prepare(kSr, 64, RenderQuality::Live, 1.0);
    CHECK(hs.oversampler().factor() == qualitySettings(RenderQuality::Live, 1.0).factor);
    // Unit-slope shapers keep the D-018 thresholds on the drive itself.
    NonlinearStage<ShaperStage<shape::HardClip>> hc;
    CHECK(hc.qualitySettingsFor(RenderQuality::Live, 1.0).factor == 4);
    CHECK(hc.qualitySettingsFor(RenderQuality::Live, 1.42).factor == 8);
    hc.prepare(kSr, 64, hc.qualitySettingsFor(RenderQuality::Live, 1.0));
    CHECK(hc.oversampler().factor() == 4);
    // The steepest stage decides; linear stages do not count.
    NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Overdrive>> mixed;
    CHECK(mixed.qualitySettingsFor(RenderQuality::Live, 0.36).factor == 8); // Overdrive: 1.44
    CHECK(mixed.qualitySettingsFor(RenderQuality::Live, 0.35).factor == 4); // Overdrive: 1.40
    // The 16x threshold and the other qualities stay on the drive itself (D-019).
    CHECK(hs.qualitySettingsFor(RenderQuality::Reference, 1.0).factor == 8);
    CHECK(hs.qualitySettingsFor(RenderQuality::Reference, 16.0).factor == 8);
    CHECK(hs.qualitySettingsFor(RenderQuality::Reference, 16.01).factor == 16);
    CHECK(hs.qualitySettingsFor(RenderQuality::Live, 16.0).factor == 8);
    CHECK(hs.qualitySettingsFor(RenderQuality::Live, 16.01).factor == 16);
    CHECK(hs.qualitySettingsFor(RenderQuality::Eco, 4.0).factor == 2);
    CHECK(hs.qualitySettingsFor(RenderQuality::LiveHq, 1.0).factor == 8);
    CHECK(hs.qualitySettingsFor(RenderQuality::Reference, 1.0).order == AdaaOrder::Second);
    CHECK(hs.qualitySettingsFor(RenderQuality::Live, 1.0).order == AdaaOrder::First);
}

namespace {

/// Checks peak(a) against a 40001-point grid on [-a, a] (endpoints included). `lipschitz` bounds
/// |f'| (or is 0 for the staircase, whose maximum sits at the endpoint, which the grid holds).
/// The lower bound allows 4 ulp: monotone curves can lose monotonicity by an ulp near a flat knee.
template <typename Fn>
void checkPeak(const Fn& fn, double lipschitz, const char* name) {
    STATIC_REQUIRE(Shape<Fn>);
    for (double a : {0.0, 0.05, 0.25, 0.5, 0.7, 0.9, 1.0, 1.2, 1.5707963267948966, 2.0, 2.7, 4.0, 9.0, 100.0}) {
        double gridMax = 0.0;
        for (int i = -20000; i <= 20000; ++i) gridMax = std::max(gridMax, std::abs(fn.f(a * i / 20000.0)));
        const double p = fn.peak(a);
        INFO(name << ", a = " << a << ": peak " << p << ", grid max " << gridMax);
        CHECK(p >= gridMax * (1.0 - 4.0 * std::numeric_limits<double>::epsilon()));
        CHECK(p <= gridMax + lipschitz * a / 20000.0 + 1e-15);
        CHECK(fn.peak(-a) == p); // a magnitude
    }
}

} // namespace

TEST_CASE("every P3 shaper declares an exact output peak", "[nonlinear-stage][quality-rule]") {
    // NonlinearStage::liveQuality() carries the input level through the group with peak(a), the
    // largest |f(x)| for |x| <= a (Shape concept). Parameterised shapers give it for their current
    // parameters.
    checkPeak(shape::Atan{}, 1.0, "Atan");
    checkPeak(shape::Algebraic{}, 1.0, "Algebraic");
    checkPeak(shape::HalfSine{}, 0.5 * std::numbers::pi, "HalfSine");
    using C = shape::Waveshaper::Curve;
    for (C c : {C::Tanh, C::Atan, C::Algebraic, C::Cubic, C::HardClip}) {
        shape::Waveshaper w;
        w.setCurve(c);
        INFO("waveshaper curve " << static_cast<int>(c));
        checkPeak(w, 1.5, "Waveshaper");
    }
    for (double asym : {0.0, 0.5, 1.0}) {
        shape::Diode d;
        d.setAsymmetry(asym);
        INFO("diode asymmetry " << asym);
        checkPeak(d, 1.0, "Diode");
    }
    // Asymmetric: the softer negative half sets the peak beyond its knee (-1/a at full asymmetry).
    shape::Diode full;
    full.setAsymmetry(1.0);
    CHECK(full.peak(100.0) == Approx(5.0).epsilon(1e-12));
    for (double curve : {-0.5, -0.2, 0.0, 0.3, 0.5}) {
        for (double effect : {0.0, 0.4, 1.0}) {
            shape::Inflator inf;
            inf.setCurve(curve);
            inf.setEffect(effect);
            INFO("inflator curve " << curve << ", effect " << effect);
            checkPeak(inf, 2.0, "Inflator");
        }
    }
    // The folder is not monotone: its peak 1 - h/2 sits at x = 1 and holds for every larger a.
    for (double soft : {0.25, 0.5, 1.0}) {
        shape::Wavefolder w;
        w.setSoftness(soft);
        INFO("wavefolder softness " << soft);
        checkPeak(w, 1.0, "Wavefolder");
        CHECK(w.peak(1.0) == Approx(1.0 - 0.5 * soft).epsilon(1e-15));
        CHECK(w.peak(37.3) == w.peak(1.0));
    }
    for (double bits : {8.0, 10.4, 16.0}) {
        shape::Bitcrusher b;
        b.setBits(bits);
        INFO("bitcrusher bits " << bits);
        checkPeak(b, 0.0, "Bitcrusher");
    }
    checkPeak(shape::LutCurve{}, 1.0, "LutCurve identity");
}

namespace {

/// The slope bound the layout rule and the live composite gain use for a shape at |x| <= a
/// (ShaperStage::compositeGain() without the drive): maxSlopeWithin(a) when the shape declares it,
/// else its slope at the origin.
template <typename Fn>
double slopeBound(const Fn& fn, double a) {
    if constexpr (requires { fn.maxSlopeWithin(1.0); }) return fn.maxSlopeWithin(a);
    else return smallSignalGain(fn);
}

/// Checks slopeBound(a) against the steepest chord of a grid on [-a, a]: never below it (the
/// bound holds), and with `tight` not above it by more than the grid allows. Two grids of 20001
/// points: one over the whole range and a fine one over |x| <= min(a, 2), where every shape here
/// has its curved part.
template <typename Fn>
void checkSteepestSlope(const Fn& fn, bool tight, const char* name) {
    for (double a : {0.05, 0.2, 0.3660254, 0.5, 0.75, 1.0, 1.5, 3.25, 16.0, 64.0}) {
        double steepest = 0.0;
        for (double reach : {a, std::min(a, 2.0)}) {
            const double h = reach / 10000.0;
            for (int i = -10000; i < 10000; ++i)
                steepest = std::max(steepest, std::abs(fn.f((i + 1) * h) - fn.f(i * h)) / h);
        }
        const double bound = slopeBound(fn, a);
        INFO(name << ", |x| <= " << a << ": bound " << bound << ", steepest chord " << steepest);
        CHECK(bound >= steepest * (1.0 - 1e-9));
        if (tight) CHECK(bound <= steepest * (1.0 + 1e-3) + 1e-9);
        CHECK(bound >= smallSignalGain(fn) * (1.0 - 1e-12)); // never below the slope at the origin
    }
}

} // namespace

TEST_CASE("the slope a shaper counts is the steepest it can reach (D-123, D-210)", "[nonlinear-stage][quality-rule]") {
    // D-210 a (PR #7 round 9): ShaperStage::compositeGain() is |effective drive| x the steepest
    // slope over the argument range, for every shape. Before, the inflator counted its slope at the
    // origin (1 at curve -50 %) although it reaches 1.299 at |x| = 0.366.
    checkSteepestSlope(shape::HardClip{}, false, "HardClip");
    checkSteepestSlope(shape::Tanh{}, false, "Tanh");
    checkSteepestSlope(shape::Cubic{}, false, "Cubic");
    checkSteepestSlope(shape::Overdrive{}, false, "Overdrive");
    checkSteepestSlope(shape::SineFold{}, false, "SineFold");
    checkSteepestSlope(shape::Atan{}, false, "Atan");
    checkSteepestSlope(shape::Algebraic{}, false, "Algebraic");
    checkSteepestSlope(shape::HalfSine{}, false, "HalfSine");
    using C = shape::Waveshaper::Curve;
    for (C c : {C::Tanh, C::Atan, C::Algebraic, C::Cubic, C::HardClip}) {
        shape::Waveshaper w;
        w.setCurve(c);
        INFO("waveshaper curve " << static_cast<int>(c));
        checkSteepestSlope(w, false, "Waveshaper");
    }
    for (double asym : {0.0, 0.25, 0.5, 0.75, 1.0}) {
        shape::Diode d;
        d.setAsymmetry(asym);
        INFO("diode asymmetry " << asym);
        checkSteepestSlope(d, false, "Diode");
    }
    for (double soft : {0.25, 0.5, 1.0}) {
        shape::Wavefolder w;
        w.setSoftness(soft);
        INFO("wavefolder softness " << soft);
        checkSteepestSlope(w, false, "Wavefolder");
    }
    // The inflator declares maxSlopeWithin(): exact for every curve and effect, at every reach.
    for (double curve : {-0.5, -0.35, -0.2, 0.0, 0.3, 0.5}) {
        for (double effect : {0.0, 0.25, 0.4, 0.5, 1.0}) {
            shape::Inflator inf;
            inf.setCurve(curve);
            inf.setEffect(effect);
            INFO("inflator curve " << curve << ", effect " << effect);
            checkSteepestSlope(inf, true, "Inflator");
        }
    }
    shape::Inflator gentle;
    gentle.setCurve(-0.5);
    CHECK(gentle.maxSlopeWithin(1.0) == Approx(1.2990381).epsilon(1e-6));
    CHECK(gentle.maxSlopeWithin(0.0) == Approx(1.0).epsilon(1e-12));
    CHECK(gentle.maxSlopeWithin(-1.0) == gentle.maxSlopeWithin(1.0)); // a magnitude
    CHECK(gentle.maxSlopeWithin(64.0) == gentle.maxSlopeWithin(1.0)); // the curve is flat past 1
    STATIC_REQUIRE(noexcept(gentle.maxSlopeWithin(1.0)));
    // The bitcrusher's staircase has no finite steepest slope (chord slope 1 over whole steps); the
    // layout rule keeps it out of multi-shaper groups instead (D-211).
}

TEST_CASE("a drawn curve's peak is exact against its table nodes", "[nonlinear-stage][quality-rule]") {
    // The table is piecewise linear, so max |f| over [-a, a] is attained at a node inside or at
    // +-a; the reference scans every node. A non-monotone, asymmetric curve with interior peaks.
    const std::array<CurvePoint, 5> pts{{{-1.0f, 0.3f, 0.0f},
                                         {-0.4f, -2.5f, 0.4f},
                                         {0.0f, 0.0f, -0.3f},
                                         {0.25f, 1.7f, 0.0f},
                                         {1.0f, 0.2f, 0.0f}}};
    auto table = std::make_unique<CurveTable>();
    table->build(pts);
    const shape::LutCurve lut{table.get()};
    for (double a : {0.0, 1e-4, 0.1, 0.2499, 0.25, 0.3, 0.399, 0.4, 0.41, 0.77, 1.0, 1.5, 40.0}) {
        double ref = std::max(std::abs(lut.f(a)), std::abs(lut.f(-a)));
        for (std::size_t i = 0; i <= CurveTable::kIntervals; ++i) {
            const double x = -1.0 + static_cast<double>(i) * CurveTable::kStep;
            if (std::abs(x) <= a) ref = std::max(ref, std::abs(lut.f(x)));
        }
        INFO("a = " << a);
        CHECK(lut.peak(a) == ref);
        CHECK(table->peak(a) == ref);
    }
    CHECK(lut.peak(1.0) == Approx(2.5).epsilon(1e-6));
    checkPeak(lut, 25.0, "LutCurve drawn"); // steepest segment: below 2.5 / 0.4 x 4 (tension)
}

TEST_CASE("P3 stages carry the level through the group (D-089)", "[nonlinear-stage][quality-rule]") {
    // A stage's output peak is |output gain| x peak(|input peak x effective drive|); an asymmetric
    // shaper's own DC blocker can pass a step of 2, so its stage doubles the bound.
    ShaperStage<shape::Inflator> inf;
    inf.setDrive(2.0f);
    inf.setOutputGain(3.0f);
    CHECK(inf.outputPeak(0.25) == Approx(3.0 * shape::Inflator{}.peak(0.5)).epsilon(1e-12));
    ShaperStage<shape::Diode> diode;
    diode.setDrive(0.5f);
    diode.setOutputGain(-1.5f);
    CHECK(diode.outputPeak(1.0) == Approx(2.0 * 1.5 * shape::Diode{}.peak(0.5)).epsilon(1e-12));
    ShaperStage<shape::Wavefolder> fold;
    fold.setDrive(251.0f); // folds with the bounded effective drive (D-019)
    CHECK(fold.outputPeak(1.0) == Approx(shape::Wavefolder{}.peak(boundedFoldDrive(251.0))).epsilon(1e-12));

    // The level reaching a later stage counts: the inflator at x4 output drives the atan by +12 dB.
    NonlinearStage<ShaperStage<shape::Inflator>, ShaperStage<shape::Atan>> chain;
    shape::Inflator gentle;
    gentle.setCurve(-0.5); // slope 1 at the origin, peak 1
    chain.stage<0>().setShaper(gentle);
    CHECK(chain.liveQuality() == RenderQuality::Live);
    chain.stage<0>().setOutputGain(4.0f);
    CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    // D-210 a (PR #7 round 9): at output gain 1.4 this pin moved from Live to LiveHq. The composite
    // gain counts the inflator's steepest reachable slope (curve -50 %: 1.299 at |x| = 0.366), not
    // its slope 1 at the origin, and 1.299 x 1.4 is above +3 dB. Just under and just over:
    chain.stage<0>().setOutputGain(1.4f);
    CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    chain.stage<0>().setOutputGain(1.08f); // 1.299 x 1.08 = 1.403
    CHECK(chain.liveQuality() == RenderQuality::Live);
    chain.stage<0>().setOutputGain(1.09f); // 1.416
    CHECK(chain.liveQuality() == RenderQuality::LiveHq);
    CHECK(chain.stage<0>().compositeGain(1.0) == Approx(1.2990381).epsilon(1e-6));
    CHECK(chain.stage<0>().smallSignalGain() == Approx(1.0).epsilon(1e-12)); // the slope at the origin

    // A drawn-curve stage forwards the peak of its current table and the preset lock rule.
    DrawnCurve smooth;
    const std::array<CurvePoint, 3> pts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    REQUIRE(smooth.setPoints(pts));
    NonlinearStage<DrawnShaperStage, ShaperStage<shape::HardClip>> drawn;
    drawn.stage<0>().setSource(&smooth);
    drawn.stage<0>().setOutputGain(0.5f);
    const shape::LutCurve lut{&smooth.acquire(&drawn.stage<0>())};
    CHECK(drawn.stage<0>().outputPeak(1.0) == Approx(2.0 * 0.5 * lut.peak(1.0)).epsilon(1e-12));
    CHECK(drawn.stage<0>().outputGain() == 0.5f);
    CHECK(drawn.liveQuality() == RenderQuality::LiveHq); // the drawn curve itself: slope about 2.08
    drawn.stage<0>().setDrive(0.5f); // about 1.04
    const double level = 2.0 * 0.5 * lut.peak(0.5); // what reaches the clipper (switch level 1)
    drawn.stage<1>().setDrive(static_cast<float>(0.99 / level));
    CHECK(drawn.liveQuality() == RenderQuality::Live);
    drawn.stage<1>().setDrive(static_cast<float>(1.01 / level));
    CHECK(drawn.liveQuality() == RenderQuality::LiveHq);
    drawn.stage<0>().setOrder(AdaaOrder::None);
    CHECK(drawn.stage<0>().presetsKeepOrder());
    CHECK(!drawn.stage<0>().orderLocked());
    drawn.prepare(kSr, 64, RenderQuality::Reference);
    CHECK(drawn.stage<0>().order() == AdaaOrder::None);
    CHECK(drawn.stage<1>().order() == AdaaOrder::Second);
}

TEST_CASE("the slope-aware drive settings carry the level through the group (D-089, D-122)", "[nonlinear-stage][quality-rule]") {
    // qualitySettingsFor(Live, maxDrive) also carries the input level through the group with every
    // shaper at maxDrive (output gains, linear peak gains, exact peaks), on top of the steepest-slope
    // rule: the larger of the two decides. Here the inflator's x4 output drives the atan.
    NonlinearStage<ShaperStage<shape::Inflator>, ShaperStage<shape::Atan>> chain;
    shape::Inflator gentle;
    gentle.setCurve(-0.5); // slope 1 at the origin, peak 1
    chain.stage<0>().setShaper(gentle);
    // D-210 a (PR #7 round 9): at output gain 1.4 this pin moved from 4x to 8x (the composite gain
    // counts the inflator's steepest reachable slope, 1.299: 1.299 x 1.4 is above +3 dB).
    chain.stage<0>().setOutputGain(1.4f);
    CHECK(chain.qualitySettingsFor(RenderQuality::Live, 1.0).factor == 8);
    chain.stage<0>().setOutputGain(1.08f);
    CHECK(chain.qualitySettingsFor(RenderQuality::Live, 1.0).factor == 4); // composite 1.403, the atan sees 1.08
    chain.stage<0>().setOutputGain(1.09f);
    CHECK(chain.qualitySettingsFor(RenderQuality::Live, 1.0).factor == 8); // composite 1.416
    chain.stage<0>().setOutputGain(4.0f);
    CHECK(chain.qualitySettingsFor(RenderQuality::Live, 1.0).factor == 8); // the atan sees 4
    REQUIRE(0.25 * 4.0 * gentle.peak(0.25) < kLiveHqGainThreshold);
    CHECK(chain.qualitySettingsFor(RenderQuality::Live, 0.25).factor == 4);
    REQUIRE(0.8 * 4.0 * gentle.peak(0.8) > kLiveHqGainThreshold);
    CHECK(chain.qualitySettingsFor(RenderQuality::Live, 0.8).factor == 8);
    // Only maxDrive counts, not the current drives: an idle drive of 0 does not lower it.
    chain.stage<1>().setDrive(0.0f);
    CHECK(chain.qualitySettingsFor(RenderQuality::Live, 0.8).factor == 8);
    // A linear stage between shapers scales the carried level by its peak gain (DcBlocker: 2).
    // The atan sees 2 x min(d, 1) x d: 1.28 at d = 0.8, 1.445 at d = 0.85.
    NonlinearStage<ShaperStage<shape::HardClip>, DcBlocker, ShaperStage<shape::Atan>> dc;
    CHECK(dc.qualitySettingsFor(RenderQuality::Live, 0.8).factor == 4);
    CHECK(dc.qualitySettingsFor(RenderQuality::Live, 0.85).factor == 8);
    // Without it the same drives stay at 4x (0.72).
    NonlinearStage<ShaperStage<shape::HardClip>, ShaperStage<shape::Atan>> plain;
    CHECK(plain.qualitySettingsFor(RenderQuality::Live, 0.85).factor == 4);
    // Other qualities keep their D-019 settings.
    CHECK(dc.qualitySettingsFor(RenderQuality::Reference, 0.85).factor == 8);
    CHECK(dc.qualitySettingsFor(RenderQuality::Eco, 0.85).factor == 2);
}

TEST_CASE("every P3 shaper declares its 8x switch level (D-089)", "[nonlinear-stage][quality-rule]") {
    // +3 dB for curves that are C1 everywhere; min(+3 dB, slope) for curves with a corner where the
    // argument reaches +-1 (input clamp), as HardClip at 1. Parameterised shapers declare the
    // lowest level over their range and report the current one.
    CHECK(shape::Atan::kLiveHqSwitchLevel == kLiveHqGainThreshold);
    CHECK(shape::Algebraic::kLiveHqSwitchLevel == kLiveHqGainThreshold);
    CHECK(shape::Diode::kLiveHqSwitchLevel == kLiveHqGainThreshold);
    CHECK(shape::HalfSine::kLiveHqSwitchLevel == kLiveHqGainThreshold);
    CHECK(shape::Wavefolder::kLiveHqSwitchLevel == kLiveHqGainThreshold);
    CHECK(shape::Bitcrusher::kLiveHqSwitchLevel == 1.0);
    CHECK(shape::Waveshaper::kLiveHqSwitchLevel == 1.0);
    CHECK(shape::Inflator::kLiveHqSwitchLevel == 1.0);
    CHECK(shape::LutCurve::kLiveHqSwitchLevel == 1.0);

    using C = shape::Waveshaper::Curve;
    for (C c : {C::Tanh, C::Atan, C::Algebraic, C::Cubic, C::HardClip}) {
        shape::Waveshaper w;
        w.setCurve(c);
        INFO("curve " << static_cast<int>(c));
        CHECK(liveHqSwitchLevel(w) == (c == C::HardClip ? 1.0 : kLiveHqGainThreshold));
        CHECK(liveHqSwitchLevel(w) >= shape::Waveshaper::kLiveHqSwitchLevel);
    }
    for (double curve : {-0.5, 0.0, 0.5}) {
        for (double effect : {0.0, 0.4, 1.0}) {
            shape::Inflator inf;
            inf.setCurve(curve);
            inf.setEffect(effect);
            INFO("inflator curve " << curve << ", effect " << effect);
            const double expected =
                effect < 1.0 ? std::min(kLiveHqGainThreshold, smallSignalGain(inf)) : kLiveHqGainThreshold;
            CHECK(liveHqSwitchLevel(inf) == expected);
            CHECK(liveHqSwitchLevel(inf) >= shape::Inflator::kLiveHqSwitchLevel);
        }
    }
    CHECK(liveHqSwitchLevel(shape::LutCurve{}) == 1.0); // identity: slope 1
    DrawnCurve smooth;
    const std::array<CurvePoint, 3> pts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    REQUIRE(smooth.setPoints(pts));
    const shape::LutCurve lut{&smooth.acquire()};
    CHECK(liveHqSwitchLevel(lut) == kLiveHqGainThreshold); // slope about 2.08

    // Stages report the current level; the group switches per stage.
    ShaperStage<shape::Waveshaper> ws;
    shape::Waveshaper hard;
    hard.setCurve(C::HardClip);
    ws.setShaper(hard);
    CHECK(ws.liveHqSwitchLevel() == 1.0);
    NonlinearStage<ShaperStage<shape::Waveshaper>> g;
    g.stage<0>().setShaper(hard);
    g.stage<0>().setDrive(1.0f);
    CHECK(g.liveQuality() == RenderQuality::Live);
    g.stage<0>().setDrive(1.05f);
    CHECK(g.liveQuality() == RenderQuality::LiveHq); // a clipping hard-clip curve
    CHECK(g.qualitySettingsFor(RenderQuality::Live, 1.05).factor == 8);
    CHECK(g.qualitySettingsFor(RenderQuality::Live, 1.0).factor == 4);
    shape::Waveshaper soft;
    soft.setCurve(C::Atan);
    g.stage<0>().setShaper(soft);
    CHECK(g.liveQuality() == RenderQuality::Live); // atan at 1.05
    CHECK(g.qualitySettingsFor(RenderQuality::Live, 1.05).factor == 4);
}

TEST_CASE("a drawn curve with zero slope at the origin switches on its argument (D-123)", "[nonlinear-stage][quality-rule]") {
    // The slope at the origin is no proxy for how hard a flat-centred curve is driven. Two rules
    // cover it: the argument (level x |drive|) reaching the end corner at +-1 runs 8x, and the
    // composite small-signal gain counts the steepest slope over the argument range the level can
    // reach, so a flat centre does not zero it for the stage itself or for later stages.
    // Dead zone: flat on |x| <= 0.5, then slope 0.2 to (+-1, +-0.1). Slope 0 at the origin.
    DrawnCurve deadGentle;
    const std::array<CurvePoint, 4> gentlePts{
        {{-1.0f, -0.1f, 0.0f}, {-0.5f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f}, {1.0f, 0.1f, 0.0f}}};
    REQUIRE(deadGentle.setPoints(gentlePts));
    // Dead zone: flat on |x| <= 0.5, then slope 2 to (+-1, +-1).
    DrawnCurve deadSteep;
    const std::array<CurvePoint, 4> steepPts{
        {{-1.0f, -1.0f, 0.0f}, {-0.5f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f}}};
    REQUIRE(deadSteep.setPoints(steepPts));
    // Smooth, slope about 4.5e-4 at the origin (exponential segments flat at 0, steepest at +-1).
    DrawnCurve smoothFlat;
    const std::array<CurvePoint, 3> smoothPts{{{-1.0f, -1.0f, 1.0f}, {0.0f, 0.0f, -1.0f}, {1.0f, 1.0f, 0.0f}}};
    REQUIRE(smoothFlat.setPoints(smoothPts));

    CHECK(deadGentle.acquire().slopeAtOrigin() == 0.0);
    CHECK(deadSteep.acquire().slopeAtOrigin() == 0.0);
    CHECK(smoothFlat.acquire().slopeAtOrigin() < 1e-3);
    // Steepest slope over |x| <= a: zero inside the dead zone, the whole table from +-1 on.
    const CurveTable& steep = deadSteep.acquire();
    CHECK(steep.maxSlopeWithin(0.25) == 0.0);
    CHECK(steep.maxSlopeWithin(0.7) == Approx(2.0).epsilon(1e-9));
    CHECK(steep.maxSlopeWithin(1.0) == steep.maxSlopeWithin(7.0));
    CHECK(steep.maxSlopeWithin(std::numeric_limits<double>::quiet_NaN()) == steep.maxSlopeWithin(1.0));
    const CurveTable& smooth = smoothFlat.acquire();
    CHECK(smooth.maxSlopeWithin(0.8) == Approx(10.0 * std::exp(8.0) / std::expm1(10.0)).epsilon(1e-2));
    CHECK(shape::LutCurve{}.maxSlopeWithin(3.0) == 1.0); // identity

    // One stage: the argument past the end corner runs 8x however flat the centre is. The gentle
    // dead zone's slope (0.2) keeps the composite gain low, so only the argument rule decides.
    {
        NonlinearStage<DrawnShaperStage> g;
        g.stage<0>().setSource(&deadGentle);
        g.stage<0>().setDrive(0.99f);
        CHECK(g.liveQuality() == RenderQuality::Live);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, 0.99).factor == 4);
        g.stage<0>().setDrive(1.01f);
        CHECK(g.liveQuality() == RenderQuality::LiveHq);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, 1.01).factor == 8);
        g.stage<0>().setDrive(1.0f);
        CHECK(g.liveQuality(0.99) == RenderQuality::Live);
        CHECK(g.liveQuality(1.01) == RenderQuality::LiveHq);
        CHECK(g.liveQuality(std::numeric_limits<double>::quiet_NaN()) == RenderQuality::LiveHq);
        g.stage<0>().setSource(nullptr); // a curve has one consumer at a time
    }
    // The smooth flat-centred curve: Live while its argument stays in the flat part, 8x past the
    // corner (and already from about drive 0.82, where |drive| x the slope it reaches passes +3 dB).
    {
        NonlinearStage<DrawnShaperStage> g;
        g.stage<0>().setSource(&smoothFlat);
        g.stage<0>().setDrive(0.5f); // slope reached 10 e^5 / (e^10 - 1) = 0.067
        CHECK(g.liveQuality() == RenderQuality::Live);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, 0.5).factor == 4);
        g.stage<0>().setDrive(1.01f);
        CHECK(g.liveQuality() == RenderQuality::LiveHq);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, 1.01).factor == 8);
        g.stage<0>().setSource(nullptr);
    }

    // The review case: tanh at output gain 3 into a dead-zone curve. The level reaching the curve is
    // 3 tanh(1) = 2.28, past the corner; the gentle curve's slope (0.2) keeps the composite gain at
    // 0.6, so only the argument rule sees it. The rule was Live / factor 4 before D-123.
    {
        NonlinearStage<ShaperStage<shape::Tanh>, DrawnShaperStage> g;
        g.stage<0>().setOutputGain(3.0f);
        g.stage<1>().setSource(&deadGentle);
        CHECK(g.liveQuality() == RenderQuality::LiveHq);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, 1.0).factor == 8);
        // At output gain 1 the curve sees tanh(1) = 0.76: no corner, gentle slope, Live.
        g.stage<0>().setOutputGain(1.0f);
        CHECK(g.liveQuality() == RenderQuality::Live);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, 1.0).factor == 4);
        g.stage<1>().setSource(&smoothFlat);
        g.stage<0>().setOutputGain(3.0f);
        CHECK(g.liveQuality() == RenderQuality::LiveHq);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, 1.0).factor == 8);
        g.stage<1>().setSource(nullptr);
    }

    // The stage's own composite check counts the steepest slope it can reach: the steep dead zone at
    // drive 0.75 reaches slope 2 (composite 1.5, above +3 dB) though its slope at the origin is 0.
    {
        NonlinearStage<DrawnShaperStage> g;
        g.stage<0>().setSource(&deadSteep);
        g.stage<0>().setDrive(0.4f); // inside the dead zone: nothing reaches the slope
        CHECK(g.liveQuality() == RenderQuality::Live);
        g.stage<0>().setDrive(0.75f);
        CHECK(g.liveQuality() == RenderQuality::LiveHq);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, 0.75).factor == 8);
        g.stage<0>().setSource(nullptr);
    }

    // A flat centre does not zero the composite gain for a later stage. Steep dead zone at drive
    // 0.7 (composite there 1.4, level 0.7: Live on its own), output gain 1.1, into an atan at
    // drive 1: the atan's composite is 0.7 x 2 x 1.1 = 1.54, above +3 dB; its level is only
    // 2 x 1.1 x 0.4 = 0.88. With the slope at the origin the composite was 0 and the group Live.
    {
        NonlinearStage<DrawnShaperStage, ShaperStage<shape::Atan>> g;
        g.stage<0>().setSource(&deadSteep);
        g.stage<0>().setDrive(0.7f);
        g.stage<0>().setOutputGain(1.1f);
        CHECK(g.liveQuality() == RenderQuality::LiveHq);
        g.stage<0>().setOutputGain(0.9f); // 1.26: Live
        CHECK(g.liveQuality() == RenderQuality::Live);
        g.stage<0>().setSource(&smoothFlat);
        g.stage<0>().setDrive(0.8f); // slope 10 e^8 / (e^10 - 1) = 1.35 reached: composite 1.08 here
        g.stage<0>().setOutputGain(1.5f); // 1.62 at the atan; its level 2 x 1.5 x 0.135 = 0.41
        CHECK(g.liveQuality() == RenderQuality::LiveHq);
        g.stage<0>().setSource(nullptr);
    }
    {
        // qualitySettingsFor walks the same rule with every shaper at maxDrive: at 0.7 the atan sees
        // a composite of 1.4 x gain x 0.7, above +3 dB from gain 1.44 on (level 0.56 x gain).
        NonlinearStage<DrawnShaperStage, ShaperStage<shape::Atan>> g;
        g.stage<0>().setSource(&deadSteep);
        g.stage<0>().setOutputGain(1.5f);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, 0.7).factor == 8);
        g.stage<0>().setOutputGain(1.4f);
        CHECK(g.qualitySettingsFor(RenderQuality::Live, 0.7).factor == 4);
        g.stage<0>().setSource(nullptr);
    }
}
