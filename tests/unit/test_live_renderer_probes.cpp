// P4-ENG-001 break-it probes kept as tests (docs/contracts/P4-ENG-001.md; the acceptance tests are in
// test_live_renderer.cpp, test_live_renderer_api.cpp and test_phaser.cpp). They attack what this
// feature changed: the phaser's loop high-pass (D-444), the 32-stage disperser cap of the live
// qualities (D-415) and the bell bound cache in the voice (D-417, D-445).

#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "ResponseUtils.h"

#include "dsp/AllpassDisperser.h"
#include "dsp/Denormals.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Phaser.h"
#include "engine/KickVoice.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <vector>

using namespace km::test;
using namespace km::engine;
using km::dsp::AllpassDisperser;
using km::dsp::Phaser;
using pid::BellSlot;
using pid::Fx;
using pid::fx;

namespace {

constexpr double kSr = 48000.0;
constexpr std::array<RenderQuality, 3> kLive{RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq};
constexpr std::array<RenderQuality, 4> kAll{RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq,
                                            RenderQuality::Reference};

void setPhaser(Phaser& p, double sr, int stages, float hz, float r, float mix, float spread = 0.0f) {
    p.prepare(sr, 256);
    p.setStages(stages);
    p.setFrequency(hz);
    p.setResonance(r);
    p.setMix(mix);
    p.setSpread(spread);
    p.reset();
}

} // namespace

// ----------------------------------------------------------------------------------------- phaser

TEST_CASE("phaser: the graph's level bound holds with the raised loop high-pass", "[p4-eng-001][fast][phaser][probe]") {
    // LayerGraph bounds the phaser by 10.8 / (1 - r) (D-254, fitted with the 1 Hz corner). The L1 norm
    // of the impulse response is the largest peak any input bounded by 1 can give.
    const km::dsp::ScopedNoDenormals guard;
    for (const double sr : {44100.0, 192000.0}) {
        for (const int stages : {2, 16}) {
            for (const float hz : {20.0f, 73.0f, 300.0f, 5000.0f}) {
                for (const auto& [r, spread] : {std::pair{0.0f, 0.0f}, {0.9f, 0.0f}, {Phaser::kMaxResonance, 0.0f}, {0.0f, 3.0f},
                                                {0.0f, 6.0f}, {0.9f, 3.0f}, {0.9f, 6.0f}, {Phaser::kMaxResonance, 3.0f},
                                                {Phaser::kMaxResonance, 6.0f}}) {
                    Phaser p;
                    setPhaser(p, sr, stages, hz, r, 1.0f, spread);
                    double l1 = 0.0;
                    std::vector<float> block(4096);
                    block[0] = 1.0f;
                    bool quiet = false;
                    for (int k = 0; k < 4000 && !quiet; ++k) {
                        p.process(block.data(), block.size());
                        quiet = peakAbs(block) < 1e-8f;
                        for (const float y : block) l1 += std::abs(static_cast<double>(y));
                        std::fill(block.begin(), block.end(), 0.0f);
                    }
                    INFO("sr " << sr << " stages " << stages << " hz " << hz << " r " << r << " spread " << spread << " L1 " << l1);
                    CHECK(quiet);
                    CHECK(l1 <= (10.8 + 0.3 * static_cast<double>(spread)) / (1.0 - static_cast<double>(r))); // spread: D-677
                }
            }
        }
    }
}

TEST_CASE("phaser: the loop bound below 15 Hz holds at every rate", "[p4-eng-001][fast][phaser][probe]") {
    // The acceptance case reads 48 kHz only. Settings of effects_all_on: 12 stages, 1 kHz, r 0.95.
    for (const double sr : {44100.0, 96000.0, 192000.0}) {
        Phaser p;
        setPhaser(p, sr, 12, 1000.0f, 0.95f, 0.8f);
        std::vector<float> h(static_cast<std::size_t>(4.0 * sr), 0.0f);
        h[0] = 1.0f;
        p.process(h.data(), h.size());
        REQUIRE(peakAbs(std::vector<float>(h.end() - 8192, h.end())) < 1e-6f);
        double worst = 0.0;
        for (int i = 0; i <= 60; ++i) worst = std::max(worst, dtftMag(h, 0.25 * i, sr));
        INFO("sr " << sr << " worst " << worst);
        CHECK(worst <= 0.5 / (1.0 - 0.95));
    }
}

TEST_CASE("phaser: the loop's low peak sits where D-444 says", "[p4-eng-001][fast][phaser][probe]") {
    // The loop high-pass moves the resonance next to DC up and lowers it; it does not remove it. The
    // cases that stop at 15 Hz read only its skirt, so the peak itself is pinned here, searched up to
    // the first notch. With the 1 Hz corner: 18.2 at 6.5 Hz and 21.1 at 13.2 Hz.
    struct Row {
        float breakHz;
        double peak, peakHz; // D-444
        double c1Db, f1Db;   // gain at the fundamentals of C1 and F1
        bool withinBound;    // the row 5 bound, 0.5 / (1 - r), wherever the peak lies
    };
    // 12 stages, r 0.95, mix 0.8: the settings of effects_all_on at three rates, then a 4 kHz break
    // at 48 kHz only (at 96 kHz the break is warped less: 16.67, and up to 0.24 dB at F1).
    for (const Row& row : {Row{1000.0f, 9.67, 15.9, 5.3, 1.6, true}, Row{4000.0f, 16.74, 32.3, 24.5, 18.6, false}}) {
        for (const double sr : {48000.0, 44100.0, 96000.0}) {
            if (row.breakHz > 1000.0f && sr != kSr) continue;
            Phaser p;
            setPhaser(p, sr, 12, row.breakHz, 0.95f, 0.8f);
            std::vector<float> h(static_cast<std::size_t>(3.0 * sr), 0.0f);
            h[0] = 1.0f;
            p.process(h.data(), h.size());
            REQUIRE(peakAbs(std::vector<float>(h.end() - 8192, h.end())) < 1e-6f);
            double peak = 0.0, peakHz = 0.0;
            for (double hz = 0.0; hz < p.notchHz(0); hz += hz < 60.0 ? 0.2 : 5.0) {
                const double m = dtftMag(h, hz, sr);
                if (m > peak) {
                    peak = m;
                    peakHz = hz;
                }
            }
            INFO("sr " << sr << " break " << row.breakHz << " peak " << peak << " at " << peakHz << " Hz");
            CHECK(std::abs(peak - row.peak) < 0.05);
            CHECK(std::abs(peakHz - row.peakHz) < 0.5);
            CHECK(std::abs(toDb(dtftMag(h, 32.703, sr)) - row.c1Db) < 0.1);
            CHECK(std::abs(toDb(dtftMag(h, 43.654, sr)) - row.f1Db) < 0.1);
            if (row.withinBound) CHECK(peak <= 0.5 / (1.0 - 0.95));
        }
    }
}

TEST_CASE("phaser: ramps between the ends of every setting stay bounded and die out", "[p4-eng-001][fast][phaser][probe]") {
    std::mt19937 rng(4444u);
    for (const double sr : {44100.0, 192000.0}) {
        for (const int stages : {1, 7, 16}) {
            Phaser p;
            setPhaser(p, sr, stages, 20.0f, 1.0f, 1.0f);
            auto x = noise(static_cast<std::size_t>(sr), 1.0f, 11u);
            // A new target every 20 samples: shorter than the 32-sample ramp, so ramps never finish.
            for (std::size_t i = 0; i < x.size(); i += 20) {
                p.setFrequency(rng() % 2u ? 20.0f : 5000.0f);
                p.setResonance(rng() % 2u ? 0.0f : 1.0f);
                p.setMix(rng() % 2u ? 0.0f : 1.0f);
                p.process(x.data() + i, std::min<std::size_t>(20, x.size() - i));
            }
            INFO("sr " << sr << " stages " << stages << " peak " << peakAbs(x));
            REQUIRE(allFinite(x));
            CHECK(peakAbs(x) <= 10.8f / (1.0f - Phaser::kMaxResonance));
            p.setFrequency(1000.0f);
            p.setResonance(0.5f);
            std::vector<float> tail(static_cast<std::size_t>(2.0 * sr), 0.0f);
            p.process(tail.data(), tail.size());
            CHECK(peakAbs(std::vector<float>(tail.end() - 1024, tail.end())) < 1e-6f);
        }
    }
}

namespace {

/// Zero or a multiple of 2^-90, the grid (v + 1e-20) - 1e-20 leaves while the sum stays in the
/// binade of 1e-20, that is for |v| up to about 3e-21. Larger values are not checked.
bool onFlushGrid(float v) {
    if (std::abs(v) >= 3.0e-21f) return true;
    const double steps = std::ldexp(static_cast<double>(v), 90);
    return steps == std::nearbyint(steps);
}

} // namespace

TEST_CASE("phaser: states and output rest on the flush grid at every setting", "[p4-eng-001][fast][phaser][tails][probe]") {
    // "Feedback tails: comb and phaser rest on the flush floor" (P3) failed once the loop corner went
    // up: every state was flushed, but the output is their sum with coefficients off the grid and a
    // limit cycle can nearly cancel in it (5.4e-32 at 300 Hz, r 0.9, 12 stages). Over a wider grid
    // that happened at every corner from 5 to 7 Hz, so the output is flushed as well. The output flush
    // would hide a missing state flush from the P3 case: the states are pinned here directly.
    std::size_t rows = 0, stray = 0, offGrid = 0, reached = 0;
    for (const double sr : {48000.0, 96000.0}) {
        for (const float hz : {150.0f, 300.0f, 1000.0f, 8000.0f}) {
            for (const float r : {0.0f, 0.5f, 0.9f}) {
                for (const int stages : {2, 12, 16}) {
                    for (const float mix : {0.5f, 0.8f}) {
                        Phaser p;
                        setPhaser(p, sr, stages, hz, r, mix);
                        auto x = noise(static_cast<std::size_t>(4.0 * sr), 1.0f, 5u);
                        const auto end = static_cast<std::size_t>(0.1 * sr);
                        std::fill(x.begin() + static_cast<std::ptrdiff_t>(end), x.end(), 0.0f);
                        constexpr std::size_t kBlock = 1024;
                        for (std::size_t i = 0; i < x.size(); i += kBlock) {
                            p.process(x.data() + i, std::min(kBlock, x.size() - i));
                            for (const float s : p.stageStates()) offGrid += onFlushGrid(s) ? 0u : 1u;
                            offGrid += onFlushGrid(p.loopFilterState()) ? 0u : 1u;
                        }
                        bool low = false;
                        for (std::size_t i = end; i < x.size(); ++i) {
                            const float a = std::abs(x[i]);
                            stray += a != 0.0f && a < 8.0e-28f ? 1u : 0u;
                            low = low || a < 1.0e-20f;
                        }
                        reached += low ? 1u : 0u;
                        ++rows;
                    }
                }
            }
        }
    }
    INFO(rows << " settings, " << reached << " reached the grid");
    CHECK(stray == 0);
    CHECK(offGrid == 0);
    CHECK(reached >= rows / 2);
}

TEST_CASE("phaser: mix 0 passes the input bit for bit", "[p4-eng-001][fast][phaser][probe]") {
    // The output flush may not touch anything near audio: down to 1e-12 (-240 dBFS).
    Phaser p;
    setPhaser(p, kSr, 12, 300.0f, 0.95f, 0.0f);
    std::vector<float> x;
    for (const float amp : {1.0f, 1.0e-6f, 1.0e-12f}) {
        for (const float v : noise(4096, 1.0f, 3u)) x.push_back(amp * (v < 0.0f ? v - 1.0f : v + 1.0f));
    }
    auto y = x;
    p.process(y.data(), y.size());
    CHECK(sameBytes(x, y));
}

// -------------------------------------------------------------------------------------- disperser

namespace {

/// The punch into a disperser, then a tanh group behind it (so the disperser's bound picks a tier).
ParamValues disperserKick(int stages, float driveDb = 6.0f) {
    ParamValues v;
    v.set(fx(Fx::Disperser, pid::kFxEnabled), 1.0f);
    v.set(fx(Fx::Disperser, pid::kFxPosition), 0.0f);
    v.set(fx(Fx::Disperser, 2), 400.0f);
    v.set(fx(Fx::Disperser, 4), static_cast<float>(stages));
    v.set(fx(Fx::Disperser, 5), 0.7f);
    v.set(pid::shaper(0, pid::ShaperSlot::Enabled), 1.0f);
    v.set(pid::shaper(0, pid::ShaperSlot::Route), static_cast<float>(Route::Punch));
    v.set(pid::shaper(0, pid::ShaperSlot::Position), 2.0f);
    v.set(pid::shaper(0, pid::ShaperSlot::Drive), driveDb);
    v.set(pid::kVoiceLengthSec, 0.3f);
    return v;
}

} // namespace

TEST_CASE("disperser cap: above 32 stages a live kick is the 32-stage kick when the layout rule keeps the same passes",
          "[p4-eng-001][fast][live][disperser][probe]") {
    // On one chain, everything that depends on the stage count must use the count that runs: the
    // block, the level bound (segment tier, the bus clipper's level), latency and hold. The chain
    // itself comes from the description, which judges the layout rule at the requested stages: one
    // pass is never rejected, so it cannot differ here. The next case pins where it does (D-446).
    for (const auto q : kLive) {
        for (const float driveDb : {0.0f, 6.0f, 18.0f}) {
            const std::vector<float> cap = renderLive(disperserKick(32, driveDb), q, 36, 127, 150.0, kSr, 64);
            for (const int stages : {33, 128}) {
                INFO("quality " << qualityName(q) << " drive " << driveDb << " stages " << stages);
                CHECK(sameBytes(renderLive(disperserKick(stages, driveDb), q, 36, 127, 150.0, kSr, 64), cap));
            }
        }
    }
    CHECK_FALSE(sameBytes(renderLive(disperserKick(128), RenderQuality::Reference, 36, 127, 150.0, kSr, 64),
                          renderLive(disperserKick(32), RenderQuality::Reference, 36, 127, 150.0, kSr, 64)));
}

TEST_CASE("disperser cap: a layout rejected at the requested stages stays rejected live", "[p4-eng-001][fast][live][disperser][probe]") {
    // The exception to the case above (D-446). Two tanh passes behind a disperser at mix 0.05: the
    // bound of 128 stages makes the layout rule drop the second pass, the bound of 32 does not. The
    // live graph keeps the description's chain, the one Reference runs, so the 128-stage kick is the
    // 32-stage kick with one pass, not with two.
    auto kick = [](int stages, int passes) {
        ParamValues v = disperserKick(stages, 2.0f);
        v.set(fx(Fx::Disperser, 5), 0.05f);
        v.set(pid::shaper(0, pid::ShaperSlot::Type), 1.0f); // tanh
        v.set(pid::shaper(0, pid::ShaperSlot::Passes), static_cast<float>(passes));
        return v;
    };
    const GraphDesc d32 = describeGraph(kick(32, 2).quantised(), CurveSet{});
    const GraphDesc d128 = describeGraph(kick(128, 2).quantised(), CurveSet{});
    CHECK((d32.issues & kIssueLayoutRejected) == 0u);
    CHECK((d128.issues & kIssueLayoutRejected) != 0u);
    CHECK((d128.warnings & kWarnLiveStagesReduced) != 0u);
    REQUIRE(d32.at(Route::Punch, 1).kind == BlockKind::ShaperGroup);
    CHECK(d32.at(Route::Punch, 1).passes == 2);
    CHECK(d128.at(Route::Punch, 1).passes == 1);
    for (const auto q : kLive) {
        const std::vector<float> asked = renderLive(kick(128, 2), q, 36, 127, 150.0, kSr, 64);
        const std::vector<float> two = renderLive(kick(32, 2), q, 36, 127, 150.0, kSr, 64);
        REQUIRE(asked.size() == two.size());
        float worst = 0.0f;
        for (std::size_t i = 0; i < two.size(); ++i) worst = std::max(worst, std::abs(asked[i] - two[i]));
        INFO("quality " << qualityName(q) << " largest difference to two passes " << worst);
        CHECK(worst > 0.05f); // 0.116
        CHECK(sameBytes(asked, renderLive(kick(32, 1), q, 36, 127, 150.0, kSr, 64)));
    }
}

TEST_CASE("disperser cap: bound, latency and hold use the stages that run", "[p4-eng-001][fast][live][disperser][probe]") {
    auto configured = [](RenderQuality q, int stages) {
        auto g = std::make_unique<LayerGraph>();
        g->prepare(kSr, 32, q);
        const ParamValues v = disperserKick(stages).quantised();
        g->configure(v, CurveSet{}, describeGraph(v, CurveSet{}), 36);
        return g;
    };
    for (const auto q : kAll) {
        const auto g32 = configured(q, 32), g128 = configured(q, 128);
        INFO("quality " << qualityName(q) << " bounds " << g32->outputBound() << " " << g128->outputBound());
        CHECK(g128->latency() == g32->latency());
        CHECK(g128->holdSamples() == g32->holdSamples());
        CHECK(g128->segmentFactor(Route::Punch) >= g32->segmentFactor(Route::Punch));
        if (q != RenderQuality::Reference) CHECK(g128->outputBound() == g32->outputBound());
    }
    // The description itself keeps the bound of the requested count, which is what Reference runs.
    const ParamValues v32 = disperserKick(32).quantised(), v128 = disperserKick(128).quantised();
    CHECK(describeGraph(v128, CurveSet{}).at(Route::Punch, 0).bound > describeGraph(v32, CurveSet{}).at(Route::Punch, 0).bound);
}

TEST_CASE("disperser cap: with no shaper behind it the bus clipper judges the stages that run",
          "[p4-eng-001][fast][live][disperser][probe]") {
    // disperserKick() has a tanh behind the disperser, and a tanh bounds its output whatever comes in:
    // a live bound taken at the requested stages does not show there. Here the disperser's bound is the
    // punch chain's output bound and reaches the bus clipper, whose 4x or 8x follows from it (D-254).
    auto kick = [](int stages) {
        ParamValues v = disperserKick(stages);
        v.set(pid::shaper(0, pid::ShaperSlot::Enabled), 0.0f);
        v.set(fx(Fx::Disperser, 5), 0.05f); // 32 stages leave the clipper at 4x, 128 would ask for 8x
        v.set(fx(Fx::BusClip, pid::kBusClipDrive), 0.0f);
        return v;
    };
    auto bound = [&](RenderQuality q, int stages) {
        auto g = std::make_unique<LayerGraph>();
        g->prepare(kSr, 32, q);
        const ParamValues v = kick(stages).quantised();
        g->configure(v, CurveSet{}, describeGraph(v, CurveSet{}), 36);
        return g->outputBound();
    };
    // Controls: Reference runs the requested stages, and there the two counts lie on either
    // side of the clipper's switch at 0 dB of drive: a bus bound of 2 x 10^(3/20) = 2.825 (D-249).
    constexpr double kSwitch = KickVoice::kBusPeakAllowance * km::dsp::kLiveHqGainThreshold;
    REQUIRE(bound(RenderQuality::Reference, 32) < kSwitch);
    REQUIRE(bound(RenderQuality::Reference, 128) > kSwitch);
    REQUIRE(makeVoice(kick(32), RenderQuality::Live, 36, 127, 150.0, kSr)->clipOversampling() == 4);
    ParamValues louder = kick(32); // and the voice does read the bound: 3.58 at 32 stages and mix 0.1
    louder.set(fx(Fx::Disperser, 5), 0.1f);
    REQUIRE(makeVoice(louder, RenderQuality::Live, 36, 127, 150.0, kSr)->clipOversampling() == 8);

    for (const auto q : kLive) {
        const double b32 = bound(q, 32);
        const std::vector<float> cap = renderLive(kick(32), q, 36, 127, 150.0, kSr, 64);
        const int factor = makeVoice(kick(32), q, 36, 127, 150.0, kSr)->clipOversampling();
        for (const int stages : {33, 128}) {
            INFO("quality " << qualityName(q) << " stages " << stages << " bound at 32 stages " << b32);
            CHECK(bound(q, stages) == b32);
            CHECK(makeVoice(kick(stages), q, 36, 127, 150.0, kSr)->clipOversampling() == factor);
            CHECK(sameBytes(renderLive(kick(stages), q, 36, 127, 150.0, kSr, 64), cap));
        }
    }
}

TEST_CASE("disperser stage changes between note-ons leave no trace", "[p4-eng-001][fast][live][disperser][probe]") {
    // One voice through a sequence of stage counts, a kick at a time; each kick must be the fresh
    // voice's, whatever the core ran before and whatever the host block size.
    constexpr std::array<int, 6> kSequence{128, 1, 33, 32, 64, 8};
    for (const auto q : kAll) {
        const auto voiceHeap = std::make_unique<KickVoice>(); // 0.8 MB: too large for a 1 MB stack
        KickVoice& voice = *voiceHeap;
        voice.prepare(kSr, 1031, q);
        voice.setTempo(150.0);
        std::size_t block = 1;
        for (const int stages : kSequence) {
            const ParamValues v = disperserKick(stages);
            const std::vector<float> fresh = renderLive(v, q, 36, 127, 150.0, kSr, 64);
            voice.setParams(v);
            voice.noteOn(36, 127);
            std::vector<float> x(fresh.size());
            for (std::size_t i = 0; i < x.size(); i += block) voice.process(x.data() + i, std::min(block, x.size() - i));
            // Let the kick finish: an unfinished one would be faded into the next, by design.
            std::vector<float> rest(4096);
            voice.process(rest.data(), rest.size());
            INFO("quality " << qualityName(q) << " stages " << stages << " block " << block);
            REQUIRE_FALSE(voice.isActive());
            CHECK(sameBytes(x, fresh));
            block = block == 1 ? 17 : block == 17 ? 64 : block == 64 ? 1031 : 1;
        }
    }
}

// ------------------------------------------------------------------------------- bell bound cache

TEST_CASE("the voice's bell cache never changes a kick", "[p4-eng-001][fast][live][bell-bound][probe]") {
    // A voice that has seen many snapshots (its cache is warm) against a fresh voice, bit for bit:
    // bells changed while off, switched back, moved, set out of range, minus zero gain, reset() and a
    // second prepare() between, setParams before the first prepare().
    std::mt19937 rng(771u);
    const auto warmHeap = std::make_unique<KickVoice>(); // 0.8 MB: too large for a 1 MB stack
    KickVoice& warm = *warmHeap;
    ParamValues v;
    v.set(pid::kVoiceLengthSec, 0.15f);
    for (std::uint32_t g = 0; g < 2; ++g) {
        v.set(pid::shaper(g, pid::ShaperSlot::Enabled), 1.0f);
        v.set(pid::shaper(g, pid::ShaperSlot::Route), static_cast<float>(g == 0 ? Route::Tail : Route::Bus));
        v.set(pid::shaper(g, pid::ShaperSlot::Position), 3.0f);
    }
    warm.setParams(v); // before prepare
    warm.prepare(kSr, 256, RenderQuality::Live);
    warm.setTempo(150.0);
    const std::array<float, 6> odd{-0.0f, 0.0f, 1.0e9f, -1.0e9f, 1.0e-30f, 0.5f};
    int graphOn = 0;
    for (int round = 0; round < 40; ++round) {
        for (int k = 0; k < 4; ++k) {
            const auto b = static_cast<std::uint32_t>(rng() % 6u);
            switch (rng() % 5u) {
            case 0: v.set(pid::bell(b, BellSlot::Enabled), static_cast<float>(rng() % 2u)); break;
            case 1: v.set(pid::bell(b, BellSlot::Type), static_cast<float>(rng() % 7u)); break;
            case 2: v.set(pid::bell(b, BellSlot::Freq), 30.0f + static_cast<float>(rng() % 4000u)); break;
            case 3: v.set(pid::bell(b, BellSlot::Gain), odd[rng() % odd.size()]); break;
            default: v.set(pid::bell(b, BellSlot::Q), odd[rng() % odd.size()]); break;
            }
            v.set(pid::bell(b, BellSlot::Route), static_cast<float>(rng() % 2u ? Route::Tail : Route::Bus));
            warm.setParams(v); // several snapshots per note, only the last one sounds
        }
        if (round == 13) warm.reset();
        if (round == 26) {
            warm.prepare(kSr, 256, RenderQuality::Live);
            warm.setTempo(150.0);
        }
        warm.noteOn(36, 127);
        const std::vector<float> fresh = renderLive(v, RenderQuality::Live, 36, 127, 150.0, kSr, 64);
        std::vector<float> x(fresh.size() + 4096);
        for (std::size_t i = 0; i < x.size(); i += 64) warm.process(x.data() + i, std::min<std::size_t>(64, x.size() - i));
        x.resize(fresh.size());
        INFO("round " << round);
        CHECK(sameBytes(x, fresh));
        graphOn += describeGraph(v.quantised(), CurveSet{}).activeCount(Route::Tail) > 1 ? 1 : 0;
    }
    CHECK(graphOn > 10); // bells really ran
}

TEST_CASE("a copied or cleared bell cache is independent and empty", "[p4-eng-001][fast][live][bell-bound][probe]") {
    ParamValues v;
    for (std::uint32_t b = 0; b < pid::kNumEqBells; ++b) {
        v.set(pid::bell(b, BellSlot::Enabled), 1.0f);
        v.set(pid::bell(b, BellSlot::Gain), 6.0f);
    }
    ParamValues q = v.quantised();
    constexpr std::uint32_t kEvery = (1u << pid::kNumEqBells) - 1u;
    BellBoundCache a;
    (void)describeGraph(q, CurveSet{}, a);
    CHECK(a.lastEvaluated == kEvery);
    const BellBoundCache copy = a;
    a = BellBoundCache{};
    (void)describeGraph(q, CurveSet{}, a);
    CHECK(a.lastEvaluated == kEvery); // cleared: nothing remembered
    BellBoundCache c = copy;
    (void)describeGraph(q, CurveSet{}, c);
    CHECK(c.lastEvaluated == 0u); // the copy kept everything
    // An all-zero field set is a real key, not "empty": a cache may not confuse the two.
    BellBoundCache zero;
    zero.entries[0].bound = 0.0f;
    CHECK(std::bit_cast<std::uint32_t>(describeGraph(q, CurveSet{}, zero).at(Route::Tail, 0).bound) ==
          std::bit_cast<std::uint32_t>(describeGraph(q, CurveSet{}).at(Route::Tail, 0).bound));
}
