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

#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

using namespace km::test;
namespace inv = km::test::inv;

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
/// clipper's intermodulation (asym_diode_dc 0.026 to 0.029, heavy_drive_chain C2 7.3e-3) and the
/// phaser's ringing (effects_all_on 4.3e-3 and 1.2e-2), plus reverb_fdn_long 6.0e-3. BLOCKERS P4-ENG-001.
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
    CHECK(dc < inv::kDcLimit * std::max(1.0, peak));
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
