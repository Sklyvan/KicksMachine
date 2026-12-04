// Review findings 3, 6 and 7: the voice goes idle (voice.length, finished envelopes), finished
// layers stop computing, overlapping note-ons crossfade over voice.declickMs (BRIEF 8, 2 to 5 ms),
// and the playback output never exceeds the fixed safety ceiling.
#include "engine/KickVoice.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

using namespace km::engine;
using pid::Layer;
using pid::LayerSlot;

namespace {
constexpr double kSr = 48000.0;

std::unique_ptr<KickVoice> makeVoice(const ParamValues& v) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512);
    voice->setParams(v);
    voice->setTempo(150.0);
    return voice;
}

std::vector<float> pull(KickVoice& voice, std::size_t n) {
    std::vector<float> x(n);
    for (std::size_t i = 0; i < n; i += 128) voice.process(x.data() + i, std::min<std::size_t>(128, n - i));
    return x;
}

float maxStep(const std::vector<float>& x, std::size_t from, std::size_t to) {
    float m = 0.0f;
    for (std::size_t i = std::max<std::size_t>(from, 1); i < to && i < x.size(); ++i) m = std::max(m, std::abs(x[i] - x[i - 1]));
    return m;
}
} // namespace

TEST_CASE("the default kick goes idle after its envelopes finish", "[voice][idle]") {
    ParamValues v;
    auto voice = makeVoice(v);
    voice->noteOn(41, 127);
    CHECK(voice->isActive());
    CHECK(voice->activeLayerCount() == 2); // punch and tail
    auto head = pull(*voice, static_cast<std::size_t>(0.4 * kSr));
    CHECK(voice->activeLayerCount() == 1); // the punch (300 ms decay) has finished, the tail has not
    auto rest = pull(*voice, static_cast<std::size_t>(1.1 * kSr));
    CHECK_FALSE(voice->isActive()); // tail ends near 0.55 s; DC blocker settled before 1.5 s
    CHECK(voice->activeLayerCount() == 0);
    const auto after = pull(*voice, 4800);
    CHECK(std::all_of(after.begin(), after.end(), [](float s) { return s == 0.0f; }));
}

TEST_CASE("voice.length ends the kick and changes the render", "[voice][idle]") {
    ParamValues v;
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHold), 3000.0f); // a tail longer than both lengths
    v.set(pid::kVoiceLengthSec, 2.0f);
    auto longVoice = makeVoice(v);
    longVoice->noteOn(41, 127);
    const auto a = pull(*longVoice, static_cast<std::size_t>(2.5 * kSr));

    v.set(pid::kVoiceLengthSec, 0.5f);
    auto shortVoice = makeVoice(v);
    shortVoice->noteOn(41, 127);
    const auto b = pull(*shortVoice, static_cast<std::size_t>(2.5 * kSr));

    CHECK(a != b);
    const auto end = static_cast<std::size_t>(0.5 * kSr);
    CHECK(std::all_of(b.begin() + static_cast<std::ptrdiff_t>(end), b.end(), [](float s) { return s == 0.0f; }));
    CHECK(km::test::peakAbs(std::vector<float>(b.begin() + static_cast<std::ptrdiff_t>(end - 2400),
                                               b.begin() + static_cast<std::ptrdiff_t>(end - 480))) > 0.05f);
    CHECK(maxStep(b, end - 960, end + 10) < 0.05f); // faded, not cut
    CHECK_FALSE(shortVoice->isActive());
    // Long voice: still sounding at 1.9 s, silent after 2 s.
    CHECK(km::test::peakAbs(std::vector<float>(a.begin() + static_cast<std::ptrdiff_t>(1.8 * kSr),
                                               a.begin() + static_cast<std::ptrdiff_t>(1.9 * kSr))) > 0.05f);
    CHECK(std::all_of(a.begin() + static_cast<std::ptrdiff_t>(2.0 * kSr), a.end(), [](float s) { return s == 0.0f; }));
}

TEST_CASE("an idle voice does no layer work", "[voice][idle]") {
    ParamValues v;
    auto voice = makeVoice(v);
    CHECK_FALSE(voice->isActive()); // before any note
    CHECK(voice->activeLayerCount() == 0);
    const auto x = pull(*voice, 4096);
    CHECK(std::all_of(x.begin(), x.end(), [](float s) { return s == 0.0f; }));
}

TEST_CASE("retrigger mid-voice crossfades over the declick time without a click", "[voice][declick]") {
    ParamValues v;
    // Smooth onset (no intentional peak-phase transient) so any step at the retrigger is the click.
    for (auto l : {Layer::Punch, Layer::Tail}) {
        v.set(pid::layer(l, LayerSlot::StartPhase), 0.0f);
        v.set(pid::layer(l, LayerSlot::AmpAttack), 3.0f);
    }
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling), -6.0f);
    v.set(pid::kDeclickMs, 3.0f);
    const std::size_t retrig = 6000; // 125 ms into the first kick, mid punch and tail
    auto voice = makeVoice(v);
    voice->noteOn(41, 127);
    auto x = pull(*voice, retrig);
    voice->noteOn(41, 127);
    const auto y = pull(*voice, 4800);
    x.insert(x.end(), y.begin(), y.end());
    CHECK(km::test::allFinite(x));
    const float before = std::abs(x[retrig - 1]);
    REQUIRE(before > 0.05f); // the old kick is loud at the retrigger point
    CHECK(maxStep(x, retrig - 64, retrig + 400) < 0.1f);
    // After the crossfade the output equals a fresh kick.
    auto fresh = makeVoice(v);
    fresh->noteOn(41, 127);
    const auto f = pull(*fresh, 4800);
    const auto fadeEnd = static_cast<std::size_t>(0.003 * kSr) + 1;
    for (std::size_t i = fadeEnd; i < 4800; i += 37) CHECK(y[i] == f[i]);
}

TEST_CASE("a note-on during a running crossfade does not click", "[voice][declick]") {
    // PR #9 review: a third note-on inside the crossfade reused the fading core and restarted the
    // fade of the other one from full weight, so the fading kick vanished and the other jumped.
    // With two cores one kick must still go: the louder-weighted one is kept and faded from its
    // current weight, so near either end of the fade nothing audible is dropped; mid-fade at most
    // half of one kick is (bounded more loosely, documented in D-069).
    ParamValues v;
    for (auto l : {Layer::Punch, Layer::Tail}) {
        v.set(pid::layer(l, LayerSlot::StartPhase), 0.0f);
        v.set(pid::layer(l, LayerSlot::AmpAttack), 3.0f);
    }
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling), -6.0f);
    v.set(pid::kDeclickMs, 3.0f); // 144 samples
    const std::size_t second = 6000;
    for (std::size_t third : {4u, 24u, 60u, 72u, 90u, 120u, 140u}) {
        auto voice = makeVoice(v);
        voice->noteOn(41, 127);
        auto x = pull(*voice, second);
        voice->noteOn(36, 127);
        const auto y = pull(*voice, third);
        voice->noteOn(46, 127);
        const auto z = pull(*voice, 2400);
        x.insert(x.end(), y.begin(), y.end());
        x.insert(x.end(), z.begin(), z.end());
        const std::size_t at = second + third;
        INFO("third note-on " << third << " samples into the crossfade: step " << maxStep(x, at - 4, at + 4));
        CHECK(km::test::allFinite(x));
        const bool mid = third > 48 && third < 100;
        CHECK(maxStep(x, at - 64, at + 400) < (mid ? 0.2f : 0.1f));
    }
}

TEST_CASE("a kick dropped by a third note-on fades out instead of stepping", "[voice][declick]") {
    // PR #9 review (residual fade): the kick a third note-on drops (at most half weight mid-fade) is
    // not cut. Its last output value ramps to zero over the declick time, so at every position in
    // the crossfade the step across the note-on stays at the size of the waveform's own sample steps
    // (below 0.03, at most 0.02 here; without the residual fade it reached 0.13, and 0.23 after a
    // fourth note-on) and the whole window keeps the
    // plain retrigger bound (0.1, the clipped new kick itself steps up to about 0.09). Also when a
    // fourth note-on lands while the residual still ramps, and at any host block size.
    ParamValues v;
    for (auto l : {Layer::Punch, Layer::Tail}) {
        v.set(pid::layer(l, LayerSlot::StartPhase), 0.0f);
        v.set(pid::layer(l, LayerSlot::AmpAttack), 3.0f);
    }
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling), -6.0f);
    v.set(pid::kDeclickMs, 3.0f); // 144 samples
    const std::size_t second = 6000;
    auto run = [&](std::size_t third, std::size_t fourth, std::size_t block) {
        auto voice = makeVoice(v);
        std::vector<float> x;
        auto take = [&](std::size_t n) {
            std::vector<float> y(n);
            for (std::size_t i = 0; i < n; i += block) voice->process(y.data() + i, std::min(block, n - i));
            x.insert(x.end(), y.begin(), y.end());
        };
        voice->noteOn(41, 127);
        take(second);
        voice->noteOn(36, 127);
        take(third);
        voice->noteOn(46, 127);
        if (fourth > 0) {
            take(fourth);
            voice->noteOn(39, 127);
        }
        take(2400);
        return x;
    };
    for (std::size_t third : {0u, 1u, 4u, 24u, 60u, 72u, 90u, 120u, 140u, 143u}) {
        const auto x = run(third, 0, 128);
        const std::size_t at = second + third;
        INFO("third note-on " << third << " samples into the crossfade: step " << maxStep(x, at - 4, at + 4));
        CHECK(km::test::allFinite(x));
        CHECK(maxStep(x, at - 1, at + 2) < 0.03f);
        CHECK(maxStep(x, at - 64, at + 400) < 0.1f);
    }
    for (std::size_t fourth : {1u, 30u, 72u, 130u}) {
        const auto x = run(72, fourth, 128);
        const std::size_t at = second + 72;
        INFO("fourth note-on " << fourth << " samples after a mid-fade third: step "
                                << maxStep(x, at + fourth - 1, at + fourth + 2));
        CHECK(km::test::allFinite(x));
        CHECK(maxStep(x, at - 1, at + 2) < 0.03f);
        CHECK(maxStep(x, at + fourth - 1, at + fourth + 2) < 0.03f);
        CHECK(maxStep(x, at - 64, at + fourth + 400) < 0.1f);
    }
    // Host block size does not change the output.
    const auto ref = run(72, 30, 128);
    for (std::size_t block : {1u, 17u, 64u}) CHECK(run(72, 30, block) == ref);
}

TEST_CASE("playback output never exceeds the fixed safety ceiling", "[voice][ceiling]") {
    ParamValues v;
    v.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 0.0f);
    for (auto l : {Layer::Tok, Layer::Tick, Layer::Punch, Layer::Tail, Layer::Rumble, Layer::Noise}) {
        v.set(pid::layer(l, LayerSlot::Enabled), 1.0f);
        v.set(pid::layer(l, LayerSlot::Level), 12.0f);
    }
    v.set(pid::kMasterGain, 12.0f);
    auto voice = makeVoice(v);
    voice->noteOn(41, 127);
    const auto x = pull(*voice, 24000);
    CHECK(km::test::allFinite(x));
    CHECK(km::test::peakAbs(x) <= kSafetyCeiling);
    CHECK(km::test::peakAbs(x) > 0.5f);
}

TEST_CASE("note-on over a sounding voice renders nothing up front", "[voice][declick]") {
    // Re-review finding 1: the old kick's continuation was rendered inside noteOn (a 5 ms spike, up
    // to 589 us at 192 kHz). The old core now keeps rendering inside process() during the fade, so a
    // note-on over a sounding voice renders no more than a note-on on an idle voice (latency priming).
    ParamValues v;
    v.set(pid::kDeclickMs, 5.0f);
    for (km::dsp::RenderQuality q : {km::dsp::RenderQuality::Live, km::dsp::RenderQuality::Reference}) {
        for (double sr : {48000.0, 192000.0}) {
            auto voice = std::make_unique<KickVoice>();
            voice->prepare(sr, 512, q);
            voice->setParams(v);
            auto before = voice->subBlocksRendered();
            voice->noteOn(41, 127);
            const auto idleCost = voice->subBlocksRendered() - before;
            std::vector<float> x(4096);
            voice->process(x.data(), x.size());
            REQUIRE(voice->isActive());
            before = voice->subBlocksRendered();
            voice->noteOn(43, 127);
            CHECK(voice->subBlocksRendered() - before == idleCost);
        }
    }
}

TEST_CASE("the crossfade mixes the old kick's true continuation with the new kick", "[voice][declick]") {
    ParamValues v;
    v.set(pid::kDeclickMs, 4.0f);
    const std::size_t at = 6000;
    const auto fadeLen = static_cast<std::size_t>(std::lround(0.004 * kSr));
    auto voice = makeVoice(v);
    voice->noteOn(41, 100);
    (void)pull(*voice, at);
    voice->noteOn(41, 127);
    std::vector<float> y(fadeLen + 64);
    for (std::size_t i = 0; i < y.size(); i += 7) voice->process(y.data() + i, std::min<std::size_t>(7, y.size() - i));

    auto old = makeVoice(v); // the first kick, never interrupted
    old->noteOn(41, 100);
    const auto o = pull(*old, at + y.size());
    auto fresh = makeVoice(v);
    fresh->noteOn(41, 127);
    const auto f = pull(*fresh, y.size());
    for (std::size_t k = 0; k < fadeLen; ++k) {
        const float r = static_cast<float>(k + 1) / static_cast<float>(fadeLen + 1);
        INFO("fade sample " << k);
        CHECK(std::abs(y[k] - (f[k] * r + o[at + k] * (1.0f - r))) < 1e-6f);
    }
    for (std::size_t k = fadeLen; k < y.size(); ++k) CHECK(y[k] == f[k]);
}

TEST_CASE("the safety clamp leaves every legal output untouched", "[voice][ceiling]") {
    // Re-review finding 2: a 0 dBFS clamp hard-clipped the default kick whenever master.gain was
    // above about +1 dB. The clamp is a runaway guard far above the legal range.
    CHECK(kSafetyCeiling >= 4.0f); // at least +12 dBFS
    for (float masterDb : {0.0f, 6.0f, 12.0f}) {
        INFO("master " << masterDb << " dB");
        ParamValues v;
        v.set(pid::kMasterGain, masterDb);
        v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling), 0.0f); // loudest legal bus ceiling
        auto a = makeVoice(v);
        auto b = makeVoice(v);
        a->noteOn(41, 127);
        b->noteOn(41, 127);
        std::vector<float> y(24000), t(24000);
        a->process(y.data(), y.size());
        b->processTimbre(t.data(), t.size());
        const float g = a->playbackGain();
        std::size_t clamped = 0;
        for (std::size_t i = 0; i < y.size(); ++i) clamped += (y[i] != t[i] * g) ? 1u : 0u;
        CHECK(clamped == 0);
    }
}

TEST_CASE("live and reference renders line up to a fraction of a sample", "[voice][latency]") {
    // Re-review finding 3: the IIR clipper's fractional latency (Live 3.11, LiveHq 4.24 samples) made
    // live lag reference by 0.11 to 0.24 samples, -36 dBFS apart on the default kick against the
    // -40 dBFS equivalence tolerance (BRIEF 6.4).
    using km::dsp::RenderQuality;
    auto render = [](float driveDb, RenderQuality q) {
        ParamValues v;
        v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), driveDb);
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(kSr, 512, q);
        voice->setParams(v);
        voice->noteOn(41, 127);
        std::vector<float> x(48000);
        voice->processTimbre(x.data(), x.size());
        return x;
    };
    auto maxDiffDb = [](const std::vector<float>& a, const std::vector<float>& b, std::size_t from = 0) {
        float m = 0.0f;
        for (std::size_t i = from; i < a.size(); ++i) m = std::max(m, std::abs(a[i] - b[i]));
        return 20.0 * std::log10(static_cast<double>(m) + 1e-30);
    };
    for (float drive : {3.0f, 6.0f}) { // 3 dB: Live 4x; 6 dB (the default): LiveHq 8x
        INFO("drive " << drive << " dB");
        const auto live = render(drive, RenderQuality::Live);
        const auto ref = render(drive, RenderQuality::Reference);
        // A residual timing offset shows up over the whole kick (it was -32 dBFS at 6 dB drive, -41
        // at 3 dB, after the first 2 ms). The first two samples differ by the onset step through a
        // minimum-phase IIR versus a linear-phase FIR, which no delay removes (D-069, P4 gate).
        const double whole = maxDiffDb(live, ref);
        const double body = maxDiffDb(live, ref, 96);
        INFO("live vs reference: whole " << whole << " dBFS, after 2 ms " << body << " dBFS");
        CHECK(body < -55.0);
        CHECK(whole < -35.0);
    }
    // Crossing the +3 dB switch from 4x to 8x must not jump either.
    const double sw = maxDiffDb(render(3.0f, RenderQuality::Live), render(3.01f, RenderQuality::Live));
    INFO("4x vs 8x at the switch " << sw << " dBFS");
    CHECK(sw < -40.0);
}

TEST_CASE("beat-length holds are not cut by voice.length", "[voice][idle][tempo]") {
    // Re-review item 4: a 4-beat tail hold at 100 BPM is 2.4 s, longer than the 2 s voice.length
    // default. A layer whose hold is in beats always plays its whole envelope; voice.length still
    // ends millisecond-held layers (tested above).
    ParamValues v;
    v.set(pid::layer(Layer::Tail, LayerSlot::LengthMode), 1.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHoldBeats), 4.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpDecay), 200.0f);
    v.set(pid::kVoiceLengthSec, 2.0f);
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512);
    voice->setParams(v);
    voice->setTempo(100.0);
    voice->noteOn(41, 127);
    const auto x = pull(*voice, static_cast<std::size_t>(3.5 * kSr));
    auto peakIn = [&](double from, double to) {
        return km::test::peakAbs(std::vector<float>(x.begin() + static_cast<std::ptrdiff_t>(from * kSr),
                                                    x.begin() + static_cast<std::ptrdiff_t>(to * kSr)));
    };
    CHECK(peakIn(2.0, 2.3) > 0.1f); // past voice.length, still holding
    CHECK(peakIn(3.0, 3.5) == 0.0f); // the envelope has ended (2.4 s hold + 0.2 s decay) and the voice idles
    CHECK_FALSE(voice->isActive());
}