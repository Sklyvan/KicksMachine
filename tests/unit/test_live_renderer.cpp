// P4-ENG-001: the live renderer is KickVoice at Eco, Live and LiveHq (D-415). Contract
// docs/contracts/P4-ENG-001.md. This file holds the acceptance tests that compile against main; the
// ones that need the new interfaces are in test_live_renderer_api.cpp.
//
//   row 1   finite, bounded, silent after the end (48 kHz fast, 44.1 and 96 slow), and the bus
//           ceiling on a sine tail, with the overshoot of every corpus entry reported
//   row 2   the voice allocates nothing after prepare (the cached describeGraph is in the api file)
//   row 5   the voice keeps the DC rule with the phaser on (the block case is in test_phaser.cpp)
//   row 7   retriggers and fades keep the DC rule (but for the listed known failures), stay click free
//           and end on a fresh note
//   row 8   at most 32 disperser stages at the live qualities (the warning bit is in the api file)
//   row 9   the stored bell bound is never below the double bound
//
// Readings on main (KM_DSP_VERSION 6) are quoted where a case fails there.

#include "AllocCounter.h"
#include "CaseParts.h"
#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"
#include "SubsonicMeter.h"

#include "dsp/AllpassDisperser.h"
#include "dsp/Denormals.h"
#include "dsp/RbjBiquad.h"
#include "dsp/Realtime.h"
#include "dsp/StaticEq.h"
#include "engine/KickVoice.h"
#include "engine/LayerGraph.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numbers>
#include <random>
#include <string>
#include <vector>

using namespace km::test;
using namespace km::engine;
namespace inv = km::test::inv;
using pid::Fx;
using pid::fx;
using pid::Layer;
using pid::LayerSlot;

namespace {

constexpr double kSr = 48000.0;
constexpr std::array<RenderQuality, 3> kLiveQualities{RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq};
constexpr std::array<int, 4> kNotes{29, 33, 36, 43}; // F1, A1, C2, G2

double dcLimit(double peak) { return inv::kDcLimit * std::max(1.0, peak); }

/// Row 1 without the ceiling rule: 64-sample blocks, one voice per quality and rate reused for the
/// entries of the part (so a state left over from one kick would show in the next).
void checkFiniteAndBounded(double sr, const Part& part = {}) {
    constexpr std::size_t kBlock = 64;
    std::size_t kicks = 0, entries = 0;
    for (std::size_t i = 0; i < corpus().size(); ++i) entries += part.has(i) ? 1 : 0;
    for (const auto q : kLiveQualities) {
        const auto voiceHeap = std::make_unique<KickVoice>(); // 0.8 MB: too large for a 1 MB stack
        KickVoice& voice = *voiceHeap;
        voice.prepare(sr, static_cast<int>(kBlock), q);
        voice.setTempo(150.0);
        std::size_t index = 0;
        for (const auto& e : corpus()) {
            if (!part.has(index++)) continue;
            for (const int velocity : {1, 127}) {
                for (const int note : kNotes) {
                    voice.reset();
                    voice.setParams(e.effective);
                    voice.noteOn(note, velocity);
                    const auto L = static_cast<std::size_t>(voice.lengthSamples());
                    // The kick, then 10 ms: long enough for the 32-sample grid to notice the end.
                    const std::size_t total = L + static_cast<std::size_t>(0.01 * sr);
                    std::vector<float> x(total, 1.0f);
                    for (std::size_t i = 0; i < total; i += kBlock) voice.process(x.data() + i, std::min(kBlock, total - i));
                    const double peak = inv::maxAbs(x);
                    std::size_t loudAfterEnd = 0;
                    for (std::size_t i = L; i < total; ++i) loudAfterEnd += x[i] == 0.0f ? 0u : 1u;
                    INFO("entry " << e.name << " quality " << qualityName(q) << " rate " << sr << " note " << note
                                  << " velocity " << velocity << " peak " << peak << " gain " << voice.playbackGain());
                    CHECK(inv::allFinite(x));
                    CHECK(peak <= static_cast<double>(kSafetyCeiling));
                    CHECK(loudAfterEnd == 0);
                    CHECK_FALSE(voice.isActive());
                    // Non-silent entries sound: above 1e-3 at unit playback gain (velocity 1 is a
                    // playback gain of about -42 dB, not another kick).
                    if (e.silentByDesign()) CHECK(peak == 0.0);
                    else CHECK(peak > 1e-3 * std::min(1.0, static_cast<double>(voice.playbackGain())));
                    ++kicks;
                }
            }
        }
    }
    CHECK(kicks == entries * 3 * 2 * kNotes.size());
    CHECK(corpus().size() >= kExpectedFixtureCount + 6);
}

} // namespace

// ------------------------------------------------------------------------------------------- row 1

TEST_CASE("every corpus entry is finite and bounded at the live qualities, part 1 of 2", "[p4-eng-001][fast][live]") { checkFiniteAndBounded(48000.0, thisPart()); }
TEST_CASE("every corpus entry is finite and bounded at the live qualities, part 2 of 2", "[p4-eng-001][fast][live]") { checkFiniteAndBounded(48000.0, thisPart()); }

TEST_CASE("every corpus entry is finite and bounded at the live qualities at 44.1 and 96 kHz", "[p4-eng-001][slow][live]") {
    // The same rule, split off to keep the new fast tests under 15 s (contract, Budgets).
    for (const double sr : {44100.0, 96000.0}) checkFiniteAndBounded(sr);
}

namespace {

/// A sine tail alone, every other layer off, through the bus clipper at `driveDb` (Amendment 1).
ParamValues sineTail(float driveDb) {
    ParamValues v;
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l)
        v.set(pid::layer(static_cast<Layer>(l), LayerSlot::Enabled), static_cast<Layer>(l) == Layer::Tail ? 1.0f : 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::Waveform), 0.0f); // sine
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHold), 250.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpDecay), 400.0f);
    v.set(pid::kVoiceLengthSec, 0.5f);
    v.set(fx(Fx::BusClip, pid::kFxEnabled), 1.0f);
    v.set(fx(Fx::BusClip, pid::kBusClipDrive), driveDb);
    return v;
}

double busCeiling(const ParamValues& quantised) {
    return std::pow(10.0, static_cast<double>(quantised.get(fx(Fx::BusClip, pid::kBusClipCeiling))) / 20.0);
}

/// max |x| of processTimbre() over the whole kick, in blocks of 64. The voice is reset first.
double timbrePeak(KickVoice& voice, const ParamValues& v, int note, int velocity) {
    voice.reset();
    voice.setParams(v);
    voice.noteOn(note, velocity);
    std::vector<float> x(static_cast<std::size_t>(voice.lengthSamples()));
    for (std::size_t i = 0; i < x.size(); i += 64) voice.processTimbre(x.data() + i, std::min<std::size_t>(64, x.size() - i));
    return inv::maxAbs(x);
}

/// The gated clause: content slower than the decimator's band stays under the ceiling.
void checkSineTailCeiling(double sr) {
    constexpr double kRule = 1.001;
    std::size_t checked = 0;
    for (const auto q : kLiveQualities) {
        const auto voiceHeap = std::make_unique<KickVoice>(); // 0.8 MB: too large for a 1 MB stack
        KickVoice& voice = *voiceHeap;
        voice.prepare(sr, 64, q);
        voice.setTempo(150.0);
        for (const float driveDb : {12.0f, 24.0f}) {
            const ParamValues v = sineTail(driveDb);
            const double ceiling = busCeiling(v.quantised());
            for (const int note : kNotes) {
                const double peak = timbrePeak(voice, v, note, 127);
                INFO("sine tail, drive " << driveDb << " dB, quality " << qualityName(q) << " rate " << sr << " note " << note
                                         << " peak " << peak << " ceiling " << ceiling << " ratio " << peak / ceiling);
                CHECK(peak <= ceiling * kRule);
                CHECK(peak >= 0.9 * ceiling); // control: the clipper is really driven
                ++checked;
            }
        }
    }
    CHECK(checked == 3 * 2 * kNotes.size());
}

/// Reported, not gated (D-441): the clipper's decimator lifts clipped wide-band onsets above the
/// ceiling, and the limiter of D-421 bounds them. One WARN line per rate, worst quality and note per
/// corpus entry.
void reportTimbreOvershoot(double sr) {
    std::string list;
    std::size_t entries = 0;
    for (const auto& e : corpus()) {
        const ParamValues p = e.effective.quantised();
        if (!p.getBool(fx(Fx::BusClip, pid::kFxEnabled)) || e.silentByDesign()) continue;
        const double ceiling = busCeiling(p);
        // Velocity 1 is another timbre only when the preset sends velocity to the bus drive.
        const bool timbreFollowsVelocity = p.get(pid::kVelTimbreDepth) > 0.0f;
        double worst = 0.0;
        int at = 0;
        RenderQuality atQuality = RenderQuality::Eco;
        for (const auto q : kLiveQualities) {
            const auto voiceHeap = std::make_unique<KickVoice>(); // 0.8 MB: too large for a 1 MB stack
            KickVoice& voice = *voiceHeap;
            voice.prepare(sr, 64, q);
            voice.setTempo(150.0);
            for (const int velocity : {1, 127}) {
                if (velocity == 1 && !timbreFollowsVelocity) continue;
                for (const int note : kNotes) {
                    const double peak = timbrePeak(voice, e.effective, note, velocity);
                    if (peak > worst) {
                        worst = peak;
                        at = note;
                        atQuality = q;
                    }
                }
            }
        }
        list += "\n  " + e.name + ": peak / bus ceiling " + std::to_string(worst / ceiling) + " (" + qualityName(atQuality) +
                " note " + std::to_string(at) + ")";
        ++entries;
    }
    WARN("live timbre overshoot per corpus entry at " << sr << " Hz (reported, not gated):" << list);
    CHECK(entries >= 20);
}

} // namespace

TEST_CASE("the live timbre of a sine tail stays under the bus ceiling", "[p4-eng-001][fast][live]") {
    checkSineTailCeiling(48000.0);
    reportTimbreOvershoot(48000.0);
}

TEST_CASE("the live timbre of a sine tail stays under the bus ceiling at 44.1 and 96 kHz", "[p4-eng-001][slow][live]") {
    for (const double sr : {44100.0, 96000.0}) {
        checkSineTailCeiling(sr);
        reportTimbreOvershoot(sr);
    }
}

// ------------------------------------------------------------------------------------------- row 2

TEST_CASE("the live path allocates nothing after prepare, with every graph block on", "[p4-eng-001][fast][live][realtime]") {
    if (!allocCounterActive()) SKIP("allocation counter compiled out (sanitizer build)");
    std::vector<const CorpusEntry*> entries;
    for (const char* name : {"effects_all_on", "heavy_drive_chain", "eq_stack_extreme", "retrig_hits_repitch", "reverb_fdn_long"}) {
        entries.push_back(findEntry(name));
        REQUIRE(entries.back() != nullptr);
    }
    for (const auto& e : corpus())
        if (!e.fixture) entries.push_back(&e);
    REQUIRE(entries.size() >= 5 + 6);

    std::vector<float> out(1031);
    for (const CorpusEntry* e : entries) {
        // Three snapshots with every bell moved, the bus drive from 0 to +24 dB (4x to 8x at Live).
        std::array<ParamValues, 3> rounds{e->effective, e->effective, e->effective};
        for (std::size_t r = 0; r < rounds.size(); ++r) {
            for (std::uint32_t b = 0; b < pid::kNumEqBells; ++b) {
                rounds[r].set(pid::bell(b, pid::BellSlot::Freq), 60.0f * static_cast<float>(1 + b) + 13.0f * static_cast<float>(r));
                rounds[r].set(pid::bell(b, pid::BellSlot::Gain), r == 1 ? -3.0f : 2.0f + static_cast<float>(r));
            }
            rounds[r].set(fx(Fx::BusClip, pid::kBusClipDrive), r == 1 ? 24.0f : 0.0f);
        }
        for (const auto q : kLiveQualities) {
            const auto voiceHeap = std::make_unique<KickVoice>(); // 0.8 MB: too large for a 1 MB stack
            KickVoice& voice = *voiceHeap;
            voice.prepare(kSr, 1031, q);
            std::array<int, 3> factor{};
            long allocations = 0;
            {
                const long before = audioThreadAllocations();
                const AudioThreadScope audio;
                auto run = [&]() noexcept KM_REALTIME {
                    for (std::size_t r = 0; r < rounds.size(); ++r) {
                        voice.setParams(rounds[r]);
                        voice.setTempo(r == 2 ? 91.3 : 150.0);
                        voice.noteOn(29 + 7 * static_cast<int>(r), 30 + 40 * static_cast<int>(r));
                        factor[r] = voice.clipOversampling();
                        voice.process(out.data(), 1);
                        voice.process(out.data(), 17);
                        // Three note-ons inside one fade, with a parameter change between them.
                        voice.noteOn(41, 127);
                        voice.process(out.data(), 17);
                        voice.setParams(rounds[(r + 1) % rounds.size()]);
                        voice.noteOn(36, 127);
                        voice.process(out.data(), 1);
                        voice.noteOn(43, 1);
                        voice.process(out.data(), 64);
                        voice.process(out.data(), 1031);
                        voice.processTimbre(out.data(), 1031);
                        voice.reset();
                    }
                };
                run();
                allocations = audioThreadAllocations() - before;
            }
            INFO("entry " << e->name << " quality " << qualityName(q));
            CHECK(allocations == 0);
            CHECK(factor[1] == 8); // the +24 dB round runs the 8x clipper whatever the quality
        }
    }
    // The 4x to 8x switch is really exercised at Live: a quiet single layer sits on 4x at 0 dB.
    const CorpusEntry* quiet = findEntry("layer_tail_sine_beats");
    REQUIRE(quiet != nullptr);
    ParamValues v = quiet->effective;
    const auto voiceHeap = std::make_unique<KickVoice>(); // 0.8 MB: too large for a 1 MB stack
    KickVoice& voice = *voiceHeap;
    voice.prepare(kSr, 512, RenderQuality::Live);
    int low = 0, high = 0;
    long allocations = 0;
    ParamValues w = v;
    v.set(fx(Fx::BusClip, pid::kBusClipDrive), 0.0f);
    w.set(fx(Fx::BusClip, pid::kBusClipDrive), 24.0f);
    {
        const long before = audioThreadAllocations();
        const AudioThreadScope audio;
        auto run = [&]() noexcept KM_REALTIME {
            voice.setParams(v);
            voice.noteOn(36, 127);
            low = voice.clipOversampling();
            voice.process(out.data(), 512);
            voice.setParams(w);
            voice.noteOn(36, 127);
            high = voice.clipOversampling();
            voice.process(out.data(), 512);
        };
        run();
        allocations = audioThreadAllocations() - before;
    }
    CHECK(allocations == 0);
    CHECK(low == 4);
    CHECK(high == 8);
}

// ------------------------------------------------------------------------------------------- row 5

TEST_CASE("the phaser of effects_all_on keeps the DC rule on the voice", "[p4-eng-001][fast][live][phaser]") {
    // Bus clipper off, so this reads the phaser's own ringing (resonance 0.95, 12 stages), with the
    // phaser off as the control. The block's bound is in test_phaser.cpp. On main, times the DC limit,
    // the same at the three qualities: F1 4.31, A1 1.61, C2 0.05, G2 1.34; phaser off 0.85, 0.75, 0.78,
    // 0.24. The content below 15 Hz is reported, not gated.
    const CorpusEntry* e = findEntry("effects_all_on");
    REQUIRE(e != nullptr);
    ParamValues on = e->effective;
    on.set(fx(Fx::BusClip, pid::kFxEnabled), 0.0f);
    REQUIRE(on.getBool(fx(Fx::Phaser, pid::kFxEnabled)));
    ParamValues off = on;
    off.set(fx(Fx::Phaser, pid::kFxEnabled), 0.0f);
    std::string readings;
    for (const auto q : kLiveQualities) {
        for (const int note : kNotes) {
            const std::vector<float> wet = renderLive(on, q, note, 127, 150.0, kSr, 512);
            const std::vector<float> dry = renderLive(off, q, note, 127, 150.0, kSr, 512);
            const double wetTimes = inv::dcAfter100ms(wet, kSr) / dcLimit(inv::maxAbs(wet));
            const double dryTimes = inv::dcAfter100ms(dry, kSr) / dcLimit(inv::maxAbs(dry));
            const std::string at = std::string(qualityName(q)) + " note " + std::to_string(note);
            readings += "\n  " + at + ": DC " + std::to_string(wetTimes) + " x the limit, below 15 Hz " +
                        std::to_string(subsonicRms(wet, kSr)) + "; phaser off " + std::to_string(dryTimes) + " x, " +
                        std::to_string(subsonicRms(dry, kSr));
            INFO(at << ": DC times the limit " << wetTimes << ", phaser off " << dryTimes);
            CHECK(wetTimes < 1.0);
            CHECK(dryTimes < 1.0); // control: the rest of the fixture keeps the rule
        }
    }
    WARN("effects_all_on, bus clipper off:" << readings);
}

// ------------------------------------------------------------------------------------------- row 7

namespace {

/// retrig_hits_repitch: the note alone, and the same note at the end of a kick followed by three
/// note-ons inside 5 ms (the third is the note itself).
struct Retrig {
    std::vector<float> fresh;
    std::vector<float> all;
    std::size_t first = 0, last = 0; ///< where the first and the last of the three note-ons land in `all`
};

Retrig renderRetrig(RenderQuality q, double bpm, int note, float ceilingDb) {
    const CorpusEntry* e = findEntry("retrig_hits_repitch");
    REQUIRE(e != nullptr);
    ParamValues v = e->effective;
    v.set(fx(Fx::BusClip, pid::kBusClipCeiling), ceilingDb);
    Retrig r;
    r.fresh = renderLive(v, q, note, 127, bpm, kSr, 512);
    auto voice = makeVoice(v, q, 41, 127, bpm, kSr);
    auto pull = [&](std::size_t n) {
        const std::size_t at = r.all.size();
        r.all.resize(at + n);
        for (std::size_t i = 0; i < n; i += 61) voice->process(r.all.data() + at + i, std::min<std::size_t>(61, n - i));
    };
    pull(6000);
    r.first = r.all.size();
    voice->noteOn(43, 127);
    pull(80);
    voice->noteOn(38, 127);
    pull(100); // 180 samples = 3.75 ms from the first to the third note-on
    r.last = r.all.size();
    voice->noteOn(note, 127);
    pull(r.fresh.size());
    return r;
}

std::vector<float> lastKick(const Retrig& r) { return {r.all.begin() + static_cast<std::ptrdiff_t>(r.last), r.all.end()}; }

struct RetrigCombo {
    RenderQuality quality;
    double bpm;
    int note;
    float ceilingDb;
};

bool operator==(const RetrigCombo& a, const RetrigCombo& b) {
    return a.quality == b.quality && a.bpm == b.bpm && a.note == b.note && a.ceilingDb == b.ceilingDb;
}

std::vector<RetrigCombo> retrigGrid() {
    std::vector<RetrigCombo> grid;
    for (const auto q : kLiveQualities)
        for (const double bpm : {60.0, 150.0})
            for (const int note : {29, 36})
                for (const float ceilingDb : {-1.0f, -6.0f}) grid.push_back({q, bpm, note, ceilingDb});
    return grid;
}

/// Known failures of the DC rule in row 7 (Amendment 1): at 60 BPM the kick's DC is the bus clipper's,
/// which this feature no longer fixes (D-440, D-443). Both the fresh note and the kick after the
/// retriggers fail. Readings on main, times the limit, the same at the three qualities:
///   note F1: ceiling -1 dB 3.52, ceiling -6 dB 1.98
///   note C2: ceiling -1 dB 2.41, ceiling -6 dB 1.36
/// (150 BPM reads 0.12 to 0.45 and stays strict.)
constexpr std::array<RetrigCombo, 12> kRetrigDcFailing{{
    {RenderQuality::Eco, 60.0, 29, -1.0f}, {RenderQuality::Eco, 60.0, 29, -6.0f},
    {RenderQuality::Eco, 60.0, 36, -1.0f}, {RenderQuality::Eco, 60.0, 36, -6.0f},
    {RenderQuality::Live, 60.0, 29, -1.0f}, {RenderQuality::Live, 60.0, 29, -6.0f},
    {RenderQuality::Live, 60.0, 36, -1.0f}, {RenderQuality::Live, 60.0, 36, -6.0f},
    {RenderQuality::LiveHq, 60.0, 29, -1.0f}, {RenderQuality::LiveHq, 60.0, 29, -6.0f},
    {RenderQuality::LiveHq, 60.0, 36, -1.0f}, {RenderQuality::LiveHq, 60.0, 36, -6.0f},
}};

bool retrigDcListed(const RetrigCombo& c) {
    return std::find(kRetrigDcFailing.begin(), kRetrigDcFailing.end(), c) != kRetrigDcFailing.end();
}

std::string describe(const RetrigCombo& c) {
    return std::string(qualityName(c.quality)) + " bpm " + std::to_string(c.bpm) + " note " + std::to_string(c.note) + " ceiling " +
           std::to_string(c.ceilingDb) + " dB";
}

} // namespace

TEST_CASE("retriggers and fades keep the DC rule and stay click free", "[p4-eng-001][fast][live][retrigger]") {
    // retrig_hits_repitch at 60 and 150 BPM, bus ceiling -1 and -6 dBFS. The step and bit-identity
    // rules hold for every combination; the DC rule for every combination not listed above.
    std::size_t dcStrict = 0;
    for (const RetrigCombo& c : retrigGrid()) {
        const Retrig r = renderRetrig(c.quality, c.bpm, c.note, c.ceilingDb);
        const std::vector<float> kick = lastKick(r);
        const std::size_t L = r.fresh.size();
        INFO(describe(c));

        if (!retrigDcListed(c)) {
            const double freshDc = inv::dcAfter100ms(r.fresh, kSr), kickDc = inv::dcAfter100ms(kick, kSr);
            INFO("fresh dc " << freshDc << ", after the retriggers " << kickDc);
            CHECK(freshDc < dcLimit(inv::maxAbs(r.fresh)));
            CHECK(kickDc < dcLimit(inv::maxAbs(kick)));
            ++dcStrict;
        }

        const auto fade = static_cast<std::size_t>(std::lround(KickVoice::kMaxDeclickSeconds * kSr));
        if (c.ceilingDb == -6.0f) {
            double step = 0.0;
            for (std::size_t i = r.first - 64; i < r.last + 2 * fade; ++i)
                step = std::max(step, std::abs(static_cast<double>(r.all[i]) - static_cast<double>(r.all[i - 1])));
            INFO("max step " << step);
            CHECK(step < 0.1);
        }
        // After the longest fade the output is the fresh note, bit for bit (per-core state).
        std::size_t differing = 0;
        for (std::size_t i = fade + 1; i < L; ++i) differing += kick[i] == r.fresh[i] ? 0u : 1u;
        CHECK(differing == 0);
    }
    // The strict and listed combinations together are the whole grid (a list entry outside it, or one
    // written twice, shows here).
    CHECK(dcStrict + kRetrigDcFailing.size() == retrigGrid().size());
}

TEST_CASE("every listed retrigger DC failure still fails on its own", "[p4-eng-001][fast][live][retrigger][live-dc]") {
    // The guard of the list, as in test_live_voice_dc_p4.cpp: a listed combination that keeps the rule
    // now, in either reading, must leave the list, which puts it under the strict check. The list can
    // only shrink.
    std::size_t failing = 0;
    for (const RetrigCombo& c : kRetrigDcFailing) {
        const Retrig r = renderRetrig(c.quality, c.bpm, c.note, c.ceilingDb);
        const std::vector<float> kick = lastKick(r);
        const double freshTimes = inv::dcAfter100ms(r.fresh, kSr) / dcLimit(inv::maxAbs(r.fresh));
        const double kickTimes = inv::dcAfter100ms(kick, kSr) / dcLimit(inv::maxAbs(kick));
        INFO("listed " << describe(c) << ": fresh " << freshTimes << " x the limit, after the retriggers " << kickTimes
                       << ": it passes now, take it off the list");
        CHECK(freshTimes >= 1.0);
        CHECK(kickTimes >= 1.0);
        failing += freshTimes >= 1.0 && kickTimes >= 1.0 ? 1u : 0u;
    }
    CHECK(failing == kRetrigDcFailing.size());
    CHECK(kRetrigDcFailing.size() <= 12);
}

// ------------------------------------------------------------------------------------------- row 8

namespace {

constexpr float kBumpHz = 1000.0f;

ParamValues disperserPatch(int stages) {
    ParamValues v;
    v.set(fx(Fx::Disperser, pid::kFxEnabled), 1.0f);
    v.set(fx(Fx::Disperser, pid::kFxRoute), static_cast<float>(Route::Tail));
    v.set(fx(Fx::Disperser, 2), kBumpHz);
    v.set(fx(Fx::Disperser, 3), 1.0f); // spread
    v.set(fx(Fx::Disperser, 4), static_cast<float>(stages));
    v.set(fx(Fx::Disperser, 5), 1.0f); // mix: the block's output alone
    return v.quantised();
}

constexpr std::size_t kImpulse = 65536;

/// Impulse response of the tail chain (the disperser alone) at a quality.
std::vector<float> graphDisperser(int stages, RenderQuality q) {
    const ParamValues v = disperserPatch(stages);
    LayerGraph g;
    g.prepare(kSr, 32, q);
    g.configure(v, CurveSet{}, describeGraph(v, CurveSet{}), 41);
    std::vector<float> x(kImpulse, 0.0f), y(kImpulse, 0.0f);
    x[0] = 1.0f;
    for (std::size_t i = 0; i < kImpulse; i += 32) g.processChain(Route::Tail, x.data() + i, y.data() + i, 32);
    return y;
}

/// The oracle: the block itself with the requested stages, as main's graph runs it in every quality.
std::vector<float> plainDisperser(int stages) {
    const ParamValues v = disperserPatch(stages);
    km::dsp::AllpassDisperser d;
    d.prepare(kSr, 32);
    d.setFrequency(v.get(fx(Fx::Disperser, 2)));
    d.setSpread(v.get(fx(Fx::Disperser, 3)));
    d.setStages(stages);
    d.reset();
    std::vector<float> h(kImpulse, 0.0f);
    h[0] = 1.0f;
    const km::dsp::ScopedNoDenormals guard; // the graph runs under the voice's FTZ/DAZ
    for (std::size_t i = 0; i < kImpulse; i += 32) d.process(h.data() + i, 32);
    return h;
}

/// Group delay in samples at one frequency: Re{ DTFT(n h) / DTFT(h) }, summed in double.
double groupDelayAt(const std::vector<float>& h, double hz) {
    const double w = 2.0 * std::numbers::pi * hz / kSr;
    std::complex<double> a(0.0), b(0.0);
    for (std::size_t n = 0; n < h.size(); ++n) {
        const std::complex<double> t = static_cast<double>(h[n]) * std::polar(1.0, -w * static_cast<double>(n));
        a += t;
        b += static_cast<double>(n) * t;
    }
    return (b * std::conj(a)).real() / std::norm(a);
}

} // namespace

TEST_CASE("live qualities run at most 32 disperser stages", "[p4-eng-001][fast][live][disperser]") {
    constexpr int kCap = km::dsp::AllpassDisperser::kMaxLiveStages;
    REQUIRE(kCap == 32);
    const double capDelay = groupDelayAt(plainDisperser(kCap), kBumpHz);
    REQUIRE(capDelay > 1000.0); // the bump is really there
    for (const int stages : {33, 64, 128}) {
        for (const auto q : kLiveQualities) {
            const double got = groupDelayAt(graphDisperser(stages, q), kBumpHz);
            INFO("quality " << qualityName(q) << ", " << stages << " stages: delay at the bump " << got << " samples, 32 stages "
                            << capDelay);
            CHECK(std::abs(got - capDelay) <= 0.5);
        }
        // The offline render keeps every requested stage.
        INFO("Reference, " << stages << " stages");
        CHECK(sameBytes(graphDisperser(stages, RenderQuality::Reference), plainDisperser(stages)));
    }
}

TEST_CASE("1 to 32 disperser stages are unchanged in every quality", "[p4-eng-001][fast][live][disperser]") {
    // Guard: the cap touches nothing at or below it. The oracle is the block driven directly.
    for (const int stages : {1, 2, 7, 16, 31, 32}) {
        const std::vector<float> want = plainDisperser(stages);
        for (const auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq, RenderQuality::Reference}) {
            INFO("quality " << qualityName(q) << ", " << stages << " stages");
            CHECK(sameBytes(graphDisperser(stages, q), want));
        }
    }
}

// ------------------------------------------------------------------------------------------- row 9

namespace {

/// The double bound of a bell, written out again from the definition in LayerGraph.cpp (D-254 round
/// 2): the L1 norm of its biquad (32 samples exactly, then the closed-form tail of its poles), the
/// largest over the eleven rates a bell can run at.
double biquadL1Bound(const km::dsp::RbjCoefs& c) {
    double s1 = 0.0, s2 = 0.0, sum = 0.0, y = 0.0, yPrev = 0.0;
    for (int n = 0; n < 32; ++n) {
        const double x = n == 0 ? 1.0 : 0.0;
        yPrev = y;
        y = c.b0 * x + s1;
        s1 = c.b1 * x - c.a1 * y + s2;
        s2 = c.b2 * x - c.a2 * y;
        sum += std::abs(y);
    }
    const double y0 = -c.a1 * y - c.a2 * yPrev, y1 = -c.a1 * y0 - c.a2 * y;
    const double disc = c.a1 * c.a1 - 4.0 * c.a2;
    double tail = std::numeric_limits<double>::infinity(), rho1 = 0.0, rho2 = 0.0;
    if (disc < 0.0) {
        const double r = std::sqrt(c.a2), re = -0.5 * c.a1, im = 0.5 * std::sqrt(-disc);
        rho1 = rho2 = r;
        if (r < 1.0 && im > 0.0) {
            const double wr = 0.5 * y0, wi = (wr * re - 0.5 * y1) / im;
            tail = 2.0 * std::hypot(wr, wi) / (1.0 - r);
        }
    } else {
        const double sq = std::sqrt(disc), p1 = 0.5 * (-c.a1 + sq), p2 = 0.5 * (-c.a1 - sq);
        rho1 = std::abs(p1);
        rho2 = std::abs(p2);
        if (rho1 < 1.0 && rho2 < 1.0 && p1 != p2) {
            const double u1 = (y1 - p2 * y0) / (p1 - p2), u2 = y0 - u1;
            tail = std::abs(u1) / (1.0 - rho1) + std::abs(u2) / (1.0 - rho2);
        }
    }
    if (rho1 < 1.0 && rho2 < 1.0) tail = std::min(tail, (std::abs(y0) + std::abs(c.a2 * y)) / ((1.0 - rho1) * (1.0 - rho2)));
    return sum + tail;
}

double doubleBellBound(const ParamValues& v, std::uint32_t b) {
    using km::dsp::RbjType;
    constexpr std::array<double, 11> kRates{32000.0,  44100.0,  48000.0,  88200.0,  96000.0,  176400.0,
                                            192000.0, 352800.0, 384000.0, 768000.0, 1536000.0};
    constexpr std::array<RbjType, 7> kTypes{RbjType::Peak,      RbjType::LowCut, RbjType::HighCut, RbjType::LowShelf,
                                            RbjType::HighShelf, RbjType::Notch,  RbjType::BandPass};
    const int type = v.getInt(pid::bell(b, pid::BellSlot::Type));
    const RbjType t = kTypes[static_cast<std::size_t>(type)];
    const bool cut = t == RbjType::LowCut || t == RbjType::HighCut || t == RbjType::Notch || t == RbjType::BandPass;
    const double q = std::clamp(static_cast<double>(v.get(pid::bell(b, pid::BellSlot::Q))), 0.1, 40.0);
    const double gain = cut ? 0.0 : std::clamp(static_cast<double>(v.get(pid::bell(b, pid::BellSlot::Gain))), -36.0, 36.0);
    const double hz = static_cast<double>(v.get(pid::bell(b, pid::BellSlot::Freq)));
    double worst = 1.0;
    for (const double fs : kRates)
        worst = std::max(worst, biquadL1Bound(km::dsp::rbjCoefs(t, fs, std::clamp(hz, 10.0, 0.49 * fs), gain, q)));
    return worst;
}

} // namespace

TEST_CASE("the stored bell bound is never below the double bound", "[p4-eng-001][fast][live][bell-bound]") {
    // On main static_cast<float> rounds to nearest, so about half of the bounds sit up to 6e-8 relative
    // below the double one: the level walk is then not an upper bound. Fix: round up when narrowing.
    std::mt19937 rng(4001u);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    const auto& reg = ParamRegistry::instance();
    auto draw = [&](ParamId id) {
        const auto& s = reg[*reg.indexOf(id)];
        return s.min + unit(rng) * (s.max - s.min);
    };
    std::size_t bells = 0, below = 0, loose = 0;
    double worst = 0.0;
    for (int set = 0; set < 500; ++set) {
        ParamValues v;
        for (std::uint32_t b = 0; b < pid::kNumEqBells; ++b) {
            v.set(pid::bell(b, pid::BellSlot::Enabled), 1.0f);
            v.set(pid::bell(b, pid::BellSlot::Route), static_cast<float>(b % 2 == 0 ? Route::Tail : Route::Bus));
            v.set(pid::bell(b, pid::BellSlot::Type), static_cast<float>(rng() % 7u));
            for (const auto s : {pid::BellSlot::Freq, pid::BellSlot::Gain, pid::BellSlot::Q}) v.set(pid::bell(b, s), draw(pid::bell(b, s)));
        }
        const ParamValues q = v.quantised();
        const GraphDesc d = describeGraph(q, CurveSet{});
        for (const Route r : {Route::Tail, Route::Bus}) {
            REQUIRE(d.size(r) == pid::kNumEqBells / 2);
            for (std::size_t i = 0; i < d.size(r); ++i) {
                const GraphBlock& k = d.at(r, i);
                const double exact = doubleBellBound(q, k.index), stored = static_cast<double>(k.bound);
                ++bells;
                if (stored < exact) {
                    ++below;
                    worst = std::max(worst, 1.0 - stored / exact);
                }
                // Rounded up, not padded: the next float at most (the oracle's own check too).
                if (std::abs(stored / exact - 1.0) > 2.5e-7) ++loose;
            }
        }
    }
    INFO(below << " of " << bells << " stored bounds below the double bound, worst relative shortfall " << worst);
    CHECK(bells == 10000);
    CHECK(below == 0);
    CHECK(loose == 0);
}
