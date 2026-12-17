// Note-on during a running retrigger crossfade (PR #5 DSP review round 1, finding 1) and the
// cacheable timbre path after a retrigger (finding 5).
// Two note-ons on one timestamp are ordinary MIDI, and a note-on can land at any point of a fade.
// The old design reused the fading core: its tail dropped from weight 1 - r to 0 in one sample and
// the fading-in core jumped from r to 1 (a step of up to the full signal level). The voice now keeps
// every sounding core on its own weight ramp, so no weight ever jumps, and after the last fade the
// output equals a fresh note bit for bit.
#include "TestUtils.h"
#include "engine/KickVoice.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace km::engine;
using pid::Layer;
using pid::LayerSlot;

namespace {
constexpr double kSr = 48000.0;
constexpr float kStepBound = 0.1f; // the bound of the single-retrigger test in test_voice_lifecycle.cpp

/// The setup of the single-retrigger click test: smooth onsets, bus ceiling -6 dBFS, 3 ms declick.
ParamValues declickSetup() {
    ParamValues v;
    for (auto l : {Layer::Punch, Layer::Tail}) {
        v.set(pid::layer(l, LayerSlot::StartPhase), 0.0f);
        v.set(pid::layer(l, LayerSlot::AmpAttack), 3.0f);
    }
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipCeiling), -6.0f);
    v.set(pid::kDeclickMs, 3.0f);
    return v;
}

std::unique_ptr<KickVoice> makeVoice(const ParamValues& v) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512);
    voice->setParams(v);
    voice->setTempo(150.0);
    return voice;
}

void pull(KickVoice& voice, std::vector<float>& into, std::size_t n) {
    const std::size_t at = into.size();
    into.resize(at + n);
    for (std::size_t i = 0; i < n; i += 61) voice.process(into.data() + at + i, std::min<std::size_t>(61, n - i));
}

float maxStep(const std::vector<float>& x, std::size_t from, std::size_t to) {
    float m = 0.0f;
    for (std::size_t i = std::max<std::size_t>(from, 1); i < to && i < x.size(); ++i)
        m = std::max(m, std::abs(x[i] - x[i - 1]));
    return m;
}

struct Result {
    std::vector<float> x;
    std::size_t firstNoteOn = 0, lastNoteOn = 0;
};

/// A kick, then a retrigger 6000 samples in, then further note-ons `gaps[i]` samples after the
/// previous one (0 = the same sample), then 4800 samples more.
Result play(const ParamValues& v, const std::vector<std::size_t>& gaps, int lastNote = 41) {
    Result r;
    auto voice = makeVoice(v);
    voice->noteOn(41, 127);
    pull(*voice, r.x, 6000);
    r.firstNoteOn = r.x.size();
    voice->noteOn(43, 100);
    r.lastNoteOn = r.x.size();
    for (std::size_t k = 0; k < gaps.size(); ++k) {
        pull(*voice, r.x, gaps[k]);
        r.lastNoteOn = r.x.size();
        voice->noteOn(k + 1 == gaps.size() ? lastNote : 40 + static_cast<int>(k), 127);
    }
    pull(*voice, r.x, 4800);
    return r;
}

std::string name(const std::vector<std::size_t>& gaps) {
    std::string s;
    for (auto g : gaps) s += std::to_string(g) + " ";
    return s;
}
} // namespace

TEST_CASE("a note-on at any point of a running crossfade makes no click", "[voice][declick][crossfade]") {
    const ParamValues v = declickSetup();
    const auto fadeLen = static_cast<std::size_t>(std::lround(0.003 * kSr)); // 144
    for (std::size_t gap : {std::size_t{0}, std::size_t{1}, std::size_t{2}, std::size_t{5}, std::size_t{24},
                            std::size_t{72}, fadeLen - 1, fadeLen, fadeLen + 1, std::size_t{300}}) {
        INFO("second note-on " << gap << " samples after the first");
        const Result r = play(v, {gap});
        REQUIRE(km::test::allFinite(r.x));
        REQUIRE(std::abs(r.x[r.firstNoteOn - 1]) > 0.05f); // the old kick is loud at the first retrigger
        const float step = maxStep(r.x, r.firstNoteOn - 64, r.lastNoteOn + 2 * fadeLen);
        INFO("max step " << step);
        CHECK(step < kStepBound);
        // After the last fade the output is a fresh note, bit for bit.
        auto fresh = makeVoice(v);
        fresh->noteOn(41, 127);
        std::vector<float> f;
        pull(*fresh, f, 4800);
        for (std::size_t i = fadeLen + 1; i < 4800; i += 13) REQUIRE(r.x[r.lastNoteOn + i] == f[i]);
    }
}

TEST_CASE("several note-ons inside one fade make no click and end on a fresh note", "[voice][declick][crossfade]") {
    const ParamValues v = declickSetup();
    const auto fadeLen = static_cast<std::size_t>(std::lround(0.003 * kSr));
    const std::vector<std::vector<std::size_t>> sequences{
        {0, 0},          // three note-ons on one timestamp
        {0, 0, 0, 0, 0}, // six
        {1, 1, 1, 1},    // one per sample
        {10, 10, 10},    // every 10 samples inside one fade
        {20, 40, 5},     {37, 0, 61, 3}, {fadeLen / 2, fadeLen / 2, fadeLen / 2}, {7, 29, 11, 53, 2, 90},
    };
    for (const auto& gaps : sequences) {
        INFO("gaps " << name(gaps));
        const Result r = play(v, gaps);
        REQUIRE(km::test::allFinite(r.x));
        const float step = maxStep(r.x, r.firstNoteOn - 64, r.lastNoteOn + 2 * fadeLen);
        INFO("max step " << step);
        CHECK(step < kStepBound);
        auto fresh = makeVoice(v);
        fresh->noteOn(41, 127);
        std::vector<float> f;
        pull(*fresh, f, 4800);
        for (std::size_t i = fadeLen + 1; i < 4800; i += 13) REQUIRE(r.x[r.lastNoteOn + i] == f[i]);
    }
}

TEST_CASE("a storm of note-ons keeps the output bounded and ends on a fresh note", "[voice][declick][crossfade]") {
    const ParamValues v = declickSetup();
    std::vector<std::size_t> gaps;
    for (int i = 0; i < 40; ++i) gaps.push_back(static_cast<std::size_t>(i % 5 == 0 ? 0 : 1 + (i * 7) % 29));
    const Result r = play(v, gaps);
    REQUIRE(km::test::allFinite(r.x));
    CHECK(km::test::peakAbs(r.x) <= 1.0f);
    auto fresh = makeVoice(v);
    fresh->noteOn(41, 127);
    std::vector<float> f;
    pull(*fresh, f, 4800);
    const auto fadeLen = static_cast<std::size_t>(std::lround(0.003 * kSr));
    for (std::size_t i = fadeLen + 1; i < 4800; i += 13) REQUIRE(r.x[r.lastNoteOn + i] == f[i]);
}

TEST_CASE("the cacheable timbre path ignores a pending crossfade and the voice goes idle", "[voice][declick][timbre]") {
    ParamValues v;
    v.set(pid::kDeclickMs, 5.0f);
    auto voice = makeVoice(v);
    voice->noteOn(41, 127);
    std::vector<float> x(2400);
    voice->process(x.data(), x.size());
    voice->noteOn(41, 127); // retrigger: arms a crossfade that only process() would advance
    std::vector<float> t(48000 * 3);
    voice->processTimbre(t.data(), t.size());
    CHECK(km::test::allFinite(t));
    CHECK_FALSE(voice->isActive());
    // The timbre of the retriggered note is the one of a fresh note.
    auto fresh = makeVoice(v);
    fresh->noteOn(41, 127);
    std::vector<float> f(t.size());
    fresh->processTimbre(f.data(), f.size());
    CHECK(t == f);
}
