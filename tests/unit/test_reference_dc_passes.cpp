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

#include "PresetCorpus.h"
#include "RenderInvariants.h"

#include "dsp/Loudness.h"
#include "dsp/NonlinearStage.h"
#include "dsp/TruePeak.h"
#include "dsp/ZeroPhaseSubsonic.h"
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
                CHECK(sameBits(got.x, single));
            }
}

TEST_CASE("reference DC passes: the fundamental of a limited render at C1 and F1 stays within 0.3 dB of the single limiter's",
          "[p1-eng-008][fast]") {
    constexpr double kBoundDb = 0.3;
    int compared = 0, limited = 0;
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
                }
    CHECK(limited >= 40); // the case is not vacuous: most of these renders are limited
    CHECK(compared >= 30);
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
                }
    }
    CHECK(limited >= 60);
}
