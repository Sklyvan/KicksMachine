#include "engine/KickRenderer.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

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
