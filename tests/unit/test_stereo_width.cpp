// Stereo width, the DSP stage alone (docs/contracts/stereo-width.md, rows 2 to 8, 11, 15 to 17; part of P3-DSP-019).
// What is wanted is written here as formulas and as the two reference groups, not taken from the stage.

#include "AllocCounter.h"
#include "ResponseUtils.h"
#include "TestUtils.h"

#include "dsp/StereoWidth.h"
#include "dsp/StereoWidthKernels.h"
#include "dsp/TruePeak.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <numbers>
#include <random>
#include <vector>

using namespace km::test;
using km::dsp::StereoWidth;
using Settings = StereoWidth::Settings;

namespace {

constexpr int kLook = 39; // the verification stage's delay at every rate
constexpr std::array<double, 6> kRates{44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};
const float kCeiling = std::pow(10.0f, -0.1f / 20.0f);

struct Change {
    std::size_t at;
    Settings to;
    std::size_t delay = 36, fade = 144;
};

struct Stereo {
    std::vector<float> left, right, mid;
    double factor = 1.0;
    std::vector<int> rest; ///< after each call: 1 silent, 2 off as well

    [[nodiscard]] std::vector<float> side() const {
        std::vector<float> s(left.size());
        for (std::size_t i = 0; i < s.size(); ++i) s[i] = 0.5f * (left[i] - right[i]);
        return s;
    }
};

/// x through the stage as the engine runs it: early = x, mid = x kLook samples later.
Stereo run(const std::vector<float>& x, double sr, const Settings& s, const std::vector<std::size_t>& cut = {256},
           const std::vector<Change>& changes = {}, km::dsp::simd::Path path = km::dsp::simd::Path::Avx2) {
    const auto stage = std::make_unique<StereoWidth>();
    stage->prepare(sr, kLook, kCeiling, path);
    stage->begin(s);
    Stereo o;
    const std::size_t n = x.size();
    o.mid.assign(n, 0.0f);
    std::copy(x.begin(), x.end() - kLook, o.mid.begin() + kLook);
    o.left = o.mid;
    o.right.assign(n, 7.0f);
    std::size_t next = 0;
    for (std::size_t pos = 0, k = 0; pos < n;) {
        while (next < changes.size() && changes[next].at == pos) {
            stage->schedule(changes[next].to, changes[next].delay, changes[next].fade);
            ++next;
        }
        std::size_t len = std::min(n - pos, cut[k++ % cut.size()]);
        if (next < changes.size()) len = std::min(len, changes[next].at - pos);
        stage->process(x.data() + pos, o.left.data() + pos, o.left.data() + pos, o.right.data() + pos, len); // in place, as in the engine
        o.rest.push_back((stage->isSilent() ? 1 : 0) + (stage->isOff() ? 1 : 0));
        pos += len;
    }
    o.factor = static_cast<double>(stage->minSideFactor());
    return o;
}

/// Magnitude of the side for a unit mid at f, measured far below the ceiling.
struct SideResponse {
    std::vector<float> h;
    double sr;
    SideResponse(double rate, const Settings& s) : sr(rate) {
        std::vector<float> x(static_cast<std::size_t>(rate), 0.0f); // the lowest edge rings for long
        x[0] = 0.01f;
        h = run(x, rate, s).side();
        for (float& v : h) v *= 100.0f;
    }
    [[nodiscard]] double db(double f) const { return toDb(dtftMag(h, f, sr)); }
};

/// First-order high-pass, bilinear, corner exact: what the contract calls the shape.
double shapeDb(double f, double fc, double sr) {
    const double t = std::tan(std::numbers::pi * f / sr), c = std::tan(std::numbers::pi * fc / sr);
    return 20.0 * std::log10(t / std::hypot(t, c));
}

double truePeak(const std::vector<float>& x, double sr) {
    km::dsp::TruePeakMeter m;
    m.prepare(sr, 4096);
    m.process(x.data(), x.size());
    return m.peakDb();
}

/// Loud, clipped, with a hard attack: the mid touches the ceiling for much of its length. Limited as in the engine,
/// so the mid itself is never over it.
std::vector<float> clippedKick(double sr, double seconds, float drive) {
    auto x = syntheticKickFixture(sr, seconds);
    for (float& v : x) v = std::tanh(drive * v);
    const auto limiter = std::make_unique<km::dsp::TruePeakLimiter>();
    limiter->setCeilingDb(-0.1);
    limiter->prepare(sr, 512);
    limiter->process(x.data(), x.size());
    return x;
}

float largestStep(const std::vector<float>& x, std::size_t from, std::size_t to) {
    float m = 0.0f;
    for (std::size_t i = std::max<std::size_t>(from, 1); i < to; ++i) m = std::max(m, std::abs(x[i] - x[i - 1]));
    return m;
}

} // namespace

TEST_CASE("width: no side at width 1 or less, left and right are the mid", "[p3-dsp-019][width]") {
    const auto x = noise(20000, 0.9f);
    for (const float w : {0.0f, 0.5f, 1.0f}) {
        const auto o = run(x, 48000.0, {w, 900.0f, 100.0f});
        CHECK(o.left == o.mid);
        CHECK(o.right == o.mid);
    }
}

TEST_CASE("width: left plus right is twice the mid", "[p3-dsp-019][width]") {
    for (const double sr : kRates)
        for (const float w : {1.2f, 1.5f, 2.0f}) {
            for (const auto& x : {noise(20000, 0.9f), clippedKick(sr, 0.3, 8.0f)}) {
                const auto o = run(x, sr, {w, 500.0f, 20.0f});
                double worst = 0.0, side = 0.0;
                for (std::size_t i = 0; i < x.size(); ++i) {
                    worst = std::max(worst, std::abs(0.5 * (static_cast<double>(o.left[i]) + o.right[i]) - o.mid[i]));
                    side = std::max(side, std::abs(0.5 * (static_cast<double>(o.left[i]) - o.right[i])));
                }
                INFO(sr << " Hz, width " << w << ": " << worst);
                CHECK(worst <= 1e-6);
                CHECK(side > 0.01); // there is a side to test
            }
        }
}

TEST_CASE("width: the side follows the first-order shape", "[p3-dsp-019][width]") {
    for (const double sr : kRates)
        for (const double fc : {500.0, 900.0, 4000.0, 9000.0, 16000.0})
            for (const float w : {1.2f, 1.5f, 2.0f}) {
                const SideResponse r(sr, {w, static_cast<float>(fc), 100.0f});
                const double gain = 20.0 * std::log10(2.0 * (static_cast<double>(w) - 1.0));
                for (double f = 250.0; f <= std::min(14000.0, 0.4 * sr); f *= 1.19) {
                    INFO(sr << " Hz, corner " << fc << ", width " << w << ", " << f << " Hz: " << r.db(f));
                    CHECK(std::abs(r.db(f) - (gain + shapeDb(f, fc, sr))) <= 0.5);
                }
            }
}

TEST_CASE("width: no side below the higher of the two edges", "[p3-dsp-019][width]") {
    // P3-DSP-019, both acceptance lines: 60 dB under the mid, here for any mono signal, as the response.
    for (const double sr : kRates)
        for (const double edge : {20.0, 50.0, 100.0, 200.0, 500.0}) {
            const SideResponse r(sr, {2.0f, 500.0f, static_cast<float>(edge)});
            for (double f = 5.0; f <= edge; f *= 1.05) {
                INFO(sr << " Hz, edge " << edge << ", " << f << " Hz: " << r.db(f));
                CHECK(r.db(f) <= -60.0);
            }
            CHECK(r.db(edge) <= -60.0);
            CHECK(r.db(1.6 * edge) >= 6.0 + shapeDb(1.6 * edge, 500.0, sr) - 1.0); // and full again soon after
        }
}

TEST_CASE("width: both reference groups are in reach", "[p3-dsp-019][width]") {
    // Side against mid per octave, measured outside; the settings come from a fit.
    constexpr std::array<double, 7> kOctaves{250, 500, 1000, 2000, 4000, 8000, 14000};
    struct Group {
        std::array<double, 7> db;
        Settings s;
    };
    for (const Group& g : {Group{{-30, -25, -18, -14, -9, -3, 0}, {1.48f, 8400.0f, 50.0f}},
                           Group{{-11, -8, -3, 0, 3, 3, 3}, {1.65f, 1400.0f, 50.0f}}}) {
        const SideResponse r(48000.0, g.s);
        for (std::size_t i = 0; i < kOctaves.size(); ++i) {
            double sum = 0.0;
            int n = 0;
            for (double f = kOctaves[i] / std::numbers::sqrt2; f < std::min(kOctaves[i] * std::numbers::sqrt2, 20000.0); f *= 1.03, ++n)
                sum += std::pow(10.0, r.db(f) / 10.0);
            const double got = 10.0 * std::log10(sum / n);
            INFO(kOctaves[i] << " Hz: " << got << " dB, wanted " << g.db[i]);
            CHECK(std::abs(got - g.db[i]) <= 2.0);
        }
    }
}

TEST_CASE("width: left and right stay under the ceiling", "[p3-dsp-019][width]") {
    double worst = -200.0, least = 1.0;
    for (const double sr : kRates)
        for (const float drive : {1.0f, 4.0f, 30.0f})
            for (const float w : {1.3f, 2.0f})
                for (const float fc : {500.0f, 4000.0f}) {
                    const auto o = run(clippedKick(sr, 0.3, drive), sr, {w, fc, 100.0f});
                    const double peak = std::max(truePeak(o.left, sr), truePeak(o.right, sr));
                    REQUIRE(truePeak(o.mid, sr) <= -0.1);
                    INFO(sr << " Hz, drive " << drive << ", width " << w << ", corner " << fc << ": " << peak << " dBTP");
                    CHECK(peak <= -0.1);
                    worst = std::max(worst, peak);
                    least = std::min(least, o.factor);
                }
    std::printf("width | worst true peak %.3f dBTP, smallest side factor %.3f\n", worst, least);
    CHECK(least < 0.5); // the reduction had work to do
}

TEST_CASE("width: a hostile mid is held as well", "[p3-dsp-019][width]") {
    // Nothing a kick does: noise at the ceiling and full-scale steps. The mid alone is already near or over it.
    double worst = -200.0;
    for (const double sr : {44100.0, 96000.0})
        for (const float amp : {0.3f, 0.6f}) {
            auto x = noise(40000, amp);
            for (std::size_t i = 0; i < x.size(); i += 997) x[i] = amp;
            const auto o = run(x, sr, {2.0f, 500.0f, 20.0f});
            const double mid = truePeak(o.mid, sr), peak = std::max(truePeak(o.left, sr), truePeak(o.right, sr));
            std::printf("width | hostile, %.0f Hz, amplitude %.1f: mid %.2f, left and right %.3f dBTP\n", sr, static_cast<double>(amp), mid, peak);
            CHECK(peak <= std::max(mid, -0.1) + 0.05);
            worst = std::max(worst, peak);
        }
    CHECK(worst > -3.0);
}

TEST_CASE("width: the side is turned down smoothly", "[p3-dsp-019][width]") {
    // A quiet high tone in the mid and one short full-scale burst. The side nobody turned down is that of the same
    // signal at a hundredth of the level: the quotient of the two is the gain, sample by sample.
    constexpr double sr = 48000.0;
    std::vector<float> x = sine(9000.0, sr, 24000, 0.2);
    for (std::size_t i = 12000; i < 12040; ++i) x[i] += 0.7f * std::sin(static_cast<float>(std::numbers::pi) * static_cast<float>(i - 12000) / 40.0f);
    std::vector<float> quiet = x;
    for (float& v : quiet) v *= 0.01f;
    const Settings s{1.5f, 500.0f, 100.0f};
    const auto o = run(x, sr, s), calm = run(quiet, sr, s);
    REQUIRE(o.factor < 0.9);
    REQUIRE(calm.factor == 1.0);
    const auto a = o.side(), b = calm.side();
    float away = 0.0f, steepest = 0.0f, last = 1.0f;
    std::size_t lastAt = 0, reduced = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const float full = 100.0f * b[i];
        if (i < 11950 || i > 12250) away = std::max(away, std::abs(a[i] - full));
        if (std::abs(full) < 0.05f) continue; // no quotient near a zero of the tone
        const float gain = a[i] / full;
        CHECK(gain >= -0.001f);
        CHECK(gain <= 1.001f);
        steepest = std::max(steepest, std::abs(gain - last) / static_cast<float>(i - lastAt));
        reduced += gain < 0.9f ? 1u : 0u;
        last = gain;
        lastAt = i;
    }
    std::printf("width | steepest gain %.4f a sample\n", static_cast<double>(steepest));
    INFO("steepest gain " << steepest << " a sample, away from the burst " << away);
    CHECK(reduced > 10);
    CHECK(away <= 1e-5f);
    CHECK(steepest <= 1.0f / 20.0f);
}

TEST_CASE("width: every path gives the same bits", "[p3-dsp-019][width][simd]") {
    // AVX2 runs the filters side by side and skips the peaks where none can be (D-625). Loud, quiet and silent stretches, settings
    // that move with and without the edge, and pieces shorter than the filters are deep.
    using km::dsp::simd::Path;
    if (!km::dsp::simd::isAvailable(Path::Avx2)) SKIP("no AVX2 here: one path only");
    std::mt19937 rng(625);
    const auto draw = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng); };
    const auto setting = [&] { return Settings{static_cast<float>(draw(0.8, 2.0)), static_cast<float>(draw(500, 16000)), static_cast<float>(draw(20, 500))}; };
    for (const double sr : kRates)
        for (int story = 0; story < 6; ++story) {
            CAPTURE(sr, story);
            auto x = clippedKick(sr, 0.4, story == 5 ? 0.3f : 8.0f);
            for (std::size_t i = 0; i < x.size(); ++i) {
                x[i] += 0.02f * static_cast<float>(draw(-1, 1));
                if (story == 4) x[i] *= 1e-6f;
                if (i > x.size() / 2 && i < x.size() / 2 + static_cast<std::size_t>(0.1 * sr)) x[i] = 0.0f;
            }
            if (story == 3) x[5000] = std::numeric_limits<float>::infinity();
            std::vector<Change> changes;
            for (std::size_t at = 500; at < x.size() - 1000; at += static_cast<std::size_t>(draw(200, 4000))) {
                Settings to = setting();
                if (!changes.empty() && changes.size() % 3 == 0) to.bypassHz = changes.back().to.bypassHz; // the edge stands
                changes.push_back({at, to, static_cast<std::size_t>(draw(0, 100)), static_cast<std::size_t>(draw(1, 600))});
            }
            const Settings s = setting();
            const std::vector<std::size_t> cut{128, 1, 4, 5, 6, 7, 133, 480, 3};
            const auto plain = run(x, sr, s, cut, changes, Path::Baseline), fast = run(x, sr, s, cut, changes);
            CHECK(plain.left != plain.right);
            CHECK(fast.left == plain.left);
            CHECK(fast.right == plain.right);
            CHECK(fast.factor == plain.factor);
            CHECK(fast.rest == plain.rest);
        }
}

namespace {

/// The nine sections one after the other on one sample, written from their equations: five allpasses in transposed
/// direct form II, a trapezoidal one-pole high-pass, three trapezoidal state variable filters.
double sectionsInTurn(km::dsp::width::Filters& f, double v, double corner, const double* edge) {
    for (int a = 0; a < 5; ++a) {
        const double y = f.apEnd[a] * v + f.z1[a];
        f.z1[a] = f.apBand[a] * (v - y) + f.z2[a];
        f.z2[a] = v - f.apEnd[a] * y;
        v = y;
    }
    const double d = (v - f.hp) * corner, low = d + f.hp;
    f.hp = low + d;
    v = v - low;
    for (int q = 0; q < 3; ++q) {
        double c[6];
        for (int n = 0; n < 6; ++n) c[n] = f.coef[n][q];
        if (edge != nullptr) {
            const double g = f.freq[q] * *edge, r = f.damping[q], z = f.notch[q];
            const double a1 = 1.0 / (1.0 + g * (g + r)), a2 = g * a1, a3 = g * a2;
            c[0] = 1.0 + z * a3 - r * a2;
            c[1] = z * a2 - r * a1;
            c[2] = z * (1.0 - a3) + r * a2;
            c[3] = 2.0 * a1 - 1.0;
            c[4] = 2.0 * a2;
            c[5] = 2.0 * a3;
        }
        const double b = f.ic1[q], l = f.ic2[q], e = v - l;
        const double y = c[0] * v + (c[1] * b + c[2] * l);
        f.ic1[q] = c[3] * b + c[4] * e;
        f.ic2[q] = l + c[4] * b + c[5] * e;
        v = y;
    }
    return v;
}

} // namespace

TEST_CASE("width: the AVX2 filters give the same doubles as the sections in turn", "[p3-dsp-019][width][simd]") {
    // On doubles, outputs and states: a difference in the last place hardly ever survives the cast to float.
    namespace width = km::dsp::width;
    if (!km::dsp::simd::isAvailable(km::dsp::simd::Path::Avx2)) SKIP("no AVX2 here");
    REQUIRE(width::avx2UnitHasAvx2());
    std::mt19937 rng(6251);
    const auto draw = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng); };
    long differing = 0;
    for (int story = 0; story < 400; ++story) {
        const bool moving = story % 2 == 1;
        width::Filters f{};
        for (int a = 0; a < 5; ++a) {
            f.apBand[a] = draw(-1.9, 1.9);
            f.apEnd[a] = draw(0.2, 0.95);
        }
        for (int q = 0; q < 3; ++q) {
            f.freq[q] = draw(0.5, 1.5);
            f.damping[q] = draw(0.1, 1.5);
            f.notch[q] = draw(-0.9, 0.5);
            for (auto& c : f.coef) c[q] = draw(-0.5, 0.9);
        }
        auto plain = f;
        for (int piece = 0; piece < 4; ++piece) {
            const auto k = static_cast<std::size_t>(story < 248 ? 5 + story / 2 : std::uniform_int_distribution<int>(5, 128)(rng));
            std::vector<float> x(k);
            std::vector<double> corner(k), edge(k), out(k), want(k);
            for (std::size_t i = 0; i < k; ++i) {
                x[i] = static_cast<float>(draw(-1, 1));
                corner[i] = draw(0.03, 0.6);
                edge[i] = draw(0.001, 0.05);
            }
            width::filtersAvx2(f, x.data(), corner.data(), moving ? edge.data() : nullptr, out.data(), k);
            for (std::size_t i = 0; i < k; ++i)
                want[i] = sectionsInTurn(plain, static_cast<double>(x[i]), corner[i], moving ? &edge[i] : nullptr);
            for (std::size_t i = 0; i < k; ++i) differing += out[i] != want[i];
            for (int a = 0; a < 5; ++a) differing += f.z1[a] != plain.z1[a] || f.z2[a] != plain.z2[a];
            for (int q = 0; q < 3; ++q) differing += f.ic1[q] != plain.ic1[q] || f.ic2[q] != plain.ic2[q];
            differing += f.hp != plain.hp;
            REQUIRE(std::isfinite(plain.hp));
        }
    }
    CHECK(differing == 0);
}

TEST_CASE("width: the side is turned down exactly where a point between samples passes the ceiling", "[p3-dsp-019][width][simd]") {
    // The input that makes the most of the interpolator, its taps' signs, up to 3 percent around the level where the
    // largest point meets the ceiling. The stage leaves the search out below some level (D-625); a bound that is too
    // generous fails here. The points are worked out from the side of a stage with a ceiling nothing reaches.
    using km::dsp::simd::Path;
    constexpr std::size_t n = 700;
    const auto side = [](const std::vector<float>& x, float ceiling, Path path, float& factor) {
        const auto stage = std::make_unique<StereoWidth>();
        stage->prepare(48000.0, kLook, ceiling, path);
        stage->begin({1.001f, 4000.0f, 200.0f}); // little side, so the bound on the sum is tight
        const std::vector<float> none(x.size(), 0.0f);
        std::vector<float> l(x.size()), r(x.size());
        stage->process(x.data(), none.data(), l.data(), r.data(), x.size());
        factor = stage->minSideFactor();
        return l;
    };
    const float top = kCeiling * static_cast<float>(std::pow(10.0, -0.05 / 20.0)); // the stage aims 0.05 dB lower
    const auto largestPoint = [&](const std::vector<float>& x) {
        float factor = 1.0f;
        auto s = side(x, 1000.0f, Path::Baseline, factor);
        REQUIRE(factor == 1.0f);
        s.erase(s.begin(), s.begin() + kLook);
        float most = 0.0f;
        std::vector<float> m(s.size() - 20), d(m.size());
        for (int p = 1; p < 4; ++p) {
            km::dsp::truepeak::steeringPhase(x.data(), m.size(), p, m.data(), Path::Baseline);
            km::dsp::truepeak::steeringPhase(s.data(), d.size(), p, d.data(), Path::Baseline);
            for (std::size_t i = 0; i < m.size(); ++i) most = std::max(most, std::abs(m[i]) + std::abs(d[i]));
        }
        return most;
    };
    int over = 0, under = 0;
    for (int phase = 1; phase < 4; ++phase) {
        std::vector<float> impulse(41, 0.0f), taps(21);
        impulse[20] = 1.0f;
        km::dsp::truepeak::steeringPhase(impulse.data(), taps.size(), phase, taps.data(), Path::Baseline);
        for (const std::size_t at : {300u, 383u, 384u, 397u}) {
            std::vector<float> signs(n, 0.0f);
            for (std::size_t u = 0; u < taps.size(); ++u) signs[at + u] = taps[20 - u] < 0.0f ? -1.0f : 1.0f;
            const float unit = largestPoint(signs);
            for (int step = -30; step <= 30; ++step) {
                auto x = signs;
                for (float& v : x) v *= top / unit * (1.0f + 0.001f * static_cast<float>(step));
                const float most = largestPoint(x);
                for (const Path path : {Path::Baseline, Path::Avx2}) {
                    float factor = 1.0f;
                    (void)side(x, kCeiling, path, factor);
                    INFO("phase " << phase << ", step " << step << ", at " << at << ", largest point " << most << ", factor " << factor);
                    if (most > top * 1.000002f) {
                        CHECK(factor < 1.0f);
                        ++over;
                    } else if (most < top * 0.999998f) {
                        CHECK(factor == 1.0f);
                        ++under;
                    }
                }
            }
        }
    }
    CHECK(over > 100);
    CHECK(under > 100);
}

TEST_CASE("width: any cut of the stream gives the same bits", "[p3-dsp-019][width]") {
    const auto x = clippedKick(48000.0, 0.3, 8.0f);
    const std::vector<Change> changes{{4000, {1.2f, 900.0f, 100.0f}}, {9000, {2.0f, 6000.0f, 300.0f}}, {9100, {1.0f, 6000.0f, 300.0f}}};
    const Settings s{1.8f, 2000.0f, 200.0f};
    const auto want = run(x, 48000.0, s, {256}, changes);
    CHECK(want.left != want.right);
    for (const auto& cut : std::vector<std::vector<std::size_t>>{{1}, {7}, {64}, {480}, {4096}, {1, 63, 1024, 5}}) {
        const auto got = run(x, 48000.0, s, cut, changes);
        INFO("cut " << cut.front());
        CHECK(got.left == want.left);
        CHECK(got.right == want.right);
    }
}

TEST_CASE("width: a scheduled change makes no click, and width 1 ends the side", "[p3-dsp-019][width]") {
    constexpr double sr = 48000.0;
    const auto x = sine(3000.0, sr, 24000, 0.2);
    struct Move {
        Settings from, to;
    };
    for (const Move& m : {Move{{1.0f, 900.0f, 100.0f}, {1.8f, 900.0f, 100.0f}}, Move{{1.8f, 900.0f, 100.0f}, {1.0f, 900.0f, 100.0f}},
                          Move{{1.8f, 900.0f, 100.0f}, {1.8f, 14000.0f, 100.0f}}, Move{{1.8f, 900.0f, 100.0f}, {1.8f, 900.0f, 500.0f}}}) {
        const auto o = run(x, sr, m.from, {256}, {{12000, m.to, 36, 144}});
        const auto s = o.side();
        const float steady = std::max(largestStep(s, 6000, 11900), largestStep(s, 18000, 24000));
        INFO("width " << m.from.width << " to " << m.to.width << ", corner " << m.to.freqHz << ", edge " << m.to.bypassHz);
        CHECK(steady > 0.0f);
        CHECK(largestStep(s, 11900, 18000) <= 1.1f * steady);
        const auto want = run(x, sr, m.to).side();
        for (std::size_t i = 22000; i < s.size(); ++i) CHECK(std::abs(s[i] - want[i]) <= 1e-4f);
        if (m.to.width <= 1.0f) CHECK(std::equal(o.left.begin() + 14000, o.left.end(), o.right.begin() + 14000));
    }
}

TEST_CASE("width: the sides of overlapping kicks add up", "[p3-dsp-019][width]") {
    // The stage is linear below the ceiling, so no kick needs a state of its own.
    constexpr double sr = 48000.0;
    const Settings s{1.8f, 900.0f, 100.0f};
    std::vector<float> a = syntheticKickFixture(sr, 0.3), b(a.size(), 0.0f), sum(a.size());
    for (float& v : a) v *= 0.1f;
    std::copy(a.begin(), a.end() - 5000, b.begin() + 5000);
    for (std::size_t i = 0; i < a.size(); ++i) sum[i] = a[i] + b[i];
    const auto x = run(a, sr, s).side(), y = run(b, sr, s).side(), z = run(sum, sr, s).side();
    CHECK(peakAbs(z) > 0.001f);
    for (std::size_t i = 0; i < z.size(); ++i) CHECK(std::abs(z[i] - x[i] - y[i]) <= 1e-6f);
}

TEST_CASE("width: silence ends in exact zeros and a silent stage", "[p3-dsp-019][width]") {
    for (const double sr : {44100.0, 192000.0})
        for (const float edge : {20.0f, 200.0f}) {
            const auto stage = std::make_unique<StereoWidth>();
            stage->prepare(sr, kLook, kCeiling);
            stage->begin({2.0f, 500.0f, edge});
            CHECK(stage->isSilent()); // nothing has come in
            std::vector<float> x = noise(2000, 0.5f), l(2000), r(2000);
            stage->process(x.data(), x.data(), l.data(), r.data(), 2000);
            CHECK_FALSE(stage->isSilent());
            const std::vector<float> zeros(2000, 0.0f);
            bool subnormal = false;
            std::size_t n = 0;
            for (; n < static_cast<std::size_t>(2.0 * sr) && !stage->isSilent(); n += 2000) {
                stage->process(zeros.data(), zeros.data(), l.data(), r.data(), 2000);
                subnormal = subnormal || anySubnormal(l) || anySubnormal(r);
            }
            INFO(sr << " Hz, edge " << edge << ", silent after " << static_cast<double>(n) / sr << " s");
            CHECK(stage->isSilent());
            CHECK_FALSE(subnormal);
            stage->process(zeros.data(), zeros.data(), l.data(), r.data(), 2000);
            CHECK(l == zeros);
            CHECK(r == zeros);
        }
}

TEST_CASE("width: reset and begin leave nothing of the past", "[p3-dsp-019][width]") {
    const auto x = clippedKick(48000.0, 0.2, 8.0f);
    const Settings s{1.7f, 1500.0f, 120.0f};
    const auto want = run(x, 48000.0, s);
    CHECK(want.left != want.right);
    const auto stage = std::make_unique<StereoWidth>();
    stage->prepare(48000.0, kLook, kCeiling);
    stage->begin({2.0f, 500.0f, 20.0f});
    const auto dirt = noise(3000, 1.0f, 5u);
    std::vector<float> l(x.size()), r(x.size());
    stage->process(dirt.data(), dirt.data(), l.data(), r.data(), dirt.size());
    stage->schedule({1.1f, 9000.0f, 400.0f}, 10, 100);
    stage->reset();
    stage->begin(s);
    stage->process(x.data(), want.mid.data(), l.data(), r.data(), x.size());
    CHECK(l == want.left);
    CHECK(r == want.right);
}

TEST_CASE("width: hostile settings and samples do not stay", "[p3-dsp-019][width][realtime]") {
    const auto stage = std::make_unique<StereoWidth>();
    stage->prepare(48000.0, kLook, kCeiling);
    const auto x = poisonedNoise(4000);
    std::vector<float> l(4000), r(4000);
    long allocations = 0;
    {
        const long before = audioThreadAllocations();
        const AudioThreadScope audio;
        stage->begin({2.0f, 900.0f, 100.0f});
        stage->process(x.data(), x.data(), l.data(), r.data(), 4000);
        stage->schedule({kNaN, kInf, -kInf}, 3, 50);
        stage->process(x.data(), x.data(), l.data(), r.data(), 4000);
        stage->schedule({1e30f, -5.0f, 1e30f}, 0, 0);
        stage->process(x.data(), x.data(), l.data(), r.data(), 4000);
        allocations = audioThreadAllocations() - before;
    }
    if (allocCounterActive()) CHECK(allocations == 0);
    // Clean input afterwards: finite, and a side again.
    const auto clean = noise(4000, 0.3f);
    stage->process(clean.data(), clean.data(), l.data(), r.data(), 4000);
    stage->process(clean.data(), clean.data(), l.data(), r.data(), 4000);
    CHECK(allFinite(l));
    CHECK(allFinite(r));
    CHECK(l != r);
}
