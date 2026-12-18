// D-152: floating-point determinism across compilers and targets (BRIEF 6.3).
//
// The build sets -ffp-contract=off for GCC and clang (cmake/CompilerOptions.cmake), so a * b + c is
// never fused into one FMA, and x86-64 (SSE2), arm64 (NEON, FMA in hardware) and MSVC compute the
// same bits. The pinned hashes below are the x86-64 values (portable clang and MSVC give the same);
// the macOS arm64 CI job runs this file too, so any divergence shows here.
//
// Only platform-independent values are pinned: the fast functions (integer and IEEE arithmetic
// only, D-148) and NonlinearStage chains of HardClip and Cubic, whose f, F and F2 are polynomials.
// Shapers that call the C library (Tanh, SineFold, Overdrive: tanh, log1p, exp, sin, cos, expm1)
// are left out, because those functions are not correctly rounded and differ between the Windows,
// Linux and macOS libraries; the input signal below is built without them for the same reason.
// Hash: FNV-1a 64 over the little-endian bytes of each float, as in the PR #15 review probe.

#include "dsp/FastMath.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Shapers.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace km::dsp;

namespace {

std::string fnv1a(const std::vector<float>& v) {
    std::uint64_t h = 1469598103934665603ull;
    for (const float f : v) {
        const auto b = std::bit_cast<std::uint32_t>(f);
        for (int i = 0; i < 4; ++i) {
            h ^= (b >> (8 * i)) & 0xFFu;
            h *= 1099511628211ull;
        }
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
    return text;
}

// Chirp 40 Hz to 18 kHz at 48 kHz (parabolic sine, no libm) plus LCG noise, then three segments
// for the ADAA branches: a constant run (identical inputs), tiny values and nearly equal values.
std::vector<float> stageInput() {
    constexpr std::size_t n = 6000;
    std::vector<float> x(n);
    std::uint32_t s = 777u;
    double phase = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double f = 40.0 + 18000.0 * static_cast<double>(i) / static_cast<double>(n);
        phase += f / 48000.0;
        phase -= static_cast<double>(static_cast<long long>(phase)); // [0, 1)
        const double u = 2.0 * phase - 1.0;                          // [-1, 1)
        const double sine = 4.0 * u * (1.0 - (u < 0.0 ? -u : u));    // parabolic, [-1, 1]
        s = s * 1664525u + 1013904223u;
        const double noise = static_cast<double>((s >> 8) & 0xFFFFu) / 65536.0 - 0.5;
        x[i] = static_cast<float>(0.9 * sine + 0.1 * noise);
    }
    for (std::size_t i = 3000; i < 3100; ++i) x[i] = x[3000];
    for (std::size_t i = 3200; i < 3300; ++i) x[i] = 1e-30f * static_cast<float>(i % 7);
    for (std::size_t i = 3400; i < 3500; ++i) x[i] = 0.5f + 1e-7f * static_cast<float>(i % 3);
    return x;
}

// Runs the chain over the input in blocks of 64 and of 37; both must give the same bits.
template <class Group>
std::string stageHash(Group& g) {
    std::string first;
    for (const std::size_t block : {std::size_t{64}, std::size_t{37}}) {
        g.reset();
        auto x = stageInput();
        for (std::size_t i = 0; i < x.size(); i += block) g.process(x.data() + i, std::min(block, x.size() - i));
        const std::string h = fnv1a(x);
        if (first.empty()) first = h;
        else CHECK(h == first);
    }
    return first;
}

template <class Fn>
std::string qualityHash(RenderQuality q) {
    NonlinearStage<ShaperStage<Fn>, ShaperStage<Fn>> g;
    g.template stage<0>().setDrive(4.0f);
    g.template stage<1>().setDrive(0.9f);
    g.template stage<1>().setOutputGain(0.8f);
    g.prepare(48000.0, 64, q);
    return stageHash(g);
}

// Reference FIR at 8x with ADAA2 on both stages.
template <class Fn>
std::string referenceAdaa2Hash() {
    NonlinearStage<ShaperStage<Fn>, ShaperStage<Fn>> g;
    g.template stage<0>().setDrive(2.5f);
    g.template stage<1>().setDrive(0.9f);
    g.setAdaaOrder(AdaaOrder::Second);
    g.prepare(48000.0, 64, 8, OversamplingFilter::ReferenceFir);
    return stageHash(g);
}

} // namespace

TEST_CASE("fp determinism: a * b + c is not contracted into one FMA", "[fp][d152]") {
    // float: a * a = 1 + 2^-12 + 2^-26 rounds to 1 + 2^-12, so the separate form gives 0 and a
    // fused multiply-add gives 2^-26. volatile keeps the compiler from folding the constants.
    volatile float va = 1.0f + 0x1p-13f;
    volatile float vc = -(1.0f + 0x1p-12f);
    const float a = va, c = vc;
    const float separate = a * a + c;
    CHECK(separate == 0.0f);
    CHECK(std::fma(a, a, c) == 0x1p-26f); // the fused value differs, so the check above can fail

    // double: a * a = 1 + 2^-26 + 2^-54 rounds to 1 + 2^-26; fused gives 2^-54.
    volatile double vda = 1.0 + 0x1p-27;
    volatile double vdc = -(1.0 + 0x1p-26);
    const double da = vda, dc = vdc;
    const double dseparate = da * da + dc;
    CHECK(dseparate == 0.0);
    CHECK(std::fma(da, da, dc) == 0x1p-54);
}

#if !KM_TEST_EXPECT_REFERENCE_MATH
TEST_CASE("fp determinism: fast exp2, log2 and tanh hashes are pinned", "[fp][d152][fastmath]") {
    // exp2 and log2 inputs and hashes: PR #3 review round 7 and PR #15 review (D-148).
    std::vector<float> xs;
    for (int i = -130 * 4096; i <= 130 * 4096; ++i) xs.push_back(static_cast<float>(i) / 4096.0f);
    std::uint32_t s = 12345u;
    for (int i = 0; i < 3000000; ++i) {
        s = s * 1664525u + 1013904223u;
        xs.push_back(static_cast<float>(static_cast<std::int32_t>(s >> 8)) * (1.0f / 65536.0f) - 128.0f);
    }
    std::vector<float> scalar(xs.size()), block(xs.size());
    for (std::size_t i = 0; i < xs.size(); ++i) scalar[i] = fastmath::exp2(xs[i]);
    fastmath::exp2(xs.data(), block.data(), xs.size());
    CHECK(fnv1a(scalar) == "c9b9722eb0401421");
    CHECK(fnv1a(block) == "c9b9722eb0401421");

    std::vector<float> ls;
    for (std::uint32_t bits = 1; bits < 0x7F800000u; bits += 613u) ls.push_back(std::bit_cast<float>(bits));
    for (const std::uint32_t bits : {0u, 0x80000000u, 0x7F800000u, 0xFF800000u, 0x7FC00000u, 0xFFC00000u,
                                     0x7F800001u, 0x807FFFFFu, 0x007FFFFFu, 0x00800000u})
        ls.push_back(std::bit_cast<float>(bits));
    scalar.assign(ls.size(), 0.0f);
    block.assign(ls.size(), 0.0f);
    for (std::size_t i = 0; i < ls.size(); ++i) scalar[i] = fastmath::log2(ls[i]);
    fastmath::log2(ls.data(), block.data(), ls.size());
    CHECK(fnv1a(scalar) == "6ceae79f1c0a0294");
    CHECK(fnv1a(block) == "6ceae79f1c0a0294");

    std::vector<float> th;
    for (int i = -12 * 4096; i <= 12 * 4096; ++i) th.push_back(fastmath::tanh(static_cast<float>(i) / 4096.0f));
    CHECK(fnv1a(th) == "a7d41b9d91d0726f");
}
#endif

TEST_CASE("fp determinism: NonlinearStage HardClip and Cubic output hashes are pinned", "[fp][d152]") {
    CHECK(qualityHash<shape::HardClip>(RenderQuality::Eco) == "cd718da28911b0be");
    CHECK(qualityHash<shape::HardClip>(RenderQuality::Live) == "9bb5b53e7d9cf4b9");
    CHECK(qualityHash<shape::HardClip>(RenderQuality::LiveHq) == "1f4804cdff112e75");
    CHECK(qualityHash<shape::HardClip>(RenderQuality::Reference) == "a9f83a1841b7efb1");
    CHECK(referenceAdaa2Hash<shape::HardClip>() == "fec9dcfc8b139531");
    CHECK(qualityHash<shape::Cubic>(RenderQuality::Eco) == "e8b47134731999e7");
    CHECK(qualityHash<shape::Cubic>(RenderQuality::Live) == "e126d388daf54536");
    CHECK(qualityHash<shape::Cubic>(RenderQuality::LiveHq) == "2e910915a222b244");
    CHECK(qualityHash<shape::Cubic>(RenderQuality::Reference) == "285a176e1400c036");
    CHECK(referenceAdaa2Hash<shape::Cubic>() == "dde070249385f9dc");
}
