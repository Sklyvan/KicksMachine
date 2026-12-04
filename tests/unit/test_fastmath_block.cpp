// Block (SIMD) forms of the per-sample fast math used by the voice's base render (D-112). They must
// give the same bits as the scalar forms, lane by lane, for every input, so a render does not
// depend on the block length or on which path a sample took.
#include "dsp/FastMathBlock.h"
#include "dsp/FastMath.h"

#include <catch2/catch_test_macros.hpp>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

using namespace km::dsp;

namespace {
bool sameBits(float a, float b) { return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b); }

std::vector<float> semitoneInputs() {
    std::vector<float> x;
    for (int i = -440000; i <= 440000; ++i) x.push_back(static_cast<float>(i) * 0.0037f);
    for (float b : {-1512.0f, 1524.0f, -1500.0f, 1500.0f, 0.0f, -0.0f, 12.0f, -12.0f, 24.0f, -24.0f}) {
        x.push_back(b);
        x.push_back(std::nextafter(b, -1.0e9f));
        x.push_back(std::nextafter(b, 1.0e9f));
    }
    for (float b : {1.0e-30f, -1.0e-30f, 1.0e6f, -1.0e6f, std::numeric_limits<float>::max(),
                    std::numeric_limits<float>::lowest()})
        x.push_back(b);
    return x;
}
} // namespace

TEST_CASE("block semitonesToRatio times a scale equals the scalar form bit for bit", "[fastmath]") {
    const auto x = semitoneInputs();
    for (float scale : {1.0f, 43.65f, 0.001f}) {
        std::vector<float> y(x.size());
        // Odd lengths and offsets exercise the SIMD body and the scalar tail.
        for (std::size_t len : {x.size(), std::size_t{1}, std::size_t{3}, std::size_t{31}}) {
            fastmath::semitonesToRatioTimes(x.data(), scale, y.data(), len);
            std::size_t bad = 0;
            for (std::size_t i = 0; i < len; ++i)
                if (!sameBits(y[i], scale * fastmath::semitonesToRatio(x[i]))) ++bad;
            INFO("scale " << scale << ", length " << len);
            CHECK(bad == 0);
        }
    }
}

TEST_CASE("block three-way product equals the scalar form bit for bit", "[fastmath]") {
    std::vector<float> a, b;
    for (int i = 0; i < 4099; ++i) {
        a.push_back(std::sin(0.37f * static_cast<float>(i)) * 1.7f);
        b.push_back(std::cos(0.11f * static_cast<float>(i)) * 0.3f + 1.0e-20f * static_cast<float>(i));
    }
    std::vector<float> y(a.size());
    for (float g : {1.0f, 0.7071f, -3.25f}) {
        for (std::size_t len : {a.size(), std::size_t{1}, std::size_t{5}, std::size_t{32}}) {
            fastmath::multiply3(a.data(), b.data(), g, y.data(), len);
            std::size_t bad = 0;
            for (std::size_t i = 0; i < len; ++i)
                if (!sameBits(y[i], a[i] * b[i] * g)) ++bad;
            INFO("gain " << g << ", length " << len);
            CHECK(bad == 0);
        }
    }
}
