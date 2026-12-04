// Kick-band aliasing gate across the whole drive range (DECISIONS D-019). The parameter registry
// lets every shaper drive go from 0 to +48 dB; the literal gate (test_aliasing.cpp,
// test_aliasing_p3.cpp: 1 to 20 kHz at 0 dBFS, drives +0 and +12 dB) stays as it is. This gate
// covers the band where kick fundamentals and their low harmonics live, at every drive:
//   tones 20 Hz to 5 kHz in sixth-octave steps (20 Hz * 2^(i/6), i = 0..47, each moved down to an
//   odd bin, so the lowest is 14.6 Hz and the highest 4.56 kHz), 0 dBFS at 48 kHz, the D-017 coherent
//   method (odd bins of a 16384-point frame, rectangular window, aliased energy of every
//   non-harmonic bin from 1 Hz to 20 kHz);
//   drives +0, +12, +24, +36 and +48 dB on every shaper, through a NonlinearStage prepared with
//   the drive-aware policy (qualitySettings(quality, drive));
//   reference below -80 dBFS, live below -60 dBFS.
// Settling is 32768 samples (not 8192): asymmetric shapers start with a DC step that their 7 Hz
// blocker removes with a 23 ms time constant, and the residue of that decay must be far below
// -80 dBFS before the analysis frame starts.
#include "dsp/DcBlocker.h"
#include "dsp/DrawnCurve.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384;
constexpr std::size_t kSettle = 32768;
constexpr std::size_t kBlock = 4096;
constexpr std::array<double, 5> kDrivesDb{0.0, 12.0, 24.0, 36.0, 48.0};
constexpr double kReferenceLimit = -80.0;
constexpr double kLiveLimit = -60.0;

/// Odd analysis bins for 20 Hz * 2^(i/6), i = 0..47 (20 Hz to 4.56 kHz), duplicates removed.
std::vector<std::size_t> kickBandBins() {
    std::vector<std::size_t> bins;
    const double binHz = kSr / static_cast<double>(kFrame);
    for (int i = 0; i <= 47; ++i) {
        auto b = static_cast<std::size_t>(20.0 * std::pow(2.0, i / 6.0) / binHz);
        if (b % 2 == 0) --b;
        if (bins.empty() || bins.back() != b) bins.push_back(b);
    }
    return bins;
}

struct Worst {
    double dbfs = -400.0;
    double hz = 0.0;
};

template <typename Stage, typename Setup>
Worst kickSweep(const std::string& name, RenderQuality q, double driveDb, double limit, Setup& setup) {
    const double drive = std::pow(10.0, driveDb / 20.0);
    NonlinearStage<Stage> chain;
    setup(chain.template stage<0>());
    chain.template stage<0>().setDrive(static_cast<float>(drive));
    chain.prepare(kSr, static_cast<int>(kBlock), q, drive);
    const QualitySettings s = qualitySettings(q, drive);
    REQUIRE(chain.oversampler().factor() == s.factor);

    Worst w;
    std::vector<float> x(kSettle + kFrame);
    for (std::size_t bin : kickBandBins()) {
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                               static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
        chain.reset();
        for (std::size_t i = 0; i < x.size(); i += kBlock) chain.process(x.data() + i, std::min(kBlock, x.size() - i));
        const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
        const double hz = static_cast<double>(bin) * kSr / static_cast<double>(kFrame);
        INFO(name << (q == RenderQuality::Reference ? ", reference " : ", live ") << s.factor << "x, drive +" << driveDb
                  << " dB, tone " << hz << " Hz: " << a << " dBFS aliased");
        CHECK(a < limit);
        if (a > w.dbfs) w = {a, hz};
    }
    return w;
}

/// Reference and live sweeps at every drive; one WARN line with the worst case per drive.
template <typename Stage, typename Setup>
void kickGate(const std::string& name, Setup setup) {
    std::ostringstream summary;
    summary << name << " kick band worst dBFS (ref / live):";
    for (double db : kDrivesDb) {
        const Worst ref = kickSweep<Stage>(name, RenderQuality::Reference, db, kReferenceLimit, setup);
        const Worst live = kickSweep<Stage>(name, RenderQuality::Live, db, kLiveLimit, setup);
        summary << " +" << db << " dB " << std::round(ref.dbfs * 10.0) / 10.0 << " @ " << std::round(ref.hz) << " Hz / "
                << std::round(live.dbfs * 10.0) / 10.0 << " @ " << std::round(live.hz) << " Hz;";
    }
    WARN(summary.str());
}

template <typename Fn>
auto with(Fn fn) {
    return [fn](ShaperStage<Fn>& st) { st.setShaper(fn); };
}

} // namespace

// ---- Policy and drive mapping (fast tests) ----

TEST_CASE("drive-aware oversampling policy picks the factor from the drive", "[aliasing][policy]") {
    const double db3 = std::pow(10.0, 3.0 / 20.0);
    // Up to +12 dB nothing changes: the literal gate's settings.
    for (double d : {0.0, 1.0, db3, 4.0}) {
        CHECK(qualitySettings(RenderQuality::Reference, d).factor == 8);
        CHECK(qualitySettings(RenderQuality::LiveHq, d).factor == 8);
        CHECK(qualitySettings(RenderQuality::Eco, d).factor == 2);
    }
    CHECK(qualitySettings(RenderQuality::Live, 1.0).factor == 4);
    CHECK(qualitySettings(RenderQuality::Live, db3).factor == 4);
    CHECK(qualitySettings(RenderQuality::Live, std::nextafter(db3, 2.0)).factor == 8); // D-018
    CHECK(qualitySettings(RenderQuality::Live, 4.0).factor == 8);
    CHECK(qualitySettings(RenderQuality::Live, 16.0).factor == 8);
    // Above drive 16 (+24.1 dB) every renderer but Eco runs 16x (D-019).
    for (double d : {16.01, 63.1, 251.2, -251.2}) {
        CHECK(qualitySettings(RenderQuality::Live, d).factor == 16);
        CHECK(qualitySettings(RenderQuality::LiveHq, d).factor == 16);
        CHECK(qualitySettings(RenderQuality::Reference, d).factor == 16);
        CHECK(qualitySettings(RenderQuality::Eco, d).factor == 2);
    }
    // Filter family and ADAA order never change with drive.
    for (double d : {1.0, 251.2}) {
        CHECK(qualitySettings(RenderQuality::Reference, d).filter == OversamplingFilter::ReferenceFir);
        CHECK(qualitySettings(RenderQuality::Reference, d).order == AdaaOrder::Second);
        CHECK(qualitySettings(RenderQuality::Live, d).filter == OversamplingFilter::LiveIir);
        CHECK(qualitySettings(RenderQuality::Live, d).order == AdaaOrder::First);
    }
    // prepare(..., quality, drive) applies it.
    NonlinearStage<ShaperStage<shape::Tanh>> st;
    st.prepare(48000.0, 64, RenderQuality::Reference, 251.2);
    CHECK(st.oversampler().factor() == 16);
    CHECK(st.stage<0>().order() == AdaaOrder::Second);
    st.prepare(48000.0, 64, RenderQuality::Live, 2.0);
    CHECK(st.oversampler().factor() == 8);
    CHECK(st.stage<0>().order() == AdaaOrder::First);
}

TEST_CASE("folding shapers map drive to a bounded fold count; other shapers do not", "[aliasing][policy]") {
    // Identity up to +12 dB, so the literal gate is untouched.
    for (double d : {0.0, 0.5, 1.0, 2.0, 3.98, 3.9810717055349722})
        CHECK(boundedFoldDrive(d) == d);
    // Monotone, continuous and C1 at the knee, bounded below +24 dB.
    double prev = boundedFoldDrive(3.9810717055349722);
    for (double db = 12.001; db <= 60.0; db += 0.01) {
        const double v = boundedFoldDrive(std::pow(10.0, db / 20.0));
        CHECK(v > prev);
        prev = v;
    }
    CHECK(20.0 * std::log10(boundedFoldDrive(std::pow(10.0, 48.0 / 20.0))) < 24.0);
    CHECK(20.0 * std::log10(boundedFoldDrive(std::pow(10.0, 24.0 / 20.0))) > 21.0);
    const double slope = (20.0 * std::log10(boundedFoldDrive(std::pow(10.0, 12.01 / 20.0))) - 12.0) / 0.01;
    CHECK(std::abs(slope - 1.0) < 1e-3);
    // A negative (phase-inverting) drive maps by magnitude, as qualitySettings reads |maxDrive|: the
    // mapping is odd, so -251.2 folds like +251.2 with the sign kept (PR #7 review round 2).
    for (double d : {0.5, 3.98, 4.0, 63.1, 251.2, 1e6})
        CHECK(boundedFoldDrive(-d) == -boundedFoldDrive(d));
    CHECK(std::abs(boundedFoldDrive(-251.2)) < std::pow(10.0, 24.0 / 20.0));
    // The stage applies it to the folders only.
    ShaperStage<shape::Wavefolder> wf;
    ShaperStage<shape::SineFold> sf;
    ShaperStage<shape::Tanh> th;
    ShaperStage<shape::HardClip> hc;
    for (float d : {1.0f, 4.0f, 63.1f, 251.2f}) {
        wf.setDrive(d);
        sf.setDrive(d);
        th.setDrive(d);
        hc.setDrive(d);
        CHECK(wf.drive() == static_cast<float>(boundedFoldDrive(d)));
        CHECK(sf.drive() == static_cast<float>(boundedFoldDrive(d)));
        CHECK(th.drive() == d);
        CHECK(hc.drive() == d);
    }
}

// ---- The kick-band gate: one test case per shaper family ----

TEST_CASE("kick-band aliasing across the drive range: P1 shapers", "[aliasing][sweep][kick-band]") {
    kickGate<ShaperStage<shape::HardClip>>("HardClip", with(shape::HardClip{}));
    kickGate<ShaperStage<shape::Tanh>>("Tanh", with(shape::Tanh{}));
    kickGate<ShaperStage<shape::Cubic>>("Cubic", with(shape::Cubic{}));
    kickGate<ShaperStage<shape::SineFold>>("SineFold", with(shape::SineFold{}));
}

TEST_CASE("kick-band aliasing across the drive range: diode and half-sine", "[aliasing][sweep][kick-band]") {
    shape::Diode d;
    d.setAsymmetry(0.5);
    kickGate<ShaperStage<shape::Diode>>("Diode asymmetry 0.5", with(d));
    d.setAsymmetry(1.0);
    kickGate<ShaperStage<shape::Diode>>("Diode asymmetry 1", with(d));
    kickGate<ShaperStage<shape::HalfSine>>("HalfSine", with(shape::HalfSine{}));
}

TEST_CASE("kick-band aliasing across the drive range: inflator", "[aliasing][sweep][kick-band]") {
    shape::Inflator inf;
    kickGate<ShaperStage<shape::Inflator>>("Inflator", with(inf));
    inf.setCurve(0.5);
    kickGate<ShaperStage<shape::Inflator>>("Inflator curve +50", with(inf));
    inf.setCurve(-0.5);
    kickGate<ShaperStage<shape::Inflator>>("Inflator curve -50", with(inf));
}

TEST_CASE("kick-band aliasing across the drive range: wavefolder", "[aliasing][sweep][kick-band]") {
    kickGate<ShaperStage<shape::Wavefolder>>("Wavefolder", with(shape::Wavefolder{}));
    shape::Wavefolder sharp;
    sharp.setSoftness(0.0); // clamped to kMinSoftness
    kickGate<ShaperStage<shape::Wavefolder>>("Wavefolder sharpest", with(sharp));
}

TEST_CASE("kick-band aliasing across the drive range: bitcrusher", "[aliasing][sweep][kick-band]") {
    shape::Bitcrusher b;
    for (double c : {0.0, 0.5, 1.0}) {
        b.setCharacter(c);
        kickGate<ShaperStage<shape::Bitcrusher>>("Bitcrusher Character " + std::to_string(c), with(b));
    }
}

TEST_CASE("kick-band aliasing across the drive range: waveshaper curves", "[aliasing][sweep][kick-band]") {
    shape::Waveshaper w;
    for (auto c : {shape::Waveshaper::Curve::Atan, shape::Waveshaper::Curve::Algebraic}) {
        w.setCurve(c);
        kickGate<ShaperStage<shape::Waveshaper>>(c == shape::Waveshaper::Curve::Atan ? "Waveshaper Atan" : "Waveshaper Algebraic",
                                                 with(w));
    }
}

TEST_CASE("kick-band aliasing across the drive range: drawn curves", "[aliasing][sweep][kick-band]") {
    // The two curves of test_aliasing_p3.cpp: a smooth asymmetric soft clip and a kinked curve.
    static DrawnCurve smooth;
    const std::array<CurvePoint, 3> smoothPts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    REQUIRE(smooth.setPoints(smoothPts));
    kickGate<DrawnShaperStage>("Drawn curve smooth", [](DrawnShaperStage& st) { st.setSource(&smooth); });
    static DrawnCurve kinked;
    const std::array<CurvePoint, 5> kinkedPts{
        {{-1.0f, -1.0f, 0.0f}, {-0.4f, -0.45f, 0.0f}, {0.0f, 0.0f, -0.3f}, {0.3f, 0.5f, 0.0f}, {1.0f, 0.8f, 0.6f}}};
    REQUIRE(kinked.setPoints(kinkedPts));
    kickGate<DrawnShaperStage>("Drawn curve kinked", [](DrawnShaperStage& st) { st.setSource(&kinked); });
}

// ---- D-121: reference FIR 8x above drive 16 for the tanh family ----

namespace {

/// Reference sweep of a group prepared with the shape-aware settings qualitySettingsFor(Reference,
/// drive) (D-121); returns the worst case and checks the factor it ran at.
template <typename Stage, typename Setup>
Worst kickSweepShapeAware(const std::string& name, double drive, int expectFactor, Setup& setup) {
    NonlinearStage<Stage> chain;
    setup(chain.template stage<0>());
    chain.template stage<0>().setDrive(static_cast<float>(drive));
    const QualitySettings s = chain.qualitySettingsFor(RenderQuality::Reference, drive);
    REQUIRE(s.factor == expectFactor);
    chain.prepare(kSr, static_cast<int>(kBlock), s);
    REQUIRE(chain.oversampler().factor() == expectFactor);
    REQUIRE(chain.oversampler().filter() == OversamplingFilter::ReferenceFir);
    REQUIRE(chain.template stage<0>().order() == AdaaOrder::Second);

    Worst w;
    std::vector<float> x(kSettle + kFrame);
    for (std::size_t bin : kickBandBins()) {
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                               static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
        chain.reset();
        for (std::size_t i = 0; i < x.size(); i += kBlock) chain.process(x.data() + i, std::min(kBlock, x.size() - i));
        const double a = km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr);
        const double hz = static_cast<double>(bin) * kSr / static_cast<double>(kFrame);
        INFO(name << ", reference " << expectFactor << "x (shape-aware), drive " << drive << ", tone " << hz << " Hz: "
                  << a << " dBFS aliased");
        CHECK(a < kReferenceLimit);
        if (a > w.dbfs) w = {a, hz};
    }
    return w;
}

/// Drives above 16 (+24.08 dB) up to the registry's +48 dB.
constexpr std::array<double, 5> kAbove16{16.01, 22.4, 63.1, 125.9, 251.2};

template <typename Stage, typename Setup>
void tanhFamilyGate8x(const std::string& name, Setup setup) {
    std::ostringstream summary;
    summary << name << " kick band, reference FIR 8x above drive 16 (D-121), worst dBFS:";
    for (double d : kAbove16) {
        const Worst w = kickSweepShapeAware<Stage>(name, d, 8, setup);
        summary << " drive " << d << " " << std::round(w.dbfs * 10.0) / 10.0 << " @ " << std::round(w.hz) << " Hz;";
    }
    WARN(summary.str());
}

} // namespace

TEST_CASE("the shape-aware reference settings run the tanh family at FIR 8x above drive 16 (D-121)", "[aliasing][policy]") {
    // Only groups whose every shaper opts in (tanh, the diode at any asymmetry, the waveshaper's
    // tanh curve) drop to 8x; every other group and every live quality keep D-019.
    NonlinearStage<ShaperStage<shape::Tanh>> tanh;
    for (double d : {16.01, 63.1, 251.2, -251.2}) {
        const QualitySettings s = tanh.qualitySettingsFor(RenderQuality::Reference, d);
        CHECK(s.factor == 8);
        CHECK(s.filter == OversamplingFilter::ReferenceFir);
        CHECK(s.order == AdaaOrder::Second);
        CHECK(tanh.qualitySettingsFor(RenderQuality::Live, d).factor == 16);
        CHECK(tanh.qualitySettingsFor(RenderQuality::LiveHq, d).factor == 16);
    }
    CHECK(tanh.qualitySettingsFor(RenderQuality::Reference, 16.0).factor == 8);
    // The drive-only policy is unchanged (D-019, pinned above).
    CHECK(qualitySettings(RenderQuality::Reference, 63.1).factor == 16);

    NonlinearStage<ShaperStage<shape::Diode>> diode;
    for (double asym : {0.0, 0.5, 1.0}) {
        shape::Diode d;
        d.setAsymmetry(asym);
        diode.stage<0>().setShaper(d);
        CHECK(diode.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 8);
    }
    NonlinearStage<ShaperStage<shape::Waveshaper>> ws;
    using C = shape::Waveshaper::Curve;
    for (C c : {C::Tanh, C::Atan, C::Algebraic, C::Cubic, C::HardClip}) {
        shape::Waveshaper w;
        w.setCurve(c);
        ws.stage<0>().setShaper(w);
        INFO("curve " << static_cast<int>(c));
        CHECK(ws.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == (c == C::Tanh ? 8 : 16));
    }
    // Every other shaper, and any group that mixes in one, keeps 16x.
    CHECK(NonlinearStage<ShaperStage<shape::HardClip>>{}.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 16);
    CHECK(NonlinearStage<ShaperStage<shape::Atan>>{}.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 16);
    CHECK(NonlinearStage<ShaperStage<shape::Inflator>>{}.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 16);
    CHECK(NonlinearStage<ShaperStage<shape::Tanh>, ShaperStage<shape::HardClip>>{}
              .qualitySettingsFor(RenderQuality::Reference, 63.1)
              .factor == 16);
    CHECK(NonlinearStage<DrawnShaperStage>{}.qualitySettingsFor(RenderQuality::Reference, 63.1).factor == 16);
    // Linear stages do not count.
    CHECK(NonlinearStage<ShaperStage<shape::Tanh>, DcBlocker, ShaperStage<shape::Diode>>{}
              .qualitySettingsFor(RenderQuality::Reference, 63.1)
              .factor == 8);
}

TEST_CASE("kick-band aliasing of the tanh family at reference FIR 8x above drive 16 (D-121)", "[aliasing][sweep][kick-band]") {
    // D-121 trades D-019's 16x for 8x on these curves only where this gate measures the margin:
    // below -80 dBFS on every kick-band tone at every drive from 16.01 to +48 dB.
    tanhFamilyGate8x<ShaperStage<shape::Tanh>>("Tanh", with(shape::Tanh{}));
    for (double asym : {0.0, 0.5, 1.0}) {
        shape::Diode d;
        d.setAsymmetry(asym);
        tanhFamilyGate8x<ShaperStage<shape::Diode>>("Diode asymmetry " + std::to_string(asym), with(d));
    }
    shape::Waveshaper w;
    w.setCurve(shape::Waveshaper::Curve::Tanh);
    tanhFamilyGate8x<ShaperStage<shape::Waveshaper>>("Waveshaper Tanh", with(w));
}
