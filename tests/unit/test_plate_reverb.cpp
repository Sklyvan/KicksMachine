// PlateReverb (feature P3-DSP-017): Dattorro plate as an alternative colour, RT60 accuracy and a
// smooth decay; Reverb selects FDN or plate with a click-free crossfade. BRIEF 6.1,
// DECISIONS D-073 and D-074.
#include "dsp/PlateReverb.h"
#include "dsp/Reverb.h"
#include "ReverbUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

std::unique_ptr<PlateReverb> makePlate(double sr, float t60, float hfRatio = 1.0f, float depthMs = 0.5f,
                                       int maxBlock = 1031) {
    auto p = std::make_unique<PlateReverb>();
    p->prepare(sr, maxBlock);
    p->setDecay(t60);
    p->setHfDamping(hfRatio);
    p->setModulation(depthMs, 1.0f);
    p->setMix(1.0f);
    p->reset();
    return p;
}

/// Largest rise (dB) of the 20 ms RMS envelope from one window to the next, after the envelope
/// peak and while it is above -60 dB re that peak. A smooth decay never jumps back up.
double maxEnvelopeRiseDb(const std::vector<float>& h, double sr) {
    const auto w = static_cast<std::size_t>(0.02 * sr);
    std::vector<double> env;
    for (std::size_t i = 0; i + w <= h.size(); i += w) env.push_back(rmsDb(h, i, i + w));
    const auto peak = static_cast<std::size_t>(std::max_element(env.begin(), env.end()) - env.begin());
    double rise = 0.0;
    for (std::size_t i = peak + 1; i < env.size() && env[i] > env[peak] - 60.0; ++i)
        rise = std::max(rise, env[i] - env[i - 1]);
    return rise;
}

std::vector<float> sine(double sr, double f, double seconds, float amp) {
    std::vector<float> x(static_cast<std::size_t>(seconds * sr));
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * f * static_cast<double>(i) / sr));
    return x;
}

} // namespace

TEST_CASE("PlateReverb: RT60 within 10% of the target and a smooth decay", "[plate][rt60]") {
    struct Case {
        double sr;
        float t60;
        float depth;
    };
    for (const Case c : {Case{48000.0, 1.2f, 0.5f}, Case{96000.0, 2.5f, 0.0f}, Case{44100.0, 6.0f, 0.5f}}) {
        auto p = makePlate(c.sr, c.t60, 1.0f, c.depth);
        const auto h = impulseResponse(*p, static_cast<std::size_t>((1.5 * c.t60 + 0.3) * c.sr), 64);
        const auto fit = fitDecay(h, c.sr);
        const double rise = maxEnvelopeRiseDb(h, c.sr);
        INFO("target " << c.t60 << " s at " << c.sr << " Hz: measured " << fit.t60 << " s, EDC deviation "
                       << fit.maxDevDb << " dB, envelope rise " << rise << " dB");
        CHECK(std::abs(fit.t60 / c.t60 - 1.0) < 0.10);
        CHECK(fit.maxDevDb < 1.5); // single slope: no double decay
        CHECK(rise < 3.0);         // no flutter or late bursts
        CHECK(allFinite(h));
    }
}

TEST_CASE("PlateReverb: damping keeps the low band and shortens the high band", "[plate][rt60]") {
    auto p = makePlate(48000.0, 2.5f, 0.3f);
    const auto h = impulseResponse(*p, static_cast<std::size_t>(4.0 * 48000.0), 64);
    const auto lo = fitDecay(bandPass(h, 48000.0, 250.0, 1.4), 48000.0);
    const auto hi = fitDecay(bandPass(h, 48000.0, 6000.0, 1.4), 48000.0);
    INFO("250 Hz " << lo.t60 << " s, 6 kHz " << hi.t60 << " s");
    CHECK(std::abs(lo.t60 / 2.5 - 1.0) < 0.10);
    CHECK(hi.t60 < 0.6 * lo.t60);
}

TEST_CASE("PlateReverb: robust, bounded, block-size and sample-rate invariant", "[plate][robust]") {
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        const auto x = noise(static_cast<std::size_t>(0.3 * sr), 0.5f, 5u);
        auto ref = makePlate(sr, 1.5f);
        const auto y0 = processChunked(*ref, x, 1);
        for (std::size_t block : {17u, 64u, 1031u}) {
            auto p = makePlate(sr, 1.5f);
            INFO("sr " << sr << " block " << block);
            CHECK(maxAbsDiff(processChunked(*p, x, block), y0) == 0.0f);
        }
    }
    for (float level : {1e6f, 1e-30f, 1e-40f, 0.0f}) {
        auto p = makePlate(48000.0, PlateReverb::kMaxDecay);
        const auto y = processChunked(*p, std::vector<float>(48000, level), 64);
        INFO("level " << level);
        CHECK(allFinite(y));
        if (level == 0.0f) CHECK(peakAbs(y) == 0.0f);
    }
    auto p = makePlate(192000.0, PlateReverb::kMaxDecay, 1.0f, PlateReverb::kMaxModDepthMs);
    auto x = noise(static_cast<std::size_t>(10.0 * 192000.0), 1.0f, 8u);
    std::fill(x.begin() + 192000, x.end(), 0.0f);
    const auto y = processChunked(*p, x, 512);
    CHECK(allFinite(y));
    CHECK(peakAbs(y) < 100.0f);
    CHECK(std::abs(mean(y, 192000)) < 1e-3);
}

TEST_CASE("Reverb: type switch FDN to plate crossfades without a click", "[reverb][plate]") {
    const double sr = 48000.0;
    const auto x = sine(sr, 100.0, 3.0, 0.5f);
    const auto at = static_cast<std::size_t>(2.0 * sr);
    const auto run = [&](float crossfadeMs, ReverbType from, ReverbType to) {
        Reverb r;
        r.prepare(sr, 64);
        r.setDecay(1.0f);
        r.setHfDamping(0.5f);
        r.setMix(1.0f);
        r.setCrossfadeMs(crossfadeMs);
        r.setType(from);
        r.reset();
        std::vector<float> y = x;
        for (std::size_t i = 0; i < y.size(); i += 64) {
            if (i == at) r.setType(to);
            r.process(y.data() + i, std::min<std::size_t>(64, y.size() - i));
        }
        return y;
    };
    const auto win = static_cast<std::size_t>(0.1 * sr);
    for (auto [from, to] : {std::pair{ReverbType::Fdn, ReverbType::Plate}, std::pair{ReverbType::Plate, ReverbType::Fdn}}) {
        const auto y = run(Reverb::kDefaultCrossfadeMs, from, to);
        // Steady state is a 100 Hz sine from either engine: its second difference is tiny. A
        // step or a kink at the switch would be orders of magnitude larger.
        const double steady = std::max(maxSecondDiff(y, at - 3 * win, at - win), maxSecondDiff(y, y.size() - 2 * win, y.size()));
        const double sw = maxSecondDiff(y, at - win / 10, at + 2 * win);
        const auto hard = run(0.0f, from, to);
        const double swHard = maxSecondDiff(hard, at - win / 10, at + 2 * win);
        INFO("from " << static_cast<int>(from) << ": steady " << steady << ", switch " << sw << ", hard switch " << swHard);
        CHECK(allFinite(y));
        CHECK(sw < 2.0 * steady);
        CHECK(swHard > 10.0 * steady); // the metric does see a click when there is no crossfade
    }
}

TEST_CASE("Reverb: setters reach both engines and the inactive engine costs nothing", "[reverb]") {
    Reverb r;
    r.prepare(48000.0, 64);
    r.setType(ReverbType::Plate);
    r.setDecay(2.0f);
    r.setMix(1.0f);
    r.reset();
    CHECK(r.type() == ReverbType::Plate);
    CHECK_FALSE(r.crossfading());
    const auto h = impulseResponse(r, static_cast<std::size_t>(3.5 * 48000.0), 64);
    const auto fit = fitDecay(h, 48000.0);
    INFO("plate through Reverb: " << fit.t60 << " s");
    CHECK(std::abs(fit.t60 / 2.0 - 1.0) < 0.10);
}

TEST_CASE("PlateReverb: RT60 within 10% at both ends of the decay range, 44.1 and 192 kHz", "[plate][rt60]") {
    for (double sr : {44100.0, 192000.0}) {
        for (float t60 : {PlateReverb::kMinDecay, PlateReverb::kMaxDecay}) {
            for (float depth : {0.0f, 0.5f}) {
                auto p = makePlate(sr, t60, 1.0f, depth, 512);
                const auto h = impulseResponse(*p, static_cast<std::size_t>(std::max(0.6, 0.75 * t60 + 0.3) * sr), 512);
                const auto fit = fitDecay(h, sr);
                INFO("sr " << sr << " T60 " << t60 << " depth " << depth << ": measured " << fit.t60 << " s");
                CHECK(std::abs(fit.t60 / t60 - 1.0) < 0.10);
            }
        }
    }
}

TEST_CASE("PlateReverb: RT60 within 10% at the minimum decay for every modulation depth, rate and phase", "[plate][rt60]") {
    // The shortest decay is the critical one: a slow or deep modulation moves the tank's modes, and how
    // far depends on where the LFO stands when the kick arrives (evaluation of PR #8, P3-DSP-017).
    double worst = 0.0;
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        for (float depth : {0.0f, 0.25f, 0.5f, 1.0f, PlateReverb::kMaxModDepthMs}) {
            for (float rate : {0.1f, 0.2f, 0.5f, 1.0f, PlateReverb::kMaxModRateHz}) {
                for (double phase : {0.0, 0.25, 0.5, 0.75}) {
                    auto p = makePlate(sr, PlateReverb::kMinDecay, 1.0f, depth, 512);
                    p->setModulation(depth, rate);
                    p->reset();
                    std::vector<float> silence(static_cast<std::size_t>(phase / rate * sr), 0.0f);
                    for (std::size_t i = 0; i < silence.size(); i += 512)
                        p->process(silence.data() + i, std::min<std::size_t>(512, silence.size() - i));
                    const auto h = impulseResponse(*p, static_cast<std::size_t>(0.8 * sr), 512);
                    const double error = fitDecay(h, sr).t60 / PlateReverb::kMinDecay - 1.0;
                    worst = std::max(worst, std::abs(error));
                    INFO("sr " << sr << " depth " << depth << " ms, rate " << rate << " Hz, LFO phase " << phase << ": error "
                               << 100.0 * error << "%");
                    CHECK(std::abs(error) < 0.10);
                }
            }
        }
    }
    std::printf("plate minimum decay %.2f s: worst RT60 error %.1f%%\n", static_cast<double>(PlateReverb::kMinDecay), 100.0 * worst);
}

TEST_CASE("PlateReverb and Reverb: a copy is an independent reverb", "[plate][reverb][copy]") {
    const auto proc = [](auto& r, std::vector<float>& x) { r.process(x.data(), x.size()); };
    CHECK(copyIsIndependent([] { return makePlate(48000.0, 1.5f); }, proc, 4800, 9600));
    // Copied in the middle of a crossfade, with a switch still waiting.
    const auto makeReverb = [] {
        auto r = std::make_unique<Reverb>();
        r->prepare(48000.0, 64);
        r->setDecay(1.0f);
        r->setMix(1.0f);
        r->reset();
        return r;
    };
    const auto procSwitching = [](Reverb& r, std::vector<float>& x) {
        if (r.type() == ReverbType::Fdn && !r.crossfading()) {
            r.setType(ReverbType::Plate);
            r.setType(ReverbType::Fdn); // waits for the first fade
        }
        r.process(x.data(), x.size());
    };
    // 500 warm-up samples end inside the first 960-sample fade.
    CHECK(copyIsIndependent(makeReverb, procSwitching, 500, 9600));
}

TEST_CASE("Reverb: one decay range for both engines, so a type switch keeps the decay", "[reverb][rt60]") {
    static_assert(Reverb::kMinDecay == PlateReverb::kMinDecay && Reverb::kMinDecay >= FdnCore::kMinDecay);
    static_assert(Reverb::kMaxDecay == FdnCore::kMaxDecay && Reverb::kMaxDecay == PlateReverb::kMaxDecay);
    for (ReverbType t : {ReverbType::Fdn, ReverbType::Plate}) {
        Reverb r;
        r.prepare(48000.0, 64);
        r.setType(t);
        r.setDecay(0.1f); // below the shared minimum: both engines clamp to it
        r.setMix(1.0f);
        r.reset();
        const auto h = impulseResponse(r, static_cast<std::size_t>(0.8 * 48000.0), 64);
        const auto fit = fitDecay(h, 48000.0);
        INFO("type " << static_cast<int>(t) << ": RT60 " << fit.t60 << " s for a request of 0.1 s");
        CHECK(std::abs(fit.t60 / Reverb::kMinDecay - 1.0) < 0.10);
    }
}

TEST_CASE("Reverb: a type switch during a running crossfade waits for it and never clicks", "[reverb][plate]") {
    const double sr = 48000.0;
    const auto x = sine(sr, 100.0, 3.0, 0.5f);
    const auto at = static_cast<std::size_t>(2.0 * sr);
    const auto fade = static_cast<std::size_t>(Reverb::kDefaultCrossfadeMs * 1e-3 * sr);
    // Requests at `at`, then a third and two thirds into the running fade, one sample before it
    // ends, or during the deferred second fade. The block size varies so the requests land at
    // different points inside a block.
    struct Case {
        std::vector<std::pair<std::size_t, ReverbType>> requests;
        ReverbType final;
    };
    const std::vector<Case> cases = {
        {{{at, ReverbType::Plate}, {at + fade / 3, ReverbType::Fdn}}, ReverbType::Fdn},
        {{{at, ReverbType::Plate}, {at + fade - 1, ReverbType::Fdn}}, ReverbType::Fdn},
        {{{at, ReverbType::Plate}, {at + fade / 3, ReverbType::Fdn}, {at + 2 * fade / 3, ReverbType::Plate}}, ReverbType::Plate},
        {{{at, ReverbType::Plate}, {at + fade / 3, ReverbType::Fdn}, {at + fade + fade / 2, ReverbType::Plate}}, ReverbType::Plate},
    };
    const auto win = static_cast<std::size_t>(0.1 * sr);
    for (std::size_t block : {std::size_t{1}, std::size_t{37}, std::size_t{64}}) {
        for (std::size_t c = 0; c < cases.size(); ++c) {
            Reverb r;
            r.prepare(sr, 64);
            r.setDecay(1.0f);
            r.setHfDamping(0.5f);
            r.setMix(1.0f);
            r.reset();
            std::vector<float> y = x;
            std::size_t next = 0;
            const auto& reqs = cases[c].requests;
            for (std::size_t i = 0; i < y.size();) {
                // Blocks split at the request points so each request lands on its exact sample.
                std::size_t m = std::min(block, y.size() - i);
                if (next < reqs.size() && reqs[next].first == i) r.setType(reqs[next++].second);
                if (next < reqs.size()) m = std::min(m, reqs[next].first - i);
                r.process(y.data() + i, m);
                i += m;
            }
            const double steady = std::max(maxSecondDiff(y, at - 3 * win, at - win), maxSecondDiff(y, y.size() - 2 * win, y.size()));
            const double sw = maxSecondDiff(y, at - win / 10, at + 3 * win);
            INFO("case " << c << ", block " << block << ": steady " << steady << ", switch " << sw);
            CHECK(allFinite(y));
            CHECK(sw < 2.0 * steady);
            CHECK(r.type() == cases[c].final);
            CHECK_FALSE(r.crossfading());
        }
    }
}

TEST_CASE("Reverb: repeated type switches do not depend on the block size", "[reverb][invariance]") {
    const double sr = 48000.0;
    const auto x = noise(static_cast<std::size_t>(0.5 * sr), 0.5f, 21u);
    // Requests at 4800 (first fade to 5760), 5000 (deferred to 5760) and 6000 (during the second
    // fade, deferred to 6720): multiples of every block size used, so they land on the same sample.
    const std::size_t req[3] = {4800, 5000, 6000};
    const ReverbType to[3] = {ReverbType::Plate, ReverbType::Fdn, ReverbType::Plate};
    const auto run = [&](std::size_t block) {
        Reverb r;
        r.prepare(sr, 128);
        r.setDecay(0.8f);
        r.setMix(1.0f);
        r.reset();
        std::vector<float> y = x;
        std::size_t next = 0;
        for (std::size_t i = 0; i < y.size(); i += block) {
            while (next < 3 && req[next] <= i) r.setType(to[next++]);
            r.process(y.data() + i, std::min(block, y.size() - i));
        }
        CHECK(r.type() == ReverbType::Plate);
        return y;
    };
    const auto ref = run(200);
    for (std::size_t b : {std::size_t{1}, std::size_t{8}, std::size_t{40}, std::size_t{100}}) {
        INFO("block " << b);
        CHECK(maxAbsDiff(run(b), ref) == 0.0f);
    }
}

namespace {

/// Dattorro's plate without any ring: every delay keeps all it was ever given. Slow and plain, to hold the
/// block's shared ring against. No damping, no predelay, fully wet.
std::vector<float> plainPlate(const std::vector<float>& x, double sr, double size, double decay, double depthMs, double bandwidthHz) {
    struct Delay {
        std::vector<double> past;
        std::size_t len;
        double at(std::size_t k) const { return k <= past.size() ? past[past.size() - k] : 0.0; } // before this sample's push
        double tap(std::size_t k) const { return k < past.size() ? past[past.size() - 1 - k] : 0.0; } // after it
    };
    const auto samples = [&](double v) { return static_cast<std::size_t>(std::lround(v * size * sr / 29761.0)); };
    const auto delay = [&](double v) { return Delay{{}, samples(v)}; };
    std::array<Delay, 4> in{delay(142), delay(107), delay(379), delay(277)};
    struct Half {
        Delay ap1, d1, ap2, d2;
        double thiran = 0.0;
    };
    Half l{delay(672), delay(4453), delay(1800), delay(3720)}, r{delay(908), delay(4217), delay(2656), delay(3163)};
    const auto allpass = [](Delay& d, double g, double v) {
        const double out = d.at(d.len), w = v + g * out;
        d.past.push_back(w);
        return out - g * w;
    };
    // The place of the moving tap in float, as in the block: which two samples it lies between hangs on the last bit.
    const auto half = [&](Half& h, double v, double lfo) {
        const float at = static_cast<float>(h.ap1.len) + static_cast<float>(depthMs * 1e-3 * sr) * static_cast<float>(lfo);
        const double pos = static_cast<double>(at), whole = static_cast<double>(std::floor(at - 0.5f)), frac = pos - whole;
        const auto m = static_cast<std::size_t>(whole);
        h.thiran = (1.0 - frac) / (1.0 + frac) * (h.ap1.at(m) - h.thiran) + h.ap1.at(m + 1);
        const double w = v - 0.7 * h.thiran;
        h.ap1.past.push_back(w);
        h.d1.past.push_back(h.thiran + 0.7 * w);
        h.d2.past.push_back(allpass(h.ap2, 0.5, decay * h.d1.tap(h.d1.len)));
    };
    const double bw = 1.0 - std::exp(-2.0 * std::numbers::pi * bandwidthHz / sr);
    std::vector<float> y(x.size());
    double low = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        low += bw * (static_cast<double>(x[i]) - low);
        double v = low;
        for (std::size_t k = 0; k < 4; ++k) v = allpass(in[k], k < 2 ? 0.75 : 0.625, v);
        const double fromR = decay * r.d2.at(r.d2.len), fromL = decay * l.d2.at(l.d2.len);
        const double phase = 2.0 * std::numbers::pi * static_cast<double>(i) / sr; // 1 Hz
        half(l, v + fromR, std::sin(phase));
        half(r, v + fromL, std::cos(phase));
        const auto t = [&](const Delay& d, double tap) { return d.tap(samples(tap)); };
        const double left = t(r.d1, 266) + t(r.d1, 2974) - t(r.ap2, 1913) + t(r.d2, 1996) - t(l.d1, 1990) - t(l.ap2, 187) - t(l.d2, 1066);
        const double right = t(l.d1, 353) + t(l.d1, 3627) - t(l.ap2, 1228) + t(l.d2, 2673) - t(r.d1, 2111) - t(r.ap2, 335) - t(r.d2, 121);
        y[i] = static_cast<float>(0.3 * (left + right));
    }
    return y;
}

} // namespace

TEST_CASE("PlateReverb: the shared ring plays what twelve endless delays play, at every size", "[plate][p4-eng-003][fast]") {
    for (const double sr : {44100.0, 48000.0, 192000.0})
        for (const float size : {0.5f, 0.77f, 1.0f, 1.34f, 1.8f})
            for (const float depthMs : {0.0f, 1.5f}) {
                PlateReverb p;
                p.prepare(sr, 512, 1.8);
                p.setSize(size);
                p.setDecay(3.0f);
                p.setModulation(depthMs, 1.0f);
                p.setMix(1.0f);
                p.reset();
                // Loud to the end, and longer than the ring, so that an overlap of two delays is heard.
                const auto x = noise(PlateReverb::samplesFor(sr, 1.8) * 5 / 4, 0.5f, 7u);
                auto y = x;
                p.process(y.data(), y.size());
                const auto want = plainPlate(x, sr, static_cast<double>(size), static_cast<double>(p.decayGain()), static_cast<double>(depthMs), 12000.0);
                double worst = 0.0;
                for (std::size_t i = 0; i < y.size(); ++i) worst = std::max(worst, static_cast<double>(std::abs(y[i] - want[i])));
                INFO(sr << " Hz, size " << size << ", depth " << depthMs << " ms: largest difference " << worst);
                CHECK(worst < 1e-5);
            }
}
