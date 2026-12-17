#include "engine/KickRenderer.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

using namespace km::engine;

namespace {
std::vector<float> renderKick(double sr, std::size_t block, int note = 30, std::size_t n = 48000) {
    KickRenderer k;
    k.prepare(sr, 2048);
    k.noteOn(note);
    std::vector<float> out(n);
    for (std::size_t i = 0; i < n; i += block) k.process(out.data() + i, std::min(block, n - i));
    return out;
}
} // namespace

TEST_CASE("kick render is finite, bounded and decays", "[engine]") {
    const auto x = renderKick(48000.0, 128);
    CHECK(km::test::allFinite(x));
    CHECK(km::test::peakAbs(x) <= 1.0f);
    CHECK(km::test::peakAbs(x) > 0.3f);
    std::vector<float> tail(x.end() - 4800, x.end());
    CHECK(km::test::peakAbs(tail) < 0.05f);
}

TEST_CASE("kick render is deterministic and block-size independent", "[engine][determinism]") {
    const auto ref = renderKick(48000.0, 32);
    const auto block = GENERATE(1, 17, 64, 128, 441, 2048);
    CHECK(renderKick(48000.0, static_cast<std::size_t>(block)) == ref);
}

TEST_CASE("kick renders at every supported sample rate", "[engine][samplerate]") {
    const double sr = GENERATE(44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0);
    const auto x = renderKick(sr, 256, 30, static_cast<std::size_t>(sr));
    CHECK(km::test::allFinite(x));
    CHECK(km::test::peakAbs(x) <= 1.0f);
}

TEST_CASE("retrigger restarts identically", "[engine][determinism]") {
    KickRenderer k;
    k.prepare(48000.0, 512);
    std::vector<float> a(9600), b(9600);
    k.noteOn(33);
    k.process(a.data(), a.size());
    k.noteOn(33);
    k.process(b.data(), b.size());
    CHECK(a == b);
}

// ---- P1-ENG-001: fixed 32-sample sub-blocks (contract docs/contracts/P1-ENG-001.md) ----

static_assert(kSubBlock == 32, "P1-ENG-001: the engine sub-block size is the constant 32");

namespace {
/// Renders `total` samples by calling process() with the host block sizes in `pattern`, cycled.
/// Returns the output and the number of sub-blocks the renderer computed.
std::pair<std::vector<float>, std::size_t> renderPattern(double sr, const std::vector<std::size_t>& pattern,
                                                         std::size_t total) {
    KickRenderer k;
    k.prepare(sr, 4096);
    k.noteOn(30);
    // Sentinel: any sample the renderer fails to write keeps a value it can never produce.
    std::vector<float> out(total, 1234.5f);
    std::size_t pos = 0, idx = 0;
    while (pos < total) {
        const std::size_t want = pattern[idx++ % pattern.size()];
        const std::size_t n = std::min(want, total - pos);
        k.process(out.data() + pos, n);
        pos += n;
    }
    return {out, k.subBlocksRendered()};
}
} // namespace

TEST_CASE("engine sub-block size is the constant 32", "[engine][subblock][acceptance]") {
    CHECK(kSubBlock == 32u);
    // The renderer computes exactly ceil(n / 32) sub-blocks for n samples, whatever the host does.
    for (const std::size_t n : {std::size_t{0}, std::size_t{1}, std::size_t{31}, std::size_t{32}, std::size_t{33},
                                std::size_t{1000}}) {
        KickRenderer k;
        k.prepare(48000.0, 512);
        k.noteOn(30);
        std::vector<float> out(n);
        k.process(out.data(), n);
        CHECK(k.subBlocksRendered() == (n + kSubBlock - 1) / kSubBlock);
    }
}

TEST_CASE("host buffers of any size are chopped identically into 32-sample sub-blocks",
          "[engine][subblock][determinism][acceptance]") {
    // Acceptance list (1, 32, 64, 127, 128, 512, 1024) plus the evaluator's sizes, at three rates.
    const std::vector<std::size_t> sizes = {1, 7, 31, 32, 33, 64, 127, 128, 333, 512, 1024, 4096};
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        const auto total = static_cast<std::size_t>(0.75 * sr) + 17; // not a multiple of 32
        const auto [ref, refBlocks] = renderPattern(sr, {kSubBlock}, total);
        REQUIRE(km::test::allFinite(ref));
        CHECK(refBlocks == (total + kSubBlock - 1) / kSubBlock);
        for (const std::size_t size : sizes) {
            INFO("rate " << sr << " host block " << size);
            const auto [out, blocks] = renderPattern(sr, {size}, total);
            CHECK(out == ref); // bit-identical, and no sample left at the sentinel
            CHECK(blocks == refBlocks);
        }
    }
}

TEST_CASE("odd and irregular host sizes carry the remainder with no sample loss",
          "[engine][subblock][determinism][acceptance]") {
    // Irregular sequences, zero-length calls included (a host may call process with 0 samples).
    const std::vector<std::vector<std::size_t>> patterns = {
        {0, 1, 0, 31, 33, 0, 7},
        {5, 0, 0, 127, 1, 64, 333, 0},
        {1023, 1, 0, 2, 4096, 3},
        {17, 19, 23, 29, 0, 31, 37},
    };
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        const auto total = static_cast<std::size_t>(0.5 * sr) + 5;
        const auto [ref, refBlocks] = renderPattern(sr, {kSubBlock}, total);
        for (std::size_t p = 0; p < patterns.size(); ++p) {
            INFO("rate " << sr << " pattern " << p);
            const auto [out, blocks] = renderPattern(sr, patterns[p], total);
            CHECK(out == ref);
            CHECK(blocks == refBlocks);
        }
    }
}

// ---- P1-DSP-010 placement: the DC blocker sits before the final clipper ----

TEST_CASE("kick DC blocker runs before the final clipper", "[engine][dc][acceptance]") {
    // A hard-driven kick whose first half cycle is a large positive lobe (sine from its peak,
    // fast 36-semitone drop): the pre-clip signal is asymmetric and carries DC. The clipper
    // (tanh times outGain) is the last stage, so the output never exceeds outGain. With the
    // blocker after the clipper (the order before D-155) the blocker's step response overshoots
    // the ceiling on the squared-off lobes.
    for (const double sr : {44100.0, 48000.0, 96000.0}) {
        for (const float drive : {2.0f, 8.0f, 30.0f}) {
            SimpleKickParams p;
            p.drive = drive;
            p.outGain = 0.8f;
            p.decaySec = 1.2;
            p.ampTension = -0.5f; // long body: a slow, square-ish clipped tail
            KickRenderer k;
            k.prepare(sr, 512);
            k.setParams(p);
            k.noteOn(26);
            std::vector<float> x(static_cast<std::size_t>(1.5 * sr));
            k.process(x.data(), x.size());
            INFO("rate " << sr << " drive " << drive << " peak " << km::test::peakAbs(x) << " mean "
                         << km::test::mean(x));
            CHECK(km::test::allFinite(x));
            CHECK(km::test::peakAbs(x) <= p.outGain);
            CHECK(std::abs(km::test::mean(x)) < 2e-3);
        }
    }
}
