// P1-ENG-006: block-size independence of the full engine.
// Contract docs/contracts/P1-ENG-006.md, decision D-261 (what "block size" means: the host timeline
// cut at event samples, chunks of B between events, whole-buffer baseline).
//
// "Full engine" means every entry point a block size can reach: ReferenceRenderer (options.blockSize,
// the delivered kick), KickVoice::process() at Eco, Live, LiveHq and Reference (the audio-thread path),
// and KickVoice::processTimbre() at Reference (the cache product). Every case runs over the shared
// corpus (tests/PresetCorpus.h) and compares ten renders by memcmp: bit identity, no epsilon.
//
// Catch2 macros are never called between noteOn and the last chunk of a timeline (HostSim.h).

#include "CaseParts.h"
#include "HostSim.h"
#include "PresetCorpus.h"
#include "RenderHelpers.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

using namespace km::test;

namespace {

constexpr std::array<std::size_t, 9> kSizes{1, 7, 32, 64, 128, 333, 512, 2048, 4096};
constexpr std::size_t kWhole = std::size_t{1} << 30;
constexpr int kF1 = 29, kA1 = 33, kC2 = 36;
constexpr float kIdleLevel = km::engine::KickVoice::kIdleLevel;

constexpr std::array<RenderQuality, 4> kQualities{RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq,
                                                  RenderQuality::Reference};

HostRun playTimeline(const ParamValues& v, RenderQuality q, const std::vector<HostEvent>& events, const Chunking& c,
                     HostPath path = HostPath::Process, bool split = true, double bpm = 150.0) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(48000.0, 512, q);
    return runTimeline(*voice, v, bpm, events, c, path, split);
}

bool bitsEqual(float a, float b) { return std::memcmp(&a, &b, sizeof a) == 0; }

} // namespace

TEST_CASE("block independence at host blocks 1 to 4096: delivered kick (ReferenceRenderer)",
          "[p1-eng-006][fast][blocks]") {
    for (const auto& e : corpus()) {
        INFO("entry " << e.name);
        // Baseline: the whole kick in one chunk.
        ReferenceRenderer whole;
        const Delivered base = renderReference(whole, e.effective, kC2, 100, 150.0, 48000.0, true, -0.1, kWhole);
        REQUIRE(base.ok);
        if (e.silentByDesign()) {
            bool allZero = true;
            for (const float v : base.x) allZero = allZero && v == 0.0f;
            CHECK(allZero);
        } else {
            CHECK(looksLikeAKick(base.x)); // the equality below is not vacuous
        }
        for (const std::size_t b : kSizes) {
            ReferenceRenderer rr;
            const Delivered d = renderReference(rr, e.effective, kC2, 100, 150.0, 48000.0, true, -0.1, b);
            INFO("block " << b << " first difference " << firstDifference(base.x, d.x));
            CHECK(d.ok);
            CHECK(sameBytes(base.x, d.x));
            CHECK(d.report == base.report);
        }
    }
}

namespace {

void checkVoiceBlocks(const Part& part) {
    const std::vector<HostEvent> events{{1000, kF1, 127}};
    std::size_t index = 0;
    for (const auto& e : corpus()) {
        if (!part.has(index++)) continue;
        for (const auto q : kQualities) {
            INFO("entry " << e.name << " quality " << qualityName(q));
            const HostRun base = playTimeline(e.effective, q, events, Chunking::whole());
            REQUIRE(base.lengthSamples > 0);
            if (e.silentByDesign()) CHECK(!looksLikeAKick(base.out, 0.0f));
            else CHECK(looksLikeAKick(base.out));
            // Before the note-on exactly zero; from the end of the kick on, idle.
            bool quietBefore = true, idleAfter = true;
            for (std::size_t i = 0; i < 1000; ++i) quietBefore = quietBefore && base.out[i] == 0.0f;
            const auto endAt = static_cast<std::size_t>(1000 + base.lengthSamples);
            for (std::size_t i = endAt; i < base.out.size(); ++i) idleAfter = idleAfter && std::abs(base.out[i]) < kIdleLevel;
            CHECK(quietBefore);
            CHECK(idleAfter);
            for (const std::size_t b : kSizes) {
                const HostRun r = playTimeline(e.effective, q, events, Chunking::of(b));
                INFO("block " << b << " first difference " << firstDifference(base.out, r.out));
                CHECK(r.lengthSamples == base.lengthSamples);
                CHECK(sameBytes(base.out, r.out));
            }
        }
    }
}

} // namespace

TEST_CASE("block independence at host blocks 1 to 4096: voice process() at Eco Live LiveHq and Reference on a host timeline, part 1 of 3", "[p1-eng-006][fast][blocks]") { checkVoiceBlocks(thisPart()); }
TEST_CASE("block independence at host blocks 1 to 4096: voice process() at Eco Live LiveHq and Reference on a host timeline, part 2 of 3", "[p1-eng-006][fast][blocks]") { checkVoiceBlocks(thisPart()); }
TEST_CASE("block independence at host blocks 1 to 4096: voice process() at Eco Live LiveHq and Reference on a host timeline, part 3 of 3", "[p1-eng-006][fast][blocks]") { checkVoiceBlocks(thisPart()); }

TEST_CASE("block independence at host blocks 1 to 4096: cache product processTimbre at Reference", "[p1-eng-006][fast][blocks]") {
    const std::vector<HostEvent> events{{0, kA1, 127}};
    for (const auto& e : corpus()) {
        INFO("entry " << e.name);
        const HostRun base = playTimeline(e.effective, RenderQuality::Reference, events, Chunking::whole(), HostPath::Timbre);
        if (!e.silentByDesign()) CHECK(looksLikeAKick(base.out));
        for (const std::size_t b : kSizes) {
            const HostRun r = playTimeline(e.effective, RenderQuality::Reference, events, Chunking::of(b), HostPath::Timbre);
            INFO("block " << b << " first difference " << firstDifference(base.out, r.out));
            CHECK(sameBytes(base.out, r.out));
        }
    }
}

TEST_CASE("block independence at host blocks 1 to 4096: retrigger storm with note-ons off the block edges", "[p1-eng-006][fast][blocks]") {
    // Two on one stamp, three inside one declick fade, a steal, a note-on at velocity 1 and 127 a sample apart.
    const std::vector<HostEvent> events{{0, 29, 127},   {0, 36, 100},    {7, 43, 90},       {480, 29, 127},
                                        {481, 36, 110}, {12000, 33, 1}, {12001, 33, 127}};
    for (const char* name : {"retrig_hits_repitch", "heavy_drive_chain", "reverb_fdn_long", "layer_tail_sine_beats",
                             "all_layers_default"}) {
        const CorpusEntry* e = findEntry(name);
        REQUIRE(e != nullptr);
        for (const auto q : {RenderQuality::Live, RenderQuality::Reference}) {
            INFO("entry " << name << " quality " << qualityName(q));
            const HostRun base = playTimeline(e->effective, q, events, Chunking::whole());
            CHECK(looksLikeAKick(base.out));
            for (const std::size_t b : kSizes) {
                const HostRun r = playTimeline(e->effective, q, events, Chunking::of(b));
                INFO("block " << b << " first difference " << firstDifference(base.out, r.out));
                CHECK(sameBytes(base.out, r.out));
            }
        }
    }
}

TEST_CASE("block independence at host blocks 1 to 4096: irregular patterns with zero-length calls", "[p1-eng-006][fast][blocks]") {
    const std::vector<HostEvent> events{{1000, kF1, 127}};
    std::vector<std::size_t> menu(kSizes.begin(), kSizes.end());
    menu.push_back(0); // zero-length calls
    const auto& all = corpus();
    for (std::size_t i = 0; i < all.size(); i += 3) {
        const auto& e = all[i];
        for (const auto q : {RenderQuality::Live, RenderQuality::Reference}) {
            INFO("entry " << e.name << " quality " << qualityName(q));
            const HostRun base = playTimeline(e.effective, q, events, Chunking::whole());
            for (std::uint32_t seed = 1; seed <= 3; ++seed) {
                std::mt19937 rng(seed);
                std::vector<std::size_t> pattern;
                for (int k = 0; k < 64; ++k) pattern.push_back(menu[rng() % menu.size()]);
                pattern.push_back(kSizes[rng() % kSizes.size()]); // at least one non-zero entry
                const HostRun r = playTimeline(e.effective, q, events, Chunking::cycle(pattern));
                INFO("seed " << seed << " first difference " << firstDifference(base.out, r.out));
                CHECK(sameBytes(base.out, r.out));
            }
        }
    }
}

TEST_CASE("block independence controls: the check can fail", "[p1-eng-006][fast][blocks]") {
    const CorpusEntry* e = findEntry("all_layers_default");
    REQUIRE(e != nullptr);
    const std::vector<HostEvent> events{{1000, kF1, 127}};
    const HostRun base = playTimeline(e->effective, RenderQuality::Live, events, Chunking::whole());
    REQUIRE(looksLikeAKick(base.out));

    SECTION("a host that does not split at events differs for at least 6 of the 9 sizes") {
        int differing = 0;
        for (const std::size_t b : kSizes) {
            const HostRun r = playTimeline(e->effective, RenderQuality::Live, events, Chunking::of(b), HostPath::Process, false);
            INFO("block " << b);
            differing += sameBytes(base.out, r.out) ? 0 : 1;
        }
        CHECK(differing >= 6);
    }
    SECTION("one sample edited at a 32-sample edge differs") {
        std::vector<float> edited = base.out;
        std::uint32_t bits = 0;
        std::memcpy(&bits, &edited[32 * 40], 4);
        bits ^= 1u; // lowest mantissa bit
        std::memcpy(&edited[32 * 40], &bits, 4);
        CHECK(!sameBytes(base.out, edited));
        CHECK(firstDifference(base.out, edited) == 32 * 40);
    }
    SECTION("one sample shifted differs") {
        std::vector<float> shifted = base.out;
        shifted.insert(shifted.begin(), 0.0f);
        shifted.pop_back();
        CHECK(!sameBytes(base.out, shifted));
        std::vector<float> longer = base.out;
        longer.push_back(0.0f);
        CHECK(!sameBytes(base.out, longer)); // the size is part of the comparison
    }
    SECTION("a silent baseline is reported as silent, so all zeros cannot pass as a kick") {
        const std::vector<float> zeros(base.out.size(), 0.0f);
        CHECK(!looksLikeAKick(zeros));
        const CorpusEntry* off = findEntry("silent_layers_off");
        REQUIRE(off != nullptr);
        const HostRun silent = playTimeline(off->effective, RenderQuality::Live, events, Chunking::whole());
        CHECK(!looksLikeAKick(silent.out));
        CHECK(looksLikeAKick(base.out));
        CHECK(bitsEqual(0.0f, silent.out[1500]));
    }
}
