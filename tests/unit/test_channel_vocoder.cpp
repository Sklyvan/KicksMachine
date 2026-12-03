// ChannelVocoder (feature P3-DSP-011): 16 to 24 log-spaced bands, envelope followers that track a
// decaying modulator per band, SIMD paths against the scalar reference, numerics (P3-DSP-027).
// BRIEF 6.1, DECISIONS D-090, D-091.
#include "dsp/ChannelVocoder.h"
#include "dsp/Denormals.h"
#include "dsp/Oscillator.h"
#include "dsp/Silence.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

std::unique_ptr<ChannelVocoder> make(double sr, int bands, simd::Path p = simd::best()) {
    auto v = std::make_unique<ChannelVocoder>();
    v->prepare(sr, 256);
    v->setBands(bands);
    v->setMix(1.0f);
    v->setSimdPath(p);
    v->reset();
    return v;
}

void solo(ChannelVocoder& v, int band) {
    for (int i = 0; i < ChannelVocoder::kMaxBands; ++i) v.setBandGain(i, i == band ? 1.0f : 0.0f);
    v.reset();
}

std::vector<float> run(ChannelVocoder& v, const std::vector<float>& mod, const std::vector<float>& car, std::size_t block) {
    std::vector<float> out(mod.size());
    for (std::size_t i = 0; i < mod.size(); i += block) {
        const std::size_t m = std::min(block, mod.size() - i);
        v.process(mod.data() + i, car.data() + i, out.data() + i, m);
    }
    return out;
}

std::vector<float> saw(double sr, float hz, std::size_t n) {
    Oscillator o;
    o.prepare(sr, 512);
    o.setWaveform(Waveform::Saw);
    o.reset();
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; i += 512) o.process(hz, x.data() + i, std::min<std::size_t>(512, n - i));
    return x;
}

std::vector<double> frameRms(const std::vector<float>& x, std::size_t from, std::size_t frame, std::size_t hop) {
    std::vector<double> r;
    for (std::size_t s = from; s + frame <= x.size(); s += hop) {
        double e = 0.0;
        for (std::size_t j = 0; j < frame; ++j) e += static_cast<double>(x[s + j]) * x[s + j];
        r.push_back(std::sqrt(e / static_cast<double>(frame)));
    }
    return r;
}

double pearson(const std::vector<double>& a, const std::vector<double>& b) {
    const std::size_t n = std::min(a.size(), b.size());
    double ma = 0.0, mb = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        ma += a[i];
        mb += b[i];
    }
    ma /= static_cast<double>(n);
    mb /= static_cast<double>(n);
    double sab = 0.0, saa = 0.0, sbb = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        sab += (a[i] - ma) * (b[i] - mb);
        saa += (a[i] - ma) * (a[i] - ma);
        sbb += (b[i] - mb) * (b[i] - mb);
    }
    return sab / std::sqrt(saa * sbb);
}

} // namespace

TEST_CASE("Channel vocoder: band count 16 to 24, centres log-spaced within 1%", "[vocoder]") {
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        for (int n = ChannelVocoder::kMinBands; n <= ChannelVocoder::kMaxBands; ++n) {
            auto v = make(sr, n);
            REQUIRE(v->bands() == n);
            const double lo = v->bandCentreHz(0), hi = v->bandCentreHz(n - 1);
            CHECK(std::abs(lo / ChannelVocoder::kDefaultLowHz - 1.0) < 0.01);
            CHECK(std::abs(hi / ChannelVocoder::kDefaultHighHz - 1.0) < 0.01);
            for (int i = 0; i < n; ++i) {
                const double ideal = lo * std::pow(hi / lo, static_cast<double>(i) / (n - 1));
                INFO("sr " << sr << " bands " << n << " band " << i);
                CHECK(std::abs(v->bandCentreHz(i) / ideal - 1.0) < 0.01);
            }
        }
    }
    auto v = make(48000.0, 20);
    v->setBands(8);
    v->reset();
    CHECK(v->bands() == ChannelVocoder::kMinBands);
    v->setBands(40);
    v->reset();
    CHECK(v->bands() == ChannelVocoder::kMaxBands);
    v->setRange(100.0f, 30000.0f); // the top is limited to 0.45 fs
    v->reset();
    CHECK(v->bandCentreHz(ChannelVocoder::kMaxBands - 1) <= 0.45 * 48000.0 * 1.0001);
}

TEST_CASE("Channel vocoder: each synthesis band peaks at its centre within 1%", "[vocoder]") {
    // Steady modulator sine at the band centre (the follower settles, ripple free), then one
    // carrier impulse: the output is the envelope times the band-pass impulse response.
    const double sr = 48000.0;
    for (int n : {16, 24}) {
        for (int band = 0; band < n; ++band) {
            auto v = make(sr, n);
            solo(*v, band);
            const double f = v->bandCentreHz(band);
            const std::size_t len = 48000, t0 = 12000;
            std::vector<float> mod(len), car(len, 0.0f);
            for (std::size_t i = 0; i < len; ++i) mod[i] = 0.5f * static_cast<float>(std::sin(2.0 * std::numbers::pi * f * i / sr));
            car[t0] = 1.0f;
            const auto out = run(*v, mod, car, 128);
            const std::vector<float> h(out.begin() + t0, out.end());
            const double pk = refinePeakHz(h, sr, f * 0.8, f * 1.25);
            INFO("bands " << n << " band " << band << " centre " << f << " peak " << pk);
            CHECK(std::abs(pk / f - 1.0) < 0.01);
        }
    }
}

TEST_CASE("Channel vocoder: saw carrier follows a decaying sine modulator, correlation above 0.9 per band", "[vocoder]") {
    const double sr = 48000.0;
    const std::size_t len = static_cast<std::size_t>(1.5 * sr);
    const auto car = saw(sr, 55.0f, len);
    for (int n : {16, 20, 24}) {
        double worst = 1.0;
        for (int band = 0; band < n; ++band) {
            auto v = make(sr, n);
            solo(*v, band);
            const double f = v->bandCentreHz(band);
            std::vector<float> mod(len);
            for (std::size_t i = 0; i < len; ++i) {
                const double t = static_cast<double>(i) / sr;
                mod[i] = static_cast<float>(0.8 * std::exp(-t / 0.25) * std::sin(2.0 * std::numbers::pi * f * t));
            }
            const auto out = run(*v, mod, car, 128);
            REQUIRE(allFinite(out));
            const double r = pearson(frameRms(out, 0, 1024, 256), frameRms(mod, 0, 1024, 256));
            INFO("bands " << n << " band " << band << " centre " << f << " Hz, correlation " << r);
            CHECK(r > 0.9);
            worst = std::min(worst, r);
        }
        UNSCOPED_INFO("bands " << n << " worst correlation " << worst);
    }
}

TEST_CASE("Channel vocoder: all bands together follow a decaying modulator", "[vocoder]") {
    const double sr = 48000.0;
    const std::size_t len = static_cast<std::size_t>(1.5 * sr);
    const auto car = saw(sr, 55.0f, len);
    auto mod = noise(len, 1.0f, 8u);
    for (std::size_t i = 0; i < len; ++i) mod[i] *= static_cast<float>(std::exp(-static_cast<double>(i) / sr / 0.3));
    auto v = make(sr, 24);
    const auto out = run(*v, mod, car, 64);
    CHECK(pearson(frameRms(out, 0, 1024, 256), frameRms(mod, 0, 1024, 256)) > 0.95);
}

TEST_CASE("Channel vocoder: SIMD paths equal the scalar reference", "[vocoder][simd]") {
    const auto mod = noise(16384, 0.7f, 31u);
    const auto car = saw(48000.0, 61.7f, 16384);
    for (int n : {16, 19, 24}) {
        auto ref = make(48000.0, n, simd::Path::Scalar);
        ref->setBandGain(3, 0.5f);
        ref->reset();
        const auto yr = run(*ref, mod, car, 128);
        REQUIRE(allFinite(yr));
        for (auto p : simd::kAllPaths) {
            if (!simd::isAvailable(p)) continue;
            auto v = make(48000.0, n, p);
            REQUIRE(v->simdPath() == p);
            v->setBandGain(3, 0.5f);
            v->reset();
            INFO("path " << simd::name(p) << " bands " << n);
            CHECK(maxAbsDiff(yr, run(*v, mod, car, 128)) <= 1e-6f);
        }
    }
}

TEST_CASE("Channel vocoder: block-size independence", "[vocoder]") {
    for (double sr : {44100.0, 96000.0}) {
        const auto mod = noise(20000, 0.5f, 4u);
        const auto car = saw(sr, 49.0f, 20000);
        auto ref = make(sr, 18);
        ref->setMix(0.6f);
        const auto yr = run(*ref, mod, car, 64);
        for (std::size_t block : {1u, 17u, 256u, 1031u}) {
            auto v = make(sr, 18);
            v->setMix(0.6f);
            INFO("sr " << sr << " block " << block);
            CHECK(maxAbsDiff(yr, run(*v, mod, car, block)) == 0.0f);
        }
    }
}

TEST_CASE("Channel vocoder: mix ramps, mix 0 passes the carrier, settings apply at note-on", "[vocoder]") {
    const auto mod = noise(8192, 0.5f, 5u);
    const auto car = saw(48000.0, 55.0f, 8192);
    auto v = make(48000.0, 16);
    v->setMix(0.0f);
    v->reset();
    CHECK(maxAbsDiff(car, run(*v, mod, car, 64)) == 0.0f);

    // A mid-note mix change ramps (32 samples): no sample jumps by more than the ramp allows.
    auto a = make(48000.0, 16);
    a->setMix(0.0f);
    a->reset();
    std::vector<float> out(4096);
    a->process(mod.data(), car.data(), out.data(), 2048);
    a->setMix(1.0f);
    a->process(mod.data() + 2048, car.data() + 2048, out.data() + 2048, 2048);
    CHECK(out[2047] == car[2047]);
    CHECK(out[2048] != car[2048]);
    CHECK(std::abs(out[2048] - car[2048]) < 0.1f); // one 32nd of the wet minus dry step

    // Band count is note-on only: process() alone does not change it.
    auto b = make(48000.0, 16);
    b->setBands(24);
    (void)run(*b, mod, car, 64);
    CHECK(b->bands() == 16);
    b->reset();
    CHECK(b->bands() == 24);
}

TEST_CASE("Channel vocoder: non-finite parameters are ignored, NaN input does not latch", "[vocoder][robust]") {
    const auto mod = noise(8192, 0.5f, 19u);
    const auto car = saw(48000.0, 55.0f, 8192);
    auto ref = make(48000.0, 20);
    const auto yr = run(*ref, mod, car, 64);
    auto bad = make(48000.0, 20);
    for (float x : {kNaN, kInf, -kInf}) {
        bad->setRange(x, x);
        bad->setAttack(x);
        bad->setRelease(x);
        bad->setBandGain(2, x);
        bad->setMix(x);
    }
    bad->reset();
    CHECK(maxAbsDiff(yr, run(*bad, mod, car, 64)) == 0.0f);

    auto v = make(48000.0, 20);
    const auto yp = run(*v, poisonedNoise(4096), poisonedNoise(4096, 3u), 64);
    CHECK(allFinite(yp));
    v->reset();
    auto fresh = make(48000.0, 20);
    CHECK(maxAbsDiff(run(*fresh, mod, car, 64), run(*v, mod, car, 64)) == 0.0f);
}

TEST_CASE("Channel vocoder: no DC from an offset carrier (P3-DSP-027)", "[vocoder][numerics]") {
    const std::size_t len = 96000;
    auto car = saw(48000.0, 55.0f, len);
    for (auto& c : car) c = 0.6f * c + 0.4f; // strongly asymmetric carrier
    const auto mod = noise(len, 0.8f, 9u);
    auto v = make(48000.0, 24);
    const auto out = run(*v, mod, car, 128);
    CHECK(std::abs(mean(out, 9600)) < 1e-3);
}

// P3-DSP-027 tail rules: a 10 s decaying tail with FTZ/DAZ off has no subnormal, ends silent by
// the threshold, and (wall clock, [perf]) costs no more than 1.5x steady noise.
namespace {
class ScopedDenormalsOn {
public:
    ScopedDenormalsOn() noexcept {
#if KM_HAS_SSE_CSR
        previous_ = _mm_getcsr();
        _mm_setcsr(previous_ & ~0x8040u);
#endif
    }
    ~ScopedDenormalsOn() noexcept {
#if KM_HAS_SSE_CSR
        _mm_setcsr(previous_);
#endif
    }
    ScopedDenormalsOn(const ScopedDenormalsOn&) = delete;
    ScopedDenormalsOn& operator=(const ScopedDenormalsOn&) = delete;

private:
    unsigned int previous_ = 0;
};

constexpr std::size_t kTail = 10 * 48000;

std::vector<float> tailOf(std::vector<float> x) {
    std::fill(x.begin() + 4800, x.end(), 0.0f);
    return x;
}
} // namespace

TEST_CASE("Channel vocoder: decaying tail has no subnormals and ends silent", "[vocoder][numerics][tails]") {
    ScopedDenormalsOn on;
    const auto mod = tailOf(noise(kTail, 1.0f, 5u));
    const auto car = tailOf(noise(kTail, 1.0f, 6u));
    auto v = make(48000.0, 24);
    const auto out = run(*v, mod, car, 32);
    CHECK_FALSE(anySubnormal(out));
    CHECK(allFinite(out));
    CHECK(isSilent(out.data() + out.size() - 4800, 4800));
}

TEST_CASE("Channel vocoder: no denormal slowdown in the tail", "[vocoder][numerics][tails][perf]") {
    ScopedDenormalsOn on;
    const auto modT = tailOf(noise(kTail, 1.0f, 5u));
    const auto carT = tailOf(noise(kTail, 1.0f, 6u));
    const auto modN = noise(kTail, 0.5f, 7u);
    const auto carN = noise(kTail, 0.5f, 8u);
    auto timeIt = [](const std::vector<float>& m, const std::vector<float>& c) {
        double best = 1e30;
        for (int rep = 0; rep < 5; ++rep) {
            auto v = make(48000.0, 24);
            const auto t0 = std::chrono::steady_clock::now();
            (void)run(*v, m, c, 32);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        return best;
    };
    const double tTail = timeIt(modT, carT), tNoise = timeIt(modN, carN);
    INFO("tail " << tTail * 1e3 << " ms, noise " << tNoise * 1e3 << " ms");
    CHECK(tTail <= 1.5 * tNoise);
}
