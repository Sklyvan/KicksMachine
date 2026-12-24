// P4-CCH-003 and P4-CCH-004: what a hit and a miss sound like
// (docs/contracts/P4-CCH-003.md, rows 1 to 9, 15, 16 and 19 to 22, with both
// amendments).
//
// Every case says which path played (the engine's hit, miss and job counters,
// and the voice's sub-block counter) next to what was heard, so an engine that
// plays everything live cannot pass. The expected sound never comes from the
// engine under test: a hit is the reference renderer's output through the
// contract's playback rules (CacheHost.h, LimiterSplit*.h), a miss is a fresh
// engine with no executor, and a gain above one goes through real
// TruePeakLimiter stages.
//
// Long grids carry [slow]; each has a fast case with the same thresholds over a
// part of the grid. Voices, engines and renderers stay off the stack (a voice
// is about 800 kB, a Windows stack 1 MB).

#include "CacheHost.h"
#include "LimiterSplitStages.h"

#include "engine/Macros.h"
#include "engine/TempoTime.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace km::engine;
using namespace km::test;
using namespace km::test::split;
using namespace km::test::cached;

namespace {

constexpr std::uint32_t kSeed = 0x0CC40003u;

// ---- A patch and the values it stands for ----

std::size_t paramIndex(std::string_view key) {
    const auto i = ParamRegistry::instance().indexOf(key);
    if (!i) throw std::runtime_error("unknown parameter: " + std::string(key));
    return *i;
}

void put(Preset& p, std::string_view key, float value) { p.values.setAt(paramIndex(key), value); }
float valueOf(const Preset& p, std::string_view key) { return p.values.at(paramIndex(key)); }

/// A corpus preset (or "default") with the master fader where the test wants
/// it.
Preset patchOf(const std::string& name, float master = 0.0f) {
    Preset p = presetOf(name);
    put(p, "master.gain", master);
    return p;
}

/// After the macros, the normaliser off (D-537, row 27): what a note of this patch plays.
ParamValues valuesOf(const Preset& p) {
    ParamValues effective;
    applyMacros(p.macros, p.values, effective);
    effective.setAt(paramIndex("out.normalise"), 0.0f);
    return effective;
}

/// KickVoice::playbackGain() of a note, read from a voice of its own.
float gainOf(const ParamValues& effective, int note = 29, int velocity = 127) {
    static const std::unique_ptr<KickVoice> voice = [] {
        auto v = std::make_unique<KickVoice>();
        v->prepare(kSr, 512, km::dsp::RenderQuality::Live);
        return v;
    }();
    voice->reset();
    voice->setParams(effective);
    voice->setTempo(150.0);
    voice->noteOn(note, velocity);
    return voice->playbackGain();
}

/// product() of CacheHost.h, rendered once per key.
const Product& productOf(const ParamValues& effective, int note = 29, int velocity = 127, double sr = kSr,
                         double bpm = 150.0) {
    static std::deque<std::pair<RenderKey, Product>> made; // a deque: references stay good
    const RenderKey key = keyOf(effective, note, velocity, sr, bpm);
    for (const auto& m : made)
        if (m.first == key) return m.second;
    made.emplace_back(key, product(effective, note, velocity, sr, bpm));
    return made.back().second;
}

std::int64_t latencyAt(double sr) {
    km::dsp::TruePeakLimiter limiter;
    limiter.prepare(sr, 512);
    return limiter.latencySamples();
}

std::int64_t sizeOf(const std::vector<float>& x) { return static_cast<std::int64_t>(x.size()); }

// ---- The engine under test ----

struct Counts {
    std::uint64_t hits = 0, misses = 0, jobs = 0, subs = 0;
};

Counts countsOf(const EngineHost& h) {
    return {h.engine->cacheHits(), h.engine->cacheMisses(), h.engine->jobsPosted(), h.engine->subBlocksRendered()};
}

Counts since(const EngineHost& h, const Counts& before) {
    const Counts now = countsOf(h);
    return {now.hits - before.hits, now.misses - before.misses, now.jobs - before.jobs, now.subs - before.subs};
}

/// An engine with the manual executor, and the patch its host holds.
struct Rig {
    ManualExecutor exec; // declared first: it outlives the engine
    EngineHost host;
    Preset patch;
    double sr;

    explicit Rig(const Preset& p, double rate = kSr) : host(rate, 512, &exec), sr(rate) {
        REQUIRE(host.prepared);
        load(p);
    }
    void load(const Preset& p) {
        patch = p;
        host.load(p);
    }
    /// An automatable parameter goes through the host array, an internal one
    /// through a snapshot.
    void set(std::string_view key, float value) {
        if (ParamRegistry::instance()[paramIndex(key)].automatable)
            host.set(key, value);
        else
            host.setInternal(key, value);
        put(patch, key, value);
    }
    [[nodiscard]] ParamValues values() const { return valuesOf(patch); }
};

struct Played {
    std::vector<float> out;
    Counts d; ///< what the counters did meanwhile
};

Played play(Rig& r, std::int64_t total, const std::vector<Midi>& notes, const Chunking& chunking = Chunking::of(128),
            std::vector<Between> between = {}) {
    const Counts before = countsOf(r.host);
    Played p;
    p.out = r.host.render(total, notes, chunking, std::move(between));
    p.d = since(r.host, before);
    return p;
}

/// One note-on played a stored render: nothing posted and the voice did no
/// work.
void requireHit(const Counts& d) {
    INFO("hits " << d.hits << ", misses " << d.misses << ", jobs " << d.jobs << ", sub-blocks " << d.subs);
    REQUIRE(d.hits == 1);
    REQUIRE(d.misses == 0);
    REQUIRE(d.jobs == 0);
    REQUIRE(d.subs == 0);
}

/// One note-on played the live voice and posted `jobs` jobs.
void requireMiss(const Counts& d, std::uint64_t jobs = 1) {
    INFO("hits " << d.hits << ", misses " << d.misses << ", jobs " << d.jobs << ", sub-blocks " << d.subs);
    REQUIRE(d.hits == 0);
    REQUIRE(d.misses == 1);
    REQUIRE(d.jobs == jobs);
    REQUIRE(d.subs > 0);
}

/// Silence at once, then one block in which the engine takes what was
/// delivered.
void settle(Rig& r) {
    r.host.engine->reset();
    r.host.block(64);
    REQUIRE(r.host.engine->isIdle());
}

/// A first note of a state: a miss whose render is then made, delivered and
/// taken.
void warm(Rig& r, int note = 29, int velocity = 127) {
    INFO("warming note " << note << " velocity " << velocity);
    const Counts before = countsOf(r.host);
    r.host.block(64, {noteAt(0, note, velocity)});
    requireMiss(since(r.host, before));
    REQUIRE(r.exec.client != nullptr);
    REQUIRE(r.exec.serve());
    settle(r);
}

/// The stored entry of a key (the test thread is the audio thread here).
const CachedRender& entryOf(Rig& r, const RenderKey& key) {
    REQUIRE(r.exec.client != nullptr);
    const CachedRender* entry = r.exec.client->cache().find(key);
    REQUIRE(entry != nullptr);
    return *entry;
}

// ---- Oracles ----

/// The same patch on a fresh engine with no executor.
std::vector<float> liveRender(const Preset& p, std::int64_t total, const std::vector<Midi>& notes, double sr = kSr,
                              double bpm = 150.0, const Chunking& chunking = Chunking::of(128)) {
    EngineHost host(sr);
    host.load(p);
    host.bpm = bpm;
    return host.render(total, notes, chunking);
}

std::vector<float> times(const std::vector<float>& x, float gain) {
    const km::dsp::ScopedNoDenormals noDenormals;
    std::vector<float> out(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) out[i] = x[i] * gain;
    return out;
}

/// The precondition of the bit for bit rows: the stage on the sum only delays
/// this signal.
void requireStageOnSumTransparent(const std::vector<float>& x, double sr) {
    const std::int64_t delay = latencyAt(sr) - smoothingLatency(sr);
    std::vector<float> padded = x;
    padded.resize(x.size() + static_cast<std::size_t>(delay), 0.0f);
    const auto out = verificationStage(std::move(padded), sr);
    const Difference d = compare(out, delay, x, 0, sizeOf(x));
    INFO("the verification stage changes " << d.samples << " samples, first " << d.first);
    REQUIRE(d.samples == 0);
}

/// Product times a gain above one, clamped, through both stages of one limiter:
/// a lone hit (rule 3).
std::vector<float> loudHitOracle(const std::vector<float>& samples, float gain, std::int64_t total, double sr,
                                 double* reductionDb = nullptr) {
    std::vector<float> x(static_cast<std::size_t>(total), 0.0f);
    {
        const km::dsp::ScopedNoDenormals noDenormals;
        for (std::size_t i = 0; i < std::min(samples.size(), x.size()); ++i)
            x[i] = std::clamp(samples[i] * gain, -kSafetyCeiling, kSafetyCeiling);
    }
    km::dsp::TruePeakLimiter limiter;
    limiter.prepare(sr, 512);
    for (std::size_t i = 0; i < x.size(); i += 512)
        limiter.process(x.data() + i, std::min<std::size_t>(512, x.size() - i));
    if (reductionDb) *reductionDb = limiter.maxGainReductionDb();
    return x;
}

struct MixNote {
    std::int64_t at = 0;
    int note = 29;
    bool cached = true;
    float declickMs = 3.0f;
};

/// Overlapping notes of one patch by the contract: a cached note is its product
/// (delayed like a live one, limited once more above unity), a live note its
/// timbre stream, both mixed with the declick weights and passed through the
/// stage on the sum. The first note is at sample 0 or later.
std::vector<float> mixOracle(const Preset& p, const std::vector<MixNote>& notes, std::int64_t total) {
    const ParamValues v = valuesOf(p);
    std::vector<Layered> layered;
    for (const auto& n : notes) {
        const std::int64_t left = total - n.at;
        std::vector<float> stream;
        if (!n.cached) {
            stream = noteStream(v, n.note, 127, left);
        } else {
            const float g = gainOf(v, n.note);
            const Product& pr = productOf(v, n.note);
            if (g <= 1.0f) {
                stream.assign(static_cast<std::size_t>(kEntry), 0.0f);
                const auto scaled = times(pr.samples, g);
                stream.insert(stream.end(), scaled.begin(), scaled.end());
                stream.resize(static_cast<std::size_t>(left), 0.0f);
            } else {
                stream = times(pr.samples, g);
                stream.resize(static_cast<std::size_t>(left), 0.0f);
                for (auto& x : stream) x = std::clamp(x, -kSafetyCeiling, kSafetyCeiling);
                stream = smoothingStage(std::move(stream));
            }
        }
        layered.push_back({n.at, n.at + kEntry, declickSamples(n.declickMs), std::move(stream)});
    }
    return verificationStage(mixNotes(layered, total));
}

/// Bit for bit (a zero's sign aside) over `count` samples from the two starts.
void checkSame(const std::vector<float>& got, std::int64_t gotFrom, const std::vector<float>& want,
               std::int64_t wantFrom, std::int64_t count) {
    REQUIRE(count > 0);
    const Difference d = compare(got, gotFrom, want, wantFrom, count);
    INFO(d.samples << " of " << count << " samples differ, first " << d.first << ", peak " << d.peakDbfs()
                   << " dBFS");
    CHECK_FALSE(d.nonFinite);
    CHECK(d.samples == 0);
}

void checkSame(const std::vector<float>& got, const std::vector<float>& want) {
    REQUIRE(got.size() == want.size());
    checkSame(got, 0, want, 0, sizeOf(want));
}

/// For crossfades, where the order of the two multiplications of a weighted
/// sample is free.
void checkMix(const std::vector<float>& got, const std::vector<float>& want) {
    REQUIRE(got.size() == want.size());
    const Difference d = compare(got, 0, want, 0, sizeOf(want), 1.0e-6);
    INFO(d.samples << " samples off the contract's mix, first " << d.first << ", peak " << d.peakDbfs() << " dBFS");
    CHECK_FALSE(d.nonFinite);
    CHECK(d.samples == 0);
}

bool differs(const std::vector<float>& a, const std::vector<float>& b) {
    return compare(a, 0, b, 0, std::min(sizeOf(a), sizeOf(b))).samples > 0;
}

/// The largest step between neighbours; infinity when a sample is not a number.
double maxStep(const std::vector<float>& x) {
    double worst = 0.0;
    for (std::size_t i = 1; i < x.size(); ++i) {
        const double step = std::abs(static_cast<double>(x[i]) - static_cast<double>(x[i - 1]));
        if (!(step <= worst)) worst = std::isnan(step) ? std::numeric_limits<double>::infinity() : step;
    }
    return worst;
}

/// Samples until a lone live voice is idle, on its 32-sample grid.
std::int64_t liveEndOf(const ParamValues& v, int note) {
    auto voice = std::make_unique<KickVoice>();
    voice->prepare(kSr, 512, km::dsp::RenderQuality::Live);
    voice->setParams(v);
    voice->setTempo(150.0);
    voice->noteOn(note, 127);
    std::vector<float> buffer(32);
    std::int64_t n = 0;
    do {
        voice->process(buffer.data(), 32);
        n += 32;
    } while (voice->isActive());
    return n;
}

} // namespace

// ---- Row 1 ----

namespace {

constexpr std::size_t kHitBlocks[] = {1, 32, 64, 128, 333, 4096};
constexpr std::int64_t kHitOffsets[] = {0, 1, 31, 33, 127};
constexpr std::size_t kNumCuts = std::size(kHitBlocks) * std::size(kHitOffsets);
/// The 4 fixtures of row 1: a driven limited chain, two long tails that end
/// above zero, a clean sine.
constexpr const char* kHitFixtures[] = {"heavy_drive_chain", "reverb_fdn_long", "layer_tail_sine_beats",
                                        "decay_short_sine"};

std::vector<std::string> hitStates() {
    std::vector<std::string> names;
    for (const auto& e : corpus())
        if (!e.fixture) names.push_back(e.name);
    for (const char* f : kHitFixtures) names.emplace_back(f);
    return names;
}

/// One lone hit in blocks of `block` at `offset`, against product x gain.
void checkOneHit(Rig& r, const Product& p, int note, int velocity, std::size_t block, std::int64_t offset) {
    const float g = gainOf(r.values(), note, velocity);
    INFO("note " << note << " velocity " << velocity << " gain " << g << " block " << block << " offset " << offset);
    REQUIRE(g <= 1.0f);
    const std::int64_t latency = latencyAt(r.sr);
    const std::int64_t total = offset + latency + sizeOf(p.samples) + 200;
    const Played got = play(r, total, {noteOn(offset, note, velocity)}, Chunking::of(block));
    requireHit(got.d);
    checkSame(got.out, hitOracle(p, g, total, latency + offset));
    CHECK(r.host.engine->isIdle());
}

struct Level {
    int velocity;
    float master;
};
constexpr Level kLevels[] = {{127, 0.0f}, {64, 0.0f}, {127, -6.0f}};

/// Every level of both notes of one state at one rate. `full`: every cut; else
/// one, taking turns.
void checkHitState(const std::string& name, double sr, bool full, std::size_t& turn, int& ringing) {
    INFO(name << " at " << sr << " Hz");
    Rig r(patchOf(name), sr);
    REQUIRE(r.host.engine->latencySamples() == latencyAt(sr));
    for (const int note : {29, 36}) {
        // These states have no velocity timbre, so velocity 64 and 127 share one
        // entry.
        REQUIRE(keyOf(r.values(), note, 64, sr) == keyOf(r.values(), note, 127, sr));
        warm(r, note);
    }
    for (const int note : {29, 36}) {
        r.set("master.gain", 0.0f);
        const Product& p = productOf(r.values(), note, 127, sr);
        float last = 0.0f;
        for (std::size_t i = p.samples.size() - 36; i < p.samples.size(); ++i)
            last = std::max(last, std::abs(p.samples[i]));
        if (last > 1.0e-3f) ++ringing;
        for (const Level level : kLevels) {
            r.set("master.gain", level.master);
            const float g = gainOf(r.values(), note, level.velocity);
            if (level.velocity == 127 && level.master == 0.0f)
                REQUIRE(g == 1.0f);
            else
                REQUIRE(g < 1.0f);
            requireStageOnSumTransparent(times(p.samples, g), sr);
            if (full) {
                for (const std::size_t block : kHitBlocks)
                    for (const std::int64_t offset : kHitOffsets)
                        checkOneHit(r, p, note, level.velocity, block, offset);
            } else {
                const std::size_t cut = (turn++ * 7) % kNumCuts; // 7 and 30 share no factor
                checkOneHit(r, p, note, level.velocity, kHitBlocks[cut % std::size(kHitBlocks)],
                            kHitOffsets[cut / std::size(kHitBlocks)]);
            }
        }
    }
}

} // namespace

TEST_CASE("a hit plays the reference render bit for bit", "[p4-cch-003][engine]") {
    std::size_t turn = 0;
    int ringing = 0;
    for (const std::string& name : hitStates())
        for (const double sr : {48000.0, 44100.0}) checkHitState(name, sr, false, turn, ringing);
    // Some entries end above silence, so losing their last samples would be heard
    // here.
    REQUIRE(ringing >= 2);
}

TEST_CASE("a hit plays the reference render bit for bit: the higher rates", "[p4-cch-003][engine]") {
    // The entry delay is several grid steps there.
    std::size_t turn = 0;
    int ringing = 0;
    for (const double sr : {88200.0, 96000.0, 176400.0, 192000.0})
        checkHitState("decay_short_sine", sr, false, turn, ringing);
}

TEST_CASE("a hit plays the reference render bit for bit: every block size at "
          "every offset",
          "[p4-cch-003][engine]") {
    Rig r(patchOf("heavy_drive_chain"));
    warm(r);
    r.set("master.gain", -6.0f);
    const Product& p = productOf(r.values());
    requireStageOnSumTransparent(times(p.samples, gainOf(r.values(), 29, 64)), kSr);
    for (const std::size_t block : kHitBlocks)
        for (const std::int64_t offset : kHitOffsets) checkOneHit(r, p, 29, 64, block, offset);
}

TEST_CASE("a hit plays the reference render bit for bit: the whole grid", "[p4-cch-003][engine][slow]") {
    std::size_t turn = 0;
    int ringing = 0;
    for (const std::string& name : hitStates())
        for (const double sr : {48000.0, 44100.0}) checkHitState(name, sr, true, turn, ringing);
    REQUIRE(ringing >= 2);
}

// ---- Row 2 ----

TEST_CASE("a hit above unity gain is limited once more", "[p4-cch-003][engine]") {
    std::size_t turn = 0;
    for (const char* name : kLimitedPresets) {
        const double sr = turn % 2 ? 44100.0 : 48000.0;
        INFO(name << " at " << sr << " Hz, master +12 dB");
        Rig r(patchOf(name, 12.0f), sr);
        warm(r);
        const Product& p = productOf(r.values(), 29, 127, sr);
        for (const int velocity : {127, 100}) {
            const float g = gainOf(r.values(), 29, velocity);
            const std::int64_t offset = velocity == 127 ? 0 : 33;
            const std::size_t block = velocity == 127 ? 128 : 7;
            INFO("velocity " << velocity << " gain " << g << " block " << block);
            REQUIRE(g > 1.0f);
            const std::int64_t total = latencyAt(sr) + sizeOf(p.samples) + 200;
            double reduction = 0.0;
            const auto want = loudHitOracle(p.samples, g, total, sr, &reduction);
            REQUIRE(reduction > 0.0); // the second limiter pass has work to do
            const Played got = play(r, offset + total, {noteOn(offset, 29, velocity)}, Chunking::of(block));
            requireHit(got.d);
            CHECK(isSilent(slice(got.out, 0, offset)));
            checkSame(got.out, offset, want, 0, total);
            CHECK(truePeakDb(got.out, sr) <= kBoundDb);
            CHECK(r.host.engine->isIdle());
        }
        ++turn;
    }
}

// ---- Row 3 ----

TEST_CASE("a miss plays the live render and posts one job", "[p4-cch-003][engine]") {
    Rig r(patchOf("raw_01", -6.0f));
    EngineHost plain(kSr);
    plain.load(r.patch);
    const ParamValues v = r.values();
    const Product& p = productOf(v);
    const std::int64_t total = sizeOf(p.samples) + 300;

    const Played first = play(r, total, {noteOn(7)});
    requireMiss(first.d);
    checkSame(first.out, plain.render(total, {noteOn(7)}));
    CHECK(plain.engine->cacheHits() == 0);
    CHECK(plain.engine->cacheMisses() == 0);
    CHECK(plain.engine->jobsPosted() == 0);

    // The one job: its render is filed under the note's key and is the render of
    // the note's values.
    REQUIRE(r.exec.client != nullptr);
    REQUIRE(r.exec.render());
    REQUIRE(r.exec.held != nullptr);
    CHECK(r.exec.held->key() == keyOf(v));
    REQUIRE(r.exec.held->channels() == 1);
    REQUIRE(r.exec.held->frames() == p.samples.size());
    checkSame(std::vector<float>(r.exec.held->samples(), r.exec.held->samples() + r.exec.held->frames()), p.samples);

    // Still pending: the same state misses again and posts nothing, also with an
    // unkeyed change.
    requireMiss(play(r, total, {noteOn(0)}).d, 0);
    r.set("master.gain", -9.0f);
    requireMiss(play(r, total, {noteOn(0)}).d, 0);
    r.set("master.gain", -6.0f);

    r.exec.deliver();
    settle(r);
    const Played hit = play(r, total, {noteOn(7)});
    requireHit(hit.d);
    const float g = gainOf(v);
    requireStageOnSumTransparent(times(p.samples, g), kSr);
    checkSame(hit.out, hitOracle(p, g, total, kLatency + 7));
}

TEST_CASE("a miss plays the live render and posts one job: overlapping misses", "[p4-cch-003][engine]") {
    Rig r(patchOf("zaag_01"));
    // F1 posts, F1 again is pending, C2 posts, F1 posts again because C2 is now
    // the newest job.
    const std::vector<Midi> notes{noteOn(0), noteOn(5000), noteOn(5100, 36, 64), noteOn(12000)};
    const std::int64_t total = 12000 + kickLength(r.values()) + 300;
    const Played got = play(r, total, notes, Chunking::of(333));
    CHECK(got.d.hits == 0);
    CHECK(got.d.misses == 4);
    CHECK(got.d.jobs == 3);
    checkSame(got.out, liveRender(r.patch, total, notes));
}

// ---- Row 4 ----

TEST_CASE("hit and miss start on the same sample", "[p4-cch-003][engine]") {
    const auto onset = [](const std::vector<float>& x) {
        const float threshold = 0.05f * largest(x);
        std::size_t i = 0;
        while (i < x.size() && !(std::abs(x[i]) > threshold)) ++i;
        return static_cast<std::int64_t>(i);
    };
    for (const double sr : {44100.0, 48000.0, 96000.0})
        for (const char* name :
             {"zaag_01", "raw_01", "decay_short_sine", "layer_tail_sine_beats", "heavy_drive_chain"}) {
            INFO(name << " at " << sr << " Hz");
            Rig r(patchOf(name), sr);
            constexpr std::int64_t kAt = 33, kWindow = 4000;
            const Played miss = play(r, kWindow, {noteOn(kAt)});
            requireMiss(miss.d);
            REQUIRE(r.exec.client != nullptr);
            REQUIRE(r.exec.serve());
            settle(r);
            const Played hit = play(r, kWindow, {noteOn(kAt)});
            requireHit(hit.d);
            REQUIRE(differs(hit.out,
                            miss.out)); // two renderers: the second really is the other one
            REQUIRE(largest(miss.out) > 0.05f);
            REQUIRE(largest(hit.out) > 0.05f);
            const std::int64_t a = onset(miss.out), b = onset(hit.out);
            INFO("miss " << a << ", hit " << b);
            REQUIRE(a < kWindow);
            CHECK(std::llabs(a - b) <= 1);
        }
}

// ---- Row 5 ----

namespace {

/// One keyed parameter of one base state, one display step away.
struct Move {
    std::size_t state;
    std::size_t index;
    float to;
};

/// The base states of the sweep, all at the shortest kick.
constexpr const char* kSweepStates[] = {"effects_all_on", "all_layers_default", "zaag_01", "frenchcore_01",
                                        "reverb_fdn_long"};

Preset sweepPatch(std::size_t state) {
    Preset p = patchOf(kSweepStates[state]);
    put(p, "voice.length", 0.25f);
    return p;
}

/// Every one-step move of a keyed parameter whose block is switched on (or is
/// the switch itself), shuffled.
std::vector<Move> sweepMoves(std::uint32_t seed) {
    const auto& reg = ParamRegistry::instance();
    std::vector<Move> moves;
    for (std::size_t s = 0; s < std::size(kSweepStates); ++s) {
        const Preset p = sweepPatch(s);
        const RenderKey baseKey = keyOf(valuesOf(p));
        for (std::size_t i = 0; i < reg.size(); ++i) {
            const ParamSpec& spec = reg[i];
            if (!spec.keyed) continue;
            const ParamSpec* enabled = reg.find(std::string_view(spec.group + ".enabled"));
            if (enabled && enabled->key != spec.key && valueOf(p, enabled->key) < 0.5f) continue;
            const float v = p.values.at(i);
            for (const float to : {v + spec.step, v - spec.step}) {
                if (to < spec.min || to > spec.max || quantisedSteps(spec, to) == quantisedSteps(spec, v)) continue;
                // A move that a macro overrides changes no effective value: that one stays a hit.
                Preset moved = p;
                moved.values.setAt(i, to);
                if (keyOf(valuesOf(moved)) == baseKey) continue;
                moves.push_back({s, i, to});
            }
        }
    }
    std::mt19937 random(seed);
    for (std::size_t i = moves.size(); i > 1; --i) std::swap(moves[i - 1], moves[random() % i]);
    return moves;
}

void sweepChangedParameters(int wantedAudible, std::uint32_t seed) {
    struct Base {
        std::unique_ptr<Rig> rig;
        std::vector<float> live, hit;
        std::int64_t total = 0;
    };
    std::array<Base, std::size(kSweepStates)> bases;
    const auto& reg = ParamRegistry::instance();
    int audible = 0, tried = 0;
    std::printf("row 5 sweep: seed 0x%08X\n", static_cast<unsigned>(seed));
    for (const Move& m : sweepMoves(seed)) {
        if (audible >= wantedAudible) break;
        Base& b = bases[m.state];
        if (!b.rig) {
            b.rig = std::make_unique<Rig>(sweepPatch(m.state));
            const Product& p = productOf(b.rig->values());
            b.total = sizeOf(p.samples) + 1200; // room for a kick a step longer
            b.hit = hitOracle(p, gainOf(b.rig->values()), b.total);
            b.live = liveRender(b.rig->patch, b.total, {noteOn(0)});
            requireStageOnSumTransparent(times(p.samples, gainOf(b.rig->values())), kSr);
            REQUIRE(differs(b.live, b.hit)); // a stale buffer would not pass for the live render
            warm(*b.rig);
            const Played proven = play(*b.rig, b.total, {noteOn(0)});
            requireHit(proven.d);
            checkSame(proven.out, b.hit);
        }
        Rig& r = *b.rig;
        const std::string key = reg[m.index].key;
        const float from = r.patch.values.at(m.index);
        const bool sameBlock = tried % 2 == 0;
        INFO("seed " << seed << ", " << kSweepStates[m.state] << ": " << key << " " << from << " -> " << m.to
                     << (sameBlock ? ", note in the same block" : ", note in the next block"));
        r.set(key, m.to);
        const Counts before = countsOf(r.host);
        if (!sameBlock) r.host.block(64);
        const auto got = r.host.render(b.total, {noteOn(0)});
        requireMiss(since(r.host, before));
        const auto want = liveRender(r.patch, b.total, {noteOn(0)});
        checkSame(got, want);
        audible += differs(want, b.live);
        ++tried;

        r.set(key, from);
        r.host.engine->reset(); // a move can make the new kick longer than the old one
        const Played again = play(r, b.total, {noteOn(0)});
        requireHit(again.d);
        checkSame(again.out, b.hit);
    }
    INFO(audible << " audible moves of " << tried << " tried");
    CHECK(audible >= wantedAudible);
}

/// After a change: a miss that posts, and the sound of a fresh engine in the
/// new state.
void requireLiveOfNewState(Rig& r, int note = 29, int velocity = 127) {
    const std::int64_t total = kickLength(r.values(), note, r.sr, r.host.bpm) + 300;
    const Played got = play(r, total, {noteOn(0, note, velocity)});
    requireMiss(got.d);
    checkSame(got.out, liveRender(r.patch, total, {noteOn(0, note, velocity)}, r.sr, r.host.bpm));
}

/// The state that was warmed: a hit, and the sound of its own reference render.
void requireStillHit(Rig& r, int note = 29, int velocity = 127) {
    const Product& p = productOf(r.values(), note, velocity, r.sr, r.host.bpm);
    const float g = gainOf(r.values(), note, velocity);
    const std::int64_t total = sizeOf(p.samples) + 300;
    requireStageOnSumTransparent(times(p.samples, g), r.sr);
    const Played got = play(r, total, {noteOn(0, note, velocity)});
    requireHit(got.d);
    checkSame(got.out, hitOracle(p, g, total));
}

/// The render that the last miss asked for: what is stored is of the new state too.
void requireHitOfNewState(Rig& r) {
    REQUIRE(r.exec.serve());
    settle(r);
    requireStillHit(r);
}

} // namespace

TEST_CASE("a changed parameter never plays the old buffer", "[p4-cch-004][engine]") {
    sweepChangedParameters(24, kSeed);
}

TEST_CASE("a changed parameter never plays the old buffer: 200 audible parameters", "[p4-cch-004][engine][slow]") {
    sweepChangedParameters(200, kSeed + 1);
}

TEST_CASE("a changed parameter never plays the old buffer: note, velocity "
          "bucket and tempo",
          "[p4-cch-004][engine]") {
    SECTION("another note") {
        Rig r(patchOf("zaag_01"));
        warm(r);
        requireStillHit(r);
        requireLiveOfNewState(r, 36);
    }
    SECTION("another velocity bucket, timbre depth 0.5") {
        Rig r(patchOf("zaag_01", -6.0f));
        r.set("vel.timbreDepth", 0.5f);
        warm(r);
        requireStillHit(r, 29,
                        126); // the same bucket: the same entry, its own gain
        REQUIRE_FALSE(keyOf(r.values(), 29, 30) == keyOf(r.values(), 29, 127));
        requireLiveOfNewState(r, 29, 30);
        // The render that this miss asked for is made with its velocity, not at full velocity.
        REQUIRE(differs(productOf(r.values(), 29, 30).samples, productOf(r.values(), 29, 127).samples));
        REQUIRE(r.exec.serve());
        settle(r);
        requireStillHit(r, 29, 30);
        requireStillHit(r, 29, 127);
    }
    SECTION("tempo, one key step, with a beat-held layer") {
        Rig r(patchOf("layer_tail_sine_beats"));
        REQUIRE(usesTempo(r.values()));
        warm(r);
        requireStillHit(r);
        r.host.bpm = 150.0004; // the same key word
        requireStillHit(r);
        r.host.bpm = 150.001;
        requireLiveOfNewState(r);
        r.host.bpm = 174.0;
        requireLiveOfNewState(r);
    }
    SECTION("tempo without anything in beats stays a hit") {
        Rig r(patchOf("decay_short_sine"));
        REQUIRE_FALSE(usesTempo(r.values()));
        warm(r);
        r.host.bpm = 174.0;
        requireStillHit(r);
    }
}

TEST_CASE("a changed parameter never plays the old buffer: macro, snapshot and "
          "drawn curve",
          "[p4-cch-004][engine]") {
    Rig r(patchOf("zaag_01"));
    warm(r);
    requireStillHit(r);
    const Preset original = r.patch;
    SECTION("a macro knob") {
        const float knob = valueOf(r.patch, "macro1");
        r.set("macro1", knob < 0.5f ? knob + 0.5f : knob - 0.5f);
        REQUIRE_FALSE(keyOf(valuesOf(original)) == keyOf(r.values()));
        requireLiveOfNewState(r);
        requireHitOfNewState(r);
    }
    SECTION("a published snapshot with another macro mapping, host values "
            "untouched") {
        Preset p = r.patch;
        REQUIRE(p.macros.count > 0);
        for (std::size_t m = 0; m < p.macros.count; ++m)
            for (std::size_t t = 0; t < p.macros.macros[m].targetCount; ++t)
                std::swap(p.macros.macros[m].targets[t].from, p.macros.macros[m].targets[t].to);
        REQUIRE_FALSE(keyOf(valuesOf(original)) == keyOf(valuesOf(p)));
        r.load(p);
        requireLiveOfNewState(r);
        requireHitOfNewState(r);
    }
    SECTION("a published snapshot of another preset") {
        r.load(patchOf("raw_01"));
        requireLiveOfNewState(r);
        requireHitOfNewState(r);
    }
    SECTION("a drawn curve") {
        Preset p = r.patch;
        const std::array<CurvePoint, 3> points{{{-1.0f, -1.0f, 0.0f}, {0.0f, 0.3f, 0.0f}, {1.0f, 1.0f, 0.0f}}};
        REQUIRE(p.curves.set(0, points));
        REQUIRE_FALSE(keyOf(valuesOf(p)) == keyOf(valuesOf(p), 29, 127, kSr, 150.0, hashCurves(p.curves)));
        r.load(p);
        // The curve does not sound yet (D-465), but the stored buffer is of the
        // state without it.
        requireLiveOfNewState(r);
        r.load(original);
        requireStillHit(r);
    }
}

TEST_CASE("a changed parameter never plays the old buffer: a move inside one "
          "display step stays a hit",
          "[p4-cch-004][engine]") {
    Rig r(patchOf("all_layers_default", -6.0f));
    warm(r);
    const Product& p = productOf(r.values());
    const float g = gainOf(r.values());
    const std::int64_t total = sizeOf(p.samples) + 300;
    requireStageOnSumTransparent(times(p.samples, g), kSr);
    for (const char* key :
         {"tail.level", "tail.pitchStart", "tail.pitchTime", "tail.ampDecay", "voice.length", "vel.timbreDepth"}) {
        INFO(key);
        const ParamSpec& spec = ParamRegistry::instance()[paramIndex(key)];
        const float from = valueOf(r.patch, key);
        float to = from + 0.3f * spec.step;
        if (to > spec.max || quantisedSteps(spec, to) != quantisedSteps(spec, from)) to = from - 0.3f * spec.step;
        REQUIRE(to != from);
        REQUIRE(quantisedSteps(spec, to) == quantisedSteps(spec, from));
        r.set(key, to);
        const Played got = play(r, total, {noteOn(0)});
        requireHit(got.d);
        checkSame(got.out, hitOracle(p, g, total));
        r.set(key, from);
    }
}

// ---- D-537: the engine has no loudness normaliser ----

TEST_CASE("the normaliser switch changes neither a miss nor a hit", "[p4-cch-003][engine]") {
    const Preset on = patchOf("normalise_boost");
    REQUIRE(valueOf(on, "out.normalise") == 1.0f);
    Preset off = on;
    put(off, "out.normalise", 0.0f);
    const Product& p = productOf(valuesOf(off));
    REQUIRE_FALSE(p.report.normalised);
    ParamValues withSwitch = valuesOf(on);
    withSwitch.setAt(paramIndex("out.normalise"), 1.0f);
    REQUIRE(differs(productOf(withSwitch).samples, p.samples)); // the renderer alone still has it
    const float g = gainOf(valuesOf(off));
    REQUIRE(g <= 1.0f);
    const std::int64_t total = sizeOf(p.samples) + 300;
    requireStageOnSumTransparent(times(p.samples, g), kSr);
    const auto hit = hitOracle(p, g, total);
    const auto live = liveRender(off, total, {noteOn(0)});

    Rig r(on);
    Played got = play(r, total, {noteOn(0)});
    requireMiss(got.d);
    checkSame(got.out, live);
    REQUIRE(r.exec.client != nullptr);
    REQUIRE(r.exec.render());
    CHECK(r.exec.held->key() == keyOf(valuesOf(off)));
    r.exec.deliver();
    settle(r);
    for (const float normalise : {1.0f, 0.0f, 1.0f}) { // one entry for both positions
        INFO("out.normalise " << normalise);
        r.set("out.normalise", normalise);
        got = play(r, total, {noteOn(0)});
        requireHit(got.d);
        checkSame(got.out, hit);
    }
    const double stepDb = 20.0 * std::log10(static_cast<double>(largest(hit)) / static_cast<double>(largest(live)));
    INFO("hit against miss " << stepDb << " dB");
    CHECK(std::abs(stepDb) < 1.0);
}

// ---- Row 6 ----

TEST_CASE("a render that arrives late is filed under its own state", "[p4-cch-004][engine]") {
    Rig r(patchOf("decay_short_sine"));
    const float from = valueOf(r.patch, "tok.coarse");
    const Preset stateA = r.patch;
    Preset stateB = stateA;
    put(stateB, "tok.coarse", from + 5.0f);
    const Product& a = productOf(valuesOf(stateA));
    const Product& b = productOf(valuesOf(stateB));
    const std::int64_t total = std::max(sizeOf(a.samples), sizeOf(b.samples)) + 300;
    const auto hitA = hitOracle(a, gainOf(valuesOf(stateA)), total);
    const auto hitB = hitOracle(b, gainOf(valuesOf(stateB)), total);
    const auto liveB = liveRender(stateB, total, {noteOn(0)});
    requireStageOnSumTransparent(a.samples, kSr);
    requireStageOnSumTransparent(b.samples, kSr);
    REQUIRE(differs(hitA, hitB));
    REQUIRE(differs(hitA, liveB));
    REQUIRE(differs(hitB, liveB));

    SECTION("job A taken by the worker before the change") {
        requireMiss(play(r, total, {noteOn(0)}).d);
        REQUIRE(r.exec.client != nullptr);
        REQUIRE(r.exec.render()); // A is held
        r.set("tok.coarse", from + 5.0f);
        Played got = play(r, total, {noteOn(0)});
        requireMiss(got.d);
        checkSame(got.out, liveB);
        r.exec.deliver();
        got = play(r, total, {noteOn(0)});
        requireMiss(got.d, 0); // B is still pending, and A is not B
        checkSame(got.out, liveB);
        REQUIRE(r.exec.serve());
        got = play(r, total, {noteOn(0)});
        requireHit(got.d);
        checkSame(got.out, hitB);
    }
    SECTION("job A taken by the worker after the change") {
        requireMiss(play(r, total, {noteOn(0)}).d);
        REQUIRE(r.exec.client != nullptr);
        r.set("tok.coarse", from + 5.0f);
        r.host.block(64); // the engine holds B's values now, the mailbox still A's job
        REQUIRE(r.exec.serve());
        const Played got = play(r, total, {noteOn(0)});
        requireMiss(got.d);
        checkSame(got.out, liveB);
    }
    r.set("tok.coarse", from);
    const Played got = play(r, total, {noteOn(0)});
    requireHit(got.d);
    checkSame(got.out, hitA);
}

// ---- Row 7 ----

namespace {

constexpr std::int64_t kBeat = 19200; ///< 150 BPM at 48 kHz
constexpr std::size_t kStates = 8;

struct BounceState {
    Preset patch;
    int note = 29;
    double bpm = 150.0;
};

std::vector<BounceState> bounceStates() {
    // A short hold and a long decay, so that the tempo is heard inside one beat and every kick is
    // still sounding when the next note cuts it.
    Preset base = patchOf("layer_tail_sine_beats", -6.0f);
    put(base, "tail.ampHoldBeats", 0.5f);
    put(base, "tail.ampDecay", 400.0f);
    auto with = [&](std::string_view key, float delta, int note = 29, double bpm = 150.0) {
        BounceState s{base, note, bpm};
        const ParamSpec& spec = ParamRegistry::instance()[paramIndex(key)];
        const float v = valueOf(base, key);
        put(s.patch, key, v + delta <= spec.max ? v + delta : v - delta);
        return s;
    };
    return {{base, 29, 150.0},
            with("tail.coarse", 3.0f),     // a host parameter
            with("tail.pitchStart", 7.0f), // another
            {base, 36, 150.0},             // the note
            {base, 29, 140.0},             // the tempo (the hold is in beats)
            with("tail.startPhase",
                 0.25f),                         // an internal one
            with("tail.fine", 40.0f, 31, 160.0), // all three at once
            with("tail.level", -6.0f)};
}

enum class Delivery { Never, AtOnce, Late };

/// `count` notes a beat apart over the states, driven block by block with the
/// worker in between.
void bounce(std::size_t count, Delivery delivery, std::size_t blockSize, std::uint32_t seed) {
    INFO("seed " << seed << ", " << count << " notes, delivery " << static_cast<int>(delivery) << ", blocks of "
                 << blockSize);
    const auto states = bounceStates();
    REQUIRE(states.size() == kStates);
    // A note alone, live and cached, in each state.
    const std::int64_t alone = kBeat + kLatency;
    std::array<std::vector<float>, kStates> live, hit;
    for (std::size_t s = 0; s < kStates; ++s) {
        INFO("state " << s);
        const ParamValues v = valuesOf(states[s].patch);
        const Product& p = productOf(v, states[s].note, 127, kSr, states[s].bpm);
        REQUIRE(sizeOf(p.samples) > kBeat); // every note is cut by the next one
        live[s] = liveRender(states[s].patch, alone, {noteOn(0, states[s].note)}, kSr, states[s].bpm);
        hit[s] = hitOracle(p, gainOf(v, states[s].note), alone);
        requireStageOnSumTransparent(times(p.samples, gainOf(v, states[s].note)), kSr);
    }
    const std::int64_t from = kLatency + static_cast<std::int64_t>(declickSamples(3.0f));
    const std::int64_t compared = alone - from;
    for (std::size_t s = 0; s < kStates; ++s)
        for (std::size_t t = 0; t < kStates; ++t) {
            INFO("states " << s << " and " << t);
            REQUIRE(compare(live[s], from, hit[t], from, compared).samples > 0);
            if (s == t) continue;
            REQUIRE(compare(live[s], from, live[t], from, compared).samples > 0);
            REQUIRE(compare(hit[s], from, hit[t], from, compared).samples > 0);
        }

    std::mt19937 random(seed);
    std::vector<std::size_t> order(count);
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = i < kStates ? i : (i % 5 == 0 ? order[i - 1] : random() % kStates); // some repeats in a row

    Rig r(states[order[0]].patch);
    const std::int64_t total = static_cast<std::int64_t>(count) * kBeat + 2000;
    std::vector<float> out;
    out.reserve(static_cast<std::size_t>(total));
    std::size_t next = 0;
    int wait = 0; // blocks until the held render is delivered
    for (std::int64_t pos = 0; pos < total;) {
        const std::int64_t n = std::min<std::int64_t>(static_cast<std::int64_t>(blockSize), total - pos);
        std::vector<MidiEvent> events;
        const std::int64_t at = static_cast<std::int64_t>(next) * kBeat;
        if (next < order.size() && at < pos + n) {
            const BounceState& s = states[order[next++]];
            r.load(s.patch);
            r.host.bpm = s.bpm;
            events.push_back(noteAt(static_cast<int>(at - pos), s.note));
        }
        const auto part = r.host.block(static_cast<std::size_t>(n), events);
        out.insert(out.end(), part.begin(), part.end());
        pos += n;
        if (delivery == Delivery::Never || r.exec.client == nullptr) continue;
        if (r.exec.held == nullptr && r.exec.render())
            wait = delivery == Delivery::AtOnce ? 0 : static_cast<int>(random() % 41);
        if (r.exec.held != nullptr && wait-- <= 0) r.exec.deliver();
    }

    // Which path each note took, from its sound after the fade.
    int asHit = 0, asLive = 0;
    for (std::size_t i = 0; i < order.size(); ++i) {
        const std::size_t s = order[i];
        const std::int64_t at = static_cast<std::int64_t>(i) * kBeat;
        const bool isLive = compare(out, at + from, live[s], from, compared).samples == 0;
        const bool isHit = compare(out, at + from, hit[s], from, compared).samples == 0;
        INFO("note " << i << " of state " << s);
        CHECK((isLive || isHit));
        asLive += isLive;
        asHit += isHit;
    }
    CHECK(r.host.engine->cacheHits() == static_cast<std::uint64_t>(asHit));
    CHECK(r.host.engine->cacheMisses() == static_cast<std::uint64_t>(asLive));

    if (delivery == Delivery::Never) {
        CHECK(asHit == 0);
        std::uint64_t posts = 1;
        for (std::size_t i = 1; i < order.size(); ++i) posts += order[i] != order[i - 1];
        CHECK(r.host.engine->jobsPosted() == posts);
        // With nothing ever delivered the bounce is the live bounce, fades
        // included.
        EngineHost plain(kSr);
        std::vector<Between> changes;
        std::vector<Midi> notes;
        for (std::size_t i = 0; i < order.size(); ++i) {
            const BounceState& s = states[order[i]];
            const std::int64_t at = static_cast<std::int64_t>(i) * kBeat;
            changes.push_back({at, [&s](EngineHost& h) {
                                   h.load(s.patch);
                                   h.bpm = s.bpm;
                               }});
            notes.push_back(noteOn(at, s.note));
        }
        checkSame(out, plain.render(total, notes, Chunking::of(blockSize), changes));
    } else if (delivery == Delivery::AtOnce) {
        // Each state is rendered at its first note and is a hit from then on.
        std::array<bool, kStates> seen{};
        std::uint64_t distinct = 0;
        for (const std::size_t s : order) {
            distinct += !seen[s];
            seen[s] = true;
        }
        CHECK(r.host.engine->cacheMisses() == distinct);
        CHECK(r.host.engine->jobsPosted() == distinct);
        CHECK(r.host.engine->cacheHits() == order.size() - distinct);
    } else {
        CHECK(asHit > 0);
        CHECK(asLive >= static_cast<int>(kStates));
    }
}

} // namespace

TEST_CASE("bounce with parameter changes", "[p4-cch-004][engine]") {
    SECTION("nothing is ever delivered") { bounce(20, Delivery::Never, 512, kSeed); }
    SECTION("delivered at once") { bounce(20, Delivery::AtOnce, 64, kSeed); }
    SECTION("delivered 0 to 40 blocks late") { bounce(24, Delivery::Late, 512, kSeed); }
}

TEST_CASE("bounce with parameter changes: 64 notes, every schedule and block size", "[p4-cch-004][engine][slow]") {
    for (const std::size_t block : {std::size_t{64}, std::size_t{512}})
        for (const Delivery d : {Delivery::Never, Delivery::AtOnce, Delivery::Late}) bounce(64, d, block, kSeed + 7);
}

// ---- Row 8 ----

TEST_CASE("two states under one hash", "[p4-cch-003][engine]") {
    Rig r(patchOf("decay_short_sine"));
    const Preset stateA = r.patch;
    Preset stateB = stateA;
    put(stateB, "tok.coarse", valueOf(stateA, "tok.coarse") + 5.0f);
    const std::int64_t total = kickLength(valuesOf(stateA)) + 300;

    // A's render arrives under a key with A's words and B's hash.
    requireMiss(play(r, total, {noteOn(0)}).d);
    REQUIRE(r.exec.client != nullptr);
    REQUIRE(r.exec.render());
    RenderKey forged = keyOf(valuesOf(stateA));
    forged.hash = keyOf(valuesOf(stateB)).hash;
    REQUIRE_FALSE(forged == keyOf(valuesOf(stateB)));
    r.exec.refile(forged);
    r.exec.deliver();
    settle(r);
    REQUIRE(r.exec.client->cache().size() == 1); // it did arrive

    r.load(stateB);
    const Played b = play(r, total, {noteOn(0)});
    requireMiss(b.d);
    checkSame(b.out, liveRender(stateB, total, {noteOn(0)}));
    r.load(stateA);
    const Played a = play(r, total, {noteOn(0)});
    CHECK(a.d.hits == 0); // nor is it found for A, whose hash it no longer has
    CHECK(a.d.misses == 1);
    checkSame(a.out, liveRender(stateA, total, {noteOn(0)}));
}

// ---- Row 9 ----

namespace {

/// Which of notes F1 and C2 are warmed before the notes play.
struct Warm {
    bool f1, c2;
};

/// Notes (first at 0) on a rig warmed as told: the mix of the contract, no
/// click, every pin returned and the last note, once its fade is over, as on an
/// idle engine.
void checkCrossfade(const Warm warmed, std::vector<MixNote> notes, float declickMs) {
    Preset patch = patchOf("layer_tail_sine_beats", -6.0f);
    put(patch, "voice.declickMs", declickMs);
    Rig r(patch);
    if (warmed.f1) warm(r, 29);
    if (warmed.c2) warm(r, 36);
    std::uint64_t hits = 0;
    std::vector<Midi> midi;
    for (auto& n : notes) {
        n.cached = n.note == 29 ? warmed.f1 : warmed.c2;
        n.declickMs = declickMs;
        hits += n.cached;
        midi.push_back(noteOn(n.at, n.note));
    }
    const ParamValues v = valuesOf(patch);
    const std::int64_t len = std::max(kickLength(v, 29), kickLength(v, 36));
    const std::int64_t total = notes.back().at + kLatency + len + 300;
    const std::int64_t checkPins = notes.back().at + 20;

    const Counts before = countsOf(r.host);
    auto out = r.host.render(checkPins, midi);
    const Counts d = since(r.host, before);
    CHECK(d.misses == notes.size() - hits);
    REQUIRE(d.hits == hits);
    // One pin for each cached player that is sounding (with three notes or fewer
    // none is taken).
    if (notes.size() <= 3)
        for (const int note : {29, 36}) {
            if (!(note == 29 ? warmed.f1 : warmed.c2)) continue;
            std::uint32_t players = 0;
            for (const auto& n : notes) players += n.note == note;
            CHECK(entryOf(r, keyOf(v, note)).pins() == players);
        }
    const auto rest = r.host.render(total - checkPins);
    out.insert(out.end(), rest.begin(), rest.end());
    CHECK(r.host.engine->isIdle());
    if (warmed.f1) CHECK(entryOf(r, keyOf(v, 29)).pins() == 0);
    if (warmed.c2) CHECK(entryOf(r, keyOf(v, 36)).pins() == 0);

    CHECK(maxStep(out) < 0.1);
    CHECK(truePeakDb(out) <= kBoundDb);
    // With a player taken, the tail of D-455 is not modelled here: step, ceiling
    // and pins above.
    if (notes.size() <= 3) checkMix(out, mixOracle(patch, notes, total));
    // After the fade of the last note: that note alone, on an idle engine, bit
    // for bit.
    const MixNote& last = notes.back();
    const auto alone = mixOracle(patch, {{0, last.note, last.cached, declickMs}}, total - last.at);
    const std::int64_t from = kLatency + static_cast<std::int64_t>(declickSamples(declickMs));
    checkSame(out, last.at + from, alone, from, total - last.at - from);
}

} // namespace

TEST_CASE("hits and misses crossfade without a click", "[p4-cch-003][engine]") {
    // The kick is a slow sine at about -8 dBFS at the note changes: a cut or a
    // jump would be a step of several tenths, the kick's own steps are under
    // 0.01.
    SECTION("hit over live") { checkCrossfade({false, true}, {{0, 29}, {4937, 36}}, 3.0f); }
    SECTION("live over hit") { checkCrossfade({true, false}, {{0, 29}, {5101, 36}}, 5.0f); }
    SECTION("hit over hit, two entries") { checkCrossfade({true, true}, {{0, 29}, {5333, 36}}, 2.0f); }
    SECTION("hit over hit, one entry twice") { checkCrossfade({true, false}, {{0, 29}, {4800, 29}}, 3.0f); }
    SECTION("three notes inside one fade") {
        checkCrossfade({true, true}, {{0, 29}, {4800, 36}, {4850, 29}}, 5.0f);
        checkCrossfade({true, false}, {{0, 29}, {4937, 36}, {4990, 29}}, 3.0f);
        checkCrossfade({false, true}, {{0, 29}, {4937, 36}, {4938, 29}}, 4.0f);
    }
    SECTION("five notes inside one fade take cached players") {
        for (const std::int64_t at : {4800, 4937, 5101, 5333}) {
            INFO("burst at " << at);
            checkCrossfade({true, true}, {{0, 29}, {at, 36}, {at + 17, 29}, {at + 48, 36}, {at + 50, 29}}, 5.0f);
            checkCrossfade({true, false}, {{0, 29}, {at, 36}, {at + 64, 29}, {at + 65, 36}, {at + 67, 29}}, 2.0f);
        }
    }
}

TEST_CASE("hits and misses crossfade without a click: a taken cached player ends without a step",
          "[p4-cch-003][engine]") {
    // Three notes inside one 5 ms fade and a fourth that needs a player, at full level: a cached player
    // cut dead, at the note-on or at the new note's entry, is a step of about 0.2; the kick's own are 0.01.
    const Preset patch = [] {
        Preset p = patchOf("layer_tail_sine_beats");
        put(p, "voice.declickMs", 5.0f);
        return p;
    }();
    Rig r(patch);
    warm(r, 29);
    warm(r, 36);
    for (const std::int64_t base : {4801, 4937, 5101, 5333})
        for (const std::int64_t gap : {1, 5, 20, 37, 50, 70, 90, 120})
            for (const std::int64_t extra : {0, 17, 35, 60}) {
                const std::int64_t fourth = base + 3 * gap + extra, end = fourth + kLatency + 400;
                INFO("notes from " << base << ", " << gap << " apart, the fourth " << extra << " later");
                r.host.engine->reset();
                const Played got = play(r, end,
                                        {noteOn(0), noteOn(base, 36), noteOn(base + gap, 29),
                                         noteOn(base + 2 * gap, 36), noteOn(fourth, 29)},
                                        Chunking::of(64));
                REQUIRE(got.d.hits == 5);
                REQUIRE(got.d.misses == 0);
                CHECK(maxStep(got.out) < 0.1);
                CHECK(truePeakDb(got.out) <= kBoundDb);
                // The taken player gave its pin back: at most three are held, and none after a reset.
                const auto f1 = keyOf(r.values(), 29), c2 = keyOf(r.values(), 36);
                CHECK(entryOf(r, f1).pins() + entryOf(r, c2).pins() <= 3);
                r.host.engine->reset();
                CHECK(entryOf(r, f1).pins() == 0);
                CHECK(entryOf(r, c2).pins() == 0);
            }
}

TEST_CASE("hits and misses crossfade without a click: a taken player ends at its note's gain",
          "[p4-cch-003][engine]") {
    // Far below the ceiling nothing limits, so 12 dB less master gain is a factor on every sample, on
    // the ramp of a taken player too.
    const float factor = static_cast<float>(std::pow(10.0, -12.0 / 20.0));
    const auto patch = [](float master) {
        Preset p = patchOf("layer_tail_sine_beats", master);
        put(p, "voice.declickMs", 5.0f);
        return p;
    };
    const bool cached = GENERATE(true, false);
    INFO((cached ? "hits" : "live notes"));
    Rig high(patch(-12.0f)), low(patch(-24.0f));
    if (cached)
        for (Rig* r : {&high, &low}) {
            warm(*r, 29);
            warm(*r, 36);
        }
    for (const std::int64_t gap : {20, 50, 90}) {
        const std::int64_t base = 4937, fourth = base + 3 * gap + 17, end = fourth + kLatency + 400;
        INFO("notes " << gap << " apart");
        const std::vector<Midi> notes{noteOn(0), noteOn(base, 36), noteOn(base + gap, 29), noteOn(base + 2 * gap, 36),
                                      noteOn(fourth, 29)};
        std::vector<float> loud, quiet;
        if (cached) {
            high.host.engine->reset();
            low.host.engine->reset();
            const Played a = play(high, end, notes, Chunking::of(64)), b = play(low, end, notes, Chunking::of(64));
            REQUIRE(a.d.hits == 5);
            REQUIRE(b.d.hits == 5);
            loud = a.out;
            quiet = b.out;
        } else {
            loud = liveRender(high.patch, end, notes);
            quiet = liveRender(low.patch, end, notes);
        }
        double worst = 0.0, peak = 0.0;
        bool finite = true;
        for (std::size_t i = 0; i < loud.size(); ++i) {
            finite = finite && std::isfinite(loud[i]) && std::isfinite(quiet[i]);
            worst = std::max(worst, static_cast<double>(std::abs(quiet[i] - loud[i] * factor)));
            peak = std::max(peak, static_cast<double>(std::abs(quiet[i])));
        }
        CHECK(finite);
        CHECK(peak > 0.01);
        CHECK(worst < 1e-6);
    }
}

namespace {

/// Two notes `d` apart for every odd d up to `last`: hit over hit, live over
/// hit, hit over live.
void checkHotOverlaps(const char* name, float master, std::int64_t last) {
    double worst = -1000.0;
    std::string where;
    Rig both(patchOf(name, master)), one(patchOf(name, master));
    warm(both, 29);
    warm(both, 36);
    warm(one, 29);
    std::size_t turn = 0;
    for (std::int64_t d = 1; d <= last; d += 2, ++turn) {
        const float fade = 2.0f + static_cast<float>(turn % 4);
        struct Run {
            Rig* rig;
            int first, second;
            std::uint64_t hits;
        };
        for (const Run run : {Run{&both, 29, 36, 2}, Run{&one, 29, 36, 1}, Run{&one, 36, 29, 1}}) {
            Rig& r = *run.rig;
            r.host.engine->reset();
            r.set("voice.declickMs", fade);
            const Played got = play(r, d + kLatency + static_cast<std::int64_t>(declickSamples(fade)) + 900,
                                    {noteOn(0, run.first), noteOn(d, run.second)}, Chunking::of(512));
            REQUIRE(got.d.hits == run.hits);
            REQUIRE(got.d.misses == 2 - run.hits);
            const double peak = truePeakDb(got.out);
            if (!(peak <= worst)) {
                worst = peak;
                where = "offset " + std::to_string(d) + ", fade " + std::to_string(fade) + " ms, notes " +
                        std::to_string(run.first) + " then " + std::to_string(run.second) + ", hits " +
                        std::to_string(run.hits);
            }
        }
    }
    INFO(name << " master " << master << ": worst " << worst << " dBTP at " << where);
    CHECK(worst <= kBoundDb);
}

} // namespace

TEST_CASE("hits and misses crossfade without a click: hot presets stay under "
          "the ceiling",
          "[p4-cch-003][engine]") {
    checkHotOverlaps("raw_01", 0.0f, 299);
    checkHotOverlaps("zaag_01", 12.0f, 299);
    checkHotOverlaps("frenchcore_01", 12.0f, 299);
}

TEST_CASE("hits and misses crossfade without a click: every hot preset over a period", "[p4-cch-003][engine][slow]") {
    for (const char* name : kLimitedPresets)
        for (const float master : {0.0f, 12.0f}) checkHotOverlaps(name, master, 1201);
}

// ---- Row 15 ----

TEST_CASE("an extreme state stays bounded, hit or miss", "[p4-cch-003][engine]") {
    for (const float master : {12.0f, 0.0f}) {
        INFO("master " << master);
        Rig r(patchOf("eq_stack_extreme", master));
        const std::int64_t total = kickLength(r.values()) + 400;
        std::vector<float> firstMiss, firstHit;
        const std::size_t blocks[] = {64, 1, 7, 333, 4096};
        for (const std::size_t block : blocks) {
            INFO("miss, block " << block);
            const Played got = play(r, total, {noteOn(0)}, Chunking::of(block));
            REQUIRE(got.d.hits == 0);
            REQUIRE(got.d.misses == 1);
            CHECK(truePeakDb(got.out) <= kBoundDb);
            if (firstMiss.empty())
                firstMiss = got.out;
            else
                checkSame(got.out, firstMiss);
        }
        REQUIRE(r.exec.client != nullptr);
        REQUIRE(r.exec.serve());
        settle(r);
        for (const std::size_t block : blocks) {
            INFO("hit, block " << block);
            const Played got = play(r, total, {noteOn(0)}, Chunking::of(block));
            requireHit(got.d);
            CHECK(truePeakDb(got.out) <= kBoundDb);
            if (firstHit.empty())
                firstHit = got.out;
            else
                checkSame(got.out, firstHit);
        }
        // Printed, not gated (contract, risks).
        const double miss = static_cast<double>(largest(firstMiss)), hit = static_cast<double>(largest(firstHit));
        std::printf("eq_stack_extreme, master %.0f dB: miss peak minus hit peak %.2f dB\n",
                    static_cast<double>(master), 20.0 * std::log10(miss / hit));
    }
}

// ---- Row 16 ----

TEST_CASE("a limited kick is as loud live as cached", "[p4-cch-003][engine]") {
    for (const char* name : kLimitedPresets) {
        INFO(name);
        Rig r(patchOf(name));
        REQUIRE(isLimited(r.values()));
        const std::int64_t total = kickLength(r.values()) + 400;
        constexpr int kVelocities[] = {127, 100, 64};
        std::array<double, 3> miss{}, hit{};
        for (std::size_t i = 0; i < 3; ++i) {
            const Played got = play(r, total, {noteOn(0, 29, kVelocities[i])});
            requireMiss(got.d, i == 0 ? 1 : 0); // the three velocities are one state
            miss[i] = 20.0 * std::log10(static_cast<double>(largest(got.out)));
        }
        REQUIRE(r.exec.client != nullptr);
        REQUIRE(r.exec.serve());
        settle(r);
        for (std::size_t i = 0; i < 3; ++i) {
            const Played got = play(r, total, {noteOn(0, 29, kVelocities[i])});
            requireHit(got.d);
            hit[i] = 20.0 * std::log10(static_cast<double>(largest(got.out)));
        }
        REQUIRE(gainOf(r.values(), 29, 100) < 1.0f);
        for (std::size_t i = 1; i < 3; ++i) {
            INFO("velocity " << kVelocities[i] << ": miss - hit " << miss[i] - hit[i] << " dB, at 127 "
                             << miss[0] - hit[0] << " dB");
            CHECK(std::abs((miss[i] - hit[i]) - (miss[0] - hit[0])) <= 0.01);
        }
    }
}

// ---- Row 19 ----

namespace {

/// Hits at `perVelocity` seeded gain depths and master gains for each velocity.
void checkGains(int perVelocity) {
    Rig r(patchOf("decay_short_sine"));
    warm(r);
    const Product& p = productOf(r.values());
    constexpr std::int64_t kWindow = kLatency + 600;
    Product head;
    head.samples.assign(p.samples.begin(), p.samples.begin() + kWindow);
    std::mt19937 random(kSeed);
    std::uniform_real_distribution<float> depth(0.0f, 1.0f), quiet(-48.0f, 0.0f), loud(0.0f, 12.0f);
    int above = 0, below = 0;
    std::printf("row 19: seed 0x%08X\n", static_cast<unsigned>(kSeed));
    for (int velocity = 1; velocity <= 127; ++velocity)
        for (int k = 0; k < perVelocity; ++k) {
            const int turn = velocity + k;
            const float d = turn % 9 == 0 ? 1.0f : turn % 11 == 0 ? 0.0f : depth(random);
            const float master = turn % 4 == 0 ? loud(random) : quiet(random);
            r.set("vel.gainDepth", d);
            r.set("master.gain", master);
            const float g = gainOf(r.values(), 29, velocity);
            INFO("seed " << kSeed << ", velocity " << velocity << ", depth " << d << ", master " << master
                         << ", gain " << g);
            const Played got = play(r, kWindow, {noteOn(0, 29, velocity)});
            requireHit(got.d);
            if (g <= 1.0f) {
                ++below;
                checkSame(got.out, hitOracle(head, g, kWindow));
            } else {
                ++above;
                checkSame(got.out, loudHitOracle(head.samples, g, kWindow, kSr));
            }
            r.host.engine->reset();
        }
    CHECK(below > 50);
    CHECK(above > 10);
    CHECK(r.host.engine->jobsPosted() == 1); // neither gain is part of the key
}

} // namespace

TEST_CASE("the gain of a hit is the voice's gain", "[p4-cch-003][engine]") { checkGains(2); }

TEST_CASE("the gain of a hit is the voice's gain: eight settings per velocity", "[p4-cch-003][engine][slow]") {
    checkGains(8);
}

// ---- Row 20 ----

namespace {

/// Distance kept from the live voice's end wherever a live first note is
/// involved: a grid step of the two voices and the difference of their
/// latencies.
constexpr std::int64_t kEndMargin = 128;

/// F1 of `first`, then C2 of `second` around the point where the first kick
/// stops sounding. Its entry says where that is: soundingFrames(). A note that
/// starts before it crossfades; one that starts at or after it is, from its
/// first sample, the note alone. `silent`: the first kick has nothing to sound,
/// so there is no "before".
void checkAfterEnded(const std::string& first, const std::string& second, bool silent) {
    const Preset a = patchOf(first, -6.0f), b = patchOf(second, -6.0f);
    const Product& pa = productOf(valuesOf(a), 29);
    const Product& pb = productOf(valuesOf(b), 36);
    const float ga = gainOf(valuesOf(a), 29), gb = gainOf(valuesOf(b), 36);
    requireStageOnSumTransparent(times(pa.samples, ga), kSr);
    requireStageOnSumTransparent(times(pb.samples, gb), kSr);
    const std::int64_t liveEnd = liveEndOf(valuesOf(a), 29);
    const std::int64_t tail = std::min<std::int64_t>(sizeOf(pb.samples) + kLatency + 200, 40000);

    for (const int firstHit : {1, 0})
        for (const int secondHit : {1, 0}) {
            INFO(first << " then " << second << ", first " << (firstHit ? "hit" : "miss") << ", second "
                       << (secondHit ? "hit" : "miss"));
            Rig r(a);
            if (secondHit) {
                r.load(b);
                warm(r, 36);
                r.load(a);
            }
            if (firstHit) warm(r, 29);

            const std::int64_t sounding = pa.report.soundingSamples;
            std::vector<std::int64_t> at;
            if (silent) {
                const std::int64_t lowest = firstHit ? std::max<std::int64_t>(sounding, 1) : liveEnd + kEndMargin;
                at = {lowest, lowest + 37, 4801};
            } else {
                INFO("the entry sounds for " << sounding << ", the live voice ends at " << liveEnd);
                REQUIRE(sounding > 2 * kEndMargin);
                REQUIRE(std::llabs(sounding - liveEnd) <= kEndMargin);
                if (firstHit)
                    at = {sounding - 1, sounding, sounding + 1, sounding + 40};
                else
                    at = {std::min(sounding, liveEnd) - kEndMargin, liveEnd + kEndMargin};
                if (sizeOf(pa.samples) - 4000 > liveEnd + kEndMargin) {
                    at.push_back(48000);
                    at.push_back(sizeOf(pa.samples) - 4000); // still before the end of the entry
                }
            }
            if (firstHit)
                CHECK(entryOf(r, keyOf(valuesOf(a), 29)).soundingFrames() == static_cast<std::size_t>(sounding));

            const std::int64_t longest = *std::max_element(at.begin(), at.end());
            const auto aloneA =
                firstHit ? hitOracle(pa, ga, longest + tail) : liveRender(a, longest + tail, {noteOn(0, 29)});
            const auto aloneB = secondHit ? hitOracle(pb, gb, tail) : liveRender(b, tail, {noteOn(0, 36)});

            for (const std::int64_t t : at) {
                INFO("second note at " << t << ", sounding " << sounding << ", live end " << liveEnd);
                r.host.engine->reset();
                r.load(a);
                const Played got = play(r, t + tail, {noteOn(0, 29), noteOn(t, 36)}, Chunking::of(333),
                                        {{t, [&b](EngineHost& h) { h.load(b); }}});
                REQUIRE(got.d.hits == static_cast<std::uint64_t>(firstHit + secondHit));
                REQUIRE(got.d.misses == static_cast<std::uint64_t>(2 - firstHit - secondHit));
                const bool before = !silent && t < (firstHit ? sounding : std::min(sounding, liveEnd));
                if (before) {
                    REQUIRE(first == second); // mixOracle takes one patch
                    const auto want =
                        mixOracle(a, {{0, 29, firstHit != 0, 3.0f}, {t, 36, secondHit != 0, 3.0f}}, t + tail);
                    // The ramp is there to be seen: this is not the note alone.
                    REQUIRE(compare(want, t + kLatency, aloneB, kLatency, 144, 1.0e-6).samples > 0);
                    checkMix(got.out, want);
                } else {
                    // The first kick as alone until the second can be heard, then the
                    // second as alone.
                    checkSame(got.out, 0, aloneA, 0, t + kLatency);
                    checkSame(got.out, t + kLatency, aloneB, kLatency, tail - kLatency);
                }
            }
        }
}

} // namespace

TEST_CASE("a note after an ended kick starts at full weight, hit or miss", "[p4-cch-003][engine]") {
    // The default kick: its entry is 2 s long and its voice ends after about 0.7
    // s.
    REQUIRE(sizeOf(productOf(valuesOf(patchOf("default", -6.0f))).samples) > 80000);
    checkAfterEnded("default", "default", false);
}

TEST_CASE("a note after an ended kick starts at full weight, hit or miss: a "
          "kick that sounds to its last sample",
          "[p4-cch-003][engine]") {
    const Product& p = productOf(valuesOf(patchOf("heavy_drive_chain", -6.0f)));
    float last = 0.0f;
    for (std::size_t i = p.samples.size() - 36; i < p.samples.size(); ++i)
        last = std::max(last, std::abs(p.samples[i]));
    REQUIRE(last > 0.01f);
    checkAfterEnded("heavy_drive_chain", "heavy_drive_chain", false);
}

TEST_CASE("a note after an ended kick starts at full weight, hit or miss: "
          "after a silent kick",
          "[p4-cch-003][engine]") {
    REQUIRE(isSilent(productOf(valuesOf(patchOf("silent_layers_off", -6.0f))).samples));
    checkAfterEnded("silent_layers_off", "zaag_01", true);
}

// ---- Row 21 ----

TEST_CASE("the fade of a hit follows the current declick", "[p4-cch-003][engine]") {
    const Preset patch = patchOf("layer_tail_sine_beats", -6.0f);
    Rig r(patch);
    warm(r, 29);
    warm(r, 36);
    REQUIRE(valueOf(patch, "voice.declickMs") == 3.0f);
    constexpr std::int64_t kSecond = 4937;
    const std::int64_t total = kSecond + kickLength(valuesOf(patch), 36) + 400;
    const auto old = mixOracle(patch, {{0, 29, true, 3.0f}, {kSecond, 36, true, 3.0f}}, total);
    // In the order 5, 2 and back to 3 ms: the change alone keeps both entries.
    for (const float ms : {5.0f, 2.0f, 3.0f}) {
        INFO(ms << " ms");
        r.host.engine->reset();
        r.set("voice.declickMs", ms);
        const Played got = play(r, total, {noteOn(0, 29), noteOn(kSecond, 36)});
        REQUIRE(got.d.hits == 2);
        REQUIRE(got.d.misses == 0);
        REQUIRE(got.d.jobs == 0);
        const auto want = mixOracle(patch, {{0, 29, true, ms}, {kSecond, 36, true, ms}}, total);
        if (ms != 3.0f) REQUIRE(compare(want, 0, old, 0, total, 1.0e-6).samples > 0);
        checkMix(got.out, want);
    }
    // Changed between the two notes: the second note's fade has the new length.
    r.host.engine->reset();
    const Played got = play(r, total, {noteOn(0, 29), noteOn(kSecond, 36)}, Chunking::of(128),
                            {{kSecond, [](EngineHost& h) { h.setInternal("voice.declickMs", 5.0f); }}});
    REQUIRE(got.d.hits == 2);
    checkMix(got.out, mixOracle(patch, {{0, 29, true, 3.0f}, {kSecond, 36, true, 5.0f}}, total));
}

// ---- Row 22 ----

TEST_CASE("a miss straight after a hit in a changed state plays that state", "[p4-cch-004][engine]") {
    const Preset stateA = patchOf("decay_short_sine", -6.0f);
    Preset stateB = stateA;
    put(stateB, "tok.coarse", valueOf(stateA, "tok.coarse") + 5.0f);
    put(stateB, "voice.declickMs", 5.0f);
    Rig r(stateB);
    warm(r, 29); // B is stored for F1 only
    r.load(stateA);
    const std::int64_t total = std::max(kickLength(valuesOf(stateA), 36), kickLength(valuesOf(stateB), 36)) + 400;
    requireMiss(play(r, total, {noteOn(0, 36)}).d); // the voice now holds A's values

    r.load(stateB);
    const Product& f1 = productOf(valuesOf(stateB), 29);
    const std::int64_t f1Total = sizeOf(f1.samples) + 300;
    const float g = gainOf(valuesOf(stateB));
    requireStageOnSumTransparent(times(f1.samples, g), kSr);
    const auto wantC2 = liveRender(stateB, total, {noteOn(0, 36)});
    REQUIRE(differs(wantC2, liveRender(stateA, total, {noteOn(0, 36)})));

    SECTION("after the hit has ended") {
        const Played hit = play(r, f1Total, {noteOn(0, 29)});
        requireHit(hit.d);
        checkSame(hit.out, hitOracle(f1, g, f1Total));
        const Played miss = play(r, total, {noteOn(0, 36)});
        requireMiss(miss.d);
        checkSame(miss.out, wantC2);
    }
    SECTION("while the hit still sounds") {
        constexpr std::int64_t kSecond = 4937;
        const Played got = play(r, kSecond + total, {noteOn(0, 29), noteOn(kSecond, 36)});
        CHECK(got.d.misses == 1);
        REQUIRE(got.d.hits == 1);
        const std::int64_t from = kLatency + static_cast<std::int64_t>(declickSamples(5.0f));
        checkSame(got.out, kSecond + from, wantC2, from, total - from);
        checkMix(got.out, mixOracle(stateB, {{0, 29, true, 5.0f}, {kSecond, 36, false, 5.0f}}, kSecond + total));
    }
}
