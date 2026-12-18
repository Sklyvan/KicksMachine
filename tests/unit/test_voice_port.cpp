// Break-it pass on the port of PR #9 (render and repitch, punch retrigger) onto the three-core
// retrigger crossfade of PR #5 (D-235, D-236). Each case puts repitched layers and retrigger hits
// through a situation D-235 guarantees for plain kicks: a note-on inside a fade, two note-ons on one
// timestamp, a declick change inside a fade, the cacheable timbre after a retrigger, the host
// block size. D-247 to D-250.
#include "TestUtils.h"
#include "engine/KickVoice.h"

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
constexpr float kStepBound = 0.1f; // the single-retrigger bound of test_voice_lifecycle.cpp

/// The click-test setup of test_voice_crossfade.cpp (smooth onsets, -6 dBFS ceiling, 3 ms declick)
/// with the punch and the tail repitched (fixed note 41) and four punch retrigger hits a quarter
/// beat apart, so hits sound at every note-on below.
ParamValues portSetup() {
    ParamValues v;
    for (auto l : {Layer::Punch, Layer::Tail}) {
        v.set(pid::layer(l, LayerSlot::StartPhase), 0.0f);
        v.set(pid::layer(l, LayerSlot::AmpAttack), 3.0f);
        v.set(pid::layer(l, LayerSlot::Repitch), 1.0f);
        v.set(pid::layer(l, LayerSlot::KeyTrack), 1.0f);
        v.set(pid::layer(l, LayerSlot::FixedNote), 41.0f);
    }
    v.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
    v.set(pid::retrig(pid::RetrigSlot::Count), 4.0f);
    v.set(pid::retrig(pid::RetrigSlot::OffsetBeats), 0.25f); // 4800 samples at 150 BPM
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling), -6.0f);
    v.set(pid::kDeclickMs, 3.0f);
    return v;
}

std::unique_ptr<KickVoice> makeVoice(const ParamValues& v, bool sharedHits = true) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512);
    voice->setSharedHits(sharedHits);
    voice->setParams(v);
    voice->setTempo(150.0);
    return voice;
}

void pull(KickVoice& voice, std::vector<float>& into, std::size_t n, std::size_t block = 61) {
    const std::size_t at = into.size();
    into.resize(at + n);
    for (std::size_t i = 0; i < n; i += block) voice.process(into.data() + at + i, std::min(block, n - i));
}

float maxStep(const std::vector<float>& x, std::size_t from, std::size_t to) {
    float m = 0.0f;
    for (std::size_t i = std::max<std::size_t>(from, 1); i < to && i < x.size(); ++i)
        m = std::max(m, std::abs(x[i] - x[i - 1]));
    return m;
}

struct Played {
    std::vector<float> x;
    std::size_t firstNoteOn = 0, lastNoteOn = 0;
};

/// Note 41, a retrigger (note 46, +5 semitones of varispeed) 6000 samples in, while the first hit
/// sounds, then note-ons `gaps[i]` samples after the previous one, the last on `lastNote`.
Played play(const ParamValues& v, const std::vector<std::size_t>& gaps, std::size_t block = 61,
            bool sharedHits = true, int lastNote = 38) {
    Played r;
    auto voice = makeVoice(v, sharedHits);
    voice->noteOn(41, 127);
    pull(*voice, r.x, 6000, block);
    r.firstNoteOn = r.lastNoteOn = r.x.size();
    voice->noteOn(46, 100);
    for (std::size_t k = 0; k < gaps.size(); ++k) {
        pull(*voice, r.x, gaps[k], block);
        r.lastNoteOn = r.x.size();
        voice->noteOn(k + 1 == gaps.size() ? lastNote : 43 + static_cast<int>(k), 127);
    }
    pull(*voice, r.x, 9600, block);
    return r;
}

std::vector<float> fresh(const ParamValues& v, int note, std::size_t n) {
    auto voice = makeVoice(v);
    voice->noteOn(note, 127);
    std::vector<float> f;
    pull(*voice, f, n);
    return f;
}
} // namespace

TEST_CASE("note-ons inside a fade with repitch and retrigger hits never step and end on a fresh note",
          "[voice][port][crossfade]") {
    const ParamValues v = portSetup();
    const auto fadeLen = static_cast<std::size_t>(std::lround(0.003 * kSr)); // 144
    const auto f = fresh(v, 38, 9600);
    for (const std::vector<std::size_t>& gaps :
         {std::vector<std::size_t>{0}, {1}, {5}, {72}, {143}, {144}, {300}, {1, 1}, {24, 48}, {72, 30}, {10, 10, 10}}) {
        const Played r = play(v, gaps);
        INFO("gaps " << gaps.size() << ", first " << gaps[0] << ", last note-on at " << r.lastNoteOn);
        REQUIRE(km::test::allFinite(r.x));
        REQUIRE(std::abs(r.x[r.firstNoteOn - 1]) > 0.05f); // the old kick sounds at the first retrigger
        const float step = maxStep(r.x, r.firstNoteOn - 64, r.lastNoteOn + 2 * fadeLen);
        INFO("max step " << step);
        CHECK(step < kStepBound);
        // Once the last fade is over the output is the last note alone, hits included, bit for bit.
        for (std::size_t i = fadeLen + 1; i < 9600; i += 7) REQUIRE(r.x[r.lastNoteOn + i] == f[i]);
    }
}

TEST_CASE("two note-ons on one timestamp with repitch and hits equal the second note alone", "[voice][port][crossfade]") {
    const ParamValues v = portSetup();
    for (std::size_t sounding : {std::size_t{0}, std::size_t{6000}}) {
        INFO("first note sounded for " << sounding << " samples");
        // A: note 41, then notes 46 and 38 on one timestamp. B: note 41, then 38 alone.
        auto a = makeVoice(v);
        auto b = makeVoice(v);
        std::vector<float> xa, xb;
        if (sounding > 0) {
            a->noteOn(41, 127);
            b->noteOn(41, 127);
            pull(*a, xa, sounding);
            pull(*b, xb, sounding);
        }
        a->noteOn(46, 100);
        a->noteOn(38, 127);
        b->noteOn(38, 127);
        pull(*a, xa, 9600);
        pull(*b, xb, 9600);
        CHECK(xa == xb);
    }
}

TEST_CASE("a declick change inside a fade with repitch and hits keeps the bound and ends fresh", "[voice][port][crossfade]") {
    ParamValues v = portSetup();
    ParamValues longer = v;
    longer.set(pid::kDeclickMs, 5.0f); // 240 samples
    const auto f = fresh(longer, 38, 9600);
    for (std::size_t gap : {std::size_t{1}, std::size_t{40}, std::size_t{100}, std::size_t{143}}) {
        auto voice = makeVoice(v);
        std::vector<float> x;
        voice->noteOn(41, 127);
        pull(*voice, x, 6000);
        const std::size_t first = x.size();
        voice->noteOn(46, 100);
        pull(*voice, x, gap);
        voice->setParams(longer);
        const std::size_t last = x.size();
        voice->noteOn(38, 127);
        pull(*voice, x, 9600);
        INFO("declick 3 to 5 ms, " << gap << " samples into the fade: max step " << maxStep(x, first - 64, last + 480));
        REQUIRE(km::test::allFinite(x));
        CHECK(maxStep(x, first - 64, last + 480) < kStepBound);
        for (std::size_t i = 241; i < 9600; i += 7) REQUIRE(x[last + i] == f[i]);
    }
}

TEST_CASE("processTimbre after a retrigger equals a fresh render with repitch and hits", "[voice][port][timbre]") {
    const ParamValues v = portSetup();
    for (std::size_t gap : {std::size_t{0}, std::size_t{30}, std::size_t{6000}}) {
        INFO("retrigger " << gap << " samples after the first note");
        auto voice = makeVoice(v);
        std::vector<float> x;
        voice->noteOn(41, 127);
        pull(*voice, x, gap); // process(): steady blocks prefetch repitch work on this core
        voice->noteOn(46, 127);
        std::vector<float> t(12000), r(12000);
        for (std::size_t i = 0; i < t.size(); i += 100) voice->processTimbre(t.data() + i, std::min<std::size_t>(100, t.size() - i));
        auto ref = makeVoice(v);
        ref->noteOn(46, 127);
        for (std::size_t i = 0; i < r.size(); i += 333) ref->processTimbre(r.data() + i, std::min<std::size_t>(333, r.size() - i));
        CHECK(t == r);
    }
}

TEST_CASE("crossfades with repitch and hits do not depend on the host block size or on hit sharing",
          "[voice][port][crossfade]") {
    const ParamValues v = portSetup();
    const std::vector<std::size_t> gaps{0, 30, 72};
    const auto ref = play(v, gaps, 64).x;
    for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{61}, std::size_t{1031}}) {
        INFO("block " << block);
        CHECK(play(v, gaps, block).x == ref);
    }
    CHECK(play(v, gaps, 64, false).x == ref); // shared hits are bit-identical through every core
}

TEST_CASE("the bus clipper's 4x / 8x choice counts the retrigger hits in the bus peak", "[voice][port][clip]") {
    // D-236 judges the clipper on the bus peak, an upper bound of the layer sum before the clipper.
    // Retrigger hits are punch instances on the same bus; one that starts while the punch and the
    // tail still sound adds its level, so the bound counts them (D-249).
    ParamValues v;
    v.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
    v.set(pid::retrig(pid::RetrigSlot::Count), 8.0f);
    v.set(pid::retrig(pid::RetrigSlot::Level), 0.0f);
    v.set(pid::retrig(pid::RetrigSlot::OffsetBeats), 0.0625f);
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 0.0f);
    auto voice = makeVoice(v);
    voice->noteOn(41, 127);
    CHECK(voice->clipLiveQuality() == km::dsp::RenderQuality::LiveHq);
    CHECK(voice->clipOversampling() == 8);
    ParamValues off = v;
    off.set(pid::retrig(pid::RetrigSlot::Enabled), 0.0f);
    auto plain = makeVoice(off);
    plain->noteOn(41, 127);
    CHECK(plain->clipLiveQuality() == km::dsp::RenderQuality::Live);
    CHECK(plain->clipOversampling() == 4);
}

namespace {
/// Hits that replay inside a fade (DSP review 1 of the port): 8 hits 1/32 beat apart at 999 BPM
/// (90 samples at 48 kHz) and a 5 ms declick (240 samples), so every core's replayed hits sound
/// while the other cores fade. Above 375 BPM 1/32 beat is shorter than a 5 ms declick.
ParamValues fastHitSetup() {
    ParamValues v = portSetup();
    v.set(pid::retrig(pid::RetrigSlot::Count), 8.0f);
    v.set(pid::retrig(pid::RetrigSlot::OffsetBeats), 0.03125f);
    v.set(pid::kDeclickMs, 5.0f);
    return v;
}

/// Note 41, then note-ons `gaps[i]` samples after the previous one (the first 200 samples in);
/// three gaps that add up to less than the fade make a third retrigger inside one fade (a steal).
Played playFast(const std::vector<std::size_t>& gaps, std::size_t block, bool sharedHits) {
    const ParamValues v = fastHitSetup();
    Played r;
    auto voice = makeVoice(v, sharedHits);
    voice->setTempo(999.0);
    voice->noteOn(41, 127);
    r.firstNoteOn = r.lastNoteOn = 0;
    const int notes[] = {46, 43, 38, 44, 39};
    for (std::size_t k = 0; k < gaps.size(); ++k) {
        pull(*voice, r.x, gaps[k], block);
        r.lastNoteOn = r.x.size();
        voice->noteOn(notes[k % 5], 127);
    }
    pull(*voice, r.x, 3000, block);
    return r;
}
} // namespace

TEST_CASE("retrigger hits that replay inside a fade stay exact on every core", "[voice][port][crossfade][retrigger]") {
    const ParamValues v = fastHitSetup();
    for (const std::vector<std::size_t>& gaps :
         {std::vector<std::size_t>{200, 60}, {200, 30, 30, 30}, {200, 100, 100, 100}, {150, 90, 45, 1, 300}}) {
        INFO("first gap " << gaps[0] << ", " << gaps.size() << " note-ons after the first");
        const Played ref = playFast(gaps, 64, true);
        REQUIRE(km::test::allFinite(ref.x));
        CHECK(playFast(gaps, 64, false).x == ref.x); // shared hits equal rendering every hit
        for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{61}, std::size_t{1031}}) {
            INFO("block " << block);
            CHECK(playFast(gaps, block, true).x == ref.x);
        }
        // After the last fade: the last note alone, its hits included, bit for bit.
        auto fresh = makeVoice(v);
        fresh->setTempo(999.0);
        const int notes[] = {46, 43, 38, 44, 39}; // as in playFast()
        fresh->noteOn(notes[(gaps.size() - 1) % 5], 127);
        std::vector<float> f;
        pull(*fresh, f, 3000);
        std::size_t mismatches = 0;
        for (std::size_t i = 241; i < 3000; ++i) mismatches += ref.x[ref.lastNoteOn + i] != f[i] ? 1u : 0u;
        CHECK(mismatches == 0);
    }
}

TEST_CASE("a reused core does not keep the bus peak of an earlier note's hits", "[voice][port][clip]") {
    ParamValues hits;
    hits.set(pid::retrig(pid::RetrigSlot::Enabled), 1.0f);
    hits.set(pid::retrig(pid::RetrigSlot::Count), 8.0f);
    hits.set(pid::retrig(pid::RetrigSlot::Level), 0.0f);
    hits.set(pid::retrig(pid::RetrigSlot::OffsetBeats), 0.0625f);
    hits.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 0.0f); // as in the case above
    ParamValues plain = hits;
    plain.set(pid::retrig(pid::RetrigSlot::Enabled), 0.0f);
    auto voice = makeVoice(hits);
    voice->noteOn(41, 127); // core 0, with hits
    CHECK(voice->clipOversampling() == 8);
    std::vector<float> x;
    pull(*voice, x, 2000);
    voice->setParams(plain);
    for (int k = 0; k < 3; ++k) { // cores 1, 0, 1: core 0 is reused without hits
        voice->noteOn(41, 127);
        INFO("note-on " << k << " without hits");
        CHECK(voice->clipLiveQuality() == km::dsp::RenderQuality::Live);
        CHECK(voice->clipOversampling() == 4);
        pull(*voice, x, 2000);
    }
}

TEST_CASE("a voice that was never prepared stays safe with repitch and hits on", "[voice][port][breakit]") {
    const auto raw = std::make_unique<KickVoice>(); // never prepared: no kernel, no hit history
    raw->setParams(portSetup());
    std::vector<float> out(12032, 1.0f); // past the first two hits (4800 and 9600 samples at 150 BPM)
    raw->noteOn(53, 100); // 12 semitones of varispeed above the fixed note
    for (std::size_t i = 0; i < out.size(); i += 128) raw->process(out.data() + i, 128);
    CHECK(km::test::allFinite(out));
}
