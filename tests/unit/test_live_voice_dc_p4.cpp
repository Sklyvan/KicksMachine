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

#include "PresetCorpus.h"
#include "RenderHelpers.h"
#include "RenderInvariants.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <vector>

using namespace km::test;
namespace inv = km::test::inv;

TEST_CASE("BLOCKED P4-ENG-001 live voice DC after the bus clipper", "[p4-eng-001][fast][!shouldfail]") {
    const double sr = 48000.0;
    for (const auto& e : corpus()) {
        for (const auto q : {RenderQuality::Eco, RenderQuality::Live, RenderQuality::LiveHq}) {
            for (const int note : {29, 36}) {
                INFO("entry " << e.name << " quality " << qualityName(q) << " note " << note);
                auto voice = makeVoice(e.effective, q, note, 127, 150.0, sr);
                const auto L = static_cast<std::size_t>(voice->lengthSamples());
                const std::size_t total = L + inv::continuationSamples(sr);
                std::vector<float> x(total, 0.0f);
                for (std::size_t i = 0; i < total; i += 512) voice->process(x.data() + i, std::min<std::size_t>(512, total - i));
                const std::vector<float> kick(x.begin(), x.begin() + static_cast<std::ptrdiff_t>(L));
                const double peak = inv::maxAbs(kick);
                const double dc = inv::dcAfter100ms(kick, sr);
                INFO("L=" << L << " peak=" << peak << " dc=" << dc);
                CHECK(dc < inv::kDcLimit * std::max(1.0, peak));
            }
        }
    }
}
