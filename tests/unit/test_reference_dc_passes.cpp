// D-265 step 4b (review round 1 of PR #40, finding 1): the DC passes after the true-peak limiter run
// only where the limiter made DC the contract can read, and they cost the kick nothing else.
//
// Each case compares the reference renderer with the single-limiter chain written out here from the
// public blocks: voice timbre at Reference quality, zero-phase subsonic removal (step 1b), normaliser,
// playback gain (option), one true-peak limiter, latency trim. That is the renderer without step 4b.
// The rules:
//   1. A limited clean kick (sine tails, no DC to read) takes no pass: it is that chain bit for bit.
//   2. Where passes run, the fundamental of the tail stays within 0.3 dB of that chain's at C1 and
//      F1. The bound holds the price of removing limiter-made DC (an asymmetric waveform loses that
//      offset and the limiter then takes slightly more on one side: 0.24 dB on asym_diode_dc at a -6
//      dBTP ceiling). A low-pass of the kick run several times cost 0.5 to 2.2 dB.
//   3. No pass raises the D-260 reading: the delivered DC after 100 ms is at most that chain's.
// The DC meter is the D-260 one (RenderInvariants.h); the rest only uses the public API.

#include "AllocCounter.h"
#include "PresetCorpus.h"
#include "RenderInvariants.h"

#include "dsp/Loudness.h"
#include "dsp/NonlinearStage.h"
#include "dsp/TruePeak.h"
#include "dsp/WindowedDc.h"
#include "dsp/ZeroPhaseSubsonic.h"
#include "engine/DcPasses.h"
#include "engine/KickVoice.h"
#include "engine/ParamIds.h"
#include "engine/ReferenceRenderer.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstring>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

namespace {

using km::dsp::RenderQuality;
using km::engine::KickVoice;
using km::engine::ParamValues;
using km::engine::ReferenceRenderer;
using km::engine::RenderOptions;
using km::engine::RenderReport;
using km::engine::RenderRequest;
namespace pid = km::engine::pid;
namespace inv = km::test::inv;

struct Rendered {
    std::vector<float> x;
    RenderReport r;
};

Rendered render(const ParamValues& v, int note, double ceilingDb, bool playback, double sr = 48000.0) {
    ReferenceRenderer rr;
    RenderRequest rq;
    rq.note = note;
    rq.velocity = 127;
    rq.bpm = 150.0;
    rq.sampleRate = sr;
    RenderOptions o;
    o.ceilingDb = ceilingDb;
    o.applyPlaybackGain = playback;
    Rendered out;
    REQUIRE(rr.render(v, rq, out.x, &out.r, o));
    return out;
}

/// The renderer without its post-limiter DC passes, from the public blocks (512-sample chunks).
std::vector<float> singleLimiterChain(const ParamValues& v, int note, double ceilingDb, bool playback, std::size_t n,
                                      double sr = 48000.0) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(sr, 512, RenderQuality::Reference);
    voice->setParams(v);
    voice->setTempo(150.0);
    voice->noteOn(note, 127);
    km::dsp::TruePeakLimiter lim;
    lim.prepare(sr, 512);
    lim.reset();
    lim.setCeilingDb(ceilingDb);
    const auto lat = static_cast<std::size_t>(lim.latencySamples());
    std::vector<float> w(n + lat, 0.0f);
    for (std::size_t i = 0; i < w.size(); i += 512) voice->processTimbre(w.data() + i, std::min<std::size_t>(512, w.size() - i));
    km::dsp::ZeroPhaseSubsonic subsonic;
    subsonic.prepare(sr, n);
    subsonic.process(w.data(), n, n, std::max(1.0, KickVoice::kEndFadeSeconds * sr));
    if (v.getBool(pid::fx(pid::Fx::Output, pid::kFxEnabled))) {
        km::dsp::LoudnessNormaliser norm;
        norm.prepare(sr, 512);
        norm.reset();
        norm.setTargetLufs(v.get(pid::fx(pid::Fx::Output, 2)));
        for (std::size_t i = 0; i < n; i += 512) norm.analyse(w.data() + i, std::min<std::size_t>(512, n - i));
        norm.process(w.data(), w.size());
    }
    if (playback) {
        const float g = voice->playbackGain();
        for (auto& s : w) s *= g;
    }
    for (std::size_t i = 0; i < w.size(); i += 512) lim.process(w.data() + i, std::min<std::size_t>(512, w.size() - i));
    return {w.begin() + static_cast<std::ptrdiff_t>(lat), w.begin() + static_cast<std::ptrdiff_t>(lat + n)};
}

bool sameBits(const std::vector<float>& a, const std::vector<float>& b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
}

/// Amplitude of x at f over [a, b) by correlation (a rotating phasor, no trig per sample).
double amplitudeAt(const std::vector<float>& x, double sr, double f, std::size_t a, std::size_t b) {
    const std::complex<double> step = std::polar(1.0, -2.0 * std::numbers::pi * f / sr);
    std::complex<double> ph = std::polar(1.0, -2.0 * std::numbers::pi * f * static_cast<double>(a) / sr), acc = 0.0;
    for (std::size_t i = a; i < b; ++i) {
        acc += static_cast<double>(x[i]) * ph;
        ph *= step;
    }
    return 2.0 * std::abs(acc) / static_cast<double>(b - a);
}

/// The tail's fundamental: the strongest frequency from 15 to 130 Hz (0.25 Hz grid) of `ref` over
/// [150 ms, end - 6 ms). Returns false when that window is under 50 ms or the tail is silent.
bool fundamental(const std::vector<float>& ref, double sr, double& f, std::size_t& a, std::size_t& b) {
    a = static_cast<std::size_t>(0.15 * sr);
    const auto guard = static_cast<std::size_t>(0.006 * sr);
    if (ref.size() < a + guard + static_cast<std::size_t>(0.05 * sr)) return false;
    b = ref.size() - guard;
    double best = 0.0;
    for (double g = 15.0; g <= 130.0; g += 0.25) {
        const double am = amplitudeAt(ref, sr, g, a, b);
        if (am > best) {
            best = am;
            f = g;
        }
    }
    return best > 1e-4;
}

const ParamValues& fixture(const char* name) {
    const km::test::CorpusEntry* e = km::test::findEntry(name);
    REQUIRE(e != nullptr);
    return e->effective;
}

} // namespace

TEST_CASE("reference DC passes: a limited clean kick takes none and is the single limiter's output, bit for bit",
          "[p1-eng-008][fast]") {
    for (const char* name : {"decay_short_sine", "layer_tail_sine_beats", "layer_rumble_fixed_c1", "layer_tick_saw"})
        for (const int note : {24, 29, 36})
            for (const bool playback : {false, true}) {
                INFO(name << " note " << note << " playback gain " << playback);
                const ParamValues& v = fixture(name);
                const Rendered got = render(v, note, -6.0, playback);
                REQUIRE(got.r.maxGainReductionDb > 1.0); // precondition: the limiter works here
                const std::vector<float> single = singleLimiterChain(v, note, -6.0, playback, got.x.size());
                REQUIRE(inv::dcAfter100ms(single, 48000.0) < 1e-4); // precondition: nothing to remove
                CHECK(got.r.dcPasses == 0);
                CHECK(sameBits(got.x, single));
            }
}

TEST_CASE("reference DC passes: the fundamental of a limited render at C1 and F1 stays within 0.3 dB of the single limiter's",
          "[p1-eng-008][fast]") {
    constexpr double kBoundDb = 0.3;
    int compared = 0, limited = 0, passed = 0;
    for (const char* name : {"all_layers_default", "layer_tail_sine_beats", "layer_rumble_fixed_c1", "asym_diode_dc",
                             "heavy_drive_chain", "effects_all_on", "reverb_fdn_long", "retrig_hits_repitch"})
        for (const int note : {24, 29})
            for (const double ceiling : {-0.1, -6.0})
                for (const bool playback : {false, true}) {
                    INFO(name << " note " << note << " ceiling " << ceiling << " playback gain " << playback);
                    const ParamValues& v = fixture(name);
                    const Rendered got = render(v, note, ceiling, playback);
                    if (!(got.r.maxGainReductionDb > 0.0)) continue;
                    ++limited;
                    const std::vector<float> single = singleLimiterChain(v, note, ceiling, playback, got.x.size());
                    double f = 0.0;
                    std::size_t a = 0, b = 0;
                    if (!fundamental(single, 48000.0, f, a, b)) continue;
                    ++compared;
                    const double changeDb = 20.0 * std::log10(amplitudeAt(got.x, 48000.0, f, a, b) / amplitudeAt(single, 48000.0, f, a, b));
                    INFO("fundamental " << f << " Hz, change " << changeDb << " dB");
                    CHECK(std::abs(changeDb) <= kBoundDb);
                    CHECK(got.r.dcPasses <= 3);
                    CHECK((got.r.dcPasses == 0) == sameBits(got.x, single)); // no pass: the single limiter's bits
                    passed += got.r.dcPasses > 0 ? 1 : 0;
                }
    CHECK(limited >= 40); // the case is not vacuous: most of these renders are limited
    CHECK(compared >= 30);
    CHECK(passed >= 4); // and some of them take a DC pass (asym_diode_dc, heavy_drive_chain)
}

TEST_CASE("reference DC passes: no pass raises the D-260 reading", "[p1-eng-008][fast]") {
    int limited = 0;
    for (const auto& e : km::test::corpus()) {
        if (!e.fixture) continue;
        for (const int note : {29, 43})
            for (const double ceiling : {-0.1, -6.0})
                for (const bool playback : {false, true}) {
                    INFO(e.name << " note " << note << " ceiling " << ceiling << " playback gain " << playback);
                    const Rendered got = render(e.effective, note, ceiling, playback);
                    if (!(got.r.maxGainReductionDb > 0.0)) continue;
                    ++limited;
                    const std::vector<float> single = singleLimiterChain(e.effective, note, ceiling, playback, got.x.size());
                    const double before = inv::dcAfter100ms(single, 48000.0), after = inv::dcAfter100ms(got.x, 48000.0);
                    INFO("D-260 single limiter " << before << ", delivered " << after);
                    CHECK(after <= before);
                    CHECK((got.r.dcPasses == 0) == sameBits(got.x, single));
                    if (got.r.dcPasses > 0) CHECK(after < before);
                }
    }
    CHECK(limited >= 60);
}

TEST_CASE("reference DC passes: the gate at 2.5e-4 is pinned by a kick that reads 3.07e-4 after the limiter",
          "[p1-eng-008][fast]") {
    // asym_diode_dc at F1 and -0.1 dBTP: between the gate and the 1e-3 rule after the first limiter,
    // so exactly one pass runs and removes the reading (a gate moved toward 1e-3 skips it).
    // At Bias 0: the kick the case was made for. The fixture stores 0.7, which sounds since D-646.
    ParamValues v = fixture("asym_diode_dc");
    v.set(km::engine::pid::shaper(0, km::engine::pid::ShaperSlot::Bias), 0.0f);
    bool sawBand = false;
    for (const bool playback : {false, true}) {
        INFO("playback gain " << playback);
        const Rendered got = render(v, 29, -0.1, playback);
        REQUIRE(got.r.maxGainReductionDb > 0.0);
        const std::vector<float> single = singleLimiterChain(v, 29, -0.1, playback, got.x.size());
        const double first = inv::dcAfter100ms(single, 48000.0);
        INFO("D-260 after the first limiter " << first << ", delivered " << inv::dcAfter100ms(got.x, 48000.0));
        if (first < 2.5e-4 || first >= 1e-3) continue;
        sawBand = true;
        CHECK(got.r.dcPasses == 1);
        CHECK(inv::dcAfter100ms(got.x, 48000.0) < 1e-6);
    }
    CHECK(sawBand); // the fixture still reads inside (2.5e-4, 1e-3) for at least one product
}

TEST_CASE("reference DC passes: a pass that does not lower the reading is undone, bit for bit, and not counted",
          "[p1-eng-008][fast]") {
    // No legal render reaches the undo branch, so this drives engine/DcPasses.h with a stub limiter
    // step: a pure delay of `lat` samples that adds an offset after 100 ms, chosen per call.
    const double sr = 48000.0;
    const std::size_t n = 24000, lat = 75, total = n + 4 * lat;
    auto makeKick = [&] {
        std::vector<float> w(total, 0.0f);
        for (std::size_t i = 1; i + 1 < n; ++i) {
            const double t = static_cast<double>(i) / sr;
            w[lat + i] = static_cast<float>(std::exp(-4.0 * t) * (0.8 * std::sin(2.0 * std::numbers::pi * 43.65 * t) + 0.01));
        }
        return w;
    };
    auto stub = [&](std::vector<float>& w, const std::vector<double>& offsets, int& calls) {
        return [&w, &offsets, &calls, lat, n, sr](std::size_t from) {
            const double offset = offsets[static_cast<std::size_t>(std::min<int>(calls, static_cast<int>(offsets.size()) - 1))];
            ++calls;
            for (std::size_t i = n; i-- > 0;) {
                const double extra = i >= km::dsp::WindowedDc::startIndex(sr) && i + 1 < n ? offset : 0.0;
                w[from + lat + i] = static_cast<float>(static_cast<double>(w[from + i]) + extra);
            }
            return 1.0; // the stub "reduced gain"
        };
    };
    std::vector<float> kept;
    kept.reserve(total);
    SECTION("the first pass makes DC worse: undone, the kick is the one before it, 0 passes") {
        std::vector<float> w = makeKick();
        const std::vector<float> before(w.begin() + lat, w.begin() + lat + n);
        const double dc0 = km::dsp::WindowedDc::read(before.data(), n, sr);
        REQUIRE(std::abs(dc0) >= km::engine::dcpass::kTarget);
        const std::vector<double> offsets{0.05}; // after the removal, +0.05: worse than dc0
        int calls = 0;
        const auto r = km::engine::dcpass::run(w.data(), lat, n, lat, sr, 240.0, 0.5, kept, stub(w, offsets, calls));
        CHECK(calls == 1);
        CHECK(r.passes == 0);
        CHECK(r.start == lat);
        CHECK(r.reductionDb == 0.5); // the undone pass's reduction is not reported
        CHECK(std::memcmp(w.data() + lat, before.data(), n * sizeof(float)) == 0);
    }
    SECTION("the first pass helps, the second makes it worse: one pass kept, the kick after it") {
        std::vector<float> w = makeKick();
        const std::vector<double> offsets{6e-4, 0.05}; // pass 1 leaves 6e-4 (lower, still over the gate)
        int calls = 0;
        const auto r = km::engine::dcpass::run(w.data(), lat, n, lat, sr, 240.0, 0.5, kept, stub(w, offsets, calls));
        CHECK(calls == 2);
        CHECK(r.passes == 1);
        CHECK(r.start == 2 * lat);
        // The kept kick is the first pass's output: its reading is the stub's 6e-4 offset, not 0.05.
        const double kept1 = km::dsp::WindowedDc::read(w.data() + r.start, n, sr);
        CHECK(std::abs(kept1 - 6e-4) < 1e-6);
        // Bit for bit: equal to running the stub once (first pass) by hand from the same kick.
        std::vector<float> hand = makeKick();
        km::dsp::WindowedDc::remove(hand.data() + lat, n, sr, 240.0, km::dsp::WindowedDc::read(hand.data() + lat, n, sr));
        int handCalls = 0;
        const std::vector<double> first{6e-4};
        stub(hand, first, handCalls)(lat);
        CHECK(std::memcmp(w.data() + r.start, hand.data() + 2 * lat, n * sizeof(float)) == 0);
    }
    SECTION("no allocation inside a pass when the undo copy has capacity") {
        std::vector<float> w = makeKick();
        const std::vector<double> offsets{0.05};
        int calls = 0;
        auto step = stub(w, offsets, calls);
        const long b = km::test::audioThreadAllocations();
        {
            km::test::AudioThreadScope audio;
            km::engine::dcpass::run(w.data(), lat, n, lat, sr, 240.0, 0.5, kept, step);
        }
        if (km::test::allocCounterActive()) CHECK(km::test::audioThreadAllocations() == b);
    }
}
