#include "dsp/Envelope.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

using namespace km::dsp;
using Catch::Approx;

TEST_CASE("linear segment hits breakpoints exactly", "[env]") {
    Envelope e;
    e.prepare(1000.0, 64);
    e.setStart(0.0f);
    const EnvSegment segs[] = {{0.1, 1.0f, 0.0f}, {0.1, 0.5f, 0.0f}};
    e.setSegments(segs, 2);
    e.noteOn();
    std::vector<float> out(300);
    e.process(out.data(), out.size());
    CHECK(out[0] == Approx(0.0f));
    CHECK(out[50] == Approx(0.5f).margin(1e-5));
    CHECK(out[100] == Approx(1.0f).margin(1e-5));
    CHECK(out[150] == Approx(0.75f).margin(1e-5));
    CHECK(out[299] == Approx(0.5f));
    CHECK(e.finished());
}

TEST_CASE("tension bends the curve and keeps endpoints", "[env]") {
    CHECK(Envelope::shape(0.0, 0.7f) == Approx(0.0));
    CHECK(Envelope::shape(1.0, 0.7f) == Approx(1.0));
    CHECK(Envelope::shape(0.5, 0.0f) == Approx(0.5));
    CHECK(Envelope::shape(0.5, 0.7f) > 0.5);  // fast start
    CHECK(Envelope::shape(0.5, -0.7f) < 0.5); // slow start
}

TEST_CASE("curved segment matches the closed-form shape", "[env]") {
    Envelope e;
    e.prepare(48000.0, 64);
    e.setStart(36.0f);
    const EnvSegment segs[] = {{0.2, 0.0f, 0.8f}};
    e.setSegments(segs, 1);
    e.noteOn();
    std::vector<float> out(9600);
    e.process(out.data(), out.size());
    for (std::size_t i : {0u, 1000u, 4800u, 9000u}) {
        const double expected = 36.0 + (0.0 - 36.0) * Envelope::shape(static_cast<double>(i) / 9600.0, 0.8f);
        CHECK(out[i] == Approx(expected).margin(1e-3));
    }
}

TEST_CASE("envelope is block-size independent", "[env][determinism]") {
    auto run = [](std::size_t block) {
        Envelope e;
        e.prepare(44100.0, 512);
        e.setStart(1.0f);
        const EnvSegment segs[] = {{0.013, 0.2f, 0.5f}, {0.0, 0.9f, 0.0f}, {0.3, 0.0f, -0.4f}};
        e.setSegments(segs, 3);
        e.noteOn();
        std::vector<float> out(20000);
        for (std::size_t i = 0; i < out.size(); i += block) e.process(out.data() + i, std::min(block, out.size() - i));
        return out;
    };
    const auto ref = run(1);
    CHECK(run(7) == ref);
    CHECK(run(64) == ref);
    CHECK(run(1031) == ref);
}
