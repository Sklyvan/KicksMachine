// Aliasing gate, one case per nonlinear block (P3-DSP-026, contract section 2, D-311).
//
// Method (D-017): 27 coherent tones from 1 to 20 kHz at 0 dBFS, 48 kHz, on odd bins of a
// 16384-point frame; aliased energy of every non-harmonic bin up to 20 kHz. Drives +0 and +12 dB.
// Reference below -80 dBFS (FIR 8x + ADAA2), Live below -60 dBFS in the quality the live policy
// picks for the block. The worst tone over the block's parameter variants is the block's value and
// goes into the CI job summary (km::test::reportAliasing).
//
// The other aliasing suites stay the detailed ones (parameter ranges, decays, kick band); this file
// is the inventory: tests/scripts/test_aliasing_gate_inventory.py fails when a shape type or one of
// the other nonlinear blocks has no case here.
//
// Tagged [sweep]: ctest label "aliasing".
#include "KickBandTone.h"
#include "TestUtils.h"
#include "VoiceProbe.h"
#include "dsp/DistortedReverb.h"
#include "dsp/DrawnCurve.h"
#include "dsp/GatedReverb.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Waveshapers.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

using namespace km::dsp;

namespace {

constexpr double kSr = 48000.0;
constexpr std::size_t kFrame = 16384;
constexpr std::size_t kSettle = 32768; // asymmetric shapes: their DC blocker must have settled
constexpr std::size_t kBlock = 4096;
constexpr std::array<double, 2> kDrivesDb{0.0, 12.0};
constexpr double kLiveGate = -60.0, kReferenceGate = -80.0;

float linear(double db) { return static_cast<float>(std::pow(10.0, db / 20.0)); }

/// Runs `worstFor(reference, driveDb)` for both renderers and drives, reports and gates each.
void gateBlock(const std::string& block, const std::function<double(bool, double)>& worstFor) {
    for (const bool reference : {false, true})
        for (const double driveDb : kDrivesDb) {
            const double limit = reference ? kReferenceGate : kLiveGate;
            const double worst = worstFor(reference, driveDb);
            km::test::reportAliasing(block, reference ? "Reference" : "Live", driveDb, worst, limit);
            INFO(block << ", " << (reference ? "Reference" : "Live") << ", drive +" << driveDb << " dB: " << worst
                       << " dBFS (limit " << limit << ")");
            CHECK(worst < limit);
        }
}

/// Worst reading of one prepared block over the 27 sweep tones.
template <typename Block>
double sweepWorst(Block& block) {
    double worst = -400.0;
    std::vector<float> x;
    for (const std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
        km::test::renderTone(block, bin, kFrame, kSettle, kBlock, x);
        worst = std::max(worst, km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr));
    }
    return worst;
}

/// One shaper stage in its own oversampling pair, over the parameter variants of its shape.
template <typename Stage>
void gateStage(const std::string& block, const std::vector<std::function<void(Stage&)>>& variants) {
    gateBlock(block, [&](bool reference, double driveDb) {
        double worst = -400.0;
        for (const auto& setup : variants) {
            NonlinearStage<Stage> chain;
            setup(chain.template stage<0>());
            chain.template stage<0>().setDrive(linear(driveDb));
            const RenderQuality q = reference ? RenderQuality::Reference : chain.liveQuality();
            chain.prepare(kSr, static_cast<int>(kBlock), q);
            worst = std::max(worst, sweepWorst(chain));
        }
        return worst;
    });
}

template <typename Fn>
std::function<void(ShaperStage<Fn>&)> with(Fn fn) {
    return [fn](ShaperStage<Fn>& st) { st.setShaper(fn); };
}

template <typename Fn>
void gateShape(const std::string& block, const std::vector<Fn>& variants) {
    std::vector<std::function<void(ShaperStage<Fn>&)>> setups;
    for (const Fn& fn : variants) setups.push_back(with(fn));
    gateStage<ShaperStage<Fn>>(block, setups);
}

} // namespace

TEST_CASE("aliasing gate: hard clip", "[gate][sweep][p3-dsp-026]") {
    gateShape<shape::HardClip>("aliasing gate: hard clip", {shape::HardClip{}});
}

TEST_CASE("aliasing gate: tanh", "[gate][sweep][p3-dsp-026]") {
    gateShape<shape::Tanh>("aliasing gate: tanh", {shape::Tanh{}});
}

TEST_CASE("aliasing gate: cubic", "[gate][sweep][p3-dsp-026]") {
    gateShape<shape::Cubic>("aliasing gate: cubic", {shape::Cubic{}});
}

TEST_CASE("aliasing gate: sine fold", "[gate][sweep][p3-dsp-026]") {
    gateShape<shape::SineFold>("aliasing gate: sine fold", {shape::SineFold{}});
}

TEST_CASE("aliasing gate: overdrive", "[gate][sweep][p3-dsp-026]") {
    gateShape<shape::Overdrive>("aliasing gate: overdrive", {shape::Overdrive{}});
}

TEST_CASE("aliasing gate: atan", "[gate][sweep][p3-dsp-026]") {
    gateShape<shape::Atan>("aliasing gate: atan", {shape::Atan{}});
}

TEST_CASE("aliasing gate: algebraic", "[gate][sweep][p3-dsp-026]") {
    gateShape<shape::Algebraic>("aliasing gate: algebraic", {shape::Algebraic{}});
}

TEST_CASE("aliasing gate: waveshaper", "[gate][sweep][p3-dsp-026]") {
    shape::Waveshaper atan, algebraic;
    atan.setCurve(shape::Waveshaper::Curve::Atan);
    algebraic.setCurve(shape::Waveshaper::Curve::Algebraic);
    gateShape<shape::Waveshaper>("aliasing gate: waveshaper", {atan, algebraic});
}

TEST_CASE("aliasing gate: diode", "[gate][sweep][p3-dsp-026]") {
    shape::Diode half, full;
    half.setAsymmetry(0.5f);
    full.setAsymmetry(1.0f);
    gateShape<shape::Diode>("aliasing gate: diode", {half, full});
}

TEST_CASE("aliasing gate: half-sine", "[gate][sweep][p3-dsp-026]") {
    gateShape<shape::HalfSine>("aliasing gate: half-sine", {shape::HalfSine{}});
}

TEST_CASE("aliasing gate: inflator", "[gate][sweep][p3-dsp-026]") {
    shape::Inflator zero, up, down;
    up.setCurve(0.5f);
    down.setCurve(-0.5f);
    gateShape<shape::Inflator>("aliasing gate: inflator", {zero, up, down});
}

TEST_CASE("aliasing gate: wavefolder", "[gate][sweep][p3-dsp-026]") {
    shape::Wavefolder standard, sharp;
    sharp.setSoftness(0.0); // clamped to the sharpest allowed corner (D-042)
    gateShape<shape::Wavefolder>("aliasing gate: wavefolder", {standard, sharp});
}

TEST_CASE("aliasing gate: bitcrusher", "[gate][sweep][p3-dsp-026]") {
    shape::Bitcrusher low, mid, high;
    low.setCharacter(0.0);
    mid.setCharacter(0.5);
    high.setCharacter(1.0);
    gateShape<shape::Bitcrusher>("aliasing gate: bitcrusher", {low, mid, high});
}

TEST_CASE("aliasing gate: drawn curve", "[gate][sweep][p3-dsp-026]") {
    // The smooth and the kinked curve of test_aliasing_p3.cpp (shape::LutCurve behind
    // DrawnShaperStage); the live policy picks 4x or 8x per curve (D-044).
    static DrawnCurve smooth, kinked;
    const std::array<CurvePoint, 3> smoothPts{{{-1.0f, -0.9f, -0.2f}, {0.0f, 0.0f, 0.3f}, {1.0f, 0.6595f, 0.0f}}};
    const std::array<CurvePoint, 5> kinkedPts{{{-1.0f, -1.0f, 0.0f},
                                               {-0.4f, -0.45f, 0.0f},
                                               {0.0f, 0.0f, -0.3f},
                                               {0.3f, 0.5f, 0.0f},
                                               {1.0f, 0.8f, 0.6f}}};
    REQUIRE(smooth.setPoints(smoothPts));
    REQUIRE(kinked.setPoints(kinkedPts));
    // One DrawnCurve serves one consumer, so each curve has one stage alive at a time.
    gateStage<DrawnShaperStage>("aliasing gate: drawn curve",
                                {[](DrawnShaperStage& st) { st.setSource(&smooth); },
                                 [](DrawnShaperStage& st) { st.setSource(&kinked); }});
}

TEST_CASE("aliasing gate: DistortedReverb loop", "[gate][sweep][p3-dsp-026]") {
    // 1 s decay, no damping or modulation; the 20 s decay and both matrices are in
    // test_distorted_reverb_aliasing.cpp. Eight frames (2.7 s) of settling leave the onset more
    // than 150 dB down.
    gateBlock("aliasing gate: DistortedReverb loop", [](bool reference, double driveDb) {
        double worst = -400.0;
        for (const LoopShape shapeKind : {LoopShape::Tanh, LoopShape::HardClip}) {
            for (const std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
                auto r = std::make_unique<DistortedReverb>();
                r->prepare(kSr, static_cast<int>(kBlock), reference ? RenderQuality::Reference : RenderQuality::Live);
                r->setShape(shapeKind);
                r->setDrive(linear(driveDb));
                r->setDecay(1.0f);
                r->setHfDamping(1.0f);
                r->setModulation(0.0f, 0.0f);
                r->setMix(1.0f);
                r->reset();
                std::vector<float> x(kFrame);
                for (int frame = 0; frame < 9; ++frame) {
                    for (std::size_t i = 0; i < kFrame; ++i)
                        x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                                           static_cast<double>(i) / static_cast<double>(kFrame)));
                    for (std::size_t i = 0; i < kFrame; i += kBlock) r->process(x.data() + i, std::min(kBlock, kFrame - i));
                }
                worst = std::max(worst, km::test::aliasedEnergyDbfs(x.data(), kFrame, bin, kSr));
            }
        }
        return worst;
    });
}

TEST_CASE("aliasing gate: GatedReverb tail shaper", "[gate][sweep][p3-dsp-026]") {
    gateBlock("aliasing gate: GatedReverb tail shaper", [](bool reference, double driveDb) {
        GatedReverb g;
        g.prepare(kSr, static_cast<int>(kBlock), reference ? RenderQuality::Reference : RenderQuality::Live);
        g.reverb().setMix(0.0f); // the tone reaches the tanh unchanged
        g.setGateSmoothingMs(0.0f);
        double worst = -400.0;
        std::vector<float> x(kSettle + kFrame);
        for (const std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
            for (std::size_t i = 0; i < x.size(); ++i)
                x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                                   static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
            g.setGateGain(1.0f);
            g.setDrive(linear(driveDb));
            g.reset();
            g.setGateGain(1.0f);
            for (std::size_t i = 0; i < x.size(); i += kBlock) g.process(x.data() + i, std::min(kBlock, x.size() - i));
            worst = std::max(worst, km::test::aliasedEnergyDbfs(x.data() + kSettle, kFrame, bin, kSr));
        }
        return worst;
    });
}

TEST_CASE("aliasing gate: reprocess passes of a graph group", "[gate][sweep][p3-dsp-026]") {
    // Two and five passes asked for; the graph runs what the layout rule accepts (D-254) and what
    // runs has to meet the gate. Types: hard clip 0, tanh 1, cubic 2, diode 5.
    using namespace km::engine;
    gateBlock("aliasing gate: reprocess passes", [](bool reference, double driveDb) {
        LayerGraph g;
        g.prepare(kSr, 32, reference ? RenderQuality::Reference : RenderQuality::Live);
        const CurveSet curves;
        double worst = -400.0;
        std::vector<float> x(kSettle + kFrame), y(kSettle + kFrame);
        for (const int type : {0, 1, 2, 5}) {
            for (const int passes : {2, 5}) {
                ParamValues v;
                v.set(pid::shaper(0, pid::ShaperSlot::Enabled), 1.0f);
                v.set(pid::shaper(0, pid::ShaperSlot::Route), static_cast<float>(Route::Tok));
                v.set(pid::shaper(0, pid::ShaperSlot::Type), static_cast<float>(type));
                v.set(pid::shaper(0, pid::ShaperSlot::Drive), static_cast<float>(driveDb));
                v.set(pid::shaper(0, pid::ShaperSlot::Passes), static_cast<float>(passes));
                const ParamValues q = v.quantised();
                const GraphDesc desc = describeGraph(q, curves);
                REQUIRE(desc.activeCount(Route::Tok) == 1);
                for (const std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
                    g.configure(q, curves, desc, 41);
                    for (std::size_t i = 0; i < x.size(); ++i)
                        x[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(bin) *
                                                           static_cast<double>(i % kFrame) / static_cast<double>(kFrame)));
                    g.processChain(Route::Tok, x.data(), y.data(), x.size());
                    worst = std::max(worst, km::test::aliasedEnergyDbfs(y.data() + kSettle, kFrame, bin, kSr));
                }
            }
        }
        return worst;
    });
}

TEST_CASE("aliasing gate: voice bus clipper", "[gate][sweep][p3-dsp-026]") {
    // The clipper as it ships, fed by a held sine layer through the voice (band-limit included).
    using namespace km::test::probe;
    gateBlock("aliasing gate: voice bus clipper", [](bool reference, double driveDb) {
        const auto window = kaiser(kFrame);
        double worst = -400.0;
        for (const std::size_t bin : km::test::sweepBins(kSr, kFrame)) {
            ParamValues v = silentPatch();
            setClip(v, true, static_cast<float>(driveDb));
            setHeld(v, Layer::Tail, static_cast<double>(bin) * kSr / static_cast<double>(kFrame), 0, 0.0f);
            const auto x = render(v, kSr, reference ? RenderQuality::Reference : RenderQuality::Live, kFrame + kFrame);
            worst = std::max(worst, nonHarmonic(x.data() + kFrame, window, probeHz(v, Layer::Tail), kSr).energyDbfs);
        }
        return worst;
    });
}
