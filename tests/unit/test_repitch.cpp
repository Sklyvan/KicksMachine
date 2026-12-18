// P3-DSP-021: render and repitch. Windowed-sinc polyphase varispeed (BRIEF 6.1: 32 taps live, 64 to
// 128 reference, Kaiser beta about 8.5, 256 to 512 phases with linear interpolation between phases,
// cutoff scaled by the ratio when pitching up). Acceptance: a 1 kHz sine repitched up one octave
// has aliased energy below -80 dBFS (reference) and -60 dBFS (live); pitch error under 1 cent
// across 24 semitones. Aliased energy uses the coherent-sampling measure of D-012.
#include "dsp/Repitch.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <random>
#include <vector>

using namespace km::dsp;

namespace {
constexpr double kSr = 48000.0;

/// Base-rate source: a sine at `hz` (computed in double, so the source itself is exact).
struct SineSource {
    double hz;
    std::int64_t n = 0;
    void operator()(float* dst, std::size_t count) {
        for (std::size_t i = 0; i < count; ++i, ++n)
            dst[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(n) / kSr));
    }
};

std::vector<float> repitch(const SincKernel& k, double ratio, double hz, std::size_t n, int seed = 0) {
    Repitcher r;
    r.setKernel(&k);
    r.start(ratio);
    SineSource src{hz};
    std::vector<float> out(n);
    if (seed == 0) {
        r.process(src, out.data(), n);
    } else {
        std::mt19937 rng(static_cast<unsigned>(seed));
        for (std::size_t p = 0; p < n;) {
            const std::size_t c = std::min<std::size_t>(n - p, 1 + rng() % 300);
            r.process(src, out.data() + p, c);
            p += c;
        }
    }
    return out;
}

/// Aliased energy of a repitched sine whose output lands exactly on odd bin `bin` (n = 16384).
double aliasDb(const SincKernel& k, double ratio, std::size_t bin) {
    constexpr std::size_t kN = 16384;
    const double outHz = static_cast<double>(bin) * kSr / static_cast<double>(kN);
    const auto y = repitch(k, ratio, outHz / ratio, 4096 + kN);
    return km::test::aliasedEnergyDbfs(y.data() + 4096, kN, bin, kSr, 24000.0);
}

/// Frequency from upward zero crossings (linear interpolation), over the whole signal after `skip`.
double zeroCrossingHz(const std::vector<float>& y, std::size_t skip) {
    double first = -1.0, last = -1.0;
    int count = 0;
    for (std::size_t i = skip + 1; i < y.size(); ++i) {
        if (y[i - 1] < 0.0f && y[i] >= 0.0f) {
            const double t = static_cast<double>(i - 1) + y[i - 1] / (y[i - 1] - y[i]);
            if (first < 0.0) first = t;
            last = t;
            ++count;
        }
    }
    return static_cast<double>(count - 1) * kSr / (last - first);
}
} // namespace

TEST_CASE("kernels follow the brief: taps, phases and Kaiser beta", "[repitch]") {
    const auto& live = SincKernel::live();
    const auto& ref = SincKernel::reference();
    CHECK(live.taps() == 32);
    CHECK(ref.taps() >= 64);
    CHECK(ref.taps() <= 128);
    CHECK(live.phases() >= 256);
    CHECK(ref.phases() >= 256);
    CHECK(live.phases() <= 512);
    CHECK(ref.phases() <= 512);
    CHECK(std::abs(live.beta() - 8.5) < 0.5);
    CHECK(std::abs(ref.beta() - 8.5) < 0.5);
    CHECK(live(0.0) > 0.0f);
    CHECK(live(static_cast<double>(live.taps()) / 2.0 + 0.01) == 0.0f); // finite support
}

TEST_CASE("a 1 kHz sine repitched up one octave stays below the aliasing gates", "[repitch]") {
    // Output on odd bin 683 of 16384 (2000.7 Hz): the input is the 1000.4 Hz sine.
    const double live = aliasDb(SincKernel::live(), 2.0, 683);
    const double ref = aliasDb(SincKernel::reference(), 2.0, 683);
    INFO("live " << live << " dBFS, reference " << ref << " dBFS");
    CHECK(live < -60.0);
    CHECK(ref < -80.0);
}

TEST_CASE("fractional ratios and pitching down stay below the aliasing gates", "[repitch]") {
    for (int semis : {-24, -13, -7, -1, 1, 5, 7, 13, 19, 24}) {
        const double ratio = std::exp2(semis / 12.0);
        for (std::size_t bin : {341u, 1365u, 4095u}) { // about 1, 4 and 12 kHz at the output
            const double outHz = static_cast<double>(bin) * kSr / 16384.0;
            if (outHz / ratio > 0.40 * kSr) continue; // source must be a valid base-rate signal
            INFO(semis << " semitones, output bin " << bin);
            const double live = aliasDb(SincKernel::live(), ratio, bin);
            const double ref = aliasDb(SincKernel::reference(), ratio, bin);
            INFO("live " << live << " dBFS, reference " << ref << " dBFS");
            CHECK(live < -60.0);
            CHECK(ref < -80.0);
        }
    }
}

TEST_CASE("content pitched above Nyquist is removed, not folded back", "[repitch]") {
    // The cutoff scales with the ratio when pitching up, so a 15 kHz tone pitched up an octave
    // (30 kHz) or a 13 kHz tone up 13 semitones (27.5 kHz) must vanish.
    struct Case {
        double ratio, hz;
    };
    for (const Case c : {Case{2.0, 15000.0}, Case{std::exp2(13.0 / 12.0), 13000.0}, Case{4.0, 7000.0}}) {
        INFO("ratio " << c.ratio << ", source " << c.hz << " Hz");
        const auto live = repitch(SincKernel::live(), c.ratio, c.hz, 4096 + 16384);
        const auto ref = repitch(SincKernel::reference(), c.ratio, c.hz, 4096 + 16384);
        const double l = km::test::levelDbfs(live.data() + 4096, 16384);
        const double r = km::test::levelDbfs(ref.data() + 4096, 16384);
        INFO("live " << l << " dBFS, reference " << r << " dBFS");
        CHECK(l < -60.0);
        CHECK(r < -80.0);
    }
}

TEST_CASE("pitch error stays under 1 cent across 24 semitones", "[repitch]") {
    const double base = 110.0;
    for (int semis = -12; semis <= 12; ++semis) {
        const double ratio = std::exp2(semis / 12.0);
        for (const SincKernel* k : {&SincKernel::live(), &SincKernel::reference()}) {
            const auto y = repitch(*k, ratio, base, 96000);
            const double hz = zeroCrossingHz(y, 512);
            const double cents = 1200.0 * std::log2(hz / (base * ratio));
            INFO(semis << " semitones: " << hz << " Hz, error " << cents << " cents");
            CHECK(std::abs(cents) < 1.0);
        }
    }
}

TEST_CASE("repitch output does not depend on the block size", "[repitch]") {
    for (double ratio : {0.5, 1.0, std::exp2(5.0 / 12.0), 4.0}) {
        const auto whole = repitch(SincKernel::live(), ratio, 440.0, 20000);
        CHECK(repitch(SincKernel::live(), ratio, 440.0, 20000, 7) == whole);
        CHECK(repitch(SincKernel::reference(), ratio, 440.0, 20000, 11) ==
              repitch(SincKernel::reference(), ratio, 440.0, 20000));
    }
}

TEST_CASE("the streamed repitch equals the defining windowed-sinc sum", "[repitch]") {
    // y[i] = sum_j K((j - i r) / s) x[j] / s with s = max(1, r), x[j] = 0 for j < 0, evaluated
    // directly in double for every tap. The streamed implementation may reorder the sum (gather for
    // r < 1, scatter for r > 1) but must compute the same filter.
    auto signal = [](std::int64_t j) {
        const auto t = static_cast<double>(j);
        return static_cast<float>(0.4 * std::sin(0.013 * t) + 0.3 * std::sin(0.71 * t + 1.0) + 0.2 * std::sin(2.9 * t + 2.0));
    };
    for (const SincKernel* k : {&SincKernel::live(), &SincKernel::reference()}) {
        for (double ratio : {0.25, 0.5, 0.7491, std::exp2(1.0 / 12.0), 1.9999, 2.0, 3.0, 4.0}) {
            Repitcher r;
            r.setKernel(k);
            r.start(ratio);
            std::int64_t pos = 0;
            auto src = [&](float* d, std::size_t m) {
                for (std::size_t i = 0; i < m; ++i) d[i] = signal(pos++);
            };
            std::vector<float> y(6000);
            r.process(src, y.data(), y.size());
            const double s = std::max(1.0, ratio), hw = 0.5 * k->taps() * s;
            double worst = 0.0;
            for (std::size_t i = 0; i < y.size(); i += 3) {
                const double x = static_cast<double>(i) * ratio;
                double acc = 0.0;
                for (auto j = std::max<std::int64_t>(0, static_cast<std::int64_t>(std::ceil(x - hw)));
                     j <= static_cast<std::int64_t>(std::floor(x + hw)); ++j)
                    acc += static_cast<double>((*k)((static_cast<double>(j) - x) / s)) * signal(j);
                worst = std::max(worst, std::abs(acc / s - static_cast<double>(y[i])));
            }
            INFO(k->taps() << " taps, ratio " << ratio << ": worst difference " << worst);
            CHECK(worst < 2e-5);
        }
    }
}

TEST_CASE("ratio 1 passes the base render through unchanged", "[repitch]") {
    Repitcher r;
    r.setKernel(&SincKernel::reference());
    r.start(1.0);
    SineSource src{440.0};
    std::vector<float> y(5000);
    r.process(src, y.data(), y.size());
    SineSource ref{440.0};
    std::vector<float> x(5000);
    ref(x.data(), x.size());
    CHECK(y == x);
}

TEST_CASE("the ratio is limited to two octaves either way", "[repitch]") {
    Repitcher r;
    r.setKernel(&SincKernel::live());
    r.start(100.0);
    CHECK(r.ratio() == kMaxRepitchRatio);
    r.start(0.001);
    CHECK(r.ratio() == kMinRepitchRatio);
    CHECK(kMaxRepitchRatio == 4.0);
    CHECK(kMinRepitchRatio == 0.25);
}

TEST_CASE("pitching up adds every base sample's taps in base-sample order, bit for bit", "[repitch]") {
    // The scatter may batch base samples (D-112), but every accumulator slot must receive its
    // contributions one by one in increasing base-sample order, each tap rounded as
    // w = b * v (on the branch grid) or (b + g * d) * v: the result is then the same bits whatever
    // the mix of process() and prefetch() calls.
    auto signal = [](std::int64_t j) {
        const auto t = static_cast<double>(j);
        return static_cast<float>(0.5 * std::sin(0.021 * t) + 0.25 * std::sin(1.3 * t + 0.5));
    };
    constexpr std::size_t kOut = 5000;
    for (const SincKernel* k : {&SincKernel::live(), &SincKernel::reference()}) {
        for (double ratio : {std::exp2(1.0 / 12.0), 1.5, 1.9999, 2.0, std::exp2(19.0 / 12.0), 4.0}) {
            const int taps = k->taps();
            const auto half = static_cast<std::int64_t>(taps / 2);
            const double inv = 1.0 / ratio;
            std::vector<float> ref(kOut + static_cast<std::size_t>(taps) + 1, 0.0f);
            const auto jEnd = static_cast<std::int64_t>(static_cast<double>(kOut + static_cast<std::size_t>(half) + 2) * ratio);
            for (std::int64_t j = 0; j < jEnd; ++j) {
                const float v = signal(j) * static_cast<float>(inv);
                const double u = static_cast<double>(j) * inv;
                const double fl = static_cast<double>(static_cast<std::int64_t>(u));
                const double fp = (u - fl) * static_cast<double>(k->phases());
                const int p = static_cast<int>(fp);
                const auto g = static_cast<float>(fp - static_cast<double>(p));
                const std::int64_t first = static_cast<std::int64_t>(fl) - half + 1;
                const float* b = k->branch(p);
                const float* d = g == 0.0f ? nullptr : k->delta(p);
                for (int m = 0; m < taps; ++m) {
                    const std::int64_t c = first + m;
                    if (c < 0 || c >= static_cast<std::int64_t>(ref.size())) continue;
                    const float w = d == nullptr ? b[m] * v : (b[m] + g * d[m]) * v;
                    ref[static_cast<std::size_t>(c)] += w;
                }
            }
            for (int seed : {0, 3, 17}) {
                Repitcher r;
                r.setKernel(k);
                r.start(ratio);
                std::int64_t pos = 0;
                auto src = [&](float* dst, std::size_t m) {
                    for (std::size_t i = 0; i < m; ++i) dst[i] = signal(pos++);
                };
                std::vector<float> y(kOut);
                std::mt19937 rng(static_cast<unsigned>(seed));
                for (std::size_t q = 0; q < kOut;) {
                    const std::size_t c = seed == 0 ? std::min<std::size_t>(kOut - q, 32)
                                                    : std::min<std::size_t>(kOut - q, 1 + rng() % 70);
                    r.process(src, y.data() + q, c);
                    q += c;
                    if (seed != 0) r.prefetch(src, static_cast<std::int64_t>(rng() % 200));
                }
                std::size_t mismatches = 0, firstBad = kOut;
                for (std::size_t i = 0; i < kOut; ++i) {
                    if (std::bit_cast<std::uint32_t>(y[i]) != std::bit_cast<std::uint32_t>(ref[i])) {
                        if (mismatches++ == 0) firstBad = i;
                    }
                }
                INFO(taps << " taps, ratio " << ratio << ", seed " << seed << ": first mismatch at " << firstBad);
                CHECK(mismatches == 0);
            }
        }
    }
}

TEST_CASE("a non-finite base sample does not survive a restart", "[repitch]") {
    // The aligned scatter (D-112) also writes the padding lanes around a base sample's taps, up to
    // batch width - 1 slots before the first tap and after the last. They add 0 * v, which is NaN
    // when v is infinite. start() must clear every slot the previous run can have touched, so a
    // restarted repitcher plays exactly what a fresh one plays (BRIEF 6.3 determinism).
    auto signal = [](std::int64_t j) {
        const auto t = static_cast<double>(j);
        return static_cast<float>(0.5 * std::sin(0.021 * t) + 0.25 * std::sin(1.3 * t + 0.5));
    };
    constexpr std::size_t kOut = 1500;
    const float inf = std::numeric_limits<float>::infinity();
    for (const SincKernel* k : {&SincKernel::live(), &SincKernel::reference()}) {
        for (double ratio : {1.5, 2.0, 2.9, 4.0}) {
            std::vector<float> fresh(kOut);
            {
                Repitcher r;
                r.setKernel(k);
                r.start(ratio);
                std::int64_t pos = 0;
                auto src = [&](float* dst, std::size_t m) {
                    for (std::size_t i = 0; i < m; ++i) dst[i] = signal(pos++);
                };
                r.process(src, fresh.data(), kOut);
            }
            REQUIRE(std::all_of(fresh.begin(), fresh.end(), [](float x) { return std::isfinite(x); }));
            const auto half = static_cast<double>(k->taps() / 2);
            // The first run turns infinite from base sample J on, so the last base samples it
            // scattered are infinite. It stops at several points around J's taps, with and without
            // work ahead (prefetch), and restarts on a finite source.
            for (std::int64_t J : {301, 302, 303, 304, 517}) {
                const double u = static_cast<double>(J) / ratio;
                for (double stopAt : {u - 0.5 * half, u + 5.0, u + 40.0}) {
                    for (bool ahead : {false, true}) {
                        Repitcher r;
                        r.setKernel(k);
                        r.start(ratio);
                        std::int64_t pos = 0;
                        auto bad = [&](float* dst, std::size_t m) {
                            for (std::size_t i = 0; i < m; ++i, ++pos) dst[i] = pos >= J ? inf : signal(pos);
                        };
                        std::vector<float> y(static_cast<std::size_t>(stopAt));
                        r.process(bad, y.data(), y.size());
                        if (ahead) r.prefetch(bad, 300);
                        r.start(ratio);
                        pos = 0;
                        auto good = [&](float* dst, std::size_t m) {
                            for (std::size_t i = 0; i < m; ++i) dst[i] = signal(pos++);
                        };
                        std::vector<float> z(kOut);
                        r.process(good, z.data(), kOut);
                        std::size_t mismatches = 0, nonFinite = 0, firstBad = kOut;
                        for (std::size_t i = 0; i < kOut; ++i) {
                            if (!std::isfinite(z[i])) ++nonFinite;
                            if (std::bit_cast<std::uint32_t>(z[i]) != std::bit_cast<std::uint32_t>(fresh[i])) {
                                if (mismatches++ == 0) firstBad = i;
                            }
                        }
                        INFO(k->taps() << " taps, ratio " << ratio << ", infinite from base sample " << J
                                       << ", restart after " << y.size() << " outputs" << (ahead ? " and a prefetch" : "")
                                       << ": first mismatch at " << firstBad);
                        CHECK(nonFinite == 0);
                        CHECK(mismatches == 0);
                    }
                }
            }
        }
    }
}
