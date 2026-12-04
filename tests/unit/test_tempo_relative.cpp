// P3-DSP-024: tempo-relative lengths. Tail hold and lanes in beats; downtempo and slowtempo kicks
// fill the beat at 100 to 140 BPM. The cache key carries the tempo only when something is tempo-synced.
#include "engine/KickVoice.h"
#include "engine/RenderKey.h"
#include "engine/TempoTime.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <memory>
#include <vector>

using namespace km::engine;
using Catch::Matchers::WithinAbs;
using pid::Layer;
using pid::LayerSlot;

namespace {
constexpr double kSr = 48000.0;

/// Tail-only patch: square wave (flat envelope readout), no pitch drop, instant attack, the given
/// hold, a 1 ms linear release and a clean bus.
ParamValues holdPatch(bool beats, float holdBeats, float holdMs) {
    ParamValues v;
    v.set(pid::layer(Layer::Punch, LayerSlot::Enabled), 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::Enabled), 1.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::Waveform), 3.0f); // square
    v.set(pid::layer(Layer::Tail, LayerSlot::PitchStart), 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpAttack), 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::LengthMode), beats ? 1.0f : 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHoldBeats), holdBeats);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHold), holdMs);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpDecay), 1.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpTension), 0.0f);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 0.0f);
    return v;
}

std::vector<float> render(const ParamValues& v, double bpm, int note = 60, std::size_t n = 48000) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 256);
    voice->setParams(v);
    voice->setTempo(bpm);
    voice->noteOn(note, 127);
    std::vector<float> out(n);
    for (std::size_t i = 0; i < n; i += 256) voice->process(out.data() + i, std::min<std::size_t>(256, n - i));
    return out;
}

/// End of the hold in ms: last sample whose magnitude is above half the hold level.
double measuredHoldMs(const std::vector<float>& x) {
    float level = 0.0f;
    for (std::size_t i = 480; i < 4800; ++i) level = std::max(level, std::abs(x[i]));
    std::size_t last = 0;
    for (std::size_t i = 0; i < x.size(); ++i)
        if (std::abs(x[i]) > 0.5f * level) last = i;
    return 1000.0 * static_cast<double>(last) / kSr;
}
} // namespace

TEST_CASE("beats convert to seconds at the host tempo", "[tempo]") {
    CHECK_THAT(beatsToSeconds(1.0, 100.0), WithinAbs(0.600, 1e-9));
    CHECK_THAT(beatsToSeconds(1.0, 140.0), WithinAbs(0.428571, 1e-6));
    CHECK_THAT(beatsToSeconds(0.5, 260.0), WithinAbs(60.0 / 520.0, 1e-9));
    CHECK(std::isfinite(beatsToSeconds(1.0, 0.0))); // invalid tempo is clamped, never Inf
}

TEST_CASE("tail hold of 1 beat equals 600 ms at 100 BPM and 429 ms at 140 BPM within 1 ms", "[tempo]") {
    const auto v = holdPatch(true, 1.0f, 0.0f);
    CHECK_THAT(layerHoldSeconds(v, Layer::Tail, 100.0), WithinAbs(0.600, 1e-6));
    CHECK_THAT(layerHoldSeconds(v, Layer::Tail, 140.0), WithinAbs(0.428571, 1e-6));
    // Measured in the rendered audio (hold end plus the 1 ms release crossing half level).
    CHECK_THAT(measuredHoldMs(render(v, 100.0)), WithinAbs(600.0, 1.0));
    CHECK_THAT(measuredHoldMs(render(v, 140.0)), WithinAbs(428.571, 1.0));
}

TEST_CASE("hold in milliseconds ignores the tempo", "[tempo]") {
    const auto v = holdPatch(false, 1.0f, 250.0f);
    CHECK_THAT(layerHoldSeconds(v, Layer::Tail, 100.0), WithinAbs(0.250, 1e-6));
    CHECK(render(v, 100.0, 60, 24000) == render(v, 140.0, 60, 24000));
    CHECK_THAT(measuredHoldMs(render(v, 100.0)), WithinAbs(250.0, 1.0));
}

TEST_CASE("downtempo tails fill the beat across 100 to 140 BPM", "[tempo]") {
    const auto v = holdPatch(true, 1.0f, 0.0f);
    for (double bpm : {100.0, 110.0, 120.0, 130.0, 140.0}) {
        INFO(bpm);
        CHECK_THAT(measuredHoldMs(render(v, bpm)), WithinAbs(60000.0 / bpm, 1.0));
    }
}

TEST_CASE("lane length in beats converts at 100 and 260 BPM", "[tempo]") {
    ParamValues v;
    v.set(pid::lane(0, pid::LaneSlot::SyncMode), 1.0f);
    v.set(pid::lane(0, pid::LaneSlot::LengthBeats), 2.0f);
    CHECK_THAT(laneLengthSeconds(v, 0, 100.0), WithinAbs(1.2, 1e-6));
    CHECK_THAT(laneLengthSeconds(v, 0, 260.0), WithinAbs(120.0 / 260.0, 1e-6));
    v.set(pid::lane(0, pid::LaneSlot::SyncMode), 0.0f);
    v.set(pid::lane(0, pid::LaneSlot::LengthMs), 750.0f);
    CHECK_THAT(laneLengthSeconds(v, 0, 100.0), WithinAbs(0.75, 1e-6));
}

TEST_CASE("tempi inside one key step give equal keys and bit-identical renders", "[tempo][cachekey]") {
    // Review finding 1: the key quantised the tempo while the voice used the raw value.
    ParamValues v = holdPatch(true, 1.0f, 0.0f);
    v.set(pid::kVoiceLengthSec, 8.0f);
    auto keyAt = [&](double bpm) {
        auto k = std::make_unique<RenderKey>();
        RenderContext ctx;
        ctx.bpm = bpm;
        makeRenderKey(v, ctx, *k);
        return k;
    };
    const std::pair<double, double> pairs[] = {{20.0, 20.0004}, {150.0, 150.0003}, {174.0001, 174.0004}};
    for (const auto& [a, b] : pairs) {
        INFO(a << " vs " << b);
        CHECK(*keyAt(a) == *keyAt(b));
        const auto n = static_cast<std::size_t>(kSr * (60.0 / a + 0.05));
        CHECK(render(v, a, 60, n) == render(v, b, 60, n));
    }
    // Property: whenever two tempi share a key, their renders are bit-identical.
    for (double base : {99.9995, 128.0, 140.00049}) {
        const double other = base + 0.0007;
        const auto n = static_cast<std::size_t>(kSr * (60.0 / base + 0.05));
        if (*keyAt(base) == *keyAt(other)) CHECK(render(v, base, 60, n) == render(v, other, 60, n));
        else CHECK(quantiseBpm(base) != quantiseBpm(other));
    }
}

TEST_CASE("cache key includes tempo only when a lane or length is tempo-synced", "[tempo][cachekey]") {
    auto keyAt = [](const ParamValues& v, double bpm) {
        auto k = std::make_unique<RenderKey>();
        RenderContext ctx;
        ctx.bpm = bpm;
        makeRenderKey(v, ctx, *k);
        return k;
    };
    ParamValues v; // defaults: no lane enabled, every layer in ms
    CHECK_FALSE(usesTempo(v));
    CHECK(*keyAt(v, 100.0) == *keyAt(v, 140.0));

    SECTION("tempo-synced lane") {
        v.set(pid::lane(2, pid::LaneSlot::Enabled), 1.0f);
        CHECK(*keyAt(v, 100.0) == *keyAt(v, 140.0)); // enabled but in seconds
        v.set(pid::lane(2, pid::LaneSlot::SyncMode), 1.0f);
        CHECK(usesTempo(v));
        CHECK_FALSE(*keyAt(v, 100.0) == *keyAt(v, 140.0));
        CHECK(*keyAt(v, 140.0) == *keyAt(v, 140.0));
    }
    SECTION("disabled lane in beats does not count") {
        v.set(pid::lane(2, pid::LaneSlot::SyncMode), 1.0f);
        CHECK_FALSE(usesTempo(v));
    }
    SECTION("layer hold in beats") {
        v.set(pid::layer(Layer::Tail, LayerSlot::LengthMode), 1.0f);
        CHECK(usesTempo(v));
        CHECK_FALSE(*keyAt(v, 100.0) == *keyAt(v, 140.0));
    }
    SECTION("punch retrigger offset in beats") {
        v.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
        CHECK(usesTempo(v));
    }
}
