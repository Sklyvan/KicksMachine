// Registry ranges against the limits of the DSP blocks on main (D-177, D-233). The schema is frozen
// (D-063), so a range may not be narrowed after the fact; this test lists every registry parameter
// that feeds a block and checks it against the block's own constants. The one known gap is
// phaser.resonance (registry 0.99, block 0.98): it is closed by a mapping (engine/BlockRanges.h),
// and the test pins both the gap and the mapping so that neither can change silently.
#include "dsp/AllpassDisperser.h"
#include "dsp/AutomationLane.h"
#include "dsp/CombFilter.h"
#include "dsp/DcBlocker.h"
#include "dsp/DrawnCurve.h"
#include "dsp/Envelope.h"
#include "dsp/ParametricEq.h"
#include "dsp/Phaser.h"
#include "dsp/ResonatorBank.h"
#include "engine/BlockRanges.h"
#include "engine/Curves.h"
#include "engine/ParamRegistry.h"

#include <catch2/catch_test_macros.hpp>

#include <limits>

using namespace km::engine;
namespace dsp = km::dsp;

namespace {
const ParamSpec& spec(const char* key) {
    const auto* s = ParamRegistry::instance().find(key);
    REQUIRE(s != nullptr);
    return *s;
}
} // namespace

TEST_CASE("registry ranges lie inside the limits of the blocks that consume them", "[params][ranges]") {
    SECTION("phaser") {
        CHECK(spec("phaser.stages").min >= 1.0f);
        CHECK(spec("phaser.stages").max <= static_cast<float>(dsp::Phaser::kMaxStages));
        CHECK(spec("phaser.freq").max <= 5000.0f);
    }
    SECTION("disperser") {
        CHECK(spec("disperser.stages").min >= 1.0f);
        CHECK(spec("disperser.stages").max <= static_cast<float>(dsp::AllpassDisperser::kMaxStages));
        CHECK(spec("disperser.spread").min == dsp::AllpassDisperser::kMinSpread);
        CHECK(spec("disperser.spread").max == dsp::AllpassDisperser::kMaxSpread);
    }
    SECTION("flanger and comb") {
        CHECK(spec("flanger.feedback").max <= dsp::CombFilter::kMaxFeedback);
        CHECK(spec("flanger.feedback").min >= 0.0f);
        // The shortest delay at the highest supported rate (192 kHz) is still above the block's minimum.
        CHECK(static_cast<double>(spec("flanger.delayMs").min) * 1e-3 * 192000.0 >= dsp::CombFilter::kMinDelaySamples);
        CHECK(static_cast<double>(spec("flanger.delayMs").max) * 1e-3 <= dsp::CombFilter::kMaxDelaySeconds);
    }
    SECTION("resonator bank") {
        CHECK(spec("resonator.count").min >= 1.0f);
        CHECK(spec("resonator.count").max <= static_cast<float>(dsp::ResonatorBank::kMaxResonators));
        CHECK(static_cast<double>(spec("resonator.decay").min) * 1e-3 >= static_cast<double>(dsp::ResonatorBank::kMinDecay));
        CHECK(static_cast<double>(spec("resonator.decay").max) * 1e-3 <= static_cast<double>(dsp::ResonatorBank::kMaxDecay));
    }
    SECTION("parametric EQ: 10 Hz to 0.49 fs, Q 0.1 to 40, gain +-36 dB (ParametricEq.h)") {
        CHECK(pid::kNumEqBells == dsp::ParametricEq::kMaxBells);
        CHECK(spec("eq01.freq").min >= 10.0f);
        CHECK(spec("eq01.freq").max <= 0.49f * 44100.0f); // the lowest supported rate
        CHECK(spec("eq01.q").min >= 0.1f);
        CHECK(spec("eq01.q").max <= 40.0f);
        CHECK(spec("eq01.gain").min >= -36.0f);
        CHECK(spec("eq01.gain").max <= 36.0f);
    }
    SECTION("automation lanes") {
        CHECK(pid::kMaxLanePoints == dsp::AutomationLane::kMaxBreakpoints);
        CHECK(spec("lane1.points").min == static_cast<float>(dsp::AutomationLane::kMinBreakpoints));
        CHECK(spec("lane1.points").max == static_cast<float>(dsp::AutomationLane::kMaxBreakpoints));
        CHECK(static_cast<double>(spec("lane1.lengthMs").max) * 1e-3 <= dsp::AutomationLane::kMaxSeconds);
        CHECK(static_cast<double>(spec("lane1.lengthBeats").max) <= dsp::AutomationLane::kMaxBeats);
    }
    SECTION("DC blocker, envelopes and drawn curves") {
        CHECK(static_cast<double>(spec("out.dcHz").max) <= dsp::DcBlocker::kMaxCutoffHz);
        CHECK(spec("out.dcHz").min > 0.0f);
        CHECK(kMinCurvePoints == dsp::DrawnCurve::kMinPoints);
        CHECK(kMaxCurvePoints == dsp::DrawnCurve::kMaxPoints);
        // The voice's amplitude envelope uses three segments, the pitch envelope one.
        CHECK(dsp::Envelope::kMaxSegments >= 3);
    }
}

TEST_CASE("phaser.resonance: the frozen registry range is wider than the block, and the mapping closes the gap",
          "[params][ranges]") {
    // The gap, pinned: if either side moves, this test says so and D-233 has to be revisited.
    CHECK(spec("phaser.resonance").max == kRegistryPhaserResonanceMax);
    CHECK(spec("phaser.resonance").automatable);
    CHECK(dsp::Phaser::kMaxResonance == 0.98f);
    CHECK(spec("phaser.resonance").max > dsp::Phaser::kMaxResonance);

    // The mapping: linear, ends at the block's maximum, never above it, monotone, total.
    CHECK(phaserResonanceFor(0.0f) == 0.0f);
    CHECK(phaserResonanceFor(kRegistryPhaserResonanceMax) == dsp::Phaser::kMaxResonance);
    CHECK(phaserResonanceFor(5.0f) == dsp::Phaser::kMaxResonance);
    CHECK(phaserResonanceFor(-1.0f) == 0.0f);
    CHECK(phaserResonanceFor(std::numeric_limits<float>::quiet_NaN()) == 0.0f);
    float prev = -1.0f;
    for (float r = 0.0f; r <= kRegistryPhaserResonanceMax; r += 0.001f) {
        const float m = phaserResonanceFor(r);
        CHECK(m >= prev);
        CHECK(m <= dsp::Phaser::kMaxResonance);
        prev = m;
    }
    // The default (0.7) is within 2% of its value before the mapping.
    CHECK(phaserResonanceFor(spec("phaser.resonance").def) > 0.98f * spec("phaser.resonance").def);

    // The block accepts the mapped value as it is (no clamp involved at the top of the range).
    dsp::Phaser p;
    p.prepare(48000.0, 512);
    p.setResonance(phaserResonanceFor(kRegistryPhaserResonanceMax));
    CHECK(p.resonance() == dsp::Phaser::kMaxResonance);
}
