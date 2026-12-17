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
// Extra step allowed when a note-on finds every core busy and drops the quietest one, for the fixed
// patterns below: measured 0.033 at most (3 cores, 96 kHz, 5 ms). It is not a general bound: that is
// the stolen core's weight (up to one third) times its signal, 0.082 above natural in random bursts
// at this -6 dB ceiling (D-235).
constexpr float kStealHeadroom = 0.04f;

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

TEST_CASE("two note-ons on one timestamp of an idle voice equal a fresh second note", "[voice][declick][crossfade]") {
    // The first note has not emitted a sample when the second arrives: there is nothing to fade out,
    // so the result is the second note alone, bit for bit (it used to play the first note's onset
    // at weight 1 fading out under the second: difference 0.92).
    for (const ParamValues& v : {declickSetup(), ParamValues{}}) {
        for (int firstNote : {41, 45, 60}) {
            INFO("first note " << firstNote);
            auto both = makeVoice(v);
            both->noteOn(firstNote, 127);
            both->noteOn(45, 100);
            auto fresh = makeVoice(v);
            fresh->noteOn(45, 100);
            std::vector<float> a, b;
            pull(*both, a, 6000);
            pull(*fresh, b, 6000);
            CHECK(a == b);
            // Three on one timestamp, and the same through processTimbre.
            auto three = makeVoice(v);
            three->noteOn(40, 90);
            three->noteOn(firstNote, 127);
            three->noteOn(45, 100);
            std::vector<float> c;
            pull(*three, c, 6000);
            CHECK(c == b);
        }
    }
}

TEST_CASE("a declick time changed inside a fade never lets the weights add up to more than one",
          "[voice][declick][crossfade]") {
    // Every core plays what a fresh voice plays for its note, scaled by its weight, so while the
    // weights add up to at most one the mix is never louder than the loudest core at that sample.
    // Saturated layers (24 dB into the clipper) make the cores about equally loud, so a weight sum
    // above one shows as a sample above the loudest standalone one (measured before the fix: peak
    // 1.170 against 0.997).
    ParamValues v;
    for (auto l : {Layer::Punch, Layer::Tail}) {
        v.set(pid::layer(l, LayerSlot::Level), 12.0f);
        v.set(pid::layer(l, LayerSlot::AmpAttack), 0.0f);
        v.set(pid::layer(l, LayerSlot::AmpHold), 3000.0f);
    }
    v.set(pid::fx(pid::Fx::BusClip, pid::kBusClipDrive), 24.0f);
    constexpr std::size_t kTail = 3000;
    auto standalone = [&](int note, std::size_t n) {
        auto voice = makeVoice(v);
        voice->noteOn(note, 127);
        std::vector<float> x;
        pull(*voice, x, n);
        return x;
    };
    for (float first : {5.0f, 2.0f, 3.0f}) {
        for (float second : {2.0f, 5.0f, 3.0f}) {
            for (std::size_t gap : {std::size_t{0}, std::size_t{10}, std::size_t{100}}) {
                INFO("declick " << first << " ms then " << second << " ms, gap " << gap);
                const std::size_t t1 = 6000, t2 = t1 + gap, total = t2 + kTail;
                const auto a = standalone(41, total);
                const auto b = standalone(43, total - t1);
                const auto c = standalone(45, total - t2);
                v.set(pid::kDeclickMs, first);
                auto voice = makeVoice(v);
                std::vector<float> x;
                voice->noteOn(41, 127);
                pull(*voice, x, t1);
                voice->noteOn(43, 127);
                pull(*voice, x, gap);
                v.set(pid::kDeclickMs, second);
                voice->setParams(v);
                voice->noteOn(45, 127);
                pull(*voice, x, kTail);
                REQUIRE(km::test::allFinite(x));
                std::size_t over = 0;
                for (std::size_t k = t1; k < total; ++k) {
                    float loudest = std::abs(a[k]);
                    loudest = std::max(loudest, std::abs(b[k - t1]));
                    if (k >= t2) loudest = std::max(loudest, std::abs(c[k - t2]));
                    if (std::abs(x[k]) > loudest * (1.0f + 1e-4f) + 1e-6f) ++over;
                }
                CHECK(over == 0);
            }
        }
    }
}

TEST_CASE("note-ons beyond the core count steal the quietest core with a bounded step", "[voice][declick][crossfade]") {
    // With every core busy the quietest is dropped: its step is its weight times its signal. 2 to 8
    // note-ons inside one fade, bursts of consecutive samples and evenly spread, at 44.1 and 96 kHz
    // with a 2 and a 5 ms declick. The bound is the natural step of the signal itself (the largest
    // sample to sample step of any one of the notes played alone) plus kStealHeadroom.
    for (double sr : {44100.0, 96000.0}) {
        for (float declickMs : {2.0f, 5.0f}) {
            ParamValues v = declickSetup();
            v.set(pid::kDeclickMs, declickMs);
            auto setup = [&] {
                auto voice = std::make_unique<KickVoice>();
                voice->prepare(sr, 512);
                voice->setParams(v);
                voice->setTempo(150.0);
                return voice;
            };
            auto pullN = [](KickVoice& voice, std::vector<float>& x, std::size_t n) {
                const std::size_t at = x.size();
                x.resize(at + n);
                for (std::size_t i = 0; i < n; i += 61) voice.process(x.data() + at + i, std::min<std::size_t>(61, n - i));
            };
            const auto fadeLen = static_cast<std::size_t>(std::lround(0.001 * declickMs * sr));
            const std::size_t onset = static_cast<std::size_t>(0.125 * sr);
            // Natural step: the largest step of any single note alone (the notes used below).
            float natural = 0.0f;
            for (int note : {41, 43, 41, 42, 43, 44, 45, 46, 47}) {
                auto voice = setup();
                voice->noteOn(note, 127);
                std::vector<float> fresh;
                pullN(*voice, fresh, onset + 4 * fadeLen);
                natural = std::max(natural, maxStep(fresh, 1, fresh.size()));
            }
            float worst = 0.0f;
            for (std::size_t notes = 2; notes <= 8; ++notes) {
                for (std::size_t spacing : {std::size_t{1}, std::size_t{3}, fadeLen / notes, fadeLen / (notes - 1)}) {
                    auto voice = setup();
                    std::vector<float> x;
                    voice->noteOn(41, 127);
                    pullN(*voice, x, onset);
                    const std::size_t from = x.size() - 64;
                    voice->noteOn(43, 100);
                    for (std::size_t k = 1; k < notes; ++k) {
                        pullN(*voice, x, spacing);
                        voice->noteOn(40 + static_cast<int>(k), 127);
                    }
                    pullN(*voice, x, 4 * fadeLen);
                    const float step = maxStep(x, from, x.size());
                    worst = std::max(worst, step);
                }
            }
            INFO("sr " << sr << " declick " << declickMs << " ms");
            CHECK(worst <= natural + kStealHeadroom);
        }
    }
}
