#include "dsp/FastMath.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace km::dsp;

TEST_CASE("fast tanh error < 1e-4 on [-5, 5] and bounded", "[fastmath]") {
    double maxErr = 0.0;
    for (int i = -50000; i <= 50000; ++i) {
        const float x = static_cast<float>(i) * 1.0e-4f;
        maxErr = std::max(maxErr, std::abs(static_cast<double>(fastmath::tanh(x)) - std::tanh(static_cast<double>(x))));
    }
    CHECK(maxErr < 1.0e-4);
    for (float x : {6.0f, 20.0f, 1.0e6f, -1.0e6f}) {
        const float y = fastmath::tanh(x);
        CHECK(std::isfinite(y));
        CHECK(std::abs(y) <= 1.0f);
    }
    CHECK(fastmath::tanh(0.0f) == 0.0f);
}

TEST_CASE("fast exp2 relative error < 1e-6 on [-30, 30]", "[fastmath]") {
    double maxRel = 0.0;
    for (int i = -30000; i <= 30000; ++i) {
        const float x = static_cast<float>(i) * 1.0e-3f;
        const double ref = std::exp2(static_cast<double>(x));
        maxRel = std::max(maxRel, std::abs(static_cast<double>(fastmath::exp2(x)) / ref - 1.0));
    }
    CHECK(maxRel < 1.0e-6);
}

TEST_CASE("fast log2 abs error < 1e-5 on [1e-6, 1e6]", "[fastmath]") {
    double maxErr = 0.0;
    for (int i = -600; i <= 600; ++i) {
        const double x = std::pow(10.0, i / 100.0);
        maxErr = std::max(maxErr, std::abs(static_cast<double>(fastmath::log2(static_cast<float>(x))) - std::log2(x)));
    }
    CHECK(maxErr < 1.0e-5);
}

TEST_CASE("midiToHz reference points", "[fastmath]") {
    CHECK(std::abs(fastmath::midiToHz(69.0) - 440.0) < 1e-9);
    CHECK(std::abs(fastmath::midiToHz(30.0) - 46.249302838954) < 1e-6); // F#1
}
