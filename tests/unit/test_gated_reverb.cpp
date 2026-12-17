// GatedReverb (feature P3-DSP-016): 100% wet reverb, gate gain (an automation lane later; a
// synthetic curve here), then oversampled distortion. Wet level below -40 dB during the punch,
// above -6 dB after 80 ms, no zipper noise. DECISIONS D-077.
#include "dsp/DcBlocker.h"
#include "dsp/Denormals.h"
#include "dsp/GatedReverb.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Reverb.h"
#include "ReverbUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

constexpr double kSr = 48000.0;

std::unique_ptr<GatedReverb> make(ReverbType type, float drive = 2.0f, float outGain = 1.0f, int maxBlock = 1031) {
    auto g = std::make_unique<GatedReverb>();
    g->prepare(kSr, maxBlock, RenderQuality::Live);
    g->reverb().setType(type);
    g->reverb().setDecay(1.0f);
    g->reverb().setHfDamping(0.5f);
    g->setDrive(drive);
    g->setOutputGain(outGain);
    g->setGateGain(1.0f);
    g->reset();
    return g;
}

/// Synthetic gate lane: held at `low` during the punch (0 to 20 ms), a tension curve up to 1 by
/// 60 ms, held open after. This is the shape an automation lane (P3-DSP-001) will produce.
float gateCurve(double t, float low) {
    if (t < 0.020) return low;
    if (t >= 0.060) return 1.0f;
    const double u = (t - 0.020) / 0.040;
    const double s = u * u * (3.0 - 2.0 * u); // smoothstep
    return static_cast<float>(low + (1.0 - low) * s);
}

std::vector<float> curve(std::size_t n, float low) {
    std::vector<float> g(n);
    for (std::size_t i = 0; i < n; ++i) g[i] = gateCurve(static_cast<double>(i) / kSr, low);
    return g;
}

std::vector<float> runPerSample(GatedReverb& g, std::vector<float> x, const std::vector<float>& gain, std::size_t block) {
    for (std::size_t i = 0; i < x.size(); i += block) {
        const std::size_t m = std::min(block, x.size() - i);
        g.process(x.data() + i, gain.data() + i, m);
    }
    return x;
}

/// The lane evaluated once per 32-sample engine sub-block and passed with setGateGain().
std::vector<float> runPerBlock(GatedReverb& g, std::vector<float> x, const std::vector<float>& gain) {
    for (std::size_t i = 0; i < x.size(); i += 32) {
        g.setGateGain(gain[i]);
        g.process(x.data() + i, std::min<std::size_t>(32, x.size() - i));
    }
    return x;
}

/// Sine with a 50 ms raised-cosine fade-in, so the reverb sees no start transient.
std::vector<float> sine(double f, std::size_t n, float amp) {
    std::vector<float> x(n);
    const double fade = 0.05 * kSr;
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i);
        const double env = t < fade ? 0.5 - 0.5 * std::cos(std::numbers::pi * t / fade) : 1.0;
        x[i] = static_cast<float>(amp * env * std::sin(2.0 * std::numbers::pi * f * t / kSr));
    }
    return x;
}

} // namespace

TEST_CASE("GatedReverb: gate lane gives wet level below -40 dB in the first 20 ms and above -6 dB after 80 ms", "[gated]") {
    const float low = std::pow(10.0f, -50.0f / 20.0f); // lane held at -50 dB during the punch
    const auto kick = syntheticKick(kSr, 0.4);
    std::vector<float> x(static_cast<std::size_t>(0.6 * kSr), 0.0f);
    std::copy(kick.begin(), kick.end(), x.begin());
    const auto g = curve(x.size(), low);
    const std::vector<float> open(x.size(), 1.0f);
    const auto ms = [](double v) { return static_cast<std::size_t>(v * 1e-3 * kSr); };
    for (ReverbType type : {ReverbType::Fdn, ReverbType::Plate}) {
        for (int mode = 0; mode < 2; ++mode) { // 0: per-sample lane, 1: per-sub-block lane
            auto gated = make(type);
            auto ref = make(type);
            const auto y = mode == 0 ? runPerSample(*gated, x, g, 64) : runPerBlock(*gated, x, g);
            const auto yOpen = runPerSample(*ref, x, open, 64);
            CHECK(allFinite(y));
            // Level relative to the same block with the gate open, per window.
            const double punch = rmsDb(y, 0, ms(20)) - rmsDb(yOpen, 0, ms(20));
            INFO("type " << static_cast<int>(type) << " mode " << mode << ": first 20 ms " << punch << " dB");
            CHECK(rmsDb(yOpen, 0, ms(20)) > -60.0); // the open reverb does sound in the punch window
            CHECK(punch < -40.0);
            for (double t = 80.0; t < 580.0; t += 10.0) {
                const double after = rmsDb(y, ms(t), ms(t + 10)) - rmsDb(yOpen, ms(t), ms(t + 10));
                INFO("window at " << t << " ms: " << after << " dB");
                CHECK(after > -6.0);
            }
        }
    }
}

TEST_CASE("GatedReverb: no zipper noise on the gate lane", "[gated][zipper]") {
    // A steady 220 Hz tone through a near-linear setting (low drive, make-up gain), so the
    // reverb output is a steady tone; the gate opens over 40 ms. Energy above 3 kHz around the
    // gate move must stay at the level of an ideal per-sample curve. A raw per-block staircase
    // (no ramp, no smoothing) must fail the same metric, which shows the metric sees zipper.
    const std::size_t n = static_cast<std::size_t>(1.5 * kSr);
    const auto x = sine(220.0, n, 0.5f);
    const std::size_t at = static_cast<std::size_t>(1.0 * kSr);
    std::vector<float> ideal(n), stair(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = (static_cast<double>(i) - static_cast<double>(at)) / kSr + 0.020;
        ideal[i] = gateCurve(std::max(t, 0.0), 0.01f);
    }
    for (std::size_t i = 0; i < n; ++i) stair[i] = ideal[i / 64 * 64]; // held per 64-sample host block
    const std::size_t len = 8192, from = at - 2048;

    auto a = make(ReverbType::Fdn, 0.05f, 20.0f);
    const auto yIdeal = runPerSample(*a, x, ideal, 64);
    auto b = make(ReverbType::Fdn, 0.05f, 20.0f);
    const auto yBlock = runPerBlock(*b, x, ideal);
    auto c = make(ReverbType::Fdn, 0.05f, 20.0f);
    const auto yStairSmoothed = runPerSample(*c, x, stair, 64);
    auto d = make(ReverbType::Fdn, 0.05f, 20.0f);
    d->setGateSmoothingMs(0.0f);
    const auto yRaw = runPerSample(*d, x, stair, 64);

    const double hfIdeal = highBandEnergyDb(yIdeal, from, len, kSr, 3000.0);
    const double hfBlock = highBandEnergyDb(yBlock, from, len, kSr, 3000.0);
    const double hfStair = highBandEnergyDb(yStairSmoothed, from, len, kSr, 3000.0);
    const double hfRaw = highBandEnergyDb(yRaw, from, len, kSr, 3000.0);
    INFO("HF energy re total: ideal " << hfIdeal << " dB, per-block lane " << hfBlock << " dB, staircase smoothed "
                                      << hfStair << " dB, raw staircase " << hfRaw << " dB");
    CHECK(hfBlock < -80.0);
    CHECK(hfStair < -80.0);
    CHECK(hfRaw > -80.0);
}

TEST_CASE("GatedReverb: closed gate is silent, DC stays below 1e-3, extreme inputs finite", "[gated][robust]") {
    auto g = make(ReverbType::Fdn, 4.0f);
    g->setGateGain(0.0f);
    g->reset();
    const auto y = processChunked(*g, syntheticKick(kSr), 64);
    CHECK(peakAbs(y) == 0.0f);

    auto h = make(ReverbType::Plate, 8.0f);
    auto x = noise(8 * 48000, 1.0f, 81u);
    for (auto& v : x) v = std::max(v, 0.0f); // asymmetric input
    const auto z = processChunked(*h, x, 128);
    INFO("DC " << mean(z, 4 * 48000));
    CHECK(std::abs(mean(z, 4 * 48000)) < 1e-3);

    for (float level : {1e6f, 1e-30f, 1e-40f}) {
        auto k = make(ReverbType::Fdn, 4.0f);
        const auto w = processChunked(*k, std::vector<float>(24000, level), 64);
        INFO("level " << level);
        CHECK(allFinite(w));
    }
}

TEST_CASE("GatedReverb: block-size independent", "[gated][invariance]") {
    for (ReverbType type : {ReverbType::Fdn, ReverbType::Plate}) {
        const auto x = syntheticKick(kSr, 0.3);
        const auto g = curve(x.size(), 0.0f);
        auto ref = make(type);
        const auto y0 = runPerSample(*ref, x, g, 1);
        for (std::size_t block : {17u, 64u, 1031u}) {
            auto r = make(type);
            INFO("type " << static_cast<int>(type) << " block " << block);
            CHECK(maxAbsDiff(runPerSample(*r, x, g, block), y0) == 0.0f);
        }
    }
}

TEST_CASE("GatedReverb: a copy is an independent gated reverb", "[gated][copy]") {
    for (ReverbType type : {ReverbType::Fdn, ReverbType::Plate}) {
        INFO("type " << static_cast<int>(type));
        const auto proc = [](GatedReverb& g, std::vector<float>& x) {
            const std::vector<float> gain(x.size(), 0.7f);
            g.process(x.data(), gain.data(), x.size());
        };
        CHECK(copyIsIndependent([&] { return make(type); }, proc, 4800, 9600));
    }
}

// D-130: with the drive settled (no change since reset) GatedReverb is bit for bit the plain
// chain with a fixed-drive shaper stage: reverb, open gate (exactly 1), NonlinearStage with
// ShaperStage::setDrive, DcBlocker::processFlushed, flushTiny. The drive ramp costs nothing and
// changes nothing when it is not moving.
TEST_CASE("GatedReverb: a settled drive is bit-identical to the fixed-drive chain", "[gated][invariance]") {
    for (RenderQuality q : {RenderQuality::Live, RenderQuality::Reference}) {
        for (ReverbType type : {ReverbType::Fdn, ReverbType::Plate}) {
            for (float drive : {1.0f, 4.0f, 8.0f}) {
                INFO("quality " << static_cast<int>(q) << " type " << static_cast<int>(type) << " drive " << drive);
                constexpr int kMax = 256;
                GatedReverb g;
                g.prepare(kSr, kMax, q);
                g.reverb().setType(type);
                g.reverb().setDecay(1.0f);
                g.reverb().setHfDamping(0.5f);
                g.setDrive(drive);
                g.setGateGain(1.0f);
                g.reset();

                Reverb rv;
                rv.prepare(kSr, kMax);
                rv.setMix(1.0f);
                rv.setType(type);
                rv.setDecay(1.0f);
                rv.setHfDamping(0.5f);
                rv.reset();
                NonlinearStage<ShaperStage<shape::Tanh>> dist;
                // The block prepares the group for the top of its drive range (D-231); so does the chain.
                dist.prepare(kSr, kMax, dist.qualitySettingsFor(q, GatedReverb::kMaxDrive));
                dist.stage<0>().setDrive(drive);
                DcBlocker dc;
                dc.prepare(kSr, kMax);
                dc.reset();

                const auto x = syntheticKick(kSr, 0.5);
                auto a = x;
                auto b = x;
                for (std::size_t i = 0; i < x.size(); i += kMax) {
                    const std::size_t m = std::min<std::size_t>(kMax, x.size() - i);
                    g.process(a.data() + i, m);
                    const ScopedNoDenormals noDenormals;
                    float* d = b.data() + i;
                    rv.process(d, m);
                    dist.process(d, m);
                    dc.processFlushed(d, m);
                    for (std::size_t k = 0; k < m; ++k) d[k] = flushTiny(d[k]);
                }
                CHECK(a == b);
            }
        }
    }
}

TEST_CASE("GatedReverb: drive changes do not depend on the block size", "[gated][invariance]") {
    for (ReverbType type : {ReverbType::Fdn, ReverbType::Plate}) {
        const auto x = syntheticKick(kSr, 0.4);
        const auto run = [&](std::size_t block) {
            auto g = make(type);
            std::vector<float> y = x;
            const std::size_t changes[] = {4000, 4100, 9000};
            const float drives[] = {8.0f, 3.0f, 1.5f};
            std::size_t i = 0;
            while (i < y.size()) {
                for (std::size_t c = 0; c < 3; ++c)
                    if (changes[c] == i) g->setDrive(drives[c]);
                std::size_t end = std::min(y.size(), i + block);
                for (std::size_t c : changes)
                    if (c > i && c < end) end = c;
                g->process(y.data() + i, end - i);
                i = end;
            }
            return y;
        };
        const auto y0 = run(1);
        for (std::size_t block : {17u, 64u, 1031u}) {
            INFO("type " << static_cast<int>(type) << " block " << block);
            CHECK(run(block) == y0);
        }
    }
}
