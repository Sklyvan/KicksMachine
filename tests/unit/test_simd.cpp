// SIMD layer (feature P3-DSP-023): baseline flags, runtime dispatch, every path against the scalar
// reference. BRIEF 6.3, DECISIONS D-050.
#include "dsp/Simd.h"
#include "dsp/SimdKernels.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <vector>

using namespace km::dsp;
using km::test::maxAbsDiff;
using km::test::noise;

namespace {

constexpr float kPathTol = 1e-6f; // feature P3-DSP-023 and P3-DSP-010

void randomCascade(simd::AllpassCascade& c, std::size_t sections, unsigned seed) {
    auto r = noise(2 * sections, 1.0f, seed);
    c = simd::AllpassCascade{};
    c.active = sections;
    c.padded = simd::padToGroup(sections);
    for (std::size_t i = 0; i < sections; ++i) {
        const double f = 0.0005 + 0.2 * (0.5 + 0.5 * r[2 * i]); // cycles per sample
        const double q = 0.7 + 30.0 * (0.5 + 0.5 * r[2 * i + 1]);
        const double g = std::tan(std::numbers::pi * f), k = 1.0 / q;
        const double a1 = 1.0 / (1.0 + g * (g + k));
        c.a1[i] = static_cast<float>(a1);
        c.a2[i] = static_cast<float>(g * a1);
        c.a3[i] = static_cast<float>(g * g * a1);
        c.k2[i] = static_cast<float>(2.0 * k);
    }
}

void randomBank(simd::SvfBank& b, std::size_t count, unsigned seed) {
    auto r = noise(3 * count, 1.0f, seed);
    b = simd::SvfBank{};
    b.padded = simd::padToGroup(count);
    for (std::size_t i = 0; i < b.padded; ++i) {
        const double f = i < count ? 0.2 * (0.5 + 0.5 * r[3 * i]) : 0.1; // cycles per sample
        const double q = i < count ? 0.5 + 200.0 * (0.5 + 0.5 * r[3 * i + 1]) : 1.0;
        const double g = std::tan(std::numbers::pi * f), k = 1.0 / q;
        const double a1 = 1.0 / (1.0 + g * (g + k));
        b.a1[i] = static_cast<float>(a1);
        b.a2[i] = static_cast<float>(g * a1);
        b.a3[i] = static_cast<float>(g * g * a1);
        b.gain[i] = i < count ? static_cast<float>(k * (1.0 + r[3 * i + 2])) : 0.0f;
    }
}

std::vector<float> runCascade(simd::Path p, const simd::AllpassCascade& proto, const std::vector<float>& in,
                              std::size_t block) {
    auto c = std::make_unique<simd::AllpassCascade>(proto);
    auto x = in;
    for (std::size_t i = 0; i < x.size(); i += block) simd::processCascade(p, *c, x.data() + i, std::min(block, x.size() - i));
    return x;
}

std::vector<float> runBank(simd::Path p, const simd::SvfBank& proto, const std::vector<float>& in, std::size_t block) {
    auto b = std::make_unique<simd::SvfBank>(proto);
    std::vector<float> acc(block * simd::kGroup), out(in.size());
    for (std::size_t i = 0; i < in.size(); i += block) {
        const std::size_t n = std::min(block, in.size() - i);
        simd::processSvfBank(p, *b, in.data() + i, n, acc.data());
        for (std::size_t j = 0; j < n; ++j) out[i + j] = simd::reduceGroup(&acc[j * simd::kGroup]);
    }
    return out;
}

} // namespace

TEST_CASE("SIMD baseline is compiled without AVX2 flags", "[simd]") {
    // The baseline library translation unit and this test translation unit both see the
    // project's baseline flags: neither may have AVX2 enabled (/arch:AVX2 or -mavx2).
    CHECK_FALSE(simd::baselineBuiltWithAvx2());
#if defined(__AVX2__)
    FAIL("test translation unit compiled with AVX2 enabled");
#endif
    // When the dispatch path is part of the build, only its own translation unit has AVX2.
    if (simd::avx2KernelsCompiled()) CHECK(simd::avx2KernelsBuiltWithAvx2());
}

TEST_CASE("SIMD path availability and lanes", "[simd]") {
    CHECK(simd::isAvailable(simd::Path::Scalar));
    CHECK(simd::isAvailable(simd::best()));
    CHECK(simd::lanes(simd::Path::Scalar) == 1);
    CHECK(simd::lanes(simd::Path::Avx2) == 8);
#if defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || defined(_M_ARM64)
    CHECK(simd::isAvailable(simd::Path::Baseline));
    CHECK(simd::lanes(simd::Path::Baseline) == 4);
#endif
    // The allpass cascade runs in double (D-175): half the lanes of the float kernels.
    CHECK(simd::cascadeLanes(simd::Path::Scalar) == 1);
    CHECK(simd::cascadeLanes(simd::Path::Avx2) == 4);
    for (auto p : simd::kAllPaths) CHECK(simd::cascadeLanes(p) == std::max(1, simd::lanes(p) / 2));
    if (!simd::avx2KernelsCompiled()) CHECK_FALSE(simd::isAvailable(simd::Path::Avx2));
    for (auto p : simd::kAllPaths) {
        CHECK(simd::isAvailable(simd::resolve(p)));
        if (simd::isAvailable(p)) CHECK(simd::resolve(p) == p);
        CHECK(simd::name(p) != nullptr);
    }
    if (simd::isAvailable(simd::Path::Avx2)) CHECK(simd::best() == simd::Path::Avx2);
}

TEST_CASE("Dispatch: allpass cascade, each forced path agrees with scalar", "[simd]") {
    const auto in = noise(4096, 1.0f, 7u);
    for (std::size_t sections : {1u, 3u, 4u, 8u, 13u, 32u, 128u}) {
        simd::AllpassCascade proto;
        randomCascade(proto, sections, 100u + static_cast<unsigned>(sections));
        for (std::size_t block : {1u, 3u, 17u, 64u, 1031u}) {
            const auto ref = runCascade(simd::Path::Scalar, proto, in, block);
            REQUIRE(km::test::allFinite(ref));
            for (auto p : simd::kAllPaths) {
                if (!simd::isAvailable(p)) continue;
                const auto got = runCascade(p, proto, in, block);
                INFO("path " << simd::name(p) << " sections " << sections << " block " << block);
                CHECK(maxAbsDiff(ref, got) <= kPathTol);
            }
        }
    }
}

TEST_CASE("Dispatch: SVF bank, each forced path agrees with scalar", "[simd]") {
    const auto in = noise(4096, 1.0f, 9u);
    for (std::size_t count : {1u, 5u, 8u, 16u, 27u, 32u}) {
        simd::SvfBank proto;
        randomBank(proto, count, 200u + static_cast<unsigned>(count));
        for (std::size_t block : {1u, 17u, 64u, 1031u}) {
            const auto ref = runBank(simd::Path::Scalar, proto, in, block);
            REQUIRE(km::test::allFinite(ref));
            for (auto p : simd::kAllPaths) {
                if (!simd::isAvailable(p)) continue;
                const auto got = runBank(p, proto, in, block);
                INFO("path " << simd::name(p) << " count " << count << " block " << block);
                CHECK(maxAbsDiff(ref, got) <= kPathTol);
            }
        }
    }
}

TEST_CASE("Dispatch: switching path between blocks is seamless", "[simd]") {
    const auto in = noise(2048, 1.0f, 11u);
    simd::AllpassCascade proto;
    randomCascade(proto, 32, 5u);
    const auto ref = runCascade(simd::Path::Scalar, proto, in, 64);

    auto c = std::make_unique<simd::AllpassCascade>(proto);
    auto x = in;
    std::size_t k = 0;
    for (std::size_t i = 0; i < x.size(); i += 64, ++k) {
        const auto p = simd::kAllPaths[k % 3];
        simd::processCascade(simd::resolve(p), *c, x.data() + i, 64);
    }
    CHECK(maxAbsDiff(ref, x) <= kPathTol);
}

TEST_CASE("flushDenormal keeps normal values and flushes tiny ones", "[simd]") {
    CHECK(simd::flushDenormal(0.5f) == 0.5f);
    CHECK(simd::flushDenormal(-1.0e-12f) == -1.0e-12f);
    CHECK(simd::flushDenormal(1.0e-30f) == 0.0f);
    CHECK(simd::flushDenormal(1.0e-40f) == 0.0f); // subnormal input
    CHECK(simd::flushDenormal(0.0f) == 0.0f);
}
