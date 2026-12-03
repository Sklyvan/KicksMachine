// Small-signal gain of the P3 shapers (D-089 rule, D-122): every shaper declares kSmallSignalGain,
// its slope at the origin (for a parameterised shaper the largest over its parameter range), and a
// parameterised shaper reports the slope for its current parameters through smallSignalGain().
// ShaperStage, DrawnShaperStage and NonlinearStage count that slope in the live 4x to 8x switch.
#include "dsp/DrawnCurve.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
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
