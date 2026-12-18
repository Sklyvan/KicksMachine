// P3-ENG-001: velocity to gain at playback and to timbre quantised into a few buckets; the render
// cache key carries the bucket only when the timbre mapping is nonzero.
#include "engine/KickVoice.h"
#include "engine/RenderKey.h"
#include "engine/Velocity.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <memory>
#include <vector>

using namespace km::engine;
using Catch::Matchers::WithinRel;

namespace {
struct Render {
    std::vector<float> timbre, out;
    float gain = 0.0f;
};

Render renderVel(const ParamValues& v, int velocity, int note = 41, std::size_t n = 24000) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(48000.0, 512);
    voice->setParams(v);
    voice->setTempo(150.0);
    voice->noteOn(note, velocity);
    Render r;
    r.timbre.resize(n);
    voice->processTimbre(r.timbre.data(), n);
    r.gain = voice->playbackGain();

    auto voice2 = std::make_unique<KickVoice>();
    voice2->prepare(48000.0, 512);
    voice2->setParams(v);
    voice2->setTempo(150.0);
    voice2->noteOn(note, velocity);
    r.out.resize(n);
    voice2->process(r.out.data(), n);
    return r;
}

ParamValues timbrePatch(float depth, int buckets = 3) {
    ParamValues v;
    v.set(pid::kVelTimbreDepth, depth);
    v.set(pid::kVelBuckets, static_cast<float>(buckets));
    return v;
}
} // namespace

TEST_CASE("bucket count is 2 to 4 and buckets cover the velocity range in order", "[velocity]") {
    const auto& spec = *ParamRegistry::instance().find(pid::kVelBuckets);
    CHECK(spec.min == 2.0f);
    CHECK(spec.max == 4.0f);
    for (int buckets = 2; buckets <= 4; ++buckets) {
        int prev = 0;
        for (int vel = 1; vel <= 127; ++vel) {
            const int b = velocityBucket(vel, buckets);
            CHECK(b >= prev);
            CHECK(b < buckets);
            prev = b;
        }
        CHECK(velocityBucket(1, buckets) == 0);
        CHECK(velocityBucket(127, buckets) == buckets - 1);
    }
    CHECK(velocityBucket(0, 3) == 0);
    CHECK(velocityBucket(500, 3) == 2);
}

TEST_CASE("velocity inside a bucket gives identical timbre buffers and different gain", "[velocity]") {
    const auto v = timbrePatch(1.0f, 3);
    REQUIRE(velocityBucket(100, 3) == velocityBucket(110, 3));
    const auto a = renderVel(v, 100);
    const auto b = renderVel(v, 110);
    CHECK(a.timbre == b.timbre);
    CHECK(a.gain != b.gain);
    CHECK(a.out != b.out);
    // Playback output is the timbre buffer times the playback gain, sample for sample.
    for (std::size_t i = 0; i < a.out.size(); i += 101) CHECK(a.out[i] == a.timbre[i] * a.gain);
    CHECK(km::test::allFinite(a.out));
}

TEST_CASE("different buckets change the timbre only when the timbre mapping is nonzero", "[velocity]") {
    REQUIRE(velocityBucket(20, 3) != velocityBucket(120, 3));
    SECTION("nonzero mapping") {
        const auto v = timbrePatch(1.0f, 3);
        CHECK(renderVel(v, 20).timbre != renderVel(v, 120).timbre);
    }
    SECTION("zero mapping") {
        const auto v = timbrePatch(0.0f, 3);
        CHECK(renderVel(v, 20).timbre == renderVel(v, 120).timbre);
    }
}

TEST_CASE("velocity gain law", "[velocity]") {
    CHECK(velocityGain(127, 1.0f) == 1.0f);
    CHECK(velocityGain(64, 0.0f) == 1.0f);
    CHECK_THAT(velocityGain(64, 1.0f), WithinRel((64.0 / 127.0) * (64.0 / 127.0), 1e-6));
    float prev = 0.0f;
    for (int vel = 1; vel <= 127; ++vel) {
        const float g = velocityGain(vel, 0.7f);
        CHECK(g > prev);
        prev = g;
    }
    // Timbre offset is zero at the top bucket and grows toward soft velocities.
    CHECK(timbreDriveOffsetDb(2, 3, 1.0f) == 0.0f);
    CHECK(timbreDriveOffsetDb(0, 3, 1.0f) < timbreDriveOffsetDb(1, 3, 1.0f));
    CHECK(timbreDriveOffsetDb(0, 3, 0.0f) == 0.0f);
}

TEST_CASE("cache key includes the velocity bucket only if the timbre mapping is nonzero", "[velocity][cachekey]") {
    RenderContext ctx;
    ctx.note = 41;
    auto key = [&](const ParamValues& v, int vel) {
        auto k = std::make_unique<RenderKey>();
        ctx.velocity = vel;
        makeRenderKey(v, ctx, *k);
        return k;
    };
    SECTION("zero mapping: every velocity shares one key") {
        const auto v = timbrePatch(0.0f);
        CHECK(*key(v, 20) == *key(v, 120));
        CHECK(key(v, 20)->hash == key(v, 127)->hash);
    }
    SECTION("nonzero mapping: same bucket shares a key, other buckets differ") {
        const auto v = timbrePatch(0.5f);
        CHECK(*key(v, 100) == *key(v, 110));
        CHECK_FALSE(*key(v, 20) == *key(v, 120));
        CHECK(key(v, 20)->hash != key(v, 120)->hash);
    }
    SECTION("playback-only parameters stay out of the key") {
        auto v = timbrePatch(0.0f);
        const auto before = key(v, 100);
        v.set(pid::kMasterGain, -12.0f);
        v.set(pid::kVelGainDepth, 0.2f);
        CHECK(*key(v, 100) == *before);
        v.set(pid::layer(pid::Layer::Tail, pid::LayerSlot::Level), -10.0f);
        CHECK_FALSE(*key(v, 100) == *before);
    }
}
