// P4-CCH-009: offline rendering (docs/contracts/P4-CCH-009.md, rows 1 to 10). Blocks go through
// PresetLoader, as in the plugin. What a kick must sound like comes from ReferenceRenderer and real
// limiter stages, or from an engine whose renders were all stored beforehand, never from the offline path.
// Engines and loaders stay off the stack (a Windows stack is 1 MB).

#include "CacheHost.h"
#include "EngineHost.h"
#include "HalfLoad.h"

#include "engine/BundledPresets.h"
#include "engine/InstanceRenderThread.h"
#include "engine/LayerGraph.h"
#include "engine/Macros.h"
#include "engine/ParamIds.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"
#include "engine/Session.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

using namespace km::engine;
using namespace km::test;
using km::test::cached::ManualExecutor;

namespace {

const PresetCatalog& catalogue() {
    static const PresetCatalog c(bundledPresets());
    return c;
}

/// Host values on their display step and the same numbers in the snapshot, as Session::planFor makes them.
LoadPlan planOf(const Preset& p) {
    const auto& reg = ParamRegistry::instance();
    LoadPlan plan;
    plan.snapshot.values = p.values;
    plan.snapshot.macros = p.macros;
    plan.snapshot.curves = p.curves;
    for (const auto& h : hostParams()) {
        const float v = quantise(reg[h.index], p.values.at(h.index));
        plan.snapshot.values.setAt(h.index, v);
        plan.hostValues.push_back(v);
    }
    return plan;
}

Preset entry(std::string_view id) {
    const auto* e = catalogue().find(id);
    REQUIRE(e != nullptr);
    return e->preset;
}

void put(Preset& p, std::string_view key, float v) { p.values.setAt(*ParamRegistry::instance().indexOf(key), v); }

/// Init, short, so that a render is cheap; the punch pitch tells states apart.
Preset shortKick(float pitch = 24.0f, float seconds = 0.25f) {
    Preset p;
    put(p, "voice.length", seconds);
    put(p, "punch.pitchStart", pitch);
    return p;
}

ParamValues effectiveOf(const LoadPlan& plan, const std::vector<float>& host) {
    ParamValues base = plan.snapshot.values, out;
    const auto list = hostParams();
    for (std::size_t i = 0; i < list.size(); ++i) base.setAt(list[i].index, host[i]);
    applyMacros(plan.snapshot.macros, base, out);
    out.set(pid::fx(pid::Fx::Output, pid::kFxEnabled), 0.0f);
    return out;
}

/// Index of the first sample with another value, or -1. A zero may have either sign: an idle engine writes
/// +0 where the oracle's limiter ends on -0.
std::int64_t firstDifference(const std::vector<float>& a, const std::vector<float>& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i)
        if (!(a[i] == b[i])) return static_cast<std::int64_t>(i);
    return a.size() == b.size() ? -1 : static_cast<std::int64_t>(n);
}

/// One lone stored kick at sample 0: the reference render times its gain, one smoothing latency late, and
/// the verification stage; above unity gain it goes through the smoothing stage instead of the delay.
std::vector<float> storedKick(const ParamValues& effective, int note, int velocity, double sr, double bpm,
                              std::size_t total) {
    const auto p = cached::product(effective, note, velocity, sr, bpm);
    const auto gain = static_cast<float>(p.report.playbackGain);
    const auto limiter = std::make_unique<km::dsp::TruePeakLimiter>();
    limiter->setCeilingDb(KickEngine::kCeilingDb);
    limiter->prepare(sr, 512);
    const auto delay = gain > 1.0f ? std::size_t{0} : static_cast<std::size_t>(limiter->smoothingLatencySamples());
    std::vector<float> out(total, 0.0f);
    for (std::size_t i = 0; i < p.samples.size() && i + delay < total; ++i) out[i + delay] = p.samples[i] * gain;
    if (gain > 1.0f) limiter->processSmoothingOnly(out.data(), total);
    limiter->processVerificationOnly(out.data(), total);
    return out;
}

/// What the plugin's glue holds: worker, engine, loader and the host's values.
struct Plugin {
    explicit Plugin(double rate = 48000.0, bool worker = true) : sr(rate), engine(std::make_unique<KickEngine>(worker ? &exec : nullptr)) {
        loader = std::make_unique<PresetLoader>(*engine);
        const auto& reg = ParamRegistry::instance();
        for (const auto& h : hostParams()) host.push_back(reg[h.index].def);
        REQUIRE(engine->prepare(sr, 512));
    }
    void load(const Preset& p) {
        plan = planOf(p);
        REQUIRE(loader->load(plan.snapshot, host.data()));
        host = plan.hostValues;
        loader->hostValuesWritten();
    }
    void set(std::string_view key, float v) { host[hostSlot(key)] = v; }
    [[nodiscard]] ParamValues effective() const { return effectiveOf(plan, host); }

    std::vector<float> block(std::size_t n, const std::vector<MidiEvent>& events = {}) {
        std::vector<float> out(n + 16, 7.0f);
        std::fill_n(out.begin(), n, std::numeric_limits<float>::quiet_NaN());
        loader->beginBlock();
        if (offline) {
            loader->processBlockOffline(out.data(), n, host.data(), bpm, events.data(), events.size());
        } else {
            const AudioThreadScope audio;
            loader->processBlock(out.data(), n, host.data(), bpm, events.data(), events.size());
        }
        bool written = true, inside = true;
        for (std::size_t i = 0; i < n; ++i) written = written && std::isfinite(out[i]);
        for (std::size_t i = n; i < out.size(); ++i) inside = inside && out[i] == 7.0f;
        REQUIRE(written);
        REQUIRE(inside);
        out.resize(n);
        return out;
    }
    /// A timeline cut by `cut`; `between` runs before the block that starts at its sample.
    std::vector<float> play(std::int64_t total, const std::vector<Midi>& notes, const Chunking& cut = Chunking::of(128),
                            const std::vector<std::pair<std::int64_t, std::function<void(Plugin&)>>>& between = {},
                            const std::function<void()>& afterBlock = {}) {
        std::vector<float> out;
        std::size_t next = 0, change = 0, step = 0;
        std::int64_t pos = 0;
        while (pos < total) {
            while (change < between.size() && between[change].first <= pos) between[change++].second(*this);
            std::int64_t n = total - pos;
            if (!cut.pattern.empty()) n = std::min(n, static_cast<std::int64_t>(cut.pattern[step++ % cut.pattern.size()]));
            else if (cut.fixed > 0) n = std::min(n, static_cast<std::int64_t>(cut.fixed));
            if (change < between.size()) n = std::min(n, between[change].first - pos);
            std::vector<MidiEvent> events;
            for (; next < notes.size() && notes[next].at < pos + n; ++next)
                events.push_back(midiAt(static_cast<int>(notes[next].at - pos), notes[next].status, notes[next].data1, notes[next].data2));
            const auto part = block(static_cast<std::size_t>(n), events);
            out.insert(out.end(), part.begin(), part.end());
            pos += n;
            if (afterBlock) afterBlock();
        }
        return out;
    }

    ManualExecutor exec; // outlives the engine
    double sr;
    double bpm = 150.0;
    bool offline = false;
    std::vector<float> host;
    LoadPlan plan;
    std::unique_ptr<KickEngine> engine;
    std::unique_ptr<PresetLoader> loader;
};

using Changes = std::vector<std::pair<std::int64_t, std::function<void(Plugin&)>>>;

/// The timeline as the realtime path plays it when every render is stored: played until no note misses.
std::vector<float> allStored(const std::function<void(Plugin&)>& setUp, std::int64_t total, const std::vector<Midi>& notes,
                             const Changes& between = {}, double sr = 48000.0) {
    const auto p = std::make_unique<Plugin>(sr);
    for (int pass = 0; pass < 12; ++pass) {
        setUp(*p);
        p->engine->reset();
        const auto misses = p->engine->cacheMisses();
        auto out = p->play(total, notes, Chunking::of(64), between, [&] {
            while (p->exec.render()) {
                p->exec.deliver();
                p->block(0); // takes it out of the queue
            }
        });
        if (p->engine->cacheMisses() == misses) return out;
    }
    FAIL("a note never found its render");
    return {};
}

std::size_t lengthOf(const Plugin& p, int note = 29) {
    return static_cast<std::size_t>(kickLength(p.effective(), note, p.sr, p.bpm)) + 256;
}

} // namespace

// ---- Row 1: the acceptance test ----

TEST_CASE("offline: the first note is the reference render", "[p4-cch-009][engine]") {
    for (const auto& e : catalogue().entries()) {
        CAPTURE(e.id);
        for (const int note : {29, 33, 36}) {
            CAPTURE(note);
            const auto p = std::make_unique<Plugin>();
            p->load(e.preset);
            p->offline = true;
            const std::size_t total = lengthOf(*p, note);
            const auto got = p->play(static_cast<std::int64_t>(total), {noteOn(0, note)});
            const auto want = storedKick(p->effective(), note, 127, p->sr, p->bpm, total);
            REQUIRE(largest(want) > 0.1f);
            CHECK(firstDifference(got, want) == -1);
            CHECK(p->engine->cacheHits() == 1);
            CHECK(p->engine->cacheMisses() == 0);
            CHECK(p->engine->jobsPosted() == 0);
            CHECK_FALSE(p->exec.render()); // nothing went to the worker

            // Self-check: the live kick is another one, so the comparison above can tell them apart.
            if (note != 29) continue;
            const auto live = std::make_unique<Plugin>();
            live->load(e.preset);
            CHECK(firstDifference(live->play(static_cast<std::int64_t>(total), {noteOn(0, note)}), want) >= 0);
        }
    }
    CHECK(catalogue().entries().size() == 16);
}

// ---- Row 2 ----

TEST_CASE("offline: every sample rate, one latency", "[p4-cch-009][engine]") {
    const double rates[] = {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};
    std::size_t i = 0;
    for (const double sr : rates) {
        CAPTURE(sr);
        const auto p = std::make_unique<Plugin>(sr);
        p->load(catalogue().entries()[1 + i++ % (catalogue().entries().size() - 1)].preset);
        const int latency = p->engine->latencySamples();
        p->offline = true;
        const std::size_t total = lengthOf(*p, 31);
        const auto got = p->play(static_cast<std::int64_t>(total), {noteOn(0, 31, 100)}, Chunking::of(480));
        CHECK(firstDifference(got, storedKick(p->effective(), 31, 100, sr, p->bpm, total)) == -1);
        CHECK(p->engine->latencySamples() == latency);
    }
}

TEST_CASE("offline: prepare() again before the export, at another rate", "[p4-cch-009][engine]") {
    const auto p = std::make_unique<Plugin>(44100.0);
    p->load(entry("raw_01"));
    p->play(4000, {noteOn(0)});
    p->sr = 96000.0;
    REQUIRE(p->engine->prepare(96000.0, 8192));
    p->offline = true;
    const std::size_t total = lengthOf(*p);
    const auto got = p->play(static_cast<std::int64_t>(total), {noteOn(0)}, Chunking::of(8192));
    CHECK(firstDifference(got, storedKick(p->effective(), 29, 127, 96000.0, p->bpm, total)) == -1);
}

// ---- Rows 3 and 4 ----

TEST_CASE("offline: a bounce sounds as with every render stored, for every block size", "[p4-cch-009][engine]") {
    const Preset patch = [] {
        Preset p = shortKick();
        put(p, "master.gain", 3.0f); // over unity for hard hits: those go through the smoothing stage
        return p;
    }();
    // Repeats, overlaps of four, two notes on one sample, velocities, a note-off and a silent note-on.
    const std::vector<Midi> notes{noteOn(0), noteOn(4095, 29), noteOn(4096, 33, 60), noteOn(5000, 36), noteOn(5000, 31, 90),
                                  noteOn(5200, 29, 127, 5), noteOn(5400, 24, 1), Midi{5500, 0x80, 29, 0}, noteOn(5501, 40, 0),
                                  noteOn(9000), noteOn(24000, 29), noteOn(60000, 29, 80)};
    const Changes tempo{{8192, [](Plugin& p) { p.bpm = 174.5; }}};
    const auto setUp = [&](Plugin& p) {
        p.bpm = 150.0;
        p.load(patch);
    };
    const auto want = allStored(setUp, 80000, notes, tempo);
    REQUIRE(largest(want) > 0.5f);
    for (const auto& cut : {Chunking::of(1), Chunking::of(7), Chunking::of(64), Chunking::of(509), Chunking::of(4096),
                            Chunking::of(100000), Chunking::cycle({0, 1, 700, 0, 0, 33, 9000, 128})}) {
        CAPTURE(cut.fixed);
        const auto p = std::make_unique<Plugin>();
        setUp(*p);
        p->offline = true;
        CHECK(firstDifference(p->play(80000, notes, cut, tempo), want) == -1);
        CHECK(p->engine->cacheMisses() == 0);
        CHECK(p->engine->jobsPosted() == 0);
        CHECK(p->engine->isIdle());
    }
}

TEST_CASE("offline: a repeated note is rendered once", "[p4-cch-009][engine]") {
    const auto p = std::make_unique<Plugin>();
    p->load(shortKick());
    p->offline = true;
    p->block(64, {noteAt(0)});
    trackLargeBlocks(20000); // a render of 0.25 s takes 48000 bytes
    p->play(200000, {noteOn(0), noteOn(20000), noteOn(40000), noteOn(100000)});
    CHECK(liveLargeBlocks() == 0);
    trackLargeBlocks(0);
    CHECK(p->engine->cacheHits() == 5);
}

// ---- Row 5 ----

TEST_CASE("offline: the flag may change at any block", "[p4-cch-009][engine]") {
    const auto setUp = [](Plugin& p) { p.load(shortKick()); };
    const std::size_t total = 20000;

    SECTION("on inside a live kick") {
        // The live kick goes on as it would have: up to the next note nothing differs from a live run.
        const auto live = std::make_unique<Plugin>(), p = std::make_unique<Plugin>();
        setUp(*live);
        setUp(*p);
        const std::vector<Midi> notes{noteOn(0), noteOn(16000, 33)};
        const auto want = live->play(total, notes);
        const auto got = p->play(total, notes, Chunking::of(128), {{1280, [](Plugin& q) { q.offline = true; }}});
        CHECK(firstDifference(slice(got, 0, 16000), slice(want, 0, 16000)) == -1);
        const auto next = storedKick(p->effective(), 33, 127, p->sr, p->bpm, total - 16000);
        CHECK(firstDifference(slice(got, 16000, 4000), next) == -1); // the first kick was over by then
    }
    SECTION("off inside a stored kick") {
        const auto p = std::make_unique<Plugin>();
        setUp(*p);
        p->offline = true;
        const std::vector<Midi> notes{noteOn(0), noteOn(16000, 33)};
        const auto got = p->play(total, notes, Chunking::of(128), {{1280, [](Plugin& q) { q.offline = false; }}});
        CHECK(firstDifference(slice(got, 0, 16000), storedKick(p->effective(), 29, 127, p->sr, p->bpm, 16000)) == -1);
        CHECK(p->engine->cacheMisses() == 1);
        CHECK(p->engine->jobsPosted() == 1); // the note after it is an ordinary miss again
        const auto live = std::make_unique<Plugin>();
        setUp(*live);
        CHECK(firstDifference(slice(got, 16000, 4000), live->play(4000, {noteOn(0, 33)})) == -1);
    }
    SECTION("a render made offline is a hit afterwards, and one the worker made is used offline") {
        const auto p = std::make_unique<Plugin>();
        setUp(*p);
        p->offline = true;
        p->block(64, {noteAt(0)});
        p->offline = false;
        p->engine->reset();
        p->block(64, {noteAt(0)});
        CHECK(p->engine->cacheMisses() == 0);
        p->engine->reset();
        p->block(64, {noteAt(0, 40)});
        REQUIRE(p->exec.serve());
        p->offline = true;
        p->engine->reset();
        const auto hits = p->engine->cacheHits();
        p->block(64, {noteAt(0, 40)});
        CHECK(p->engine->cacheHits() == hits + 1);
    }
    SECTION("every block another flag") {
        // Blocks 0, 2, 4 and so on have the flag of the start, and every note falls into one of them.
        const std::vector<Midi> notes{noteOn(0), noteOn(4300, 33), noteOn(8999)};
        const auto live = std::make_unique<Plugin>();
        setUp(*live);
        const auto stored = allStored(setUp, total, notes), alive = live->play(total, notes);
        for (const bool offline : {true, false}) {
            CAPTURE(offline);
            const auto p = std::make_unique<Plugin>();
            setUp(*p);
            p->offline = offline;
            const auto got = p->play(total, notes, Chunking::of(1000), {}, [&] { p->offline = !p->offline; });
            CHECK(p->engine->cacheMisses() == (offline ? 0u : 3u));
            CHECK(p->engine->cacheHits() == (offline ? 3u : 0u));
            CHECK(firstDifference(got, offline ? stored : alive) == -1);
        }
    }
}

// ---- Row 6 ----

TEST_CASE("offline: every note has the values of its own start", "[p4-cch-009][engine]") {
    Preset a = shortKick(20.0f), b = shortKick(40.0f);
    const auto& reg = ParamRegistry::instance();
    Macro depth{"depth"};
    depth.addTarget(MacroTarget{reg[*reg.indexOf("punch.pitchStart")].id, 10.0f, 44.0f, 0.0f});
    a.macros.add(depth);
    put(a, "macro1", 0.3f);
    const Changes changes{{10240, [](Plugin& p) { p.set("macro1", 0.9f); }},
                          {20480, [](Plugin& p) { p.set("punch.fine", 35.0f); }},
                          {30720, [&](Plugin& p) { p.load(b); }},
                          {40960, [&](Plugin& p) { p.load(a); }}};
    std::vector<Midi> notes;
    for (int i = 0; i < 25; ++i) notes.push_back(noteOn(i * 2048 + i * 3));
    const auto setUp = [&](Plugin& p) { p.load(a); };
    const auto want = allStored(setUp, 60000, notes, changes);
    for (const auto& cut : {Chunking::of(64), Chunking::of(1024), Chunking::whole()}) {
        const auto p = std::make_unique<Plugin>();
        setUp(*p);
        p->offline = true;
        CHECK(firstDifference(p->play(60000, notes, cut, changes), want) == -1);
        CHECK(p->engine->cacheMisses() == 0);
    }
}

TEST_CASE("offline: a load from another thread: every kick is the reference render of a complete state",
          "[p4-cch-009][threads][engine]") {
    // Quiet kicks of one block each. Two states that differ in the snapshot, the host values and a macro.
    std::vector<Preset> presets{shortKick(12.0f), shortKick(48.0f)};
    for (int i = 0; i < 2; ++i) {
        put(presets[static_cast<std::size_t>(i)], "punch.startPhase", i == 0 ? 0.05f : 0.3f);
        put(presets[static_cast<std::size_t>(i)], "master.gain", -18.0f);
    }
    std::vector<LoadPlan> plans{planOf(presets[0]), planOf(presets[1])};
    constexpr std::size_t kCell = 13000; // past the kick
    std::vector<std::vector<float>> want;
    for (const auto& plan : plans) want.push_back(storedKick(effectiveOf(plan, plan.hostValues), 29, 127, 48000.0, 150.0, kCell));
    REQUIRE(firstDifference(want[0], want[1]) >= 0);

    InstanceRenderThread worker;
    const auto engine = std::make_unique<KickEngine>(&worker);
    const auto loader = std::make_unique<PresetLoader>(*engine);
    REQUIRE(engine->prepare(48000.0, 512));
    std::vector<std::atomic<float>> host(plans[0].hostValues.size());
    for (std::size_t i = 0; i < host.size(); ++i) host[i] = plans[0].hostValues[i];
    REQUIRE(loader->load(plans[0].snapshot, plans[0].hostValues.data()));
    loader->hostValuesWritten();

    std::atomic<bool> done{false};
    int loads = 0;
    bool loaded = true;
    std::thread loading([&] {
        std::vector<float> now(host.size());
        while (!done) {
            const auto& next = plans[static_cast<std::size_t>(++loads % 2)];
            for (std::size_t i = 0; i < host.size(); ++i) now[i] = host[i];
            loaded = loader->load(next.snapshot, now.data()) && loaded;
            for (std::size_t i = 0; i < host.size(); ++i) host[i] = next.hostValues[i];
            loader->hostValuesWritten();
        }
    });
    int heard[3] = {0, 0, 0};
    std::vector<float> values(host.size()), out(kCell);
    const std::vector<MidiEvent> note{noteAt(0)};
    for (int i = 0; i < 400; ++i) {
        loader->beginBlock();
        for (std::size_t k = 0; k < host.size(); ++k) values[k] = host[k];
        loader->processBlockOffline(out.data(), kCell, values.data(), 150.0, note.data(), note.size());
        ++heard[firstDifference(out, want[0]) == -1 ? 0 : firstDifference(out, want[1]) == -1 ? 1 : 2];
        engine->reset();
    }
    done = true;
    loading.join();
    INFO(loads << " loads, heard " << heard[0] << " and " << heard[1]);
    CHECK(loaded);
    CHECK(heard[0] > 0);
    CHECK(heard[1] > 0);
    // Host values written between two loads belong to neither preset alone only while the loader has not
    // been told; it is told every time, so nothing else may be heard.
    CHECK(heard[2] == 0);
}

TEST_CASE("offline: a load that arrives while a note's render is made", "[p4-cch-009][threads][engine]") {
    // The load was announced before the block, so it does not wait: its snapshot comes in the middle of the
    // render, and the note that is started again belongs to the new state and needs a second render.
    const auto p = std::make_unique<Plugin>(192000.0);
    Preset slow = entry("uptempo_01");
    put(slow, "voice.length", 8.0f);
    p->load(slow);
    const auto quick = planOf(shortKick());
    const auto before = storedKick(p->effective(), 29, 127, p->sr, p->bpm, 4000);
    const auto after = storedKick(effectiveOf(quick, quick.hostValues), 29, 127, p->sr, p->bpm, 4000);
    HalfLoad::begin(*p->loader, quick.snapshot, p->host.data());
    std::atomic<bool> running{false};
    std::thread loading([&] {
        while (!running) std::this_thread::yield();
        std::this_thread::sleep_for(std::chrono::milliseconds(5)); // the render takes tens of them
        HalfLoad::finish(*p->loader, quick.snapshot);
    });
    p->offline = true;
    running = true;
    const auto got = p->block(4000, {noteAt(0)});
    loading.join();
    // A machine that lets the other thread sleep through the render hears the old state, whole.
    CHECK((firstDifference(got, after) == -1 || firstDifference(got, before) == -1));
    CHECK(p->engine->cacheMisses() == 0);
}

// ---- Row 7 ----

TEST_CASE("offline: a load waits for a block that renders for seconds", "[p4-cch-009][threads][engine]") {
    using Clock = std::chrono::steady_clock;
    const auto p = std::make_unique<Plugin>(192000.0);
    Preset heavy = entry("uptempo_01");
    put(heavy, "voice.length", 4.0f);
    p->load(heavy);
    // One block, a render per note, until it has taken well over the second a load usually waits.
    std::vector<MidiEvent> notes;
    for (int i = 0; i < 100; ++i) notes.push_back(noteAt(i * 100, 24 + i % 60, 127 - i));
    std::vector<float> out(12000);
    std::atomic<bool> running{false};
    bool loaded = false;
    const Preset other = shortKick(44.0f);
    const LoadPlan plan = planOf(other);
    const std::vector<float> now = p->host;
    std::thread loading([&] {
        while (!running) std::this_thread::yield();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        loaded = p->loader->load(plan.snapshot, now.data());
    });
    // As many notes as it takes: time one render first.
    const auto t0 = Clock::now();
    cached::product(p->effective(), 50, 127, 192000.0);
    const double one = std::chrono::duration<double>(Clock::now() - t0).count();
    const auto count = std::min(notes.size(), static_cast<std::size_t>(2.0 / one) + 2);
    running = true;
    const auto begin = Clock::now();
    p->loader->processBlockOffline(out.data(), out.size(), now.data(), 150.0, notes.data(), count);
    const double took = std::chrono::duration<double>(Clock::now() - begin).count();
    loading.join();
    INFO(count << " renders of about " << one << " s, block " << took << " s");
    if (took < 1.1) SKIP("this machine renders " << count << " kicks in " << took << " s");
    CHECK(loaded);
}

// ---- Row 8 ----

TEST_CASE("offline: with the flag false nothing changes, also after offline blocks", "[p4-cch-009][engine]") {
    for (const auto* id : {"init", "zaag_01"}) {
        CAPTURE(id);
        EngineHost bare; // no worker, no loader: the live kick
        const Preset preset = entry(id);
        const auto p = std::make_unique<Plugin>();
        p->load(preset);
        bare.load(preset);
        bare.values = p->host;
        const std::vector<Midi> notes{noteOn(0), noteOn(9000, 33)};
        const auto want = bare.render(40000, notes);
        const long before = audioThreadAllocations(), freed = audioThreadDeallocations();
        CHECK(firstDifference(p->play(40000, notes), want) == -1);
        CHECK(p->engine->jobsPosted() == 2);

        p->offline = true;
        p->play(20000, {noteOn(0, 50)});
        p->offline = false;
        p->engine->reset();
        CHECK(firstDifference(p->play(40000, notes), want) == -1); // two misses again: their jobs were never served
        CHECK(p->engine->jobsPosted() >= 3);
        CHECK(audioThreadAllocations() == before);
        CHECK(audioThreadDeallocations() == freed);
    }
}

// ---- Row 9 ----

TEST_CASE("offline: without a worker", "[p4-cch-009][engine]") {
    for (const bool refused : {false, true}) {
        const auto p = std::make_unique<Plugin>(48000.0, refused);
        if (refused) {
            p->engine->release();
            p->exec.refuse = true;
            REQUIRE(p->engine->prepare(48000.0, 512));
        }
        p->load(shortKick());
        p->offline = true;
        const auto want = storedKick(p->effective(), 29, 127, 48000.0, 150.0, 13000);
        trackLargeBlocks(40000);
        for (int repeat = 0; repeat < 2; ++repeat) CHECK(firstDifference(p->play(13000, {noteOn(0)}), want) == -1);
        p->engine->release();
        CHECK(liveLargeBlocks() == 0); // nobody else would free it
        trackLargeBlocks(0);
        REQUIRE(p->engine->prepare(48000.0, 512));
        p->offline = false; // live, as before
        EngineHost bare;
        bare.load(shortKick());
        bare.values = p->host;
        p->engine->reset();
        CHECK(firstDifference(p->play(13000, {noteOn(0)}), bare.render(13000, {noteOn(0)})) == -1);
        CHECK(p->engine->jobsPosted() == 0);
    }
}

namespace {

/// Beat-held kicks at a slow tempo and 192 kHz, all sounding together.
void checkLongest(bool retriggers, const std::vector<int>& pitches, bool worker = true) {
    const auto p = std::make_unique<Plugin>(192000.0, worker);
    Preset longest = shortKick(24.0f, 8.0f);
    for (const std::string layer : {"tail", "punch"}) {
        put(longest, layer + ".lengthMode", 1.0f); // in beats
        put(longest, layer + ".ampHoldBeats", 4.0f);
        put(longest, layer + ".ampDecay", 8000.0f);
    }
    put(longest, "retrig.enabled", retriggers ? 1.0f : 0.0f);
    put(longest, "retrig.count", 8.0f);
    put(longest, "retrig.offsetBeats", 1.0f);
    p->load(longest);
    p->bpm = 20.0;
    const std::size_t bytes = CachedRender::bytesFor(static_cast<std::size_t>(kickLength(p->effective(), 29, p->sr, p->bpm)), 1);
    CAPTURE(bytes);
    REQUIRE((retriggers ? 1 : 2) * bytes > InstanceRenders::kCacheBytes);
    constexpr std::int64_t kApart = 2000;
    const auto first = storedKick(p->effective(), pitches[0], 127, p->sr, p->bpm, kApart);
    p->offline = true;
    trackLargeBlocks(bytes / 2);
    std::vector<Midi> notes;
    for (std::size_t i = 0; i < pitches.size(); ++i) notes.push_back(noteOn(static_cast<std::int64_t>(i) * kApart, pitches[i]));
    const auto got = p->play(static_cast<std::int64_t>(pitches.size()) * kApart, notes, Chunking::of(256));
    CHECK(firstDifference(slice(got, 0, kApart), first) == -1);
    CHECK(p->engine->cacheMisses() == 0);
    CHECK(p->engine->cacheHits() == pitches.size());

    // Back in real time the kicks go on and end. Then only what the cache holds is left, neither the renders
    // beside it nor the renderer's scratch, and the audio thread has freed nothing itself (BRIEF 9b).
    p->offline = false;
    const long freed = audioThreadDeallocations();
    p->block(512);
    {
        const AudioThreadScope audio;
        p->engine->reset();
    }
    p->block(512);
    CHECK(audioThreadDeallocations() == freed);
    if (worker) {
        CHECK_FALSE(p->exec.render()); // its pass frees them, else release() does
        if (allocCounterActive()) CHECK(liveLargeBlocks() == (retriggers ? 0 : 1));
    }
    p->engine->release();
    CHECK(liveLargeBlocks() == 0); // nor kept for ever
    trackLargeBlocks(0);
}

} // namespace

TEST_CASE("offline: kicks the cache has no room for beside each other are still reference renders", "[p4-cch-009][engine]") {
    checkLongest(false, {29, 30, 31});
}

TEST_CASE("offline: a kick larger than the whole cache is still the reference render", "[p4-cch-009][engine][slow]") {
    checkLongest(true, {29, 30});
}

TEST_CASE("offline: without a worker release() frees the renders that have played", "[p4-cch-009][engine]") {
    checkLongest(false, {29, 30, 31}, false);
}

TEST_CASE("offline: the scratch of a long render is given back at once", "[p4-cch-009][engine]") {
    // 5.9 MB in the cache; the renderer would keep about four times that for good.
    const auto p = std::make_unique<Plugin>(192000.0);
    p->load(shortKick(24.0f, 8.0f));
    p->offline = true;
    trackLargeBlocks(InstanceRenders::kMaxEntryBytes);
    p->block(64, {noteAt(0)});
    if (allocCounterActive()) CHECK(liveLargeBlocks() == 1);
    trackLargeBlocks(0);
}

TEST_CASE("offline: out of memory the note plays live and the next one is right", "[p4-cch-009][engine]") {
    if (!allocCounterActive()) SKIP("this build cannot make an allocation fail");
    const auto p = std::make_unique<Plugin>();
    p->load(shortKick());
    p->offline = true;
    failAllocation(1000);
    const auto first = p->play(13000, {noteOn(0)});
    REQUIRE(allocationFailed());
    failAllocation(0);
    EngineHost bare;
    bare.load(shortKick());
    bare.values = p->host;
    CHECK(firstDifference(first, bare.render(13000, {noteOn(0)})) == -1);
    CHECK(p->engine->cacheMisses() == 1);
    p->engine->reset();
    CHECK(firstDifference(p->play(13000, {noteOn(0)}), storedKick(p->effective(), 29, 127, 48000.0, 150.0, 13000)) == -1);
}

// ---- Row 10 ----

TEST_CASE("offline: prepare, release and reset from another thread", "[p4-cch-009][threads][engine]") {
    InstanceRenderThread worker;
    const auto engine = std::make_unique<KickEngine>(&worker);
    const auto loader = std::make_unique<PresetLoader>(*engine);
    REQUIRE(engine->prepare(48000.0, 256));
    const auto plan = planOf(shortKick());
    REQUIRE(loader->load(plan.snapshot, plan.hostValues.data()));
    loader->hostValuesWritten();
    // The host acts on three blocks of four, at a moment of its own, and leaves the fourth alone.
    std::atomic<int> turn{-1}, acted{-1};
    constexpr int kTurns = 300;
    std::thread host([&] {
        for (int seen = -1; seen < kTurns - 1;) {
            const int now = turn;
            if (now == seen) {
                std::this_thread::yield();
                continue;
            }
            seen = now;
            if (now % 4 != 3) {
                std::this_thread::sleep_for(std::chrono::microseconds(now * 377 % 9000));
                if (now % 4 == 0) engine->reset();
                else if (now % 4 == 1) engine->prepare(44100.0, 256);
                else engine->release();
                if (now % 4 == 2) engine->prepare(48000.0, 256);
            }
            acted = now;
        }
    });
    std::vector<float> out(3000);
    bool finite = true;
    float peak = 0.0f;
    int silent = 0; // of the blocks left alone
    for (int i = 0; i < kTurns; ++i) {
        while (i % 4 == 3 && acted < i - 1) std::this_thread::yield();
        turn = i;
        const std::vector<MidiEvent> notes{noteAt(0, 29 + i % 7), noteAt(1500, 29)};
        const bool offline = i % 5 != 4;
        if (offline) loader->processBlockOffline(out.data(), out.size(), plan.hostValues.data(), 150.0, notes.data(), notes.size());
        else loader->processBlock(out.data(), out.size(), plan.hostValues.data(), 150.0, notes.data(), notes.size());
        float blockPeak = 0.0f;
        for (const float x : out) {
            finite = finite && std::isfinite(x);
            blockPeak = std::max(blockPeak, std::abs(x));
        }
        if (i % 4 == 3 && !(blockPeak > 0.1f)) ++silent;
        peak = std::max(peak, blockPeak);
    }
    host.join();
    CHECK(finite);
    CHECK(silent == 0);
    CHECK(peak <= 1.0f);

    // Whatever happened, the engine is in order again.
    REQUIRE(engine->prepare(48000.0, 256));
    std::vector<float> kick(13000);
    const std::vector<MidiEvent> note{noteAt(0)};
    loader->processBlockOffline(kick.data(), kick.size(), plan.hostValues.data(), 150.0, note.data(), 1);
    CHECK(firstDifference(kick, storedKick(effectiveOf(plan, plan.hostValues), 29, 127, 48000.0, 150.0, 13000)) == -1);
}

// ---- A bias the layout rule refuses (P4-ENG-003, D-646): the same kick on every path ----

namespace {

/// A tanh into a hard clip that only passes the kick on. A bias on the clipper is taken while the clipper stays
/// idle and refused once it would clip; macro 1 moves it over that point. Lane 1, if on, lifts the tanh's output,
/// which wakes the clipper at the lane's highest value.
Preset idleClipper(float bias, bool lane = false, bool macro = false) {
    Preset p = shortKick(24.0f, 0.3f);
    const auto group = [&](std::uint32_t g, float type, float drive, float out) {
        p.values.set(pid::shaper(g, pid::ShaperSlot::Enabled), 1.0f);
        p.values.set(pid::shaper(g, pid::ShaperSlot::Route), static_cast<float>(Route::Tail));
        p.values.set(pid::shaper(g, pid::ShaperSlot::Position), static_cast<float>(g));
        p.values.set(pid::shaper(g, pid::ShaperSlot::Type), type);
        p.values.set(pid::shaper(g, pid::ShaperSlot::Drive), drive);
        p.values.set(pid::shaper(g, pid::ShaperSlot::OutGain), out);
    };
    group(0, 1.0f, 12.0f, -12.0f);
    group(1, 0.0f, 6.0f, 0.0f);
    p.values.set(pid::shaper(1, pid::ShaperSlot::Bias), bias);
    if (lane) {
        p.values.set(pid::lane(0, pid::LaneSlot::Enabled), 1.0f);
        p.values.set(pid::lane(0, pid::LaneSlot::Target), static_cast<float>(pid::shaper(0, pid::ShaperSlot::OutGain)));
        p.values.set(pid::lane(0, pid::LaneSlot::Depth), 0.12f);
        p.values.set(pid::lane(0, pid::LaneSlot::SyncMode), 0.0f);
        p.values.set(pid::lane(0, pid::LaneSlot::LengthMs), 200.0f);
        p.values.set(pid::lane(0, pid::LaneSlot::PointCount), 3.0f);
        for (std::uint32_t k = 0; k < 3; ++k) {
            p.values.set(pid::lanePoint(0, k, 0), 0.5f * static_cast<float>(k));
            p.values.set(pid::lanePoint(0, k, 1), 0.5f * static_cast<float>(k));
            p.values.set(pid::lanePoint(0, k, 2), 0.0f);
        }
    }
    if (macro) {
        Macro m{"bias"};
        m.addTarget(MacroTarget{pid::shaper(1, pid::ShaperSlot::Bias), 0.0f, 1.0f, 0.0f});
        p.macros.add(m);
    }
    return p;
}

bool biasRefused(const ParamValues& v) {
    return (describeGraph(v.quantised(), CurveSet{}).issues & kIssueBiasRejected) != 0u;
}

float largestStep(const std::vector<float>& x, std::size_t from, std::size_t to) {
    float s = 0.0f;
    for (std::size_t i = std::max<std::size_t>(from, 1); i < std::min(to, x.size()); ++i) s = std::max(s, std::abs(x[i] - x[i - 1]));
    return s;
}

} // namespace

TEST_CASE("a refused bias: live, stored and bounced kicks are those without bias", "[p4-eng-003][engine]") {
    for (const bool lane : {false, true}) {
        const float bias = lane ? 0.3f : 1.0f;
        CAPTURE(lane);
        const Preset with = idleClipper(bias, lane), without = idleClipper(0.0f, lane);
        REQUIRE(biasRefused(effectiveOf(planOf(with), planOf(with).hostValues)));
        REQUIRE(describeGraph(effectiveOf(planOf(without), planOf(without).hostValues).quantised(), CurveSet{}).issues == kIssueNone);
        // The lane alone makes the difference: the same bias is taken without it.
        if (lane) REQUIRE_FALSE(biasRefused(effectiveOf(planOf(idleClipper(bias)), planOf(idleClipper(bias)).hostValues)));
        const auto a = std::make_unique<Plugin>(), b = std::make_unique<Plugin>();
        a->load(with);
        b->load(without);
        const auto total = static_cast<std::int64_t>(lengthOf(*a));
        for (const bool offline : {false, true}) {
            CAPTURE(offline);
            a->engine->reset();
            b->engine->reset();
            a->offline = b->offline = offline;
            const auto x = a->play(total, {noteOn(0)});
            CHECK(firstDifference(x, b->play(total, {noteOn(0)})) == -1);
            if (offline) CHECK(firstDifference(x, storedKick(b->effective(), 29, 127, b->sr, b->bpm, x.size())) == -1);
        }
        const auto setUp = [](const Preset& p) { return [&p](Plugin& g) { g.load(p); }; };
        CHECK(firstDifference(allStored(setUp(with), total, {noteOn(0)}), allStored(setUp(without), total, {noteOn(0)})) == -1);
    }
}

TEST_CASE("a macro moves the bias over the refusal while kicks play", "[p4-eng-003][engine]") {
    const Preset patch = idleClipper(0.0f, false, true);
    // Position of the macro: 0 no bias, 0.4 taken, 0.9 refused.
    const auto at = [&](float m) {
        const auto p = std::make_unique<Plugin>();
        p->load(patch);
        p->set("macro1", m);
        return biasRefused(p->effective());
    };
    REQUIRE_FALSE(at(0.4f));
    REQUIRE(at(0.9f));
    constexpr std::int64_t kSecond = 6000, kThird = 40000, kTotal = 60000; // the second kick cuts the first, the third starts from rest
    const std::vector<Midi> notes{noteOn(0), noteOn(kSecond), noteOn(kThird)};
    const auto run = [&](float first, float then, std::int64_t moved, bool stored, const Chunking& cut) {
        const auto setUp = [&](Plugin& p) {
            p.load(patch);
            p.set("macro1", first);
        };
        const Changes move{{moved, [then](Plugin& p) { p.set("macro1", then); }}};
        if (stored) return allStored(setUp, kTotal, notes, move);
        const auto p = std::make_unique<Plugin>(48000.0, false);
        setUp(*p);
        return p->play(kTotal, notes, cut, move);
    };
    for (const bool stored : {false, true})
        for (const auto& [from, to] : {std::pair{0.4f, 0.9f}, std::pair{0.9f, 0.4f}}) {
            INFO((stored ? "stored" : "live") << ", macro " << from << " to " << to);
            const Chunking cut = Chunking::of(64);
            const auto still = run(from, from, 3008, stored, cut), other = run(to, to, 3008, stored, cut);
            const auto moved = run(from, to, 3008, stored, cut);
            // The kick that sounds keeps its values up to the next note, and the third one is the kick of the new setting.
            const auto differs = firstDifference(moved, still);
            CHECK(differs >= kSecond);
            bool same = true;
            for (auto i = static_cast<std::size_t>(kThird); i < moved.size(); ++i) same = same && moved[i] == other[i];
            CHECK(same);
            // A sweep of the macro in small steps under the kick is the same as one jump.
            const auto p = std::make_unique<Plugin>(48000.0, false);
            p->load(patch);
            p->set("macro1", from);
            Changes sweep;
            for (int i = 1; i <= 40; ++i)
                sweep.emplace_back(1024 + 64 * i, [from, to, i](Plugin& g) { g.set("macro1", from + (to - from) * static_cast<float>(i) / 40.0f); });
            if (!stored) CHECK(firstDifference(p->play(kTotal, notes, cut, sweep), moved) == -1);
            // No click where the settings change hands: no larger step than the same cut without a move.
            const auto from0 = static_cast<std::size_t>(kSecond) - 64, to0 = static_cast<std::size_t>(kSecond) + 1024;
            const float limit = std::max(largestStep(still, from0, to0), largestStep(other, from0, to0));
            INFO("step " << largestStep(moved, from0, to0) << ", without a move " << limit);
            CHECK(largestStep(moved, from0, to0) <= 1.02f * limit);
            if (stored) continue;
            for (const auto& c : {Chunking::of(1), Chunking::of(509)}) CHECK(firstDifference(run(from, to, 3008, false, c), moved) == -1);
        }
}
