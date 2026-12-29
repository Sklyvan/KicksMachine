// Sleeping layer chains through the voice, level lanes on (docs/contracts/note-on-cost.md, row 6b). The
// oracle is the same voice with the skip switched off; every comparison is of bits.
#include "CaseParts.h"
#include "PresetCorpus.h"

#include "engine/KickVoice.h"
#include "engine/LevelLanes.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace km::engine;
using km::dsp::RenderQuality;
using pid::LaneSlot;
using pid::Layer;
using pid::LayerSlot;
using pid::ShaperSlot;

namespace {

constexpr ParamId level(Layer l) { return pid::layer(l, LayerSlot::Level); }

/// Falls at first, then rises to the full depth after `ms`.
void setLane(ParamValues& v, std::uint32_t i, ParamId target, float depth, float ms) {
    v.set(pid::lane(i, LaneSlot::Enabled), 1.0f);
    v.set(pid::lane(i, LaneSlot::Target), static_cast<float>(target));
    v.set(pid::lane(i, LaneSlot::Depth), depth);
    v.set(pid::lane(i, LaneSlot::SyncMode), 0.0f);
    v.set(pid::lane(i, LaneSlot::LengthMs), ms);
    v.set(pid::lane(i, LaneSlot::PointCount), 3.0f);
    const float points[3][2] = {{0.0f, 0.4f}, {0.2f, 0.0f}, {1.0f, 1.0f}};
    for (std::uint32_t p = 0; p < 3; ++p) {
        v.set(pid::lanePoint(i, p, 0), points[p][0]);
        v.set(pid::lanePoint(i, p, 1), points[p][1]);
    }
}

/// A short punch and three hits of it, each followed by silence: the punch chain sleeps and wakes.
void punchHits(ParamValues& v) {
    v.set(pid::layer(Layer::Punch, LayerSlot::Enabled), 1.0f);
    v.set(pid::layer(Layer::Punch, LayerSlot::LengthMode), 0.0f);
    v.set(pid::layer(Layer::Punch, LayerSlot::AmpHold), 0.0f);
    v.set(pid::layer(Layer::Punch, LayerSlot::AmpDecay), 10.0f);
    v.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
    v.set(pid::retrig(pid::RetrigSlot::Count), 3.0f);
    v.set(pid::retrig(pid::RetrigSlot::Level), 0.0f);
    v.set(pid::kVoiceLengthSec, 1.2f);
}

std::vector<float> play(KickVoice& voice, const ParamValues& v, std::size_t total, const std::vector<std::size_t>& blocks) {
    voice.reset();
    voice.setParams(v);
    voice.setTempo(150.0);
    voice.noteOn(41, 100);
    std::vector<float> out(total);
    for (std::size_t pos = 0, k = 0; pos < total; ++k) {
        const std::size_t n = std::min(blocks[k % blocks.size()], total - pos);
        // A second note while the first still sounds: two cores, one of them asleep in part.
        if (pos <= total / 2 && total / 2 < pos + n) voice.noteOn(36, 127);
        voice.process(out.data() + pos, n);
        pos += n;
    }
    return out;
}

bool sameBits(const std::vector<float>& a, const std::vector<float>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](float x, float y) { return std::bit_cast<std::uint32_t>(x) == std::bit_cast<std::uint32_t>(y); });
}

} // namespace

namespace {

void checkSleepingChains(const km::test::Part& part) {
    const std::vector<std::vector<std::size_t>> patterns{{1}, {7}, {32}, {64}, {128}, {512}, {1024}, {31, 1, 100, 33, 5}};
    const auto with = std::make_unique<KickVoice>(), without = std::make_unique<KickVoice>();
    std::size_t slept = 0, turn = 0;
    for (const auto quality : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
        with->prepare(48000.0, 1024, quality);
        without->prepare(48000.0, 1024, quality);
        without->setRestSkip(false);
        std::size_t index = 0;
        for (const auto& e : km::test::corpus()) {
            const bool mine = part.has(index++);
            // The bundled presets in every quality, the fixtures in turn.
            if (e.fixture && turn++ % 3 != 0) continue;
            if (!mine) continue;
            for (int variant = 0; variant < 3; ++variant) {
                ParamValues v = e.effective;
                if (variant >= 1) {
                    setLane(v, 0, level(Layer::Punch), -0.4f, 700.0f);
                    setLane(v, 1, level(Layer::Tail), 0.2f, 400.0f);
                    for (std::uint32_t g = 0; g < pid::kNumShaperGroups; ++g)
                        setLane(v, 2 + g, pid::shaper(g, ShaperSlot::OutGain), g % 2 == 0 ? -0.5f : 0.3f, 300.0f + 200.0f * static_cast<float>(g));
                }
                if (variant == 2) punchHits(v);
                const auto& blocks = patterns[static_cast<std::size_t>(turn + static_cast<std::size_t>(variant)) % patterns.size()];
                const std::uint64_t before = with->restSkippedSamples();
                const auto a = play(*with, v, 60000, blocks);
                INFO(e.name << ", variant " << variant << ", quality " << static_cast<int>(quality) << ", first block " << blocks[0]);
                REQUIRE(sameBits(a, play(*without, v, 60000, blocks)));
                if (with->restSkippedSamples() > before) ++slept;
            }
        }
    }
    CHECK(slept >= 20); // the comparison is not of two voices that both run everything
    CHECK(without->restSkippedSamples() == 0);
}

} // namespace

TEST_CASE("a voice with sleeping chains plays the same bits, lanes on and off, part 1 of 2", "[note-on-cost][voice]") { checkSleepingChains(km::test::thisPart()); }
TEST_CASE("a voice with sleeping chains plays the same bits, lanes on and off, part 2 of 2", "[note-on-cost][voice]") { checkSleepingChains(km::test::thisPart()); }

TEST_CASE("split cases: the parts in km_note_on_cost_tests cover every preset once", "[parts]") {
    const std::string group = "a voice with sleeping chains plays the same bits, lanes on and off";
    const auto cases = km::test::registeredCases();
    const std::vector<std::string> none;
    CHECK(km::test::partProblems(cases, group, km::test::corpus().size()) == none);
    CHECK(km::test::unguardedGroups(cases, {group}) == none);
}
