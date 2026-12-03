#include "dsp/FastMath.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ios>
#include <limits>
#include <vector>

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

// ---------------------------------------------------------------------------------------------
// Reference path (P1-DSP-003, D-026). This file is built twice: into km_tests (fast path unless
// the KM_FASTMATH_REFERENCE option is ON) and into km_tests_refmath (always the std:: path).
// KM_TEST_EXPECT_REFERENCE_MATH is set by tests/CMakeLists.txt independently of the header, so
// the selection test below cannot pass vacuously.

#ifndef KM_TEST_EXPECT_REFERENCE_MATH
#error "tests/CMakeLists.txt must define KM_TEST_EXPECT_REFERENCE_MATH (0 or 1)"
#endif

namespace {
[[maybe_unused]] std::vector<float> fastmathGrid() {
    std::vector<float> g;
    for (int i = -50000; i <= 50000; ++i) g.push_back(static_cast<float>(i) * 1.0e-4f); // tanh grid
    for (int i = -30000; i <= 30000; ++i) g.push_back(static_cast<float>(i) * 1.0e-3f); // exp2 grid
    for (int i = -600; i <= 600; ++i) g.push_back(static_cast<float>(std::pow(10.0, i / 100.0))); // log2 grid
    const float inf = std::numeric_limits<float>::infinity();
    for (float v : {0.0f, -0.0f, inf, -inf, std::numeric_limits<float>::quiet_NaN()}) g.push_back(v);
    return g;
}

[[maybe_unused]] bool sameBits(float a, float b) {
    if (std::isnan(a) || std::isnan(b)) return std::isnan(a) && std::isnan(b);
    return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}
} // namespace

TEST_CASE("fastmath path selection matches the build flag", "[fastmath]") {
    constexpr bool expectReference = KM_TEST_EXPECT_REFERENCE_MATH != 0;
    CHECK(fastmath::kReferencePath == expectReference);
    // Behavioural proof as well: the two paths differ at log2(0) (fast: -126, std: -inf).
    if (expectReference) {
        CHECK(fastmath::log2(0.0f) == -std::numeric_limits<float>::infinity());
    } else {
        CHECK(fastmath::log2(0.0f) == -126.0f);
    }
}

#if KM_TEST_EXPECT_REFERENCE_MATH
TEST_CASE("fastmath reference path equals std:: bit for bit", "[fastmath]") {
    std::size_t tanhBad = 0, exp2Bad = 0, log2Bad = 0, n = 0;
    for (float x : fastmathGrid()) {
        ++n;
        if (!sameBits(fastmath::tanh(x), std::tanh(x))) ++tanhBad;
        if (!sameBits(fastmath::exp2(x), std::exp2(x))) ++exp2Bad;
        if (!sameBits(fastmath::log2(x), std::log2(x))) ++log2Bad;
    }
    CHECK(n == 100001 + 60001 + 1201 + 5);
    CHECK(tanhBad == 0);
    CHECK(exp2Bad == 0);
    CHECK(log2Bad == 0);
}
#else
TEST_CASE("fastmath is defined at the domain edges", "[fastmath]") {
    const float inf = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    float prev = 0.0f;
    for (float x : {-inf, -1000.0f, -127.0f, -126.0f, 127.0f, 128.0f, 1000.0f, inf}) {
        const float y = fastmath::exp2(x);
        INFO("exp2(" << x << ") = " << y);
        CHECK(std::isfinite(y));
        CHECK(y >= 0.0f);
        CHECK(y >= prev);
        prev = y;
    }
    CHECK(std::isnan(fastmath::exp2(nan)));
    CHECK(fastmath::exp2(127.0f) == 0x1p127f);
    CHECK(fastmath::exp2(-126.0f) == 0x1p-126f);

    const float subnormal = 1.0e-40f;
    REQUIRE(std::fpclassify(subnormal) == FP_SUBNORMAL);
    for (float x : {0.0f, -0.0f, -1.0f, subnormal, inf, -inf, nan}) {
        const float y = fastmath::log2(x);
        INFO("log2(" << x << ") = " << y);
        CHECK((std::isfinite(y) || std::isnan(y)));
    }
    // Subnormals are handled as such, not read as 2^-127 times a bogus mantissa.
    for (float x : {1.0e-40f, 1.0e-45f, 5.0e-39f, 0x1p-149f, 0x1.fffffcp-127f}) {
        INFO("log2 of subnormal " << x);
        CHECK(std::abs(static_cast<double>(fastmath::log2(x)) - std::log2(static_cast<double>(x))) < 1.0e-5);
    }
    CHECK(std::isnan(fastmath::tanh(nan)));
}

TEST_CASE("fastmath edge values are exactly the documented ones", "[fastmath]") {
    // FastMath.h: log2 of 0, of a negative number and of NaN is -126, log2(+inf) is 128; exp2 is 0
    // below -126 and clamps to 2^127 at and above 127.
    const float inf = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(fastmath::log2(0.0f) == -126.0f);
    CHECK(fastmath::log2(-0.0f) == -126.0f);
    CHECK(fastmath::log2(-1.0f) == -126.0f);
    CHECK(fastmath::log2(-1.0e-40f) == -126.0f);
    CHECK(fastmath::log2(-inf) == -126.0f);
    CHECK(fastmath::log2(nan) == -126.0f);
    CHECK(fastmath::log2(-nan) == -126.0f);
    CHECK(fastmath::log2(inf) == 128.0f);
    CHECK(fastmath::exp2(std::nextafter(-126.0f, -inf)) == 0.0f);
    CHECK(fastmath::exp2(-126.5f) == 0.0f);
    CHECK(fastmath::exp2(-1000.0f) == 0.0f);
    CHECK(fastmath::exp2(-inf) == 0.0f);
    CHECK(fastmath::exp2(127.0f) == 0x1p127f);
    CHECK(fastmath::exp2(std::nextafter(127.0f, inf)) == 0x1p127f);
    CHECK(fastmath::exp2(127.5f) == 0x1p127f);
    CHECK(fastmath::exp2(1000.0f) == 0x1p127f);
    CHECK(fastmath::exp2(inf) == 0x1p127f);
}

TEST_CASE("fast log2 holds its bound on every positive subnormal", "[fastmath]") {
    // Exhaustive over the 2^23 - 1 positive subnormal floats (D-027 renormalises them by 2^23).
    // Needs DAZ off: under DAZ a subnormal reads as 0 and gives -126 (documented).
    volatile float smallest = 0x1p-149f;
    REQUIRE(smallest > 0.0f);
    double maxAbs = 0.0;
    std::uint32_t worstBits = 0;
    for (std::uint32_t b = 1; b < 0x00800000u; ++b) {
        const float x = std::bit_cast<float>(b);
        const double err = std::abs(static_cast<double>(fastmath::log2(x)) - std::log2(static_cast<double>(x)));
        if (err > maxAbs) {
            maxAbs = err;
            worstBits = b;
        }
    }
    INFO("worst subnormal 0x" << std::hex << worstBits << std::dec << ": abs error " << maxAbs);
    CHECK(maxAbs < 1.0e-5);
}

TEST_CASE("fast exp2 and log2 hold their bounds over the whole float range", "[fastmath]") {
    // Documented in FastMath.h: exp2 relative error < 1e-6 on [-126, 127]; log2 absolute error
    // < 1e-5 for every positive finite float, subnormals included.
    double maxRel = 0.0;
    for (int i = -126000; i <= 127000; ++i) {
        // i / 1000.0 is correctly rounded, so the grid starts at exactly -126 (a float product
        // i * 1e-3f lands just below -126, outside the documented domain).
        const float x = static_cast<float>(i / 1000.0);
        REQUIRE(x >= -126.0f);
        const double ref = std::exp2(static_cast<double>(x));
        maxRel = std::max(maxRel, std::abs(static_cast<double>(fastmath::exp2(x)) / ref - 1.0));
    }
    CHECK(maxRel < 1.0e-6);
    double maxAbs = 0.0;
    for (int i = -14900; i <= 12799; ++i) {
        const float x = static_cast<float>(std::exp2(i / 100.0));
        if (!(x > 0.0f) || !std::isfinite(x)) continue;
        maxAbs = std::max(maxAbs, std::abs(static_cast<double>(fastmath::log2(x)) - std::log2(static_cast<double>(x))));
    }
    CHECK(maxAbs < 1.0e-5);
}
#endif
