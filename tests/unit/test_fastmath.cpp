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

#if defined(_M_X64) || defined(__x86_64__) || defined(__SSE2__)
#include <xmmintrin.h> // _mm_getcsr, _mm_setcsr
#endif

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
    // Integer classification, so DAZ and FTZ do not change this (tested below).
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

namespace {
/// The fast exp2 recipe (std::floor for the integer part). The block form computes the floor by
/// truncation with a correction and must give the same bits: the engine's pitch path uses it,
/// and renders must not move.
float exp2FloorRecipe(float x) {
#if defined(__clang__)
#pragma clang fp contract(off) // as in FastMath.h: no FMA, same bits on every target
#endif
    if (x != x) return x;
    if (x < -126.0f) return 0.0f;
    if (x > 127.0f) x = 127.0f;
    const float fi = std::floor(x);
    const float f = x - fi;
    const float p = 1.0f + f * (0.693151589f + f * (0.240164372f + f * (0.0557937297f + f * (0.0090311809f + f * 0.00185874787f))));
    const auto bits = static_cast<std::uint32_t>(static_cast<std::int32_t>(fi) + 127) << 23;
    return p * std::bit_cast<float>(bits);
}
} // namespace

TEST_CASE("fast exp2 block form equals the scalar recipe bit for bit", "[fastmath]") {
    // P1-DSP-003 on MSVC (PR #3 evaluator): MSVC leaves the scalar loop scalar and vectorises
    // std::exp2, so loops use the xsimd block form. Every float in [-130, 130] at 1/4096 steps,
    // each integer and its neighbours one ulp either side, signed zeros, infinities and NaN;
    // scalar and block both against the std::floor recipe.
    const float inf = std::numeric_limits<float>::infinity();
    std::vector<float> xs;
    for (int i = -130 * 4096; i <= 130 * 4096; ++i) xs.push_back(static_cast<float>(i) / 4096.0f);
    for (int k = -130; k <= 130; ++k) {
        const float x = static_cast<float>(k);
        xs.insert(xs.end(), {x, std::nextafter(x, -1000.0f), std::nextafter(x, 1000.0f)});
    }
    xs.insert(xs.end(), {0.0f, -0.0f, 1.0e-30f, -1.0e-30f, 0x1p-149f, -0x1p-149f, inf, -inf, 1.0e30f, -1.0e30f});
    std::vector<float> block(xs.size());
    fastmath::exp2(xs.data(), block.data(), xs.size());
    std::size_t bad = 0;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        const auto want = std::bit_cast<std::uint32_t>(exp2FloorRecipe(xs[i]));
        if (std::bit_cast<std::uint32_t>(fastmath::exp2(xs[i])) != want ||
            std::bit_cast<std::uint32_t>(block[i]) != want) {
            if (bad < 8) UNSCOPED_INFO("exp2(" << xs[i] << ") differs");
            ++bad;
        }
    }
    CHECK(bad == 0);
    CHECK(xs.size() > 1000000); // 1 064 961 grid points plus the integers, their neighbours and the extras
    // NaN stays NaN; every length 0 to 40 (tails) and in place.
    const float nan = std::numeric_limits<float>::quiet_NaN();
    std::vector<float> v(40);
    for (std::size_t len = 0; len <= v.size(); ++len) {
        for (std::size_t i = 0; i < v.size(); ++i) v[i] = (i % 5 == 3) ? nan : -7.3f + 0.37f * static_cast<float>(i);
        std::vector<float> ref(v);
        fastmath::exp2(v.data(), v.data(), len);
        for (std::size_t i = 0; i < v.size(); ++i) {
            const float want = i < len ? fastmath::exp2(ref[i]) : ref[i];
            INFO("length " << len << ", element " << i);
            CHECK(std::bit_cast<std::uint32_t>(v[i]) == std::bit_cast<std::uint32_t>(want));
        }
    }
}

TEST_CASE("fast log2 block form equals the scalar form bit for bit", "[fastmath]") {
    const float inf = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    std::vector<float> xs;
    for (std::uint32_t b = 1; b < 0x00800000u; b += 97u) xs.push_back(std::bit_cast<float>(b)); // subnormals
    for (std::uint32_t e = 1; e < 255; ++e)
        for (std::uint32_t m = 0; m < 0x00800000u; m += 70001u) xs.push_back(std::bit_cast<float>((e << 23) | m));
    xs.insert(xs.end(), {0.0f, -0.0f, -1.0f, -1.0e-40f, inf, -inf, nan, -nan, 0x1p-149f, 0x1.fffffep127f});
    std::vector<float> block(xs.size());
    fastmath::log2(xs.data(), block.data(), xs.size());
    std::size_t bad = 0;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        if (std::bit_cast<std::uint32_t>(block[i]) != std::bit_cast<std::uint32_t>(fastmath::log2(xs[i]))) {
            if (bad < 8) UNSCOPED_INFO("log2(" << xs[i] << ") differs");
            ++bad;
        }
    }
    CHECK(bad == 0);
    std::vector<float> v(40);
    for (std::size_t len = 0; len <= v.size(); ++len) {
        for (std::size_t i = 0; i < v.size(); ++i) v[i] = 0.001f * static_cast<float>((i * 7919u) % 100000u);
        std::vector<float> ref(v);
        fastmath::log2(v.data(), v.data(), len);
        for (std::size_t i = 0; i < v.size(); ++i) {
            const float want = i < len ? fastmath::log2(ref[i]) : ref[i];
            INFO("length " << len << ", element " << i);
            CHECK(std::bit_cast<std::uint32_t>(v[i]) == std::bit_cast<std::uint32_t>(want));
        }
    }
}

namespace {
/// Turns flush-to-zero and denormals-are-zero on for its lifetime (the mode a host may run the
/// audio thread in), restoring the previous mode after. available is false on targets where the
/// test cannot set the mode.
struct FlushDenormals {
#if defined(_M_X64) || defined(__x86_64__) || defined(__SSE2__)
    static constexpr bool available = true;
    unsigned saved = _mm_getcsr();
    FlushDenormals() { _mm_setcsr(saved | 0x8040u); } // FTZ (bit 15) and DAZ (bit 6)
    ~FlushDenormals() { _mm_setcsr(saved); }
#elif defined(__aarch64__) && defined(__clang__)
    static constexpr bool available = true;
    std::uint64_t saved = __builtin_arm_rsr64("fpcr");
    FlushDenormals() { __builtin_arm_wsr64("fpcr", saved | (1ull << 24)); } // FZ: inputs and outputs
    ~FlushDenormals() { __builtin_arm_wsr64("fpcr", saved); }
#else
    static constexpr bool available = false;
#endif
};
} // namespace

TEST_CASE("fast log2 gives the same bits with flush-to-zero and denormals-are-zero on", "[fastmath]") {
    // PR #3 macOS CI: on arm64 the scalar and NEON paths treated subnormal operands differently.
    // log2 now classifies and renormalises with integer operations, so the floating-point mode
    // cannot change a result: every subnormal at stride 31, a stride through the normals, edges.
    const float inf = std::numeric_limits<float>::infinity();
    std::vector<float> xs;
    for (std::uint32_t b = 1; b < 0x00800000u; b += 31u) xs.push_back(std::bit_cast<float>(b));
    for (std::uint32_t e = 1; e < 255; ++e)
        for (std::uint32_t m = 0; m < 0x00800000u; m += 700001u) xs.push_back(std::bit_cast<float>((e << 23) | m));
    xs.insert(xs.end(), {0.0f, -0.0f, -1.0e-40f, 0x1p-149f, 0x1.fffffcp-127f, 0x1p-126f, inf, -inf});
    std::vector<float> plain(xs.size()), scalarFlushed(xs.size()), blockFlushed(xs.size());
    for (std::size_t i = 0; i < xs.size(); ++i) plain[i] = fastmath::log2(xs[i]);
    {
        const FlushDenormals mode;
        volatile float tiny = 0x1p-149f;
        volatile float flushed = tiny * 1.0f;
        if (FlushDenormals::available) REQUIRE(flushed == 0.0f); // the mode is really on
        for (std::size_t i = 0; i < xs.size(); ++i) scalarFlushed[i] = fastmath::log2(xs[i]);
        fastmath::log2(xs.data(), blockFlushed.data(), xs.size());
    }
    std::size_t bad = 0;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        const auto want = std::bit_cast<std::uint32_t>(plain[i]);
        if (std::bit_cast<std::uint32_t>(scalarFlushed[i]) != want ||
            std::bit_cast<std::uint32_t>(blockFlushed[i]) != want) {
            if (bad < 8) UNSCOPED_INFO("log2(" << xs[i] << "): " << plain[i] << " plain, " << scalarFlushed[i]
                                               << " scalar flushed, " << blockFlushed[i] << " block flushed");
            ++bad;
        }
    }
    CHECK(bad == 0);
    CHECK(fastmath::log2(0x1p-149f) == -149.0f);
}

TEST_CASE("fast exp2 scalar equals block with flush-to-zero and denormals-are-zero off and on", "[fastmath]") {
    // PR #3 review round 7: in each floating-point mode the scalar and block forms give the same
    // bits. Between the modes only a negative subnormal input differs (DAZ reads it as 0): plain
    // mode gives 0x1.fffffap-1, FTZ/DAZ gives 1.0, both within the 1e-6 relative bound of the
    // true value 1 (FastMath.h). Outputs are never subnormal (2^-126 or 0 at the bottom), so FTZ
    // changes nothing else.
    const float inf = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    std::vector<float> xs;
    for (std::uint32_t b = 1; b < 0x00800000u; b += 31u) {
        xs.push_back(std::bit_cast<float>(b));               // positive subnormals
        xs.push_back(std::bit_cast<float>(b | 0x80000000u)); // negative subnormals
    }
    for (int i = -130 * 256; i <= 130 * 256; ++i) xs.push_back(static_cast<float>(i) / 256.0f);
    xs.insert(xs.end(), {0.0f, -0.0f, 0x1p-126f, -0x1p-126f, -126.0f, std::nextafter(-126.0f, -200.0f), 127.0f, inf,
                         -inf, nan});
    auto run = [&xs](std::vector<float>& scalar, std::vector<float>& block) {
        scalar.resize(xs.size());
        block.resize(xs.size());
        for (std::size_t i = 0; i < xs.size(); ++i) scalar[i] = fastmath::exp2(xs[i]);
        fastmath::exp2(xs.data(), block.data(), xs.size());
    };
    std::vector<float> plainScalar, plainBlock, flushedScalar, flushedBlock;
    run(plainScalar, plainBlock);
    {
        const FlushDenormals mode;
        volatile float tiny = 0x1p-149f;
        volatile float flushed = tiny * 1.0f;
        if (FlushDenormals::available) REQUIRE(flushed == 0.0f); // the mode is really on
        run(flushedScalar, flushedBlock);
    }
    auto bits = [](float v) { return std::bit_cast<std::uint32_t>(v); };
    std::size_t badPlain = 0, badFlushed = 0, badModes = 0;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        if (bits(plainScalar[i]) != bits(plainBlock[i])) ++badPlain;
        if (bits(flushedScalar[i]) != bits(flushedBlock[i])) ++badFlushed;
        const bool negativeSubnormal = xs[i] < 0.0f && xs[i] > -0x1p-126f;
        if (negativeSubnormal) {
            CHECK(bits(plainScalar[i]) == bits(0x1.fffffap-1f));
            if (FlushDenormals::available) CHECK(bits(flushedScalar[i]) == bits(1.0f));
            CHECK(std::abs(static_cast<double>(plainScalar[i]) - 1.0) <= 1e-6);
        } else if (bits(plainScalar[i]) != bits(flushedScalar[i])) {
            if (badModes < 8) UNSCOPED_INFO("exp2(" << xs[i] << "): " << plainScalar[i] << " plain, " << flushedScalar[i]
                                                    << " flushed");
            ++badModes;
        }
    }
    CHECK(badPlain == 0);
    CHECK(badFlushed == 0);
    CHECK(badModes == 0);
}

TEST_CASE("fast log2 is exact on powers of two and holds its bound on every normal float", "[fastmath]") {
    // Powers of two give the exponent exactly (mantissa 1, so the series term is 0).
    for (int k = -149; k <= 127; ++k) {
        const float x = std::ldexp(1.0f, k);
        INFO("log2(2^" << k << ")");
        CHECK(fastmath::log2(x) == static_cast<float>(k));
    }
    // Every 7001st mantissa of every normal binade (about 300 000 floats; all 2 billion are too
    // many for the fast label), plus both ends of each binade and the sqrt(2) fold point.
    double maxAbs = 0.0;
    std::uint32_t worstBits = 0;
    for (std::uint32_t e = 1; e < 255; ++e) {
        auto at = [&](std::uint32_t mant) {
            const std::uint32_t b = (e << 23) | (mant & 0x007FFFFFu);
            const float x = std::bit_cast<float>(b);
            const double err = std::abs(static_cast<double>(fastmath::log2(x)) - std::log2(static_cast<double>(x)));
            if (err > maxAbs) {
                maxAbs = err;
                worstBits = b;
            }
        };
        for (std::uint32_t m = 0; m < 0x00800000u; m += 7001u) at(m);
        for (std::uint32_t m : {0u, 1u, 0x003504F2u, 0x003504F3u, 0x003504F4u, 0x007FFFFEu, 0x007FFFFFu}) at(m);
    }
    INFO("worst 0x" << std::hex << worstBits << std::dec << ": abs error " << maxAbs);
    CHECK(maxAbs < 1.0e-5);
}
#endif
