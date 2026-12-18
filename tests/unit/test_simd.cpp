// SIMD layer (feature P3-DSP-023): baseline flags, runtime dispatch, every path against the scalar
// reference. BRIEF 6.3, DECISIONS D-050.
#include "dsp/Simd.h"
#include "dsp/SimdExact.h"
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

// D-131: xsimd's neon64 arch divides and takes square roots of float batches with an estimate and
// Newton-Raphson steps (not correctly rounded), so feedback loops on NEON drifted from the scalar
// reference. divExact and sqrtExact must give the scalar IEEE result in every lane of the build's
// default batch (neon64 on Apple silicon, the SSE2 baseline on x64).
TEST_CASE("divExact and sqrtExact match scalar IEEE division and square root bit for bit", "[simd]") {
    using B = xsimd::batch<float>;
    constexpr std::size_t L = B::size;
    unsigned seed = 12345u;
    const auto next = [&seed] {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>(seed >> 8) / 16777216.0f; // [0, 1)
    };
    std::size_t divMismatch = 0, sqrtMismatch = 0;
    alignas(64) float a[L], b[L], q[L], r[L];
    for (int it = 0; it < 20000; ++it) {
        for (std::size_t i = 0; i < L; ++i) {
            const float e = std::ldexp(1.0f, static_cast<int>(next() * 40.0f) - 20); // 2^-20 to 2^20
            a[i] = (next() - 0.5f) * e;
            b[i] = (0.5f + next()) * std::ldexp(1.0f, static_cast<int>(next() * 8.0f) - 4);
        }
        simd::divExact(B::load_aligned(a), B::load_aligned(b)).store_aligned(q);
        simd::sqrtExact(B::load_aligned(b)).store_aligned(r);
        for (std::size_t i = 0; i < L; ++i) {
            divMismatch += q[i] != a[i] / b[i];
            sqrtMismatch += r[i] != std::sqrt(b[i]);
        }
    }
    INFO("arch " << B::arch_type::name());
    CHECK(divMismatch == 0);
    CHECK(sqrtMismatch == 0);
    CHECK(simd::divExact(1.0f, 3.0f) == 1.0f / 3.0f);
    CHECK(simd::sqrtExact(2.0f) == std::sqrt(2.0f));
}

namespace {

/// Clears FTZ and DAZ for the scope (the opposite of ScopedNoDenormals), so a subnormal costs full
/// price and stays visible. The kernels hold no guard (D-189): this is how a bare call runs.
class ScopedFlushBitsCleared {
public:
    ScopedFlushBitsCleared() noexcept {
        if constexpr (fpenv::kAvailable) {
            previous_ = fpenv::read();
            fpenv::write(previous_ & ~fpenv::kFlushBits);
        }
    }
    ~ScopedFlushBitsCleared() noexcept {
        if constexpr (fpenv::kAvailable) fpenv::write(previous_);
    }
    ScopedFlushBitsCleared(const ScopedFlushBitsCleared&) = delete;
    ScopedFlushBitsCleared& operator=(const ScopedFlushBitsCleared&) = delete;

private:
    fpenv::Word previous_{};
};

/// Smallest magnitude a flushed state can hold apart from exact zero (D-051): (x + 1e-20) - 1e-20
/// rounds to multiples of the ulp of 1e-20, about 8.1e-28 in float and 1.5e-36 in double. The
/// thresholds sit an order of magnitude below; without the flush the states decay through them
/// (mutation results in D-189).
constexpr float kFloatStateFloor = 1.0e-28f;
constexpr double kDoubleStateFloor = 1.0e-37;

template <class T>
bool belowFloor(T v, T floor) {
    return v != T(0) && std::abs(v) < floor;
}

/// Noise burst of `burst` samples, then silence up to `len`: the tail decays on the states alone.
std::vector<float> burstThenSilence(std::size_t len, std::size_t burst, unsigned seed) {
    auto x = noise(len, 1.0f, seed);
    std::fill(x.begin() + static_cast<std::ptrdiff_t>(burst), x.end(), 0.0f);
    return x;
}

} // namespace

TEST_CASE("Kernels: allpass cascade state flush holds with FTZ/DAZ off (bare kernel, every path)", "[simd][denormals]") {
    // D-051 / D-189: processCascade holds no ScopedNoDenormals, so its add-subtract flush is the
    // only thing keeping the double states (and the float output) off the subnormal range when it
    // runs bare. A 0.1 s burst, then 5 s of decay; after every block, no state may be subnormal
    // or below the flush floor, and no output may be subnormal or below the float floor (the
    // D-175 output flush). Sections decay fast enough (slowest: 0.01 cycles per sample, Q 4) that
    // an unflushed state crosses every threshold within the run.
    ScopedFlushBitsCleared flushOff;
    constexpr std::size_t kSections = 8, kBurst = 4800, kLen = kBurst + 240000, kBlk = 256;
    simd::AllpassCascade proto;
    proto.active = kSections;
    proto.padded = simd::padToGroup(kSections);
    for (std::size_t i = 0; i < kSections; ++i) {
        const double f = 0.01 * std::pow(8.0, static_cast<double>(i) / (kSections - 1)); // 0.01 to 0.08
        const double q = 0.7 + 3.3 * static_cast<double>(i % 4) / 3.0;                    // 0.7 to 4
        const double g = std::tan(std::numbers::pi * f), k = 1.0 / q;
        const double a1 = 1.0 / (1.0 + g * (g + k));
        proto.a1[i] = a1;
        proto.a2[i] = g * a1;
        proto.a3[i] = g * g * a1;
        proto.k2[i] = 2.0 * k;
    }
    for (auto p : simd::kAllPaths) {
        if (!simd::isAvailable(p)) continue;
        auto c = std::make_unique<simd::AllpassCascade>(proto);
        auto x = burstThenSilence(kLen, kBurst, 41u);
        std::size_t subOut = 0, lowOut = 0, subState = 0, lowState = 0, nonZeroOut = 0;
        for (std::size_t i = 0; i < kLen; i += kBlk) {
            const std::size_t n = std::min(kBlk, kLen - i);
            simd::processCascade(p, *c, x.data() + i, n);
            for (std::size_t j = i; j < i + n; ++j) {
                subOut += std::fpclassify(x[j]) == FP_SUBNORMAL;
                lowOut += belowFloor(x[j], kFloatStateFloor);
                nonZeroOut += i >= kBurst && x[j] != 0.0f;
            }
            for (std::size_t s = 0; s < kSections; ++s) {
                for (double v : {c->ic1[s], c->ic2[s]}) {
                    subState += std::fpclassify(v) == FP_SUBNORMAL;
                    lowState += belowFloor(v, kDoubleStateFloor);
                }
            }
        }
        INFO("path " << simd::name(p) << ": subnormal outputs " << subOut << ", outputs below the float floor " << lowOut
                     << ", subnormal states " << subState << ", states below the double floor " << lowState);
        CHECK(subOut == 0);
        CHECK(lowOut == 0);
        CHECK(subState == 0);
        CHECK(lowState == 0);
        CHECK(nonZeroOut > 0); // the decay was observed, not skipped
    }
}

TEST_CASE("Kernels: SVF bank state flush holds with FTZ/DAZ off (bare kernel, every path)", "[simd][denormals]") {
    // D-051 / D-189: processSvfBank holds no guard either. 16 band-passes (0.005 to 0.05 cycles per
    // sample, Q 2 to 10), a 0.1 s burst, then 3 s of decay: after every block no float state may be
    // subnormal or below the flush floor, and no partial sum may be subnormal.
    ScopedFlushBitsCleared flushOff;
    constexpr std::size_t kCount = 16, kBurst = 4800, kLen = kBurst + 144000, kBlk = 256;
    simd::SvfBank proto;
    proto.padded = simd::padToGroup(kCount);
    for (std::size_t i = 0; i < kCount; ++i) {
        const double f = 0.005 * std::pow(10.0, static_cast<double>(i) / (kCount - 1)); // 0.005 to 0.05
        const double q = 2.0 + 8.0 * static_cast<double>(i % 5) / 4.0;                    // 2 to 10
        const double g = std::tan(std::numbers::pi * f), k = 1.0 / q;
        const double a1 = 1.0 / (1.0 + g * (g + k));
        proto.a1[i] = static_cast<float>(a1);
        proto.a2[i] = static_cast<float>(g * a1);
        proto.a3[i] = static_cast<float>(g * g * a1);
        proto.gain[i] = static_cast<float>(k);
    }
    const auto x = burstThenSilence(kLen, kBurst, 43u);
    for (auto p : simd::kAllPaths) {
        if (!simd::isAvailable(p)) continue;
        auto b = std::make_unique<simd::SvfBank>(proto);
        std::vector<float> acc(kBlk * simd::kGroup);
        std::size_t subAcc = 0, subOut = 0, subState = 0, lowState = 0, nonZeroOut = 0;
        for (std::size_t i = 0; i < kLen; i += kBlk) {
            const std::size_t n = std::min(kBlk, kLen - i);
            simd::processSvfBank(p, *b, x.data() + i, n, acc.data());
            for (std::size_t j = 0; j < n * simd::kGroup; ++j) subAcc += std::fpclassify(acc[j]) == FP_SUBNORMAL;
            for (std::size_t j = 0; j < n; ++j) {
                const float y = simd::reduceGroup(&acc[j * simd::kGroup]);
                subOut += std::fpclassify(y) == FP_SUBNORMAL;
                nonZeroOut += i >= kBurst && y != 0.0f;
            }
            for (std::size_t r = 0; r < kCount; ++r) {
                for (float v : {b->ic1[r], b->ic2[r]}) {
                    subState += std::fpclassify(v) == FP_SUBNORMAL;
                    lowState += belowFloor(v, kFloatStateFloor);
                }
            }
        }
        INFO("path " << simd::name(p) << ": subnormal partial sums " << subAcc << ", subnormal outputs " << subOut
                     << ", subnormal states " << subState << ", states below the float floor " << lowState);
        CHECK(subAcc == 0);
        CHECK(subOut == 0);
        CHECK(subState == 0);
        CHECK(lowState == 0);
        CHECK(nonZeroOut > 0);
    }
}
