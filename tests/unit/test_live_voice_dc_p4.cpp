// BLOCKED P4-ENG-001 live voice DC after the bus clipper (docs/BLOCKERS.md, D-265).
//
// The DC assertion of the P1-ENG-008 live-path case ("the live voice path keeps the invariants"),
// moved here unchanged: same corpus, notes, qualities and threshold, 1e-3 x max(1, peak) on the D-260
// meter. Every other live-path invariant stays in that case. The bus clipper makes DC again after the
// voice's DC blocker, and the reference renderer's offline zero-phase removal (D-265) cannot run in a
// voice, so this fails today.
//
// [!shouldfail] is the BRIEF 13.6 "behind a flag" step, approved by Joan on 2026-12-19, not a
// weakening: the threshold is unchanged, the case runs in the fast suite, and it turns red the moment
// the defect is fixed. Removing the tag is the P4-ENG-001 unblock check.
//
// Strengthened after review round 3 (D-265): [!shouldfail] needs only one failing check, so it holds
// ONLY the 21 combinations that fail today, listed below. Every other corpus entry, note and quality,
// including real presets added later, is in the strict case, which may not fail. A guard checks the
// list names real corpus combinations and that the two cases together cover the whole corpus.

#include "BundledDcExceptions.h"
#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace km::test;
namespace inv = km::test::inv;
namespace pid = km::engine::pid;
using km::engine::ParamValues;
using km::engine::Route;
using pid::Fx;
using pid::fx;
using pid::Layer;
using pid::LayerSlot;

namespace {

constexpr double kSr = 48000.0;
constexpr std::array<int, 2> kNotes{29, 36};
constexpr std::array<RenderQuality, 3> kQualities{RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq};

struct Combo {
    std::string_view entry;
    int note;
    RenderQuality quality;
};

/// The live-path combinations whose DC is over the threshold today (48 kHz, D-260 meter): the bus
/// clipper's intermodulation (asym_diode_dc 0.026 to 0.029, about 0.09 since its Bias sounds, D-646; heavy_drive_chain C2 7.3e-3,
/// effects_all_on 3.0e-3 at F1 and 1.25e-2 at C2), plus reverb_fdn_long 6.0e-3. Since its loop corner
/// went to 6 Hz (D-444) the phaser keeps the rule ahead of the clipper, but it still shapes what the
/// clipper turns into DC: at C2 effects_all_on reads 0.07 x the limit without it. BLOCKERS P4-ENG-001.
constexpr std::array<Combo, 21> kKnownFailing{{
    {"asym_diode_dc", 29, RenderQuality::Eco},      {"asym_diode_dc", 29, RenderQuality::Live},
    {"asym_diode_dc", 29, RenderQuality::LiveHq},   {"asym_diode_dc", 36, RenderQuality::Eco},
    {"asym_diode_dc", 36, RenderQuality::Live},     {"asym_diode_dc", 36, RenderQuality::LiveHq},
    {"effects_all_on", 29, RenderQuality::Eco},     {"effects_all_on", 29, RenderQuality::Live},
    {"effects_all_on", 29, RenderQuality::LiveHq},  {"effects_all_on", 36, RenderQuality::Eco},
    {"effects_all_on", 36, RenderQuality::Live},    {"effects_all_on", 36, RenderQuality::LiveHq},
    {"heavy_drive_chain", 36, RenderQuality::Eco},  {"heavy_drive_chain", 36, RenderQuality::Live},
    {"heavy_drive_chain", 36, RenderQuality::LiveHq},
    {"reverb_fdn_long", 29, RenderQuality::Eco},    {"reverb_fdn_long", 29, RenderQuality::Live},
    {"reverb_fdn_long", 29, RenderQuality::LiveHq}, {"reverb_fdn_long", 36, RenderQuality::Eco},
    {"reverb_fdn_long", 36, RenderQuality::Live},   {"reverb_fdn_long", 36, RenderQuality::LiveHq},
}};

bool knownFailing(std::string_view entry, int note, RenderQuality q) {
    return std::any_of(kKnownFailing.begin(), kKnownFailing.end(),
                       [&](const Combo& c) { return c.entry == entry && c.note == note && c.quality == q; });
}

/// The live path of one combination, checked against the unchanged threshold 1e-3 x max(1, peak).
void checkLiveDc(const CorpusEntry& e, int note, RenderQuality q) {
    INFO("entry " << e.name << " quality " << qualityName(q) << " note " << note);
    auto voice = makeVoice(e.effective, q, note, 127, 150.0, kSr);
    const auto L = static_cast<std::size_t>(voice->lengthSamples());
    const std::size_t total = L + inv::continuationSamples(kSr);
    std::vector<float> x(total, 0.0f);
    for (std::size_t i = 0; i < total; i += 512) voice->process(x.data() + i, std::min<std::size_t>(512, total - i));
    const std::vector<float> kick(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(L));
    const double peak = inv::maxAbs(kick);
    const double dc = inv::dcAfter100ms(kick, kSr);
    INFO("L=" << L << " peak=" << peak << " dc=" << dc);
    // A bundled preset with an accepted reading of its own (D-661) may not get worse than that.
    CHECK(dc < allowedLiveDc(e, note, kSr) * inv::kDcLimit * std::max(1.0, peak));
}

} // namespace

TEST_CASE("P4-ENG-001 live voice DC: every combination that passes today stays under the threshold", "[p4-eng-001][fast]") {
    std::size_t strict = 0;
    for (const auto& e : corpus())
        for (const auto q : kQualities)
            for (const int note : kNotes) {
                if (knownFailing(e.name, note, q)) continue;
                ++strict;
                checkLiveDc(e, note, q);
            }
    // Guard: every listed combination is a real corpus combination (a renamed fixture cannot drop out
    // of the flagged case unnoticed), and the strict and flagged cases together cover the whole corpus.
    for (const Combo& c : kKnownFailing) {
        INFO("listed " << c.entry << " note " << c.note << " quality " << qualityName(c.quality));
        CHECK(findEntry(c.entry) != nullptr);
        CHECK(std::find(kNotes.begin(), kNotes.end(), c.note) != kNotes.end());
    }
    CHECK(strict + kKnownFailing.size() == corpus().size() * kNotes.size() * kQualities.size());
    CHECK(strict >= 93); // 19 fixtures x 6 combinations, less the 21 listed
}

TEST_CASE("BLOCKED P4-ENG-001 live voice DC after the bus clipper", "[p4-eng-001][fast][!shouldfail]") {
    for (const Combo& c : kKnownFailing) {
        const CorpusEntry* e = findEntry(c.entry);
        REQUIRE(e != nullptr);
        checkLiveDc(*e, c.note, c.quality);
    }
}

// ------------------------------------------------------------------------------------------------
// P4-ENG-001 row 4 and Amendment 1 (docs/contracts/P4-ENG-001.md). They add to the two cases above
// and change nothing in them. The strict case without a list (row 3) waits on branch
// tests/p4-live-dc-strict for the feature that fixes the DC (D-443).

namespace {

struct LiveDc {
    double dc = 0.0;
    double peak = 0.0;
    [[nodiscard]] bool ok() const { return dc < inv::kDcLimit * std::max(1.0, peak); } // the unchanged rule
};

LiveDc readLiveDc(const CorpusEntry& e, int note, RenderQuality q) {
    const std::vector<float> kick = renderLive(e.effective, q, note, 127, 150.0, kSr, 512);
    return LiveDc{inv::dcAfter100ms(kick, kSr), inv::maxAbs(kick)};
}

} // namespace

TEST_CASE("every listed combination still fails on its own", "[p4-eng-001][fast][live-dc]") {
    // Row 4: [!shouldfail] needs only one failing check, so a partial fix (the phaser alone, say) would
    // go unnoticed. A listed combination that passes must leave kKnownFailing, which puts it in the
    // strict case at the top. The list can only shrink.
    std::size_t failing = 0;
    for (const Combo& c : kKnownFailing) {
        const CorpusEntry* e = findEntry(c.entry);
        REQUIRE(e != nullptr);
        const LiveDc r = readLiveDc(*e, c.note, c.quality);
        INFO("listed " << c.entry << " quality " << qualityName(c.quality) << " note " << c.note << " dc=" << r.dc
                       << " peak=" << r.peak << ": it passes now, take it off the list");
        CHECK_FALSE(r.ok());
        failing += r.ok() ? 0u : 1u;
    }
    CHECK(failing == kKnownFailing.size());
    CHECK(kKnownFailing.size() <= 21);
}

// ------------------------------------------------------------------------------------------------
// P4-ENG-001, Amendment 1: the saw tail joins the known failures (D-443). No corpus entry has a saw
// tail or a clipped positive flanger, and both are ordinary hard-dance sounds. The voice's DC blocker
// sits before the bus clipper: its input is DC free, but carries even harmonics, and the tanh turns
// those into DC with nothing after it to take it out. Same two-sided structure as above: a listed
// combination must still fail on its own, every other one is under the strict rule.

namespace {

/// A held saw tail alone. With `feedback` above 0 it runs through the key-tracked flanger with
/// positive polarity (feedback peaks on the harmonics), then the bus clipper at `driveDb`.
struct SawCombo {
    float driveDb;
    float feedback;
    float k;
    int note;
    RenderQuality quality;
};

ParamValues sawTail(const SawCombo& c) {
    ParamValues v;
    for (std::uint32_t l = 0; l < pid::kNumLayers; ++l)
        v.set(pid::layer(static_cast<Layer>(l), LayerSlot::Enabled), static_cast<Layer>(l) == Layer::Tail ? 1.0f : 0.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::Waveform), 2.0f); // saw
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHold), 250.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpDecay), 400.0f);
    v.set(pid::kVoiceLengthSec, 0.5f);
    v.set(fx(Fx::BusClip, pid::kBusClipDrive), c.driveDb);
    if (c.feedback > 0.0f) {
        v.set(fx(Fx::Flanger, pid::kFxEnabled), 1.0f);
        v.set(fx(Fx::Flanger, pid::kFxRoute), static_cast<float>(Route::Tail));
        v.set(fx(Fx::Flanger, 2), 1.0f); // key track
        v.set(fx(Fx::Flanger, 3), c.k);
        v.set(fx(Fx::Flanger, 5), c.feedback);
        v.set(fx(Fx::Flanger, 6), 0.0f); // positive
        v.set(fx(Fx::Flanger, 7), 0.5f);
    }
    return v;
}

bool operator==(const SawCombo& a, const SawCombo& b) {
    return a.driveDb == b.driveDb && a.feedback == b.feedback && a.k == b.k && a.note == b.note && a.quality == b.quality;
}

std::vector<SawCombo> sawGrid() {
    std::vector<SawCombo> grid;
    for (const auto q : kQualities)
        for (const float driveDb : {6.0f, 12.0f, 24.0f})
            for (const float feedback : {0.0f, 0.5f, 0.8f, 0.95f})
                for (const float k : {1.0f, 2.0f}) {
                    if (feedback == 0.0f && k != 1.0f) continue; // no flanger: k does nothing
                    for (const int note : kNotes) grid.push_back({driveDb, feedback, k, note, q});
                }
    return grid;
}

constexpr auto kEco = RenderQuality::Eco;
constexpr auto kLive = RenderQuality::Live;
constexpr auto kLiveHq = RenderQuality::LiveHq;

/// {bus drive dB, flanger feedback (0: no flanger), flanger k, note, quality}. On main every one of
/// them fails, 8.5 to 71 times the limit, the same at the three qualities. The flanger is not needed:
/// the saw tail alone reads 8.5 to 62 times.
constexpr std::array<SawCombo, 126> kKnownFailingSaw{{
    {6.0f, 0.00f, 1.0f, 29, kEco}, {6.0f, 0.00f, 1.0f, 29, kLive}, {6.0f, 0.00f, 1.0f, 29, kLiveHq},
    {6.0f, 0.00f, 1.0f, 36, kEco}, {6.0f, 0.00f, 1.0f, 36, kLive}, {6.0f, 0.00f, 1.0f, 36, kLiveHq},
    {6.0f, 0.50f, 1.0f, 29, kEco}, {6.0f, 0.50f, 1.0f, 29, kLive}, {6.0f, 0.50f, 1.0f, 29, kLiveHq},
    {6.0f, 0.50f, 1.0f, 36, kEco}, {6.0f, 0.50f, 1.0f, 36, kLive}, {6.0f, 0.50f, 1.0f, 36, kLiveHq},
    {6.0f, 0.50f, 2.0f, 29, kEco}, {6.0f, 0.50f, 2.0f, 29, kLive}, {6.0f, 0.50f, 2.0f, 29, kLiveHq},
    {6.0f, 0.50f, 2.0f, 36, kEco}, {6.0f, 0.50f, 2.0f, 36, kLive}, {6.0f, 0.50f, 2.0f, 36, kLiveHq},
    {6.0f, 0.80f, 1.0f, 29, kEco}, {6.0f, 0.80f, 1.0f, 29, kLive}, {6.0f, 0.80f, 1.0f, 29, kLiveHq},
    {6.0f, 0.80f, 1.0f, 36, kEco}, {6.0f, 0.80f, 1.0f, 36, kLive}, {6.0f, 0.80f, 1.0f, 36, kLiveHq},
    {6.0f, 0.80f, 2.0f, 29, kEco}, {6.0f, 0.80f, 2.0f, 29, kLive}, {6.0f, 0.80f, 2.0f, 29, kLiveHq},
    {6.0f, 0.80f, 2.0f, 36, kEco}, {6.0f, 0.80f, 2.0f, 36, kLive}, {6.0f, 0.80f, 2.0f, 36, kLiveHq},
    {6.0f, 0.95f, 1.0f, 29, kEco}, {6.0f, 0.95f, 1.0f, 29, kLive}, {6.0f, 0.95f, 1.0f, 29, kLiveHq},
    {6.0f, 0.95f, 1.0f, 36, kEco}, {6.0f, 0.95f, 1.0f, 36, kLive}, {6.0f, 0.95f, 1.0f, 36, kLiveHq},
    {6.0f, 0.95f, 2.0f, 29, kEco}, {6.0f, 0.95f, 2.0f, 29, kLive}, {6.0f, 0.95f, 2.0f, 29, kLiveHq},
    {6.0f, 0.95f, 2.0f, 36, kEco}, {6.0f, 0.95f, 2.0f, 36, kLive}, {6.0f, 0.95f, 2.0f, 36, kLiveHq},
    {12.0f, 0.00f, 1.0f, 29, kEco}, {12.0f, 0.00f, 1.0f, 29, kLive}, {12.0f, 0.00f, 1.0f, 29, kLiveHq},
    {12.0f, 0.00f, 1.0f, 36, kEco}, {12.0f, 0.00f, 1.0f, 36, kLive}, {12.0f, 0.00f, 1.0f, 36, kLiveHq},
    {12.0f, 0.50f, 1.0f, 29, kEco}, {12.0f, 0.50f, 1.0f, 29, kLive}, {12.0f, 0.50f, 1.0f, 29, kLiveHq},
    {12.0f, 0.50f, 1.0f, 36, kEco}, {12.0f, 0.50f, 1.0f, 36, kLive}, {12.0f, 0.50f, 1.0f, 36, kLiveHq},
    {12.0f, 0.50f, 2.0f, 29, kEco}, {12.0f, 0.50f, 2.0f, 29, kLive}, {12.0f, 0.50f, 2.0f, 29, kLiveHq},
    {12.0f, 0.50f, 2.0f, 36, kEco}, {12.0f, 0.50f, 2.0f, 36, kLive}, {12.0f, 0.50f, 2.0f, 36, kLiveHq},
    {12.0f, 0.80f, 1.0f, 29, kEco}, {12.0f, 0.80f, 1.0f, 29, kLive}, {12.0f, 0.80f, 1.0f, 29, kLiveHq},
    {12.0f, 0.80f, 1.0f, 36, kEco}, {12.0f, 0.80f, 1.0f, 36, kLive}, {12.0f, 0.80f, 1.0f, 36, kLiveHq},
    {12.0f, 0.80f, 2.0f, 29, kEco}, {12.0f, 0.80f, 2.0f, 29, kLive}, {12.0f, 0.80f, 2.0f, 29, kLiveHq},
    {12.0f, 0.80f, 2.0f, 36, kEco}, {12.0f, 0.80f, 2.0f, 36, kLive}, {12.0f, 0.80f, 2.0f, 36, kLiveHq},
    {12.0f, 0.95f, 1.0f, 29, kEco}, {12.0f, 0.95f, 1.0f, 29, kLive}, {12.0f, 0.95f, 1.0f, 29, kLiveHq},
    {12.0f, 0.95f, 1.0f, 36, kEco}, {12.0f, 0.95f, 1.0f, 36, kLive}, {12.0f, 0.95f, 1.0f, 36, kLiveHq},
    {12.0f, 0.95f, 2.0f, 29, kEco}, {12.0f, 0.95f, 2.0f, 29, kLive}, {12.0f, 0.95f, 2.0f, 29, kLiveHq},
    {12.0f, 0.95f, 2.0f, 36, kEco}, {12.0f, 0.95f, 2.0f, 36, kLive}, {12.0f, 0.95f, 2.0f, 36, kLiveHq},
    {24.0f, 0.00f, 1.0f, 29, kEco}, {24.0f, 0.00f, 1.0f, 29, kLive}, {24.0f, 0.00f, 1.0f, 29, kLiveHq},
    {24.0f, 0.00f, 1.0f, 36, kEco}, {24.0f, 0.00f, 1.0f, 36, kLive}, {24.0f, 0.00f, 1.0f, 36, kLiveHq},
    {24.0f, 0.50f, 1.0f, 29, kEco}, {24.0f, 0.50f, 1.0f, 29, kLive}, {24.0f, 0.50f, 1.0f, 29, kLiveHq},
    {24.0f, 0.50f, 1.0f, 36, kEco}, {24.0f, 0.50f, 1.0f, 36, kLive}, {24.0f, 0.50f, 1.0f, 36, kLiveHq},
    {24.0f, 0.50f, 2.0f, 29, kEco}, {24.0f, 0.50f, 2.0f, 29, kLive}, {24.0f, 0.50f, 2.0f, 29, kLiveHq},
    {24.0f, 0.50f, 2.0f, 36, kEco}, {24.0f, 0.50f, 2.0f, 36, kLive}, {24.0f, 0.50f, 2.0f, 36, kLiveHq},
    {24.0f, 0.80f, 1.0f, 29, kEco}, {24.0f, 0.80f, 1.0f, 29, kLive}, {24.0f, 0.80f, 1.0f, 29, kLiveHq},
    {24.0f, 0.80f, 1.0f, 36, kEco}, {24.0f, 0.80f, 1.0f, 36, kLive}, {24.0f, 0.80f, 1.0f, 36, kLiveHq},
    {24.0f, 0.80f, 2.0f, 29, kEco}, {24.0f, 0.80f, 2.0f, 29, kLive}, {24.0f, 0.80f, 2.0f, 29, kLiveHq},
    {24.0f, 0.80f, 2.0f, 36, kEco}, {24.0f, 0.80f, 2.0f, 36, kLive}, {24.0f, 0.80f, 2.0f, 36, kLiveHq},
    {24.0f, 0.95f, 1.0f, 29, kEco}, {24.0f, 0.95f, 1.0f, 29, kLive}, {24.0f, 0.95f, 1.0f, 29, kLiveHq},
    {24.0f, 0.95f, 1.0f, 36, kEco}, {24.0f, 0.95f, 1.0f, 36, kLive}, {24.0f, 0.95f, 1.0f, 36, kLiveHq},
    {24.0f, 0.95f, 2.0f, 29, kEco}, {24.0f, 0.95f, 2.0f, 29, kLive}, {24.0f, 0.95f, 2.0f, 29, kLiveHq},
    {24.0f, 0.95f, 2.0f, 36, kEco}, {24.0f, 0.95f, 2.0f, 36, kLive}, {24.0f, 0.95f, 2.0f, 36, kLiveHq},
}};

bool sawListed(const SawCombo& c) {
    return std::find(kKnownFailingSaw.begin(), kKnownFailingSaw.end(), c) != kKnownFailingSaw.end();
}

std::string describe(const SawCombo& c) {
    return std::string(qualityName(c.quality)) + " drive " + std::to_string(c.driveDb) + " feedback " +
           std::to_string(c.feedback) + " k " + std::to_string(c.k) + " note " + std::to_string(c.note);
}

/// The live path of one saw tail with the bus clipper on or off.
LiveDc readSawDc(const SawCombo& c, bool clipperOn) {
    ParamValues v = sawTail(c);
    v.set(fx(Fx::BusClip, pid::kFxEnabled), clipperOn ? 1.0f : 0.0f);
    const std::vector<float> kick = renderLive(v, c.quality, c.note, 127, 150.0, kSr, 512);
    return LiveDc{inv::dcAfter100ms(kick, kSr), inv::maxAbs(kick)};
}

} // namespace

TEST_CASE("P4-ENG-001 saw tail into the bus clipper: every combination that passes today stays under the threshold",
          "[p4-eng-001][fast][live-dc]") {
    std::size_t strict = 0;
    for (const SawCombo& c : sawGrid()) {
        INFO(describe(c));
        // Control: the clipper's own input keeps the rule, so what the list holds is the clipper's DC.
        const LiveDc open = readSawDc(c, false);
        INFO("clipper off dc=" << open.dc << " peak=" << open.peak);
        CHECK(open.ok());
        if (sawListed(c)) continue;
        ++strict;
        const LiveDc r = readSawDc(c, true);
        INFO("clipper on dc=" << r.dc << " peak=" << r.peak);
        CHECK(r.ok());
    }
    // The strict and listed combinations together are the whole grid (a list entry outside it, or one
    // written twice, shows here).
    CHECK(strict + kKnownFailingSaw.size() == sawGrid().size());
}

TEST_CASE("every listed saw tail combination still fails on its own", "[p4-eng-001][fast][live-dc]") {
    std::size_t failing = 0;
    for (const SawCombo& c : kKnownFailingSaw) {
        const LiveDc r = readSawDc(c, true);
        INFO("listed " << describe(c) << " dc=" << r.dc << " peak=" << r.peak << ": it passes now, take it off the list");
        CHECK(r.peak > 0.1); // it sounds: the reading is not of a silent buffer
        CHECK_FALSE(r.ok());
        failing += r.ok() ? 0u : 1u;
    }
    CHECK(failing == kKnownFailingSaw.size());
    CHECK(kKnownFailingSaw.size() <= 126);
}
