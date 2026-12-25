// atRest() and skip() of the blocks a sleeping layer chain is made of (docs/contracts/note-on-cost.md):
// at rest, skip(n) is what process() of n zeros does.
#include "dsp/BusBandLimit.h"
#include "dsp/Denormals.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Oversampler.h"
#include "dsp/StaticEq.h"
#include "dsp/Waveshapers.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

using namespace km::dsp;

namespace {

std::vector<float> noise(std::size_t n, float amp) {
    std::vector<float> x(n);
    std::uint32_t s = 7;
    for (float& v : x) {
        s = s * 1664525u + 1013904223u;
        v = amp * (static_cast<float>(s >> 8) / 8388608.0f - 1.0f);
    }
    return x;
}

bool sameBits(const std::vector<float>& a, const std::vector<float>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](float x, float y) { return std::bit_cast<std::uint32_t>(x) == std::bit_cast<std::uint32_t>(y); });
}

/// Rings `block` out, then compares skip(gap) with gap zeros, for a burst that decays into the flush again.
template <typename Block, typename Prepare, typename Process, typename Skip>
void check(Prepare&& prepare, Process&& process, Skip&& skip) {
    const ScopedNoDenormals ftz;
    for (const std::size_t gap : {1u, 5u, 31u, 32u, 33u, 255u, 256u, 1000u}) {
        INFO("gap " << gap);
        const auto run = std::make_unique<Block>(), slept = std::make_unique<Block>();
        for (Block* b : {run.get(), slept.get()}) {
            prepare(*b);
            CHECK(b->atRest());
            auto x = noise(300, 0.5f);
            process(*b, x);
            CHECK_FALSE(b->atRest());
            std::size_t waited = 0;
            for (; !b->atRest() && waited < 400000; ++waited) {
                std::vector<float> zero(1, 0.0f);
                process(*b, zero);
            }
            REQUIRE(b->atRest());
        }
        std::vector<float> zeros(gap, 0.0f);
        process(*run, zeros);
        CHECK(std::all_of(zeros.begin(), zeros.end(), [](float v) { return v == 0.0f; }));
        CHECK(run->atRest());
        skip(*slept, gap);
        for (const float amp : {0.5f, 1e-12f}) {
            auto a = noise(40, amp);
            a.resize(6000, 0.0f);
            auto b = a;
            process(*run, a);
            process(*slept, b);
            CHECK(sameBits(a, b));
        }
    }
}

/// A shape that does not pass through the origin, as one with a bias would be. The engine has none yet.
struct OffCentre : shape::Tanh {
    static constexpr double kOffset = 0.25;
    static double f(double x) noexcept { return shape::Tanh::f(x) + kOffset; }
    static double F(double x) noexcept { return shape::Tanh::F(x) + kOffset * x; }
    static double F2(double x) noexcept { return shape::Tanh::F2(x) + 0.5 * kOffset * x * x; }
    static double peak(double a) noexcept { return shape::Tanh::peak(a) + kOffset; }
};

} // namespace

TEST_CASE("StaticEq at rest", "[note-on-cost][blocks]") {
    check<StaticEq>(
        [](StaticEq& e) {
            e.prepare(48000.0, 512);
            e.setBand(0, {true, RbjType::Peak, 120.0f, 6.0f, 4.0f});
            e.setBand(2, {true, RbjType::HighShelf, 5000.0f, -4.0f, 0.7f});
        },
        [](StaticEq& e, std::vector<float>& x) { e.process(x.data(), x.size()); }, [](StaticEq&, std::size_t) {});
}

TEST_CASE("BusBandLimit at rest", "[note-on-cost][blocks]") {
    check<BusBandLimit>([](BusBandLimit& b) { b.prepare(48000.0, 512); },
                        [](BusBandLimit& b, std::vector<float>& x) { b.process(x.data(), x.size()); },
                        [](BusBandLimit& b, std::size_t n) { b.skip(n); });
}

TEST_CASE("Oversampler at rest", "[note-on-cost][blocks]") {
    const auto process = [](Oversampler& o, std::vector<float>& x) {
        for (std::size_t pos = 0; pos < x.size(); pos += 32) {
            const std::size_t n = std::min<std::size_t>(32, x.size() - pos);
            o.process(x.data() + pos, n, [](std::span<float>) {});
        }
    };
    for (const int factor : {2, 4, 8, 16}) {
        INFO("factor " << factor);
        check<Oversampler>([&](Oversampler& o) { o.prepare(48000.0, 32, factor, OversamplingFilter::LiveIir); }, process,
                           [](Oversampler& o, std::size_t n) { o.skip(n); });
    }
    const auto fir = std::make_unique<Oversampler>();
    fir->prepare(48000.0, 32, 8, OversamplingFilter::ReferenceFir);
    CHECK_FALSE(fir->atRest()); // offline only: it never claims rest
}

TEST_CASE("ShaperStage at rest", "[note-on-cost][blocks]") {
    const auto process = [](auto& s, std::vector<float>& x) { s.process(x.data(), x.size()); };
    const auto none = [](auto&, std::size_t) {};
    const auto prepare = [](auto& s) {
        s.prepare(384000.0, 256);
        s.setOrder(AdaaOrder::First);
        s.setDrive(4.0f);
        s.reset();
    };
    check<ShaperStage<shape::Tanh>>(prepare, process, none);
    check<ShaperStage<shape::HardClip>>(prepare, process, none);

    // An asymmetric shaper has a DC blocker at 7 Hz without a flush: its state outlasts any kick, so the stage
    // never claims rest after a sound, and its chain runs on.
    ShaperStage<shape::Diode> diode;
    prepare(diode);
    CHECK(diode.atRest());
    auto x = noise(300, 0.5f);
    process(diode, x);
    std::vector<float> second(384000, 0.0f);
    process(diode, second);
    CHECK_FALSE(diode.atRest());

    // Silence in is not silence out: never at rest.
    ShaperStage<OffCentre> offCentre;
    prepare(offCentre);
    CHECK_FALSE(offCentre.atRest());
    std::vector<float> zeros(64, 0.0f);
    process(offCentre, zeros);
    CHECK(zeros.back() != 0.0f);

    ShaperStage<shape::Tanh> s;
    prepare(s);
    CHECK(s.atRest());
    s.setDriveGlide(100, 0.1);
    s.glideDrive(8.0f);
    CHECK_FALSE(s.atRest()); // the drive moves on in silence
    prepare(s);
    s.setOrder(AdaaOrder::Second);
    CHECK_FALSE(s.atRest());
}
