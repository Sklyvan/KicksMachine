// Follow-up tests that earlier reviews asked for. Each one pins behaviour that main already has;
// none changes plugin/Source. Tag [followup] plus the feature tag; all fast.
//   1. retrigger crossfade lasts exactly voice.declickMs (D-235)
//   2. the oscillator phase right after note-on is the stored start phase
//   3. the render key uses the rounded timbre depth, like the voice does
//   4. Reprocess::delayHalfSamples() against the measured group delay (D-250)
//   5. Bitcrusher::setBits clamps to [1, 24], not to the 8 bits of the Character mapping
#include "TestUtils.h"
#include "dsp/Oscillator.h"
#include "dsp/Reprocess.h"
#include "dsp/Waveshapers.h"
#include "engine/KickVoice.h"
#include "engine/RenderKey.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <memory>
#include <numbers>
#include <vector>

using namespace km::dsp;
using namespace km::engine;

namespace {

// ---------------------------------------------------------------------------------------------
// 1. Retrigger declick length

std::unique_ptr<KickVoice> declickVoice(double sr, float declickMs) {
    ParamValues v;
    v.set(pid::kDeclickMs, declickMs);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512);
    voice->setParams(v);
    voice->setTempo(150.0);
    return voice;
}

void pullChunks(KickVoice& voice, std::vector<float>& into, std::size_t n) {
    const std::size_t at = into.size();
    into.resize(at + n);
    for (std::size_t i = 0; i < n; i += 61) voice.process(into.data() + at + i, std::min<std::size_t>(61, n - i));
}

} // namespace

TEST_CASE("the retrigger crossfade lasts exactly voice.declickMs", "[followup][voice][declick]") {
    // A kick, a different note 6000 samples in, against that second note played alone. The two
    // outputs differ while the old core still has weight and are bit-identical from the first
    // sample after the fade (D-235), so the last differing sample marks the fade length.
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        for (float ms : {2.0f, 3.0f, 4.2f, 5.0f}) {
            const double exact = static_cast<double>(ms) * sr / 1000.0;
            const std::size_t after = static_cast<std::size_t>(0.02 * sr);

            auto retrig = declickVoice(sr, ms);
            std::vector<float> a;
            retrig->noteOn(41, 127);
            pullChunks(*retrig, a, 6000);
            const std::size_t at = a.size();
            retrig->noteOn(43, 127);
            pullChunks(*retrig, a, after);

            auto fresh = declickVoice(sr, ms);
            std::vector<float> b;
            fresh->noteOn(43, 127);
            pullChunks(*fresh, b, after);

            std::size_t diffs = 0, last = 0;
            for (std::size_t k = 0; k < after; ++k) {
                if (a[at + k] != b[k]) {
                    ++diffs;
                    last = k;
                }
            }
            const std::size_t fadeLen = last + 1;
            INFO("sr " << sr << " declick " << ms << " ms: expected " << exact << " samples, measured " << fadeLen
                       << ", differing samples " << diffs);
            REQUIRE(diffs > 0);
            CHECK(std::abs(static_cast<double>(fadeLen) - exact) <= 0.5 + 1e-9);
            // Every sample inside the fade carries the old core, so none of them is equal to a fresh note.
            CHECK(diffs == fadeLen);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// 2. Phase after note-on

TEST_CASE("the oscillator phase right after note-on is the stored start phase", "[followup][osc]") {
    // Start phases in [0, 1) are stored as given, others wrap into [0, 1). The oscillator is run
    // to an arbitrary phase first, so a note-on that kept its running phase (or reset to 0) fails.
    struct Case {
        double set, stored;
    };
    const Case cases[] = {{0.0, 0.0}, {0.3, 0.3}, {0.999, 0.999}, {0.25, 0.25}, {1.25, 0.25}, {-0.25, 0.75}, {3.5, 0.5}};
    for (Waveform w : {Waveform::Sine, Waveform::Triangle, Waveform::Saw, Waveform::Square}) {
        for (const Case& c : cases) {
            Oscillator o;
            o.prepare(48000.0, 64);
            o.setWaveform(w);
            o.setStartPhase(c.set);
            o.noteOn();
            INFO("waveform " << static_cast<int>(w) << " start phase " << c.set);
            CHECK(o.phase() == c.stored);
            std::vector<float> x(77);
            o.process(110.0f, x.data(), x.size());
            REQUIRE(o.phase() != c.stored); // it really moved
            o.noteOn();
            CHECK(o.phase() == c.stored);
            o.process(110.0f, x.data(), 5);
            o.reset();
            CHECK(o.phase() == c.stored);
        }
    }
    // The first sine sample is the sine at the stored phase.
    for (double p : {0.0, 0.125, 0.25, 0.7}) {
        Oscillator o;
        o.prepare(48000.0, 64);
        o.setWaveform(Waveform::Sine);
        o.setStartPhase(p);
        o.noteOn();
        float first = 0.0f;
        o.process(55.0f, &first, 1);
        INFO("start phase " << p);
        CHECK(std::abs(static_cast<double>(first) - std::sin(2.0 * std::numbers::pi * p)) < 1e-6);
    }
}

namespace {

// ---------------------------------------------------------------------------------------------
// 3. Render key and timbre depth

constexpr std::size_t kTimbreSamples = 2400;

std::vector<float> timbre(float depth, int velocity) {
    ParamValues v;
    v.set(pid::kVelTimbreDepth, depth);
    const auto voiceHeap = std::make_unique<KickVoice>(); // 0.8 MB: too large for a 1 MB stack
    KickVoice& voice = *voiceHeap;
    voice.prepare(48000.0, 512);
    voice.setParams(v);
    voice.setTempo(150.0);
    voice.noteOn(41, velocity);
    std::vector<float> out(kTimbreSamples);
    voice.processTimbre(out.data(), out.size());
    return out;
}

RenderKey keyFor(float depth, int velocity) {
    ParamValues v;
    v.set(pid::kVelTimbreDepth, depth);
    RenderContext ctx;
    ctx.note = 41;
    ctx.velocity = velocity;
    ctx.sampleRate = 48000.0;
    ctx.quality = RenderQuality::Live;
    ctx.bpm = 150.0;
    RenderKey k;
    makeRenderKey(v, ctx, k);
    return k;
}

} // namespace

TEST_CASE("the render key follows the rounded timbre depth, as the voice renders it", "[followup][render-key][velocity]") {
    // vel.timbreDepth has a 0.001 display step. The voice quantises it at setParams and the key
    // holds the same count of steps, so jitter below half a step changes neither, and one step
    // changes both. Velocity 1 is bucket 0, where the depth moves the bus drive by up to 18 dB.
    const int vel = 1;
    SECTION("one display step renders differently and has a different key") {
        for (float base : {0.2f, 0.5f, 0.9f}) {
            INFO("depth " << base << " against " << base + 0.001f);
            CHECK(timbre(base, vel) != timbre(base + 0.001f, vel));
            CHECK_FALSE(keyFor(base, vel) == keyFor(base + 0.001f, vel));
        }
    }
    SECTION("jitter below half a step renders identically and shares one key") {
        for (float base : {0.2f, 0.5f, 0.9f}) {
            for (float jitter : {-0.0004f, 0.0004f}) {
                INFO("depth " << base << " against " << base + jitter);
                CHECK(timbre(base, vel) == timbre(base + jitter, vel));
                CHECK(keyFor(base, vel) == keyFor(base + jitter, vel));
            }
        }
    }
    SECTION("whatever renders differently has a different key") {
        // 0.0004 rounds to 0 (no velocity timbre at all): same render as 0. Its key may differ from
        // the key of 0 (the "depth > 0" gate reads the unrounded value, so it adds the bucket word:
        // an extra cache entry for an identical render, harmless). The invariant that matters is one way.
        const float depths[] = {0.0f, 0.0004f, 0.0006f, 0.001f, 0.0014f, 0.0016f, 0.002f, 0.05f, 0.5f, 1.0f};
        for (int velocity : {1, 50, 127}) {
            for (float d1 : depths) {
                for (float d2 : depths) {
                    const bool sameRender = timbre(d1, velocity) == timbre(d2, velocity);
                    const bool sameKey = keyFor(d1, velocity) == keyFor(d2, velocity);
                    INFO("velocity " << velocity << " depths " << d1 << " and " << d2);
                    if (!sameRender) CHECK_FALSE(sameKey);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// 4. Reprocess delay report against the measured group delay

namespace {

using TanhPass = SubChain<ShaperStage<shape::Tanh>>;
using TanhReprocess = Reprocess<TanhPass>;

/// Group delay in samples of the active passes, measured on a small sine inside the shaper's linear
/// range (64 samples per cycle, 64 cycles): the phase lag of the output against the input.
double measuredDelaySamples(TanhReprocess& r) {
    constexpr std::size_t period = 64, cycles = 64, settle = 8 * period, n = period * cycles;
    r.prepare(48000.0, 512);
    r.reset();
    std::vector<float> x(settle + n);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = 0.01f * static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(period)));
    std::vector<float> y = x;
    r.process(y.data(), y.size());
    std::complex<double> sx = 0.0, sy = 0.0;
    for (std::size_t i = settle; i < settle + n; ++i) {
        const std::complex<double> w = std::polar(1.0, -2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(period));
        sx += static_cast<double>(x[i]) * w;
        sy += static_cast<double>(y[i]) * w;
    }
    return (std::arg(sx) - std::arg(sy)) / (2.0 * std::numbers::pi / static_cast<double>(period));
}

} // namespace

TEST_CASE("Reprocess reports the group delay of its passes, for every uniform ADAA order", "[followup][reprocess]") {
    // ADAA1 is a half sample, ADAA2 one sample, no ADAA none; passes add up.
    for (AdaaOrder order : {AdaaOrder::None, AdaaOrder::First, AdaaOrder::Second}) {
        for (int passes = 1; passes <= TanhReprocess::kMaxPasses; ++passes) {
            TanhReprocess r;
            r.setPasses(passes);
            r.setOrder(order);
            const double measured = measuredDelaySamples(r);
            INFO("order " << static_cast<int>(order) << ", " << passes << " passes: reported " << r.delayHalfSamples()
                          << " half samples, measured " << measured << " samples");
            CHECK(r.delayHalfSamples() == passes * static_cast<int>(order));
            CHECK(std::abs(0.5 * r.delayHalfSamples() - measured) < 0.02);
        }
    }
}

TEST_CASE("Reprocess ignores the order of a pass that is not active", "[followup][reprocess]") {
    TanhReprocess r;
    r.setPasses(2);
    r.setOrder(AdaaOrder::First);
    for (int p = 2; p < TanhReprocess::kMaxPasses; ++p) r.pass(p).setOrder(AdaaOrder::Second);
    const double measured = measuredDelaySamples(r);
    INFO("reported " << r.delayHalfSamples() << " half samples, measured " << measured << " samples");
    CHECK(r.delayHalfSamples() == 2);
    CHECK(std::abs(0.5 * r.delayHalfSamples() - measured) < 0.02);
}

// ---------------------------------------------------------------------------------------------
// 5. Bitcrusher bit depth range

namespace {

/// Output of the bitcrusher at bit depth `bits` for a grid of inputs inside and outside [-1, 1].
std::vector<double> crushGrid(double bits) {
    shape::Bitcrusher b;
    b.setBits(bits);
    std::vector<double> y;
    for (int i = -1500; i <= 1500; ++i) y.push_back(b.f(static_cast<double>(i) * 0.001));
    return y;
}

} // namespace

TEST_CASE("Bitcrusher setBits clamps to 1 to 24 bits, not to the 8 bits of the Character mapping", "[followup][bitcrusher]") {
    // Documented range of setBits(): [1, 24]. Quantiser Q(v) = round(v L) / L with L = 2^(bits - 1).
    for (double bits : {1.0, 2.0, 4.0, 7.0, 8.0, 12.0, 16.0, 24.0}) {
        shape::Bitcrusher b;
        b.setBits(bits);
        const double L = std::exp2(bits - 1.0);
        for (int i = -300; i <= 300; ++i) {
            const double x = static_cast<double>(i) * 0.0037;
            const double expected = std::round(std::clamp(x, -1.0, 1.0) * L) / L;
            INFO(bits << " bits, x " << x);
            REQUIRE(b.f(x) == expected);
        }
    }
    // Below 8 bits is reachable through setBits (the grid tests use 2 and 4 bit), and it is coarser.
    shape::Bitcrusher four;
    four.setBits(4.0);
    CHECK(four.f(0.3) == 0.25); // L = 8: round(2.4) / 8
    shape::Bitcrusher eight;
    eight.setBits(8.0);
    CHECK(eight.f(0.3) != four.f(0.3));
    // Out of range values clamp to the ends of [1, 24].
    CHECK(crushGrid(0.0) == crushGrid(1.0));
    CHECK(crushGrid(-3.0) == crushGrid(1.0));
    CHECK(crushGrid(0.2) == crushGrid(1.0));
    CHECK(crushGrid(30.0) == crushGrid(24.0));
    CHECK(crushGrid(1000.0) == crushGrid(24.0));
    // One bit has levels -1, 0, 1 (L = 1).
    shape::Bitcrusher one;
    one.setBits(1.0);
    CHECK(one.f(0.4) == 0.0);
    CHECK(one.f(0.5) == 1.0); // round half away from zero
    CHECK(one.f(-0.5) == -1.0);
    CHECK(one.f(0.6) == 1.0);
    // The Character mapping is the part that starts at 8 bits: 0 is 8 bits, 1 is 16, outside clamps.
    CHECK(shape::Bitcrusher::bitsForCharacter(0.0) == 8.0);
    CHECK(shape::Bitcrusher::bitsForCharacter(1.0) == 16.0);
    CHECK(shape::Bitcrusher::bitsForCharacter(-5.0) == 8.0);
    CHECK(shape::Bitcrusher::bitsForCharacter(7.0) == 16.0);
    shape::Bitcrusher viaCharacter;
    viaCharacter.setCharacter(0.0);
    CHECK(viaCharacter.f(0.001) == 0.0); // 8 bits: half step 1 / 256
    CHECK(viaCharacter.f(0.005) == 1.0 / 128.0);
}

TEST_CASE("Reprocess reports the group delay when passes run different ADAA orders", "[followup][reprocess][mixed]") {
    // pass(p) is public, so passes can differ in order. delayHalfSamples() must still be the sum.
    struct Mix {
        int passes;
        AdaaOrder orders[5];
    };
    using O = AdaaOrder;
    const Mix mixes[] = {{2, {O::First, O::Second}},
                         {2, {O::Second, O::First}},
                         {2, {O::None, O::First}},
                         {3, {O::First, O::None, O::Second}},
                         {5, {O::Second, O::First, O::First, O::None, O::Second}}};
    for (const Mix& m : mixes) {
        TanhReprocess r;
        r.setPasses(m.passes);
        int sum = 0;
        for (int p = 0; p < m.passes; ++p) {
            r.pass(p).setOrder(m.orders[p]);
            sum += static_cast<int>(m.orders[p]);
        }
        const double measured = measuredDelaySamples(r);
        INFO(m.passes << " passes, orders " << static_cast<int>(m.orders[0]) << static_cast<int>(m.orders[1]) << ": reported "
                      << r.delayHalfSamples() << " half samples, measured " << measured << " samples (" << 2.0 * measured
                      << " half samples), sum of orders " << sum);
        CHECK(std::abs(2.0 * measured - sum) < 0.04); // the measurement agrees with the sum of the orders
        CHECK(r.delayHalfSamples() == sum);
    }
}

