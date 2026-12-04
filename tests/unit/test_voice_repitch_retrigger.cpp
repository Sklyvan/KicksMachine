// P3-DSP-021 (render and repitch inside the voice) and P3-DSP-022 (punch retrigger).
// Retrigger acceptance: the second hit appears at the programmed offset within 1 sample at 160 BPM;
// level and pitch offsets verified by spectral analysis within 0.5 dB and 5 cents.
// Also: block-size independence, bit-exact render-key semantics and bounded note-on cost.
#include "dsp/Denormals.h"
#include "engine/KeyTracking.h"
#include "engine/KickVoice.h"
#include "engine/RenderKey.h"
#include "engine/TempoTime.h"
#include "TestUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>
#include <numbers>
#include <random>
#include <vector>

using namespace km::engine;
using pid::Layer;
using pid::LayerSlot;
using pid::RetrigSlot;

namespace {
constexpr double kSr = 48000.0;

std::vector<float> render(const ParamValues& v, int note, double bpm, std::size_t n, int chunkSeed = 0,
                          km::dsp::RenderQuality q = km::dsp::RenderQuality::Live) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, q);
    voice->setParams(v);
    voice->setTempo(bpm);
    voice->noteOn(note, 127);
    std::vector<float> x(n);
    if (chunkSeed == 0) {
        voice->processTimbre(x.data(), n);
    } else {
        std::mt19937 rng(static_cast<unsigned>(chunkSeed));
        for (std::size_t p = 0; p < n;) {
            const std::size_t c = std::min<std::size_t>(n - p, 1 + rng() % 257);
            voice->processTimbre(x.data() + p, c);
            p += c;
        }
    }
    return x;
}

/// Only one layer, a steady sine (no pitch drop), long hold, no bus clip and no level change.
ParamValues singleLayer(Layer layer, int fixedNote, float keyTrack, bool repitch) {
    ParamValues v;
    for (auto l : {Layer::Tok, Layer::Tick, Layer::Punch, Layer::Tail, Layer::Rumble, Layer::Noise})
        v.set(pid::layer(l, LayerSlot::Enabled), l == layer ? 1.0f : 0.0f);
    v.set(pid::layer(layer, LayerSlot::Waveform), 0.0f);
    v.set(pid::layer(layer, LayerSlot::Level), 0.0f);
    v.set(pid::layer(layer, LayerSlot::PitchStart), 0.0f);
    v.set(pid::layer(layer, LayerSlot::StartPhase), 0.0f);
    v.set(pid::layer(layer, LayerSlot::FixedNote), static_cast<float>(fixedNote));
    v.set(pid::layer(layer, LayerSlot::KeyTrack), keyTrack);
    v.set(pid::layer(layer, LayerSlot::AmpAttack), 0.0f);
    v.set(pid::layer(layer, LayerSlot::AmpHold), 1000.0f);
    v.set(pid::layer(layer, LayerSlot::AmpDecay), 400.0f);
    v.set(pid::layer(layer, LayerSlot::LengthMode), 0.0f);
    v.set(pid::layer(layer, LayerSlot::Repitch), repitch ? 1.0f : 0.0f);
    v.set(pid::fx(pid::Fx::BusClip, pid::kFxEnabled), 0.0f);
    v.set(pid::kVoiceLengthSec, 4.0f);
    return v;
}

/// Hann-windowed single-bin DFT magnitude (sine-referenced, linear) at `hz`.
double toneAmp(const std::vector<float>& x, std::size_t off, std::size_t n, double hz) {
    double re = 0.0, im = 0.0, ws = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n));
        const double ph = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / kSr;
        re += w * x[off + i] * std::cos(ph);
        im += w * x[off + i] * std::sin(ph);
        ws += w;
    }
    return 2.0 * std::sqrt(re * re + im * im) / ws;
}

/// Spectral peak frequency near `guess`: maximum of the windowed DFT on a 0.05-cent grid.
double peakHz(const std::vector<float>& x, std::size_t off, std::size_t n, double guess) {
    double best = guess, bestA = -1.0;
    for (double c = -60.0; c <= 60.0; c += 0.05) {
        const double hz = guess * std::exp2(c / 1200.0);
        const double a = toneAmp(x, off, n, hz);
        if (a > bestA) {
            bestA = a;
            best = hz;
        }
    }
    return best;
}

double cents(double a, double b) { return 1200.0 * std::log2(a / b); }
} // namespace

// ---------------------------------------------------------------------------------------------
// Render and repitch in the voice

TEST_CASE("a repitched layer is its base-note render read at the note's speed", "[voice][repitch]") {
    // Tail on F1 (fixed note 41), fully key-tracked. Played an octave up with repitch, it is the
    // note-41 render read twice as fast, with the envelope times of the base render stretched by the
    // ratio (D-080): the pitch doubles, the envelope (hold, decay, kick length) does not change.
    // (Compared through short-time RMS envelopes: the bus DC blocker shifts 87 Hz and 175 Hz by
    // different phases, so a sample-by-sample comparison would measure the DC blocker.)
    const auto v = singleLayer(Layer::Tail, 41, 1.0f, true);
    const auto base = render(v, 41, 150.0, 96000);
    const auto up = render(v, 53, 150.0, 96000);
    const auto direct = render(singleLayer(Layer::Tail, 41, 1.0f, false), 53, 150.0, 96000);
    auto rms = [](const std::vector<float>& x, std::size_t from, std::size_t n) {
        double s = 0.0;
        for (std::size_t i = from; i < from + n; ++i) s += static_cast<double>(x[i]) * x[i];
        return std::sqrt(s / static_cast<double>(n));
    };
    // Windows of exactly 10 periods of the base note (20 of the octave up) so the RMS has no bias.
    const auto w = static_cast<std::size_t>(std::lround(10.0 * kSr / midiNoteHz(41)));
    double worstBase = 0.0, worstDirect = 0.0;
    for (std::size_t k = 1; (k + 1) * w <= base.size(); ++k) {
        const double a = rms(up, k * w, w);
        const double b = rms(base, k * w, w);
        const double d = rms(direct, k * w, w);
        if (b < 0.01) continue;
        worstBase = std::max(worstBase, std::abs(20.0 * std::log10(a / b)));
        worstDirect = std::max(worstDirect, std::abs(20.0 * std::log10(a / d)));
    }
    INFO("worst envelope deviation " << worstBase << " dB from the base note, " << worstDirect
                                     << " dB from the direct render");
    CHECK(worstBase < 0.2);
    CHECK(worstDirect < 0.2);
    CHECK(std::abs(cents(peakHz(up, 2000, 16000, midiNoteHz(53)), 2.0 * peakHz(base, 2000, 16000, midiNoteHz(41)))) < 1.0);
    CHECK(up != direct); // the repitch path really ran
    // Both end with the base render: silent after hold plus decay (1.4 s) and the DC blocker tail.
    CHECK(km::test::peakAbs(std::vector<float>(up.begin() + 80000, up.end())) < 1e-3f);
}
TEST_CASE("repitched layers keep the key-tracked pitch within 1 cent", "[voice][repitch]") {
    const auto v = singleLayer(Layer::Tail, 41, 1.0f, true);
    for (int note : {29, 35, 41, 46, 53}) {
        const auto x = render(v, note, 150.0, 24000);
        const double expected = midiNoteHz(note);
        const double hz = peakHz(x, 2000, 16000, expected);
        INFO("note " << note << ": " << hz << " Hz, expected " << expected);
        CHECK(std::abs(cents(hz, expected)) < 1.0);
    }
}

TEST_CASE("live varispeed goes up at most an octave and reference two with the pitch exact", "[voice][repitch]") {
    // D-083: pitching up by r costs r times the base synthesis and r times the kernel taps, so the
    // live renderer varispeeds upwards by at most 12 semitones (the rest moves the base note) while
    // the reference renderer keeps +-24. Downwards both keep -24. Checked through the base samples
    // the repitch stream pulls per output sample (the varispeed ratio), the pitch, and the live
    // envelope against the reference one at +24.
    const auto v = singleLayer(Layer::Tail, 41, 1.0f, true);
    constexpr std::size_t kOut = 9600;
    auto baseSamples = [&](int note, km::dsp::RenderQuality q) {
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(kSr, 512, q);
        voice->setParams(v);
        voice->setTempo(150.0);
        voice->noteOn(note, 127);
        std::vector<float> x(kOut);
        voice->processTimbre(x.data(), kOut);
        return static_cast<double>(voice->repitchBaseSamplesRendered()) / static_cast<double>(kOut);
    };
    struct Case {
        int note;
        double live, reference; // expected varispeed ratio
    };
    for (const Case c : {Case{65, 2.0, 4.0}, Case{59, 2.0, std::exp2(18.0 / 12.0)}, Case{53, 2.0, 2.0},
                         Case{46, std::exp2(5.0 / 12.0), std::exp2(5.0 / 12.0)}, Case{17, 0.25, 0.25}}) {
        const double live = baseSamples(c.note, km::dsp::RenderQuality::Live);
        const double ref = baseSamples(c.note, km::dsp::RenderQuality::Reference);
        INFO("note " << c.note << ": base samples per output " << live << " live, " << ref << " reference");
        // The stream reads ahead by at most one 32-sample chunk plus the kernel half width.
        CHECK(live >= c.live);
        CHECK(live < c.live + 160.0 / static_cast<double>(kOut));
        CHECK(ref >= c.reference);
        CHECK(ref < c.reference + 320.0 / static_cast<double>(kOut));
        CHECK(baseSamples(c.note, km::dsp::RenderQuality::Eco) == live);
        CHECK(baseSamples(c.note, km::dsp::RenderQuality::LiveHq) == live);
    }
    // +24 semitones: exact pitch in both, and the same envelope (RMS over windows of 40 periods).
    const auto live = render(v, 65, 150.0, 48000, 0, km::dsp::RenderQuality::Live);
    const auto ref = render(v, 65, 150.0, 48000, 0, km::dsp::RenderQuality::Reference);
    for (const auto* x : {&live, &ref}) {
        const double hz = peakHz(*x, 2000, 16000, midiNoteHz(65));
        INFO("note 65: " << hz << " Hz");
        CHECK(std::abs(cents(hz, midiNoteHz(65))) < 1.0);
    }
    auto rms = [](const std::vector<float>& x, std::size_t from, std::size_t n) {
        double s = 0.0;
        for (std::size_t i = from; i < from + n; ++i) s += static_cast<double>(x[i]) * x[i];
        return std::sqrt(s / static_cast<double>(n));
    };
    const auto w = static_cast<std::size_t>(std::lround(40.0 * kSr / midiNoteHz(65)));
    double worst = 0.0;
    for (std::size_t k = 1; (k + 1) * w <= live.size(); ++k) {
        const double a = rms(live, k * w, w), b = rms(ref, k * w, w);
        if (b < 0.01) continue;
        worst = std::max(worst, std::abs(20.0 * std::log10(a / b)));
    }
    INFO("worst live vs reference envelope deviation at +24 semitones: " << worst << " dB");
    CHECK(worst < 0.2);
}

TEST_CASE("a beat-held repitched layer stays locked to the tempo", "[voice][repitch][tempo]") {
    // One beat is 0.5 s at 120 BPM and 0.4 s at 150 BPM whatever the note (square tail, 1 ms decay,
    // measured like the tempo tests: the last sample above half the held level).
    auto v = singleLayer(Layer::Tail, 41, 1.0f, true);
    v.set(pid::layer(Layer::Tail, LayerSlot::Waveform), 3.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::LengthMode), 1.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpHoldBeats), 1.0f);
    v.set(pid::layer(Layer::Tail, LayerSlot::AmpDecay), 1.0f);
    for (double bpm : {120.0, 150.0}) {
        for (int note : {41, 53, 29}) {
            const auto x = render(v, note, bpm, 36000);
            float level = 0.0f;
            for (std::size_t i = 480; i < 4800; ++i) level = std::max(level, std::abs(x[i]));
            std::size_t last = 0;
            for (std::size_t i = 0; i < x.size(); ++i)
                if (std::abs(x[i]) > 0.5f * level) last = i;
            const double ms = 1000.0 * static_cast<double>(last) / kSr;
            INFO("note " << note << " at " << bpm << " BPM: held " << ms << " ms");
            CHECK(std::abs(ms - 60000.0 / bpm) < 1.0);
        }
    }
}
TEST_CASE("the default kick at its base note is unchanged by repitch", "[voice][repitch]") {
    ParamValues on;
    ParamValues off;
    off.set(pid::layer(Layer::Tail, LayerSlot::Repitch), 0.0f);
    REQUIRE(on.getBool(pid::layer(Layer::Tail, LayerSlot::Repitch))); // tail repitch is the default
    CHECK(render(on, 41, 150.0, 48000) == render(off, 41, 150.0, 48000));
    CHECK(render(on, 46, 150.0, 48000) != render(off, 46, 150.0, 48000));
}

// ---------------------------------------------------------------------------------------------
// Punch retrigger

namespace {
ParamValues retriggerPatch(bool on, int count, float offsetBeats, float levelDb, float pitchSemis) {
    auto v = singleLayer(Layer::Punch, 69, 0.0f, false); // 440 Hz steady sine
    v.set(pid::layer(Layer::Punch, LayerSlot::AmpHold), 300.0f);
    v.set(pid::layer(Layer::Punch, LayerSlot::AmpDecay), 200.0f);
    v.set(pid::retrig(RetrigSlot::Enabled), on ? 1.0f : 0.0f);
    v.set(pid::retrig(RetrigSlot::Count), static_cast<float>(count));
    v.set(pid::retrig(RetrigSlot::OffsetBeats), offsetBeats);
    v.set(pid::retrig(RetrigSlot::Level), levelDb);
    v.set(pid::retrig(RetrigSlot::Pitch), pitchSemis);
    return v;
}

std::size_t firstDifference(const std::vector<float>& a, const std::vector<float>& b) {
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i] != b[i]) return i;
    return a.size();
}
} // namespace

TEST_CASE("the second hit lands on the programmed offset within 1 sample at 160 BPM", "[voice][retrigger]") {
    for (float offset : {0.25f, 0.5f, 0.49f, 0.125f}) { // 1/16, 1/8 and the klaplong 0.49 to 0.51 beat
        INFO("offset " << offset << " beat");
        const auto with = render(retriggerPatch(true, 1, offset, -6.0f, 0.0f), 69, 160.0, 48000);
        const auto without = render(retriggerPatch(false, 1, offset, -6.0f, 0.0f), 69, 160.0, 48000);
        const double expected = static_cast<double>(offset) * 60.0 / 160.0 * kSr;
        const auto at = static_cast<double>(firstDifference(with, without));
        INFO("second hit at sample " << at << ", expected " << expected);
        CHECK(std::abs(at - expected) <= 1.0);
    }
}

TEST_CASE("Nth hits repeat at multiples of the offset", "[voice][retrigger]") {
    const float offset = 0.125f;
    const auto step = static_cast<std::size_t>(std::lround(offset * 60.0 / 160.0 * kSr));
    for (int count = 2; count <= 4; ++count) {
        const auto a = render(retriggerPatch(true, count, offset, -6.0f, 0.0f), 69, 160.0, 48000);
        const auto b = render(retriggerPatch(true, count - 1, offset, -6.0f, 0.0f), 69, 160.0, 48000);
        INFO("count " << count);
        const auto at = static_cast<double>(firstDifference(a, b));
        CHECK(std::abs(at - static_cast<double>(static_cast<std::size_t>(count) * step)) <= 1.0);
    }
}

TEST_CASE("retrigger level and pitch offsets match within 0.5 dB and 5 cents", "[voice][retrigger]") {
    struct Case {
        float level, pitch;
    };
    for (const Case c : {Case{-6.0f, 0.0f}, Case{-12.0f, 7.0f}, Case{0.0f, -5.0f}, Case{3.0f, 12.0f}}) {
        INFO("level " << c.level << " dB, pitch " << c.pitch << " st");
        const float offset = 0.5f; // 9000 samples at 160 BPM
        const auto with = render(retriggerPatch(true, 1, offset, c.level, c.pitch), 69, 160.0, 24000);
        const auto first = render(retriggerPatch(false, 1, offset, c.level, c.pitch), 69, 160.0, 24000);
        // The bus clip is off, so the second hit alone is the difference of the two renders.
        std::vector<float> second(with.size());
        for (std::size_t i = 0; i < with.size(); ++i) second[i] = with[i] - first[i];
        const std::size_t at = 9000, n = 8192;
        const double f1 = peakHz(first, 1000, n, 440.0);
        const double f2 = peakHz(second, at + 1000, n, 440.0 * std::exp2(c.pitch / 12.0));
        const double a1 = toneAmp(first, 1000, n, f1);
        const double a2 = toneAmp(second, at + 1000, n, f2);
        INFO("first " << f1 << " Hz, second " << f2 << " Hz; level " << 20.0 * std::log10(a2 / a1) << " dB");
        CHECK(std::abs(cents(f2, f1) - 100.0 * c.pitch) < 5.0);
        CHECK(std::abs(20.0 * std::log10(a2 / a1) - c.level) < 0.5);
    }
}

TEST_CASE("retriggered hits of a repitched punch stay on the tempo grid", "[voice][retrigger][repitch]") {
    auto on = retriggerPatch(true, 2, 0.25f, -6.0f, 0.0f);
    auto off = retriggerPatch(false, 2, 0.25f, -6.0f, 0.0f);
    for (auto* v : {&on, &off}) {
        v->set(pid::layer(Layer::Punch, LayerSlot::Repitch), 1.0f);
        v->set(pid::layer(Layer::Punch, LayerSlot::KeyTrack), 1.0f);
    }
    const auto step = 0.25 * 60.0 / 160.0 * kSr; // 4500 samples
    for (int note : {69, 81, 57}) {
        INFO("note " << note);
        const auto a = render(on, note, 160.0, 24000);
        const auto b = render(off, note, 160.0, 24000);
        // The repitch kernel reads ahead of the hit, so allow its half width (16 taps times the ratio)
        // early; at the base note the hit is direct and its sine starts at 0, so it shows 1 sample late.
        const auto at = static_cast<double>(firstDifference(a, b));
        CHECK(at <= step + 1.0);
        CHECK(at >= step - 70.0);
        // Pitch of the second hit follows the note.
        std::vector<float> second(a.size());
        for (std::size_t i = 0; i < a.size(); ++i) second[i] = a[i] - b[i];
        const double hz = peakHz(second, 4500 + 600, 4096, midiNoteHz(note));
        CHECK(std::abs(cents(hz, midiNoteHz(note))) < 5.0);
    }
}

TEST_CASE("retrigger hits past voice.length are not cut", "[voice][retrigger]") {
    auto v = retriggerPatch(true, 3, 1.0f, -6.0f, 0.0f); // hits at 1, 2 and 3 beats: 3 s at 60 BPM
    v.set(pid::kVoiceLengthSec, 0.5f);
    const auto x = render(v, 69, 60.0, static_cast<std::size_t>(4.0 * kSr));
    CHECK(km::test::peakAbs(std::vector<float>(x.begin() + static_cast<std::ptrdiff_t>(3.05 * kSr),
                                               x.begin() + static_cast<std::ptrdiff_t>(3.2 * kSr))) > 0.1f);
}

// ---------------------------------------------------------------------------------------------
// Cache key, block size and cost

namespace {
ParamValues busyPatch() {
    ParamValues v; // default kick: punch and tail, tail repitched
    v.set(pid::layer(Layer::Punch, LayerSlot::Repitch), 1.0f);
    v.set(pid::retrig(RetrigSlot::Enabled), 1.0f);
    v.set(pid::retrig(RetrigSlot::Count), 3.0f);
    v.set(pid::retrig(RetrigSlot::OffsetBeats), 0.125f);
    v.set(pid::retrig(RetrigSlot::Pitch), 5.0f);
    return v;
}
} // namespace

TEST_CASE("repitch and retrigger renders do not depend on the block size", "[voice][repitch][retrigger]") {
    const auto v = busyPatch();
    for (int note : {41, 48, 33}) {
        for (auto q : {km::dsp::RenderQuality::Live, km::dsp::RenderQuality::Reference}) {
            const auto whole = render(v, note, 160.0, 30000, 0, q);
            CHECK(render(v, note, 160.0, 30000, 5, q) == whole);
            CHECK(render(v, note, 160.0, 30000, 9, q) == whole);
        }
    }
}

TEST_CASE("equal render keys mean bit-identical repitch and retrigger renders", "[voice][key]") {
    const auto v = busyPatch();
    REQUIRE(usesTempo(v));
    for (double bpm : {90.0, 160.0003, 174.0001}) {
        const double other = bpm + 0.0003;
        RenderKey k1, k2;
        RenderContext c;
        c.note = 48;
        c.bpm = bpm;
        makeRenderKey(v, c, k1);
        c.bpm = other;
        makeRenderKey(v, c, k2);
        if (!(k1 == k2)) continue; // straddles a key step
        CHECK(render(v, 48, bpm, 30000) == render(v, 48, other, 30000));
    }
    // Every retrigger and repitch parameter is part of the key.
    RenderKey base, changed;
    RenderContext c;
    c.bpm = 160.0;
    makeRenderKey(v, c, base);
    for (ParamId id : {pid::retrig(RetrigSlot::Count), pid::retrig(RetrigSlot::OffsetBeats),
                       pid::retrig(RetrigSlot::Level), pid::retrig(RetrigSlot::Pitch),
                       pid::layer(Layer::Punch, LayerSlot::Repitch), pid::layer(Layer::Tail, LayerSlot::Repitch)}) {
        auto w = v;
        const auto* spec = ParamRegistry::instance().find(id);
        REQUIRE(spec != nullptr);
        w.set(id, w.get(id) == spec->max ? spec->min : spec->max);
        makeRenderKey(w, c, changed);
        INFO(spec->key);
        CHECK_FALSE(changed == base);
    }
}

TEST_CASE("note-on cost stays bounded with repitch and retrigger", "[voice][repitch][retrigger]") {
    // A note-on renders only the clipper latency priming; repitch and retrigger add no up-front work.
    for (auto q : {km::dsp::RenderQuality::Live, km::dsp::RenderQuality::Reference}) {
        auto plain = std::make_unique<KickVoice>();
        auto busy = std::make_unique<KickVoice>();
        for (auto* voice : {plain.get(), busy.get()}) voice->prepare(kSr, 512, q);
        ParamValues p;
        p.set(pid::layer(Layer::Tail, LayerSlot::Repitch), 0.0f);
        plain->setParams(p);
        busy->setParams(busyPatch());
        plain->noteOn(41, 127);
        busy->noteOn(53, 127);
        CHECK(busy->subBlocksRendered() == plain->subBlocksRendered());
        CHECK(busy->repitchBaseSamplesRendered() <= 2048); // ring lookahead only, not the whole layer
    }
}

namespace {
/// Overlapping notes (crossfades included) through process() in host blocks of `block` samples.
std::vector<float> playSequence(const ParamValues& v, km::dsp::RenderQuality q, std::size_t block, bool shared) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, q);
    voice->setSharedHits(shared);
    voice->setParams(v);
    voice->setTempo(150.0);
    constexpr std::size_t kTotal = 60000;
    constexpr std::size_t kNotes[] = {0, 2544, 16944, 31000}; // 53 ms, then 300 ms apart, then 292 ms
    constexpr int kKeys[] = {65, 29, 50, 41};                 // up an octave, down, fractional, identity
    std::vector<float> x(kTotal);
    std::size_t next = 0;
    for (std::size_t pos = 0; pos < kTotal;) {
        if (next < std::size(kNotes) && pos == kNotes[next]) {
            voice->noteOn(kKeys[next], 100);
            ++next;
        }
        std::size_t n = std::min(block, kTotal - pos);
        if (next < std::size(kNotes)) n = std::min(n, kNotes[next] - pos);
        voice->process(x.data() + pos, n);
        pos += n;
    }
    return x;
}
} // namespace

TEST_CASE("shared retrigger hits are bit-identical to rendering every hit", "[voice][retrigger]") {
    // D-084: the hits of a note are one punch instance started at different times, so the voice
    // renders the first and replays it delayed for the others. That must not change a single bit:
    // repitched up, down and not at all, direct hits, every quality, any host block size, across
    // crossfades, and past the history ring's wrap and its size limit (then each hit renders).
    auto repitched = [](float offsetBeats) {
        ParamValues v; // every layer on and repitched, bus clip on (default), long holds
        for (auto l : {Layer::Tok, Layer::Tick, Layer::Punch, Layer::Tail, Layer::Rumble, Layer::Noise}) {
            v.set(pid::layer(l, LayerSlot::Enabled), 1.0f);
            v.set(pid::layer(l, LayerSlot::AmpHold), 2000.0f);
            if (l == Layer::Noise) continue;
            v.set(pid::layer(l, LayerSlot::Repitch), 1.0f);
            v.set(pid::layer(l, LayerSlot::KeyTrack), 1.0f);
            v.set(pid::layer(l, LayerSlot::FixedNote), 41.0f);
        }
        v.set(pid::retrig(RetrigSlot::Enabled), 1.0f);
        v.set(pid::retrig(RetrigSlot::Count), 8.0f);
        v.set(pid::retrig(RetrigSlot::OffsetBeats), offsetBeats);
        v.set(pid::retrig(RetrigSlot::Pitch), 5.0f);
        return v;
    };
    auto direct = retriggerPatch(true, 8, 0.03125f, -6.0f, 0.0f); // plain hits, not repitched
    direct.set(pid::layer(Layer::Punch, LayerSlot::AmpDecay), 30.0f);
    struct Case {
        const char* name;
        ParamValues v;
    };
    // 1/32 beat: all 8 hits overlap; 1/4 beat: 0.7 s from first to last hit, the ring wraps; 1/2
    // beat: 1.4 s, beyond the ring, so every hit renders itself.
    const Case cases[] = {{"repitched 1/32", repitched(0.03125f)}, {"repitched 1/4", repitched(0.25f)},
                          {"repitched 1/2", repitched(0.5f)},      {"direct", direct},
                          {"busy", busyPatch()}};
    for (const auto& c : cases) {
        for (auto q : {km::dsp::RenderQuality::Live, km::dsp::RenderQuality::Eco, km::dsp::RenderQuality::Reference}) {
            INFO(c.name << ", quality " << static_cast<int>(q));
            const auto separate = playSequence(c.v, q, 64, false);
            CHECK(km::test::allFinite(separate));
            for (std::size_t block : {std::size_t{1}, std::size_t{17}, std::size_t{64}, std::size_t{128}}) {
                INFO("block " << block);
                CHECK(playSequence(c.v, q, block, true) == separate);
            }
        }
    }
    // And it saves the work: only the first hit's repitch stream renders. After 200 ms (every hit
    // has started), eight shared hits have pulled exactly the base samples of one hit.
    auto baseSamples = [&](int count, bool shared) {
        auto v = repitched(0.03125f);
        v.set(pid::retrig(RetrigSlot::Count), static_cast<float>(count));
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(kSr, 512, km::dsp::RenderQuality::Live);
        voice->setSharedHits(shared);
        voice->setParams(v);
        voice->setTempo(150.0);
        voice->noteOn(65, 100);
        std::vector<float> x(9600);
        voice->processTimbre(x.data(), x.size());
        return voice->repitchBaseSamplesRendered();
    };
    const auto one = baseSamples(1, true);
    INFO("base samples: one hit " << one << ", eight shared " << baseSamples(8, true) << ", eight separate "
                                  << baseSamples(8, false));
    CHECK(baseSamples(8, true) == one);
    CHECK(baseSamples(8, false) > one + 7 * 2 * 4800); // seven more streams, ratio 2, 100 ms or more each
}

namespace {
struct LongRun {
    std::vector<float> x;
    std::int64_t baseAtSecondNote = 0; ///< repitch base samples of the first note's core, before note 2
    bool activeAtEnd = true;
};

/// A first note longer than 100000 samples (its hits sound for more than 2 s, so the shared-hit
/// history wraps), then a second note (`shortV`) at kSecond that crossfades it and rings out to
/// idle before `kTotal` (every envelope finishes well inside voice.length).
LongRun playLong(const ParamValues& v, const ParamValues& shortV, double bpm, km::dsp::RenderQuality q,
                 std::size_t block, bool shared, std::size_t kTotal = 230000) {
    constexpr std::size_t kSecond = 130000;
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, q);
    voice->setSharedHits(shared);
    voice->setParams(v);
    voice->setTempo(bpm);
    LongRun r;
    r.x.assign(kTotal, 1.0f);
    voice->noteOn(65, 100);
    for (std::size_t pos = 0; pos < kTotal;) {
        if (pos == kSecond) {
            r.baseAtSecondNote = voice->repitchBaseSamplesRendered();
            voice->setParams(shortV);
            voice->noteOn(50, 100);
        }
        std::size_t n = std::min(block, kTotal - pos);
        if (pos < kSecond) n = std::min(n, kSecond - pos);
        voice->process(r.x.data() + pos, n);
        pos += n;
    }
    r.activeAtEnd = voice->isActive();
    return r;
}

/// Every layer on, long holds, the punch retriggered 8 times at `offsetBeats`; repitched or direct.
ParamValues longHits(bool repitch, float offsetBeats, float holdMs) {
    ParamValues v;
    for (auto l : {Layer::Tok, Layer::Tick, Layer::Punch, Layer::Tail, Layer::Rumble, Layer::Noise}) {
        v.set(pid::layer(l, LayerSlot::Enabled), 1.0f);
        v.set(pid::layer(l, LayerSlot::AmpHold), holdMs);
        v.set(pid::layer(l, LayerSlot::AmpDecay), 40.0f);
        if (l == Layer::Noise) continue;
        v.set(pid::layer(l, LayerSlot::Repitch), repitch ? 1.0f : 0.0f);
        v.set(pid::layer(l, LayerSlot::KeyTrack), 1.0f);
        v.set(pid::layer(l, LayerSlot::FixedNote), 41.0f);
    }
    v.set(pid::retrig(RetrigSlot::Enabled), 1.0f);
    v.set(pid::retrig(RetrigSlot::Count), 8.0f);
    v.set(pid::retrig(RetrigSlot::OffsetBeats), offsetBeats);
    v.set(pid::retrig(RetrigSlot::Pitch), 5.0f);
    v.set(pid::kVoiceLengthSec, 8.0f);
    v.set(pid::kDeclickMs, 5.0f);
    return v;
}
} // namespace

TEST_CASE("shared retrigger hits stay bit-identical past the history wrap and the size limit", "[voice][retrigger]") {
    // PR #9 re-review: hits whose start lies more than KickVoice::kHitHistory - kSubBlock samples
    // after the first cannot replay it. At 48 kHz, 1/2 beat: 154 BPM puts the 8th hit 65455 samples
    // after the first (inside the 65504-sample limit, all 7 replay), 153.8 BPM 65540 (outside: the
    // 8th renders itself, the others still replay, D-110). 1 beat at 100 BPM: hits 2 and 3 replay,
    // 4 to 8 render. The first note sounds for more than 100000 samples, so the history wraps; the
    // second rings out to idle: short, or (longSecond) the same long patch, whose 8th hit renders
    // itself while the history wraps again. Shared must equal separate in every bit, and save the work.
    struct Case {
        const char* name;
        ParamValues v;
        double bpm;
        bool longSecond = false;
    };
    const Case cases[] = {{"repitched 1/2 at 154", longHits(true, 0.5f, 2000.0f), 154.0},
                          {"repitched 1/2 at 153.8", longHits(true, 0.5f, 2000.0f), 153.8},
                          {"repitched 1 at 100", longHits(true, 1.0f, 2000.0f), 100.0},
                          {"direct 1/2 at 153.8", longHits(false, 0.5f, 2000.0f), 153.8},
                          {"repitched 1/2 at 153.8, long second note", longHits(true, 0.5f, 2000.0f), 153.8, true}};
    for (const auto& c : cases) {
        const std::size_t total = c.longSecond ? 330000 : 230000;
        const auto shortV = [&] {
            auto w = c.v;
            if (c.longSecond) return w;
            for (auto l : {Layer::Tok, Layer::Tick, Layer::Punch, Layer::Tail, Layer::Rumble, Layer::Noise})
                w.set(pid::layer(l, LayerSlot::AmpHold), 30.0f);
            w.set(pid::retrig(RetrigSlot::OffsetBeats), 0.0625f);
            return w;
        }();
        for (auto q : {km::dsp::RenderQuality::Live, km::dsp::RenderQuality::Reference}) {
            INFO(c.name << ", quality " << static_cast<int>(q));
            const auto separate = playLong(c.v, shortV, c.bpm, q, 64, false, total);
            CHECK(km::test::allFinite(separate.x));
            CHECK_FALSE(separate.activeAtEnd); // rang out to idle
            CHECK(separate.x.back() == 0.0f);
            for (std::size_t block : {std::size_t{1}, std::size_t{37}, std::size_t{128}}) {
                INFO("block " << block);
                const auto shared = playLong(c.v, shortV, c.bpm, q, block, true, total);
                CHECK(shared.x == separate.x);
                CHECK_FALSE(shared.activeAtEnd);
            }
        }
    }
    // Work: at 154 BPM one repitch stream serves all 8 hits; at 153.8 BPM the 8th hit adds its own
    // stream; at 100 BPM, 1 beat, five hits render themselves.
    auto base = [](float offset, double bpm, bool shared) {
        const auto v = longHits(true, offset, 2000.0f);
        return playLong(v, v, bpm, km::dsp::RenderQuality::Live, 64, shared).baseAtSecondNote;
    };
    const auto all154 = base(0.5f, 154.0, true);
    const auto part1538 = base(0.5f, 153.8, true);
    const auto sep1538 = base(0.5f, 153.8, false);
    const auto part100 = base(1.0f, 100.0, true);
    const auto sep100 = base(1.0f, 100.0, false);
    INFO("base samples before note 2: 154 shared " << all154 << ", 153.8 shared " << part1538 << " separate "
                                                   << sep1538 << ", 100 shared " << part100 << " separate " << sep100);
    CHECK(part1538 > all154);
    CHECK(part1538 < sep1538);
    CHECK(part100 < sep100);
}

TEST_CASE("voice output does not depend on the caller's denormal mode", "[voice][repitch][retrigger]") {
    // PR #9 re-review: every render path (latency priming at note-on, sub-blocks and the repitch
    // work done ahead in process()) runs under the voice's own flush-to-zero guard, so a host or a
    // test that holds none gets the same samples as one that does.
    auto play = [](bool outerGuard, km::dsp::RenderQuality q) {
        auto voice = std::make_unique<KickVoice>();
        voice->prepare(kSr, 512, q);
        auto v = longHits(true, 0.03125f, 200.0f);
        v.set(pid::layer(Layer::Punch, LayerSlot::AmpDecay), 3000.0f);
        v.set(pid::layer(Layer::Tail, LayerSlot::AmpDecay), 3000.0f);
        voice->setParams(v);
        voice->setTempo(150.0);
        std::vector<float> x(200000);
        for (std::size_t pos = 0; pos < x.size(); pos += 64) {
            std::unique_ptr<km::dsp::ScopedNoDenormals> guard;
            if (outerGuard) guard = std::make_unique<km::dsp::ScopedNoDenormals>();
            if (pos % 96000 == 0) voice->noteOn(pos == 0 ? 65 : 29, 100);
            voice->process(x.data() + pos, 64);
        }
        return x;
    };
    for (auto q : {km::dsp::RenderQuality::Live, km::dsp::RenderQuality::Reference}) {
        INFO("quality " << static_cast<int>(q));
        CHECK(play(false, q) == play(true, q));
    }
}
