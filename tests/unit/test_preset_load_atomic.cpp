// P5-PRE-001 rows 8 and 9: atomic preset loads through engine/PresetLoader
// (docs/contracts/P5-PRE-001.md with its amendments, D-481, D-520, D-521). A
// preset reaches the engine in two halves, the snapshot and one host value per
// parameter; a note in between must play the complete old state or the complete
// new one, and a sounding kick must not change.
//
// The deterministic cases load between blocks and read
// KickEngine::effectiveValues() after the block with the note. The [threads]
// case loads from a second thread while blocks run and judges every note by its
// samples, because effectiveValues() is only as of the end of a block.

#include "CacheHost.h"
#include "EngineHost.h"
#include "PresetCorpus.h"

#include "engine/BundledPresets.h"
#include "engine/InstanceRenderThread.h"
#include "engine/Macros.h"
#include "engine/ParamIds.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"
#include "engine/Session.h"
#include "engine/SessionController.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <numeric>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace km::engine;
using namespace km::test;

#if defined(__SANITIZE_THREAD__)
#define KM_TEST_TSAN 1
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define KM_TEST_TSAN 1
#endif
#endif

namespace {

#if defined(KM_TEST_TSAN)
constexpr int kThreadedLoads = 600;
constexpr int kHalfLoadBlocks = 10000;
#else
constexpr int kThreadedLoads = 10000; // contract row 8
constexpr int kHalfLoadBlocks = 40000;
#endif

std::size_t hostCount() { return hostParams().size(); }

/// A plan made the way Session::planFor has to make one: host values on the
/// display step, and the same numbers in the snapshot. The normaliser is on in
/// all of them: the engine plays as if it were off (D-537), and the loader must
/// still recognise the state.
LoadPlan makePlan(const Preset& p) {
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
    plan.snapshot.values.set(pid::fx(pid::Fx::Output, pid::kFxEnabled), 1.0f);
    return plan;
}

/// What a note plays when the engine holds `plan`'s snapshot and the host holds
/// `host`.
ParamValues effectiveOf(const LoadPlan& plan, const std::vector<float>& host) {
    ParamValues base = plan.snapshot.values, out;
    const auto list = hostParams();
    for (std::size_t i = 0; i < list.size(); ++i)
        base.setAt(list[i].index, host[i]);
    applyMacros(plan.snapshot.macros, base, out);
    out.set(pid::fx(pid::Fx::Output, pid::kFxEnabled), 0.0f);
    return out;
}

/// Empty when equal; else the first keys that differ, so a failure names them.
std::string differing(const ParamValues& got, const ParamValues& want) {
    const auto& reg = ParamRegistry::instance();
    std::string out;
    int n = 0;
    for (std::size_t i = 0; i < reg.size(); ++i) {
        if (got.at(i) == want.at(i))
            continue;
        if (++n <= 5)
            out += reg[i].key + "=" + std::to_string(got.at(i)) + " (want " + std::to_string(want.at(i)) + ") ";
    }
    if (n > 5)
        out += "and " + std::to_string(n - 5) + " more";
    return out;
}

Macro mapping(const char* name, std::string_view key, float from, float to) {
    const auto& reg = ParamRegistry::instance();
    Macro m{name};
    m.addTarget(MacroTarget{reg[*reg.indexOf(key)].id, from, to, 0.0f});
    return m;
}

/// Every parameter but the switches at a place of its own per marker, and a
/// macro mapping of its own, so a state that takes anything from another preset
/// matches no marker. The switches stay, so that a render costs what the
/// default kick costs.
LoadPlan marker(int m) {
    static constexpr float kAt[] = {0.2f, 0.8f, 0.55f};
    const auto& reg = ParamRegistry::instance();
    Preset p;
    for (std::size_t i = 0; i < reg.size(); ++i)
        if (reg[i].type != ParamType::Bool)
            p.values.setAt(i, quantise(reg[i], fromNormalised(reg[i], kAt[m])));
    if (m == 0) {
        p.macros.add(mapping("one", "tail.level", -30.0f, -10.0f));
        p.macros.add(mapping("two", "eq02.freq", 100.0f, 200.0f));
    } else if (m == 1) {
        p.macros.add(mapping("one", "punch.level", -30.0f, -10.0f));
        p.macros.add(mapping("two", "tail.level", -8.0f, -2.0f));
    } else {
        p.macros.add(mapping("one", "eq03.gain", 1.0f, 12.0f));
    }
    return makePlan(p);
}

/// The glue around a PresetLoader: EngineHost supplies the engine, the host
/// array and the tempo, and every block goes through the loader.
class Rig {
public:
    explicit Rig(bool prepare = true) {
        if (prepare)
            REQUIRE(host.prepare(48000.0, 512));
        loader = std::make_unique<PresetLoader>(*host.engine);
    }

    std::vector<float> block(std::size_t n, const std::vector<MidiEvent>& events = {}) {
        buffer_.assign(n + EngineHost::kGuard, EngineHost::kGuardValue);
        std::fill_n(buffer_.begin(), n, std::numeric_limits<float>::quiet_NaN());
        {
            const AudioThreadScope audio;
            loader->processBlock(buffer_.data(), n, host.values.data(), host.bpm, events.data(), events.size());
        }
        for (std::size_t i = 0; i < n; ++i)
            if (!std::isfinite(buffer_[i]))
                throw std::runtime_error("sample not written or not finite");
        for (std::size_t i = n; i < buffer_.size(); ++i)
            if (buffer_[i] != EngineHost::kGuardValue)
                throw std::runtime_error("wrote past the block");
        return {buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(n)};
    }

    /// `total` samples in blocks of 128, with note-ons at absolute samples.
    std::vector<float> render(std::int64_t total, const std::vector<Midi>& notes = {}) {
        std::vector<float> out;
        std::vector<MidiEvent> inBlock;
        for (std::int64_t pos = 0; pos < total;) {
            const auto n = std::min<std::int64_t>(128, total - pos);
            inBlock.clear();
            for (const auto& m : notes)
                if (m.at >= pos && m.at < pos + n)
                    inBlock.push_back(midiAt(static_cast<int>(m.at - pos), m.status, m.data1, m.data2));
            const auto part = block(static_cast<std::size_t>(n), inBlock);
            out.insert(out.end(), part.begin(), part.end());
            pos += n;
        }
        return out;
    }

    /// As the glue does before it reads the host values; block() follows.
    void beginBlock() {
        const AudioThreadScope audio;
        loader->beginBlock();
    }

    /// One block with one note; the values that note played (nothing changes
    /// after it in the block).
    ParamValues note(std::size_t n = 64, std::size_t offset = 0) {
        block(n, {noteAt(static_cast<int>(offset))});
        return host.engine->effectiveValues();
    }

    void load(const LoadPlan& p) { REQUIRE(loader->load(p.snapshot, host.values.data())); }
    void write(const LoadPlan& p, std::size_t from = 0, std::size_t to = static_cast<std::size_t>(-1)) {
        for (std::size_t i = from; i < std::min(to, p.hostValues.size()); ++i)
            host.values[i] = p.hostValues[i];
    }
    void written() { loader->hostValuesWritten(); }
    void apply(const LoadPlan& p) {
        load(p);
        write(p);
        written();
    }

    EngineHost host{EngineHost::Unprepared{}};
    std::unique_ptr<PresetLoader> loader;

private:
    std::vector<float> buffer_;
};

/// Checked at the end of a case: no audio-thread allocation since construction,
/// no note given up.
struct Clean {
    long before = audioThreadAllocations();
    void check(const Rig& rig) const {
        CHECK(rig.loader->unresolvedNotes() == 0u);
        if (allocCounterActive())
            CHECK(audioThreadAllocations() - before == 0);
    }
};

} // namespace

TEST_CASE("the loader alone changes nothing", "[p5-pre-001][engine]") {
    const Clean clean;
    EngineHost direct;
    Rig rig;
    std::vector<float> a, b;
    const std::vector<std::vector<MidiEvent>> events{
        {noteAt(3, 29), noteAt(3, 36), noteAt(40, 31)}, {}, {noteAt(0, 33)}, {noteAt(511, 29, 60), noteAt(0, 40)}};
    const std::array<std::size_t, 6> sizes{64, 0, 1, 512, 2048, 37};
    for (std::size_t i = 0; i < 60; ++i) {
        const std::size_t n = sizes[i % sizes.size()];
        if (i == 20) {
            direct.set("punch.level", -12.0f);
            rig.host.set("punch.level", -12.0f);
        }
        const auto& e = events[i % events.size()];
        const auto x = direct.block(n, e);
        const auto y = rig.block(n, e);
        a.insert(a.end(), x.begin(), x.end());
        b.insert(b.end(), y.begin(), y.end());
    }
    REQUIRE(largest(a) > 0.1f);
    CHECK(firstMismatch(a, b) == -1);
    CHECK(differing(rig.host.engine->effectiveValues(), direct.engine->effectiveValues()) == "");
    clean.check(rig);
}

TEST_CASE("a note never mixes two presets", "[p5-pre-001][engine]") {
    const Clean clean;
    const std::array<LoadPlan, 2> plans{marker(0), marker(1)};
    const std::array<ParamValues, 2> want{effectiveOf(plans[0], plans[0].hostValues),
                                          effectiveOf(plans[1], plans[1].hostValues)};
    REQUIRE(differing(want[0], want[1]) != "");

    std::mt19937 rng(481);
    Rig rig;
    rig.apply(plans[0]);
    REQUIRE(differing(rig.note(), want[0]) == "");

    for (std::size_t trial = 0; trial < 30; ++trial) {
        const std::size_t next = (trial + 1) % 2;
        std::vector<std::size_t> slots(hostCount());
        std::iota(slots.begin(), slots.end(), std::size_t{0});
        std::shuffle(slots.begin(), slots.end(), rng);

        const auto noteNow = [&] {
            const std::size_t n = 1 + rng() % 200;
            return rig.note(n, rng() % n);
        };
        REQUIRE(differing(noteNow(), want[1 - next]) == ""); // still the old preset
        rig.load(plans[next]);
        for (std::size_t batch = 0; batch < 3; ++batch) {
            const std::size_t blocks = 1 + rng() % 16;
            for (std::size_t k = 0; k < blocks; ++k) {
                INFO("trial " << trial << ", " << batch << " batches written, block " << k);
                REQUIRE(differing(noteNow(), want[next]) == "");
            }
            for (std::size_t i = batch * slots.size() / 3; i < (batch + 1) * slots.size() / 3; ++i)
                rig.host.values[slots[i]] = plans[next].hostValues[slots[i]];
        }
        INFO("trial " << trial);
        REQUIRE(differing(noteNow(), want[next]) == ""); // all written, not yet reported
        rig.written();
        REQUIRE(differing(noteNow(), want[next]) == "");
        REQUIRE(differing(noteNow(), want[next]) == "");
    }
    clean.check(rig);
}

TEST_CASE("a second load does not take the first one's host writes for automation", "[p5-pre-001][engine]") {
    const Clean clean;
    const auto a = marker(0), b = marker(1), c = marker(2);
    const auto wantC = effectiveOf(c, c.hostValues);
    const auto wantB = effectiveOf(b, b.hostValues);

    // What became of the first load's writes, and whether a block saw it.
    for (const std::size_t writtenPart : {std::size_t{0}, std::size_t{1}, std::size_t{2}}) {
        for (const bool reported : {false, true}) {
            for (const bool blockBetween : {false, true}) {
                if (reported && writtenPart != 2)
                    continue;
                INFO("first load wrote " << writtenPart << "/2, reported " << reported << ", block " << blockBetween);
                Rig rig;
                rig.apply(a);
                rig.note();
                rig.load(b);
                rig.write(b, 0, writtenPart * hostCount() / 2);
                if (reported)
                    rig.written();
                if (blockBetween)
                    CHECK(differing(rig.note(), wantB) == "");
                rig.load(c);
                CHECK(differing(rig.note(), wantC) == "");
                rig.write(c, 0, hostCount() / 3);
                CHECK(differing(rig.note(), wantC) == "");
                rig.write(c);
                rig.written();
                CHECK(differing(rig.note(), wantC) == "");
                CHECK(differing(rig.note(), wantC) == "");
                clean.check(rig);
            }
        }
    }

    // Back and forth without a block: the second load is the state the host still
    // holds.
    Rig rig;
    rig.apply(a);
    rig.note();
    rig.load(b);
    rig.load(a);
    CHECK(differing(rig.note(), effectiveOf(a, a.hostValues)) == "");
    clean.check(rig);
}

TEST_CASE("a load before the first block, before prepare and while blocks stop", "[p5-pre-001][engine]") {
    const Clean clean;
    const auto b = marker(1), c = marker(2);
    const auto wantB = effectiveOf(b, b.hostValues);
    const auto wantC = effectiveOf(c, c.hostValues);

    SECTION("before the first block, nothing written yet") {
        Rig rig;
        rig.load(b);
        CHECK(differing(rig.note(), wantB) == "");
        rig.write(b, 0, hostCount() / 2);
        CHECK(differing(rig.note(), wantB) == "");
        clean.check(rig);
    }
    SECTION("before prepare") {
        Rig rig(false);
        rig.load(b);
        CHECK(isSilent(rig.block(256, {noteAt(0)})));
        rig.write(b, 0, hostCount() / 2);
        CHECK(isSilent(rig.block(256)));
        CHECK_FALSE(rig.host.prepare(22050.0, 512));
        CHECK(isSilent(rig.block(256)));
        REQUIRE(rig.host.prepare(48000.0, 512));
        CHECK(differing(rig.note(), wantB) == "");
        rig.write(b);
        rig.written();
        CHECK(differing(rig.note(), wantB) == "");
        clean.check(rig);
    }
    SECTION("two loads while blocks stop, then a kick that sounded through both") {
        const auto a = marker(0);
        Rig still, rig;
        for (Rig* r : {&still, &rig}) {
            r->apply(a);
            r->block(1000, {noteAt(10)});
        }
        const auto unmoved = still.block(3000);
        rig.load(b);
        rig.write(b);
        rig.written();
        rig.load(c);
        rig.write(c, 0, hostCount() / 2);
        const auto moved = rig.block(3000);
        REQUIRE(largest(unmoved) > 0.0f);
        CHECK(firstMismatch(moved, unmoved) == -1);
        CHECK(differing(rig.note(), wantC) == "");
        clean.check(rig);
    }
}

TEST_CASE("values restored while no block runs are heard in the first block", "[p5-pre-001][engine]") {
    // Undo in a stopped host: preset 1 is loaded and written, then the host puts every value back to
    // what it was before. The host has the last word, so the first note plays preset 1's snapshot with
    // the restored values, and so does every later one.
    const Clean clean;
    const auto a = marker(0), b = marker(1);
    for (const std::size_t samples : {std::size_t{0}, std::size_t{64}}) {
        CAPTURE(samples);
        Rig rig;
        rig.apply(a);
        rig.block(64);
        rig.apply(b);
        rig.write(a);
        rig.beginBlock();
        CHECK(differing(rig.note(samples), effectiveOf(b, a.hostValues)) == "");
        rig.beginBlock();
        CHECK(differing(rig.note(), effectiveOf(b, a.hostValues)) == "");
        clean.check(rig);
    }
}

TEST_CASE("starting a note again on its sample leaves no trace, all players busy", "[p5-pre-001][engine]") {
    // What the loader does in a block next to a load, on the engine alone: the note started in
    // zero-length blocks with other values first equals the note started once. Three kicks before it,
    // closer together than their fades, keep every player busy.
    const auto a = marker(0), b = marker(1);
    const auto play = [&](int starts, std::size_t gap) {
        const auto engine = std::make_unique<KickEngine>();
        REQUIRE(engine->prepare(48000.0, 512));
        engine->publish(a.snapshot);
        std::vector<float> out(9600);
        std::size_t pos = 0;
        const auto on = noteAt(0);
        for (int k = 0; k < 3; ++k, pos += gap)
            engine->processBlock(out.data() + pos, gap, a.hostValues.data(), 150.0, &on, 1);
        engine->publish(b.snapshot);
        for (int s = 1; s <= starts; ++s) {
            const auto& values = (starts - s) % 2 == 0 ? b.hostValues : a.hostValues;
            engine->processBlock(out.data() + pos, 0, values.data(), 150.0, &on, 1);
        }
        engine->processBlock(out.data() + pos, out.size() - pos, b.hostValues.data(), 150.0, nullptr, 0);
        return out;
    };
    for (const std::size_t gap : {std::size_t{20}, std::size_t{45}, std::size_t{70}}) {
        const auto once = play(1, gap);
        CHECK(std::any_of(once.begin(), once.end(), [](float x) { return x != 0.0f; }));
        for (int starts = 2; starts <= 5; ++starts) {
            CAPTURE(gap, starts);
            CHECK(play(starts, gap) == once);
        }
    }
}

TEST_CASE("without hostValuesWritten the preset holds until the host moves a value", "[p5-pre-001][engine]") {
    const Clean clean;
    const auto a = marker(0), b = marker(1), c = marker(2);
    const std::size_t knob = hostSlot("punch.pitchTime");
    Rig rig;
    rig.apply(a);
    rig.note();
    const float old = rig.host.values[knob];
    REQUIRE(old != b.hostValues[knob]);

    rig.load(b); // the host takes none of it
    auto want = b.hostValues;
    for (int i = 0; i < 40; ++i)
        REQUIRE(differing(rig.note(), effectiveOf(b, want)) == "");

    rig.host.set("punch.pitchTime", 333.0f);
    want[knob] = 333.0f;
    CHECK(differing(rig.note(), effectiveOf(b, want)) == "");
    // Once the host has moved a value it keeps ruling, also back at the value
    // from before the load.
    rig.host.values[knob] = old;
    want[knob] = old;
    CHECK(differing(rig.note(), effectiveOf(b, want)) == "");
    CHECK(differing(rig.note(), effectiveOf(b, want)) == "");

    rig.load(c);
    CHECK(differing(rig.note(), effectiveOf(c, c.hostValues)) == "");
    clean.check(rig);
}

TEST_CASE("automation during and after a load rules the value it moves, and "
          "only that one",
          "[p5-pre-001][engine]") {
    const Clean clean;
    const auto a = marker(0), b = marker(1);
    const std::size_t late = hostSlot("punch.pitchTime"); // moved while the glue has not written it
    const std::size_t back = hostSlot("punch.pitchStart");
    Rig rig;
    rig.apply(a);
    rig.note();
    const float oldBack = rig.host.values[back];
    const float oldLate = rig.host.values[late];
    REQUIRE(oldBack != b.hostValues[back]);
    REQUIRE(oldLate != b.hostValues[late]);

    rig.load(b);
    rig.write(b, 0, std::min(late, back)); // neither of the two
    auto want = b.hostValues;
    rig.host.values[late] = 444.0f;
    want[late] = 444.0f;
    CHECK(differing(rig.note(), effectiveOf(b, want)) == "");
    // Back to its old value while the load is still open: the host has moved it,
    // so it rules.
    rig.host.values[late] = oldLate;
    want[late] = oldLate;
    CHECK(differing(rig.note(), effectiveOf(b, want)) == "");

    rig.write(b); // the glue writes over the automation
    CHECK(differing(rig.note(), effectiveOf(b, b.hostValues)) == "");
    rig.written();
    CHECK(differing(rig.note(), effectiveOf(b, b.hostValues)) == "");

    want = b.hostValues;
    rig.host.values[back] = oldBack;
    want[back] = oldBack;
    CHECK(differing(rig.note(), effectiveOf(b, want)) == "");
    clean.check(rig);
}

TEST_CASE("a knob moved right after a load is heard", "[p5-pre-001][engine]") {
    const Clean clean;
    const auto a = marker(0), b = marker(1);
    const std::size_t knob = hostSlot("punch.pitchTime");
    Rig rig;
    rig.apply(a);
    rig.note();
    const float old = rig.host.values[knob];

    rig.load(b);
    rig.host.values[knob] = 555.0f; // before the glue has written anything
    auto want = b.hostValues;
    want[knob] = 555.0f;
    CHECK(differing(rig.note(), effectiveOf(b, want)) == "");

    rig.write(b);
    rig.written();
    rig.host.values[knob] = 666.0f; // no block since the writes
    want[knob] = 666.0f;
    CHECK(differing(rig.note(), effectiveOf(b, want)) == "");

    // Back to the value from before a load, straight after the writes. A block
    // has to pass before the loader can know the writes are in; from the second
    // block on the knob must rule.
    rig.apply(a);
    rig.note();
    rig.apply(b);
    rig.host.values[knob] = old;
    want = b.hostValues;
    want[knob] = old;
    rig.note();
    CHECK(differing(rig.note(), effectiveOf(b, want)) == "");
    clean.check(rig);
}

TEST_CASE("a macro moved while a preset loads uses the new mapping only", "[p5-pre-001][engine]") {
    const Clean clean;
    const auto a = marker(0), b = marker(1);
    const std::size_t one = hostSlot("macro1"), two = hostSlot("macro2");
    Rig rig;
    rig.apply(a);
    rig.note();
    rig.load(b);
    auto want = b.hostValues;
    CHECK(differing(rig.note(), effectiveOf(b, want)) == "");
    const std::size_t half = std::min(one, two); // the knobs are written last
    rig.write(b, 0, half / 2);
    for (int i = 1; i <= 20; ++i) {
        const float m = static_cast<float>(i) * 0.04f;
        rig.host.set("macro1", m);
        rig.host.set("macro2", 1.0f - m);
        want[one] = m;
        want[two] = 1.0f - m;
        if (i == 10)
            rig.write(b, half / 2, half);
        INFO("knob " << m);
        REQUIRE(differing(rig.note(), effectiveOf(b, want)) == "");
    }
    rig.write(b);
    rig.written();
    CHECK(differing(rig.note(), effectiveOf(b, b.hostValues)) == "");
    clean.check(rig);
}

TEST_CASE("load equals a fresh engine", "[p5-pre-001][engine]") {
    const Clean clean;
    const PresetCatalog catalogue(bundledPresets());
    const Session session(catalogue);
    REQUIRE(catalogue.entries().size() >= 7); // init and six presets

    // A kick of the engine the contract names: snapshot and host values from the
    // file itself.
    const auto fresh = [](const std::string& id, int note, std::int64_t total) {
        EngineHost host;
        if (id != kInitPresetId) {
            Preset p;
            REQUIRE(loadPresetFile(pluginPresetDir() / (id + ".json"), p).ok);
            host.load(p);
        }
        return host.render(total, {noteOn(0, note)}, Chunking::of(128));
    };
    const auto lengthOf = [](const LoadPlan& plan, int note) {
        return kickLength(effectiveOf(plan, plan.hostValues), note) + 75 + 64;
    };

    std::string previous{kInitPresetId};
    const auto entries = catalogue.entries();
    for (std::size_t e = 1; e <= entries.size(); ++e) {
        const std::string id = entries[e % entries.size()].id; // the last round loads init after a preset
        const auto plan = session.planFor(id);
        const auto before = session.planFor(previous);
        REQUIRE(plan.has_value());
        REQUIRE(before.has_value());
        for (const int note : {29, 43}) {
            INFO(previous << " then " << id << ", note " << note);
            Rig still, rig;
            still.apply(*before);
            rig.apply(*before);
            const std::int64_t first = std::min<std::int64_t>(lengthOf(*before, note), 3000);
            const std::int64_t oldLength = lengthOf(*before, note);
            auto unmoved = still.render(first, {noteOn(0, note)});
            auto moved = rig.render(first, {noteOn(0, note)});
            rig.apply(*plan); // the kick is sounding
            const auto restUnmoved = still.render(oldLength - first + 2048);
            const auto rest = rig.render(oldLength - first + 2048);
            unmoved.insert(unmoved.end(), restUnmoved.begin(), restUnmoved.end());
            moved.insert(moved.end(), rest.begin(), rest.end());
            REQUIRE(largest(unmoved) > 0.01f);
            CHECK(firstMismatch(moved, unmoved) == -1);
            REQUIRE(rig.host.engine->isIdle());

            const std::int64_t total = lengthOf(*plan, note);
            const auto want = fresh(id, note, total);
            REQUIRE(largest(want) > 0.01f);
            CHECK(firstMismatch(rig.render(total, {noteOn(0, note)}), want) == -1);
            rig.render(2048);
            rig.apply(*plan); // the same preset again
            CHECK(firstMismatch(rig.render(total, {noteOn(0, note)}), want) == -1);
            clean.check(rig);
        }
        previous = id;
    }
}

// ---- Loads from another thread ----

TEST_CASE("load waits for the running block to end", "[p5-pre-001][threads][engine]") {
    using Clock = std::chrono::steady_clock;
    const auto* heavy = findEntry("heavy_drive_chain");
    REQUIRE(heavy != nullptr);
    Preset busy = heavy->preset;
    busy.values.setAt(*ParamRegistry::instance().indexOf("voice.length"), 1.0f);
    const auto a = makePlan(busy), b = marker(1);

    EngineHost host(192000.0, 512);
    auto loader = std::make_unique<PresetLoader>(*host.engine);
    REQUIRE(loader->load(a.snapshot, host.values.data()));
    std::copy(a.hostValues.begin(), a.hostValues.end(), host.values.begin());
    loader->hostValuesWritten();
    const std::vector<float> now = host.values;

    // One block that takes a while: one second at 192 kHz with a note every tenth of it.
    std::vector<float> out(192000u);
    std::vector<MidiEvent> notes;
    for (int i = 0; i < 10; ++i)
        notes.push_back(noteAt(i * 19200));
    std::atomic<bool> started{false};
    bool loaded = false;
    Clock::time_point returned;
    std::thread loading([&] {
        while (!started.load())
            std::this_thread::yield();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        loaded = loader->load(b.snapshot, now.data());
        returned = Clock::now();
    });
    const auto begin = Clock::now();
    started.store(true);
    loader->processBlock(out.data(), out.size(), now.data(), 150.0, notes.data(), notes.size());
    const auto end = Clock::now();
    loading.join();

    const auto ms = [](Clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); };
    INFO("block " << ms(end - begin) << " ms, load returned after " << ms(returned - begin) << " ms");
    REQUIRE(ms(end - begin) > 30.0); // self-check: the load was called while the block ran
    // A block over a second makes load() give up, as its contract says (slow builds get there). Then
    // nothing has changed.
    if (ms(end - begin) < 900.0) {
        CHECK(loaded);
        CHECK(ms(returned - begin) > 0.5 * ms(end - begin)); // it came back with the block's end
    } else if (ms(end - begin) > 1200.0) {
        CHECK_FALSE(loaded);
    }
    std::vector<float> next(64);
    loader->processBlock(next.data(), next.size(), host.values.data(), 150.0, notes.data(), 1);
    const auto& held = loaded ? b : a;
    CHECK(differing(host.engine->effectiveValues(), effectiveOf(held, held.hostValues)) == "");
}

namespace {

constexpr int kCell = 256;            // one heard note per cell, long past the 3 ms retrigger fade
constexpr int kFrom = 150, kTo = 230; // the samples of a kick that are its own:
                                      // fade over, next note not yet
constexpr std::array<int, 3> kPitches{29, 33, 36};
using Window = std::array<float, kTo - kFrom>;

/// Two presets that differ in every part a load carries: a snapshot value, host
/// values and a macro mapping. Quiet, so the limiter is a pure delay and a
/// window of the output is a window of the kick.
LoadPlan audible(bool b) {
    const auto& reg = ParamRegistry::instance();
    Preset p;
    const auto set = [&](std::string_view key, float v) { p.values.setAt(*reg.indexOf(key), v); };
    set("voice.length", 0.25f);
    set("punch.startPhase",
        b ? 0.3f : 0.05f);                // not automatable: travels in the snapshot
    set("noise.seed", b ? 22.0f : 11.0f); // silent, marks the snapshot
    set("punch.pitchStart", b ? 48.0f : 12.0f);
    set("punch.level", b ? -12.0f : -6.0f);
    set("master.gain", -18.0f);
    p.macros.add(mapping("body", "tail.level", b ? -18.0f : -3.0f, b ? -18.0f : -3.0f));
    return makePlan(p);
}

Window windowAt(const std::vector<float>& out, std::int64_t noteAtSample, int latency) {
    Window w{};
    for (int i = 0; i < kTo - kFrom; ++i)
        w[static_cast<std::size_t>(i)] = out[static_cast<std::size_t>(noteAtSample + latency + kFrom + i)];
    return w;
}

/// The automated parameter that is heard: a note must play the value of the block that brought it.
constexpr const char* kHeard = "punch.fine";
constexpr std::array<float, 4> kHeardValues{-60.0f, -25.0f, 30.0f, 70.0f}; // never a preset's own

struct Automated {
    const char* key;
    float base, step; // values base + k * step, never the parameter's default
};
/// Automated parameters of blocks that are off in both presets, so only the values show them.
constexpr std::array<Automated, 3> kSilent{
    {{"tok.level", -40.0f, 0.04f}, {"flanger.delayMs", 5.0f, 0.03f}, {"phaser.freq", 2000.0f, 4.0f}}};

} // namespace

TEST_CASE("a load waits for a block whose host values are being read", "[p5-pre-001][threads][engine]") {
    // The glue reads its host array between beginBlock() and processBlock(). A load that starts in
    // between waits, so values read before it never meet its snapshot.
    const auto a = marker(0), b = marker(1);
    Rig rig;
    rig.apply(a);
    rig.block(64);
    for (int round = 0; round < 20; ++round) {
        const auto& from = round % 2 == 0 ? a : b;
        const auto& to = round % 2 == 0 ? b : a;
        const std::vector<float> atLoad = rig.host.values;
        rig.beginBlock();
        std::atomic<bool> done{false};
        bool ok = false;
        std::thread loading([&] {
            ok = rig.loader->load(to.snapshot, atLoad.data());
            done = true;
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        CHECK_FALSE(done.load());
        CHECK(differing(rig.note(), effectiveOf(from, from.hostValues)) == "");
        loading.join();
        REQUIRE(ok);
        rig.write(to);
        rig.written();
        rig.beginBlock();
        CHECK(differing(rig.note(), effectiveOf(to, to.hostValues)) == "");
    }
    CHECK(rig.loader->unresolvedNotes() == 0u);
}

TEST_CASE("a reset() on a third thread loses a note at most: none mixes two presets",
          "[p5-pre-001][p4-cch-003][p5-plg-004][threads][engine]") {
    const bool restores = GENERATE(false, true); // saved states through the SessionController, or bare loads
    INFO("restores " << restores);
    const std::array<LoadPlan, 2> plans{audible(false), audible(true)};
    const int latency = EngineHost{}.engine->latencySamples();
    // The live and the stored kick of each preset, and proof that half a load is heard as something else.
    std::array<Window, 4> whole{};
    for (std::size_t preset = 0; preset < 2; ++preset) {
        const auto host = [&](std::size_t hostSide, km::engine::RenderExecutor* executor) {
            auto h = std::make_unique<EngineHost>(48000.0, 512, executor);
            h->engine->publish(plans[preset].snapshot);
            std::copy(plans[hostSide].hostValues.begin(), plans[hostSide].hostValues.end(), h->values.begin());
            return h;
        };
        const std::vector<Midi> notes{noteOn(0)};
        cached::ManualExecutor exec;
        const auto h = host(preset, &exec);
        whole[preset] = windowAt(h->render(kCell + latency, notes), 0, latency);
        REQUIRE(exec.serve());
        h->engine->reset();
        h->block(64);
        whole[preset + 2] = windowAt(h->render(kCell + latency, notes), 0, latency);
        REQUIRE(h->engine->cacheHits() == 1u);
        const auto half = windowAt(host(1 - preset, nullptr)->render(kCell + latency, notes), 0, latency);
        REQUIRE(half != whole[preset]);
        REQUIRE(half != whole[preset + 2]);
    }
    REQUIRE(whole[0] != whole[1]);
    InstanceRenderThread worker;
    auto engine = std::make_unique<KickEngine>(&worker);
    REQUIRE(engine->prepare(48000.0, 2 * kCell));
    auto loader = std::make_unique<PresetLoader>(*engine);
    const std::size_t count = hostCount();
    std::array<std::atomic<float>, kMaxAutomatable> live{};
    for (std::size_t i = 0; i < count; ++i)
        live[i].store(plans[0].hostValues[i]);
    REQUIRE(loader->load(plans[0].snapshot, plans[0].hostValues.data()));
    loader->hostValuesWritten();
    const PresetCatalog catalogue(bundledPresets());
    SessionController controller(*loader, catalogue,
                                 {[&](float* v) {
                                      for (std::size_t j = 0; j < count; ++j)
                                          v[j] = live[j].load();
                                  },
                                  [&](const float* v, SessionController::Write) {
                                      for (std::size_t j = 0; j < count; ++j)
                                          live[j].store(v[j]);
                                  }});
    std::array<std::string, 2> states;
    for (std::size_t s = 0; s < 2; ++s) {
        PluginState state;
        state.presetId = "some_preset"; // one name: only the content tells the two apart
        state.preset.values = plans[s].snapshot.values;
        state.preset.macros = plans[s].snapshot.macros;
        states[s] = saveState(state);
    }

    std::atomic<bool> done{false};
    std::atomic<long> heard{0}; // on a crowded machine few notes survive: load on until enough did
    int refused = 0;
    std::thread loading([&] {
        std::vector<float> now(count);
        for (int i = 0; i < 400 || (heard.load() <= 200 && i < 20000); ++i) {
            if (restores) {
                refused += !controller.restore(states[i % 2 == 0 ? 1u : 0u]).ok;
                std::this_thread::sleep_for(std::chrono::microseconds(200));
                continue;
            }
            const auto& p = plans[i % 2 == 0 ? 1u : 0u];
            for (std::size_t j = 0; j < count; ++j)
                now[j] = live[j].load();
            refused += !loader->load(p.snapshot, now.data());
            for (std::size_t j = 0; j < count; ++j)
                live[j].store(p.hostValues[j]);
            loader->hostValuesWritten();
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
        done.store(true);
    });
    std::thread resetting([&] {
        std::minstd_rand random(3);
        while (!done.load()) {
            for (int i = 0; i < 30; ++i)
                engine->reset();
            std::this_thread::sleep_for(std::chrono::microseconds(random() % 200));
        }
    });

    std::vector<float> host(count), out(2 * kCell); // the window of its note is inside
    const std::vector<MidiEvent> note{noteAt(0, 29)};
    long started = 0, ended = 0, lost = 0, mixed = 0, lostButHeard = 0, bad = 0;
    int tail = 50;
    while (!done.load() || tail-- > 0) {
        loader->beginBlock();
        for (std::size_t i = 0; i < count; ++i)
            host[i] = live[i].load();
        const auto starts = engine->cacheHits() + engine->cacheMisses(), unresolved = loader->unresolvedNotes();
        loader->processBlock(out.data(), out.size(), host.data(), 150.0, note.data(), note.size());
        for (const float x : out)
            bad += !(std::abs(x) <= 1.0f);
        if (engine->cacheHits() + engine->cacheMisses() == starts || loader->unresolvedNotes() != unresolved) {
            ++lost;
            lostButHeard += std::any_of(out.begin(), out.end(), [](float x) { return x != 0.0f; });
        } else {
            ++started;
            // Whole, or ended by the reset(): one that meets this block is served before its next sample.
            const Window w = windowAt(out, 0, latency);
            const bool silent = w == Window{};
            ended += silent;
            heard += !silent;
            mixed += !silent && std::find(whole.begin(), whole.end(), w) == whole.end();
        }
    }
    loading.join();
    resetting.join();
    INFO(started << " notes started, " << ended << " of them ended at once, " << lost << " lost to a reset()");
    // Afterwards the note is of the state that was set last, whatever was stored on the way.
    for (std::size_t preset : {1u, 0u, 1u}) {
        REQUIRE(controller.restore(states[preset]).ok);
        engine->reset();
        for (std::size_t i = 0; i < count; ++i)
            host[i] = live[i].load();
        loader->processBlock(out.data(), out.size(), host.data(), 150.0, note.data(), note.size());
        const Window w = windowAt(out, 0, latency);
        CHECK((w == whole[preset] || w == whole[preset + 2]));
    }
    CHECK(refused == 0);
    CHECK(started - ended > 100);
    CHECK(mixed == 0);
    CHECK(lostButHeard == 0);
    CHECK(bad == 0);
}

namespace km::engine {
/// A load whose thread the system stops halfway, for as long as the test likes.
struct HalfLoad {
    static void begin(PresetLoader& loader, const EngineSnapshot& snapshot, const float* hostValuesNow) {
        loader.loading_.store(true);
        loader.announce(snapshot, hostValuesNow);
    }
};
} // namespace km::engine

TEST_CASE("a note that no complete state is found for is silent", "[p5-pre-001][p5-plg-004][engine]") {
    // One thread, no luck: a snapshot past the loader leaves it as helpless as a reset() that turns its
    // first start away while a load is halfway.
    const LoadPlan a = audible(false), b = audible(true);
    LoadPlan stranger = a;
    stranger.snapshot.values.setAt(*ParamRegistry::instance().indexOf("punch.startPhase"), 0.6f);
    Rig rig;
    rig.apply(a);
    const auto isSilent = [](const std::vector<float>& out) {
        return std::all_of(out.begin(), out.end(), [](float x) { return x == 0.0f; });
    };
    REQUIRE_FALSE(isSilent(rig.block(2 * kCell, {noteAt(0, 29)})));
    HalfLoad::begin(*rig.loader, b.snapshot, rig.host.values.data());
    rig.host.engine->publish(stranger.snapshot);
    const long allocations = audioThreadAllocations();
    CHECK(isSilent(rig.block(2 * kCell, {noteAt(0, 29)})));
    CHECK(rig.loader->unresolvedNotes() == 1u);
    CHECK(isSilent(rig.block(2 * kCell)));
    if (allocCounterActive())
        CHECK(audioThreadAllocations() == allocations);
    // Nothing of it stays: the next load plays as in a fresh engine.
    rig.apply(b);
    rig.block(64);
    Rig fresh;
    fresh.apply(b);
    fresh.block(64);
    CHECK(rig.render(4096, {noteOn(0)}) == fresh.render(4096, {noteOn(0)}));
    CHECK(rig.loader->unresolvedNotes() == 1u);
}

TEST_CASE("a note that a reset() costs its state during a load is silent, not half a preset",
          "[p5-pre-001][p5-plg-004][threads][engine]") {
    const bool snapshotArrived = GENERATE(false, true); // the thread stops before or after the engine's half
    INFO("snapshot arrived " << snapshotArrived);
    const std::array<LoadPlan, 2> plans{audible(false), audible(true)};
    const std::size_t count = hostCount();
    const int latency = EngineHost{}.engine->latencySamples();
    const auto heard = static_cast<std::size_t>(std::distance(
        hostParams().begin(), std::find_if(hostParams().begin(), hostParams().end(), [](const auto& h) {
            return ParamRegistry::instance()[h.index].key == kHeard;
        })));
    REQUIRE(heard < count);
    // Every whole kick: either preset, at each value of the automated parameter.
    std::vector<Window> whole;
    for (const auto& plan : plans)
        for (const float value : kHeardValues) {
            EngineHost h;
            h.engine->publish(plan.snapshot);
            std::copy(plan.hostValues.begin(), plan.hostValues.end(), h.values.begin());
            h.values[heard] = value;
            whole.push_back(windowAt(h.render(kCell + latency, {noteOn(0)}), 0, latency));
        }
    const auto enginePtr = std::make_unique<KickEngine>(); // too large for the 1 MB stack of Windows
    KickEngine& engine = *enginePtr;
    REQUIRE(engine.prepare(48000.0, 2 * kCell));
    const auto loaderPtr = std::make_unique<PresetLoader>(engine);
    PresetLoader& loader = *loaderPtr;
    std::vector<float> host = plans[0].hostValues, out(2 * kCell);
    REQUIRE(loader.load(plans[0].snapshot, host.data()));
    loader.hostValuesWritten();
    const std::vector<MidiEvent> note{noteAt(0, 29)};
    loader.processBlock(out.data(), out.size(), host.data(), 150.0, note.data(), note.size());
    HalfLoad::begin(loader, plans[1].snapshot, host.data());
    if (snapshotArrived)
        engine.publish(plans[1].snapshot);

    // One reset() per block, close to its start: the note has to meet it, and no second one may end the kick.
    std::atomic<bool> done{false};
    std::atomic<int> started{0};
    std::thread resetting([&] {
        std::minstd_rand random(3);
        for (int seen = 0; !done.load();) {
            if (started.load() == seen) {
                std::this_thread::yield();
                continue;
            }
            seen = started.load();
            for (std::atomic<unsigned> wait{static_cast<unsigned>(random() % 200)}; wait.load() > 0;)
                --wait;
            engine.reset();
        }
    });
    long complete = 0, halves = 0, unresolvedHeard = 0;
    for (int block = 0; block < kHalfLoadBlocks; ++block) {
        host[heard] = kHeardValues[static_cast<std::size_t>(block) % kHeardValues.size()];
        const auto unresolved = loader.unresolvedNotes();
        ++started;
        loader.processBlock(out.data(), out.size(), host.data(), 150.0, note.data(), note.size());
        const Window w = windowAt(out, 0, latency);
        if (loader.unresolvedNotes() != unresolved)
            unresolvedHeard += std::any_of(out.begin(), out.end(), [](float x) { return x != 0.0f; });
        if (w == Window{})
            continue; // lost to the reset(), or ended by it
        const bool isWhole = std::find(whole.begin(), whole.end(), w) != whole.end();
        complete += isWhole;
        halves += !isWhole;
    }
    done.store(true);
    resetting.join();
    INFO(complete << " whole kicks, " << loader.unresolvedNotes() << " notes without a complete state");
    CHECK(halves == 0);
    CHECK(unresolvedHeard == 0);
    // How often the two threads meet is up to the machine, on one core never: the case above needs no luck.
    CHECK(complete > 0);
}

TEST_CASE("a note never mixes two presets while another thread loads them", "[p5-pre-001][threads][engine]") {
    // With the render thread a note plays live or stored, and either has to be of one preset.
    const bool cached = GENERATE(false, true);
    INFO("render thread " << cached);
    const std::array<LoadPlan, 2> plans{audible(false), audible(true)};
    const std::array<ParamValues, 2> want{effectiveOf(plans[0], plans[0].hostValues),
                                          effectiveOf(plans[1], plans[1].hostValues)};
    const int latency = EngineHost{}.engine->latencySamples();

    const std::size_t heardSlot = hostSlot(kHeard);
    // A fresh engine that holds the snapshot of one preset and the host values of another.
    const auto reference = [&](std::size_t snapshot, std::size_t hostSide, std::size_t pitch, std::size_t value) {
        EngineHost h;
        h.engine->publish(plans[snapshot].snapshot);
        const auto& v = plans[hostSide].hostValues;
        std::copy(v.begin(), v.end(), h.values.begin());
        h.values[heardSlot] = kHeardValues[value];
        return windowAt(h.render(kCell + latency, {noteOn(0, kPitches[pitch])}), 0, latency);
    };

    const auto storedReference = [&](std::size_t preset, std::size_t pitch, std::size_t value) {
        cached::ManualExecutor exec;
        EngineHost h(48000.0, 512, &exec);
        h.engine->publish(plans[preset].snapshot);
        const auto& v = plans[preset].hostValues;
        std::copy(v.begin(), v.end(), h.values.begin());
        h.values[heardSlot] = kHeardValues[value];
        h.block(64, {noteAt(0, kPitches[pitch])});
        REQUIRE(exec.serve());
        h.block(64);
        h.engine->reset();
        const auto window = windowAt(h.render(kCell + latency, {noteOn(0, kPitches[pitch])}), 0, latency);
        REQUIRE(h.engine->cacheHits() == 1u);
        return window;
    };

    // Reference windows [preset][pitch][automation value], and the proof that a half-loaded state or
    // another automation value would be heard as something else.
    std::array<std::array<std::array<Window, kHeardValues.size()>, kPitches.size()>, 2> ref{};
    for (std::size_t n = 0; n < kPitches.size(); ++n) {
        for (std::size_t v = 0; v < kHeardValues.size(); ++v) {
            ref[0][n][v] = reference(0, 0, n, v);
            ref[1][n][v] = reference(1, 1, n, v);
            const std::array<Window, 4> mix{ref[0][n][v], reference(0, 1, n, v), reference(1, 0, n, v), ref[1][n][v]};
            for (std::size_t i = 0; i < 4; ++i)
                for (std::size_t j = i + 1; j < 4; ++j)
                    REQUIRE(mix[i] != mix[j]);
            for (std::size_t other = 0; other < v; ++other) {
                REQUIRE(ref[0][n][v] != ref[0][n][other]);
                REQUIRE(ref[1][n][v] != ref[1][n][other]);
            }
        }
    }
    auto stored = ref;
    if (cached)
        for (std::size_t preset = 0; preset < 2; ++preset)
            for (std::size_t n = 0; n < kPitches.size(); ++n)
                for (std::size_t v = 0; v < kHeardValues.size(); ++v)
                    stored[preset][n][v] = storedReference(preset, n, v);
    // A retriggered kick has the same window as a fresh one, or the windows prove nothing.
    {
        EngineHost h;
        h.engine->publish(plans[1].snapshot);
        std::copy(plans[1].hostValues.begin(), plans[1].hostValues.end(), h.values.begin());
        h.values[heardSlot] = kHeardValues[2];
        std::vector<Midi> notes;
        for (int c = 0; c < 6; ++c)
            notes.push_back(noteOn(c * kCell, kPitches[static_cast<std::size_t>(c) % 3]));
        const auto out = h.render(7 * kCell, notes);
        for (int c = 0; c < 6; ++c)
            REQUIRE(windowAt(out, c * kCell, latency) == ref[1][static_cast<std::size_t>(c) % 3][2]);
    }

    InstanceRenderThread worker;
    auto engine = std::make_unique<KickEngine>(cached ? &worker : nullptr);
    REQUIRE(engine->prepare(48000.0, 2048));
    auto loader = std::make_unique<PresetLoader>(*engine);
    const std::size_t count = hostCount();
    static_assert(std::atomic<float>::is_always_lock_free);
    std::array<std::atomic<float>, kMaxAutomatable> live{}; // the host's parameter atomics
    for (std::size_t i = 0; i < count; ++i)
        live[i].store(plans[0].hostValues[i]);
    REQUIRE(loader->load(plans[0].snapshot, plans[0].hostValues.data()));
    loader->hostValuesWritten();

    // The silent automated parameters first, the heard one last.
    std::array<std::size_t, kSilent.size() + 1> autoSlot{};
    std::array<ParamId, kSilent.size() + 1> autoId{};
    for (std::size_t j = 0; j < autoSlot.size(); ++j) {
        autoSlot[j] = j < kSilent.size() ? hostSlot(kSilent[j].key) : heardSlot;
        autoId[j] = ParamRegistry::instance()[hostParams()[autoSlot[j]].index].id;
    }
    // Neither preset's own value is one the automation sends.
    for (const auto& w : want) {
        for (std::size_t j = 0; j < kSilent.size(); ++j) {
            const float own = w.get(autoId[j]);
            REQUIRE((own < kSilent[j].base || own > kSilent[j].base + 499.0f * kSilent[j].step));
        }
        for (const float v : kHeardValues)
            REQUIRE(w.get(autoId.back()) != v);
    }

    std::atomic<std::uint64_t> epoch{0}; // odd while load() runs
    std::atomic<bool> done{false};
    int refused = 0;
    std::thread loading([&] {
        std::vector<float> now(count);
        std::minstd_rand rng(5);
        for (int i = 0; i < kThreadedLoads; ++i) {
            const auto& p = plans[i % 2 == 0 ? 1u : 0u];
            for (std::size_t j = 0; j < count; ++j)
                now[j] = live[j].load(std::memory_order_relaxed);
            epoch.fetch_add(1);
            if (!loader->load(p.snapshot, now.data()))
                ++refused;
            epoch.fetch_add(1);
            for (std::size_t j = 0; j < count; ++j) {
                live[j].store(p.hostValues[j], std::memory_order_relaxed);
                if (rng() % 97 == 0)
                    std::this_thread::yield();
            }
            loader->hostValuesWritten();
        }
        done.store(true);
    });

    constexpr std::size_t kRing = 1u << 14;
    std::vector<float> ring(kRing), out(2048), host(count);
    std::vector<MidiEvent> events;
    events.reserve(64);
    struct Cell {
        std::int64_t at;
        std::size_t pitch, value;
    };
    std::size_t heardValue = 0; // of the running block
    std::array<Cell, 16> open{};
    std::size_t openFrom = 0, openTo = 0;
    std::minstd_rand rng(17);
    std::int64_t pos = 0, nextCell = 0;
    std::array<long, 2> heard{};
    long mixedNotes = 0, mixedStates = 0, automationLost = 0, overlapped = 0, quiet = 0, k = 0;
    std::int64_t firstMixed = -1;
    const long allocations = audioThreadAllocations();
    const auto start = std::chrono::steady_clock::now();

    // Several note-ons on the cell's sample: only the last is heard.
    const auto addCell = [&](int offset) {
        const std::size_t extra = rng() % 4;
        std::size_t pitch = 0;
        for (std::size_t i = 0; i <= extra; ++i) {
            pitch = rng() % kPitches.size();
            events.push_back(noteAt(offset, kPitches[pitch]));
        }
        open[openTo++ % open.size()] = {nextCell, pitch, heardValue};
        nextCell += kCell;
    };

    int tail = 300; // blocks after the last load: all of them without one
    while (!done.load() || tail-- > 0) {
        const auto pick = rng() % 10;
        const std::size_t n = pick < 2 ? 0u : pick < 4 ? 1u : pick < 8 ? 64u : 2048u;
        events.clear();
        ++k;
        heardValue = static_cast<std::size_t>(rng() % kHeardValues.size());
        if (n == 0 && nextCell == pos)
            addCell(0);
        while (nextCell < pos + static_cast<std::int64_t>(n))
            addCell(static_cast<int>(nextCell - pos));
        {
            // As the processor does: from here to the end of processBlock() a load waits, so the
            // array below is never older than a load that has started.
            const AudioThreadScope audio;
            loader->beginBlock();
        }
        for (std::size_t i = 0; i < count; ++i)
            host[i] = live[i].load(std::memory_order_relaxed);
        std::array<float, kSilent.size() + 1> automation{};
        for (std::size_t j = 0; j < autoSlot.size(); ++j) {
            const auto& spec = ParamRegistry::instance()[hostParams()[autoSlot[j]].index];
            const float v = j < kSilent.size() ? kSilent[j].base + static_cast<float>(cached ? 0 : k % 499) * kSilent[j].step
                                               : kHeardValues[heardValue];
            automation[j] = quantise(spec, v);
            host[autoSlot[j]] = automation[j];
        }
        const auto before = epoch.load();
        {
            const AudioThreadScope audio;
            loader->processBlock(out.data(), n, host.data(), 150.0, events.data(), events.size());
        }
        const auto after = epoch.load();

        for (std::size_t j = 0; j < autoSlot.size(); ++j)
            if (engine->effectiveValues().get(autoId[j]) != automation[j])
                ++automationLost;
        if (before == after && before % 2 == 0) {
            // No load() ran during this block, so the engine holds one preset as a
            // whole.
            ++quiet;
            ParamValues got = engine->effectiveValues();
            for (std::size_t j = 0; j < autoSlot.size(); ++j)
                got.set(autoId[j], want[0].get(autoId[j]));
            if (!(got == want[0]) && !(got == want[1]))
                ++mixedStates;
        } else {
            ++overlapped;
        }

        for (std::size_t i = 0; i < n; ++i)
            ring[static_cast<std::size_t>(pos + static_cast<std::int64_t>(i)) % kRing] = out[i];
        pos += static_cast<std::int64_t>(n);
        for (; openFrom != openTo; ++openFrom) {
            const Cell& c = open[openFrom % open.size()];
            if (c.at + latency + kTo > pos)
                break;
            Window w{};
            for (int i = 0; i < kTo - kFrom; ++i)
                w[static_cast<std::size_t>(i)] = ring[static_cast<std::size_t>(c.at + latency + kFrom + i) % kRing];
            if (w == ref[0][c.pitch][c.value] || w == stored[0][c.pitch][c.value])
                ++heard[0];
            else if (w == ref[1][c.pitch][c.value] || w == stored[1][c.pitch][c.value])
                ++heard[1];
            else if (mixedNotes++ == 0)
                firstMixed = c.at;
        }
        // Only where a timed wait is coarse (a 15 ms timer) does the run get this
        // long: pauses between blocks then let the remaining loads through without
        // one.
        if (std::chrono::steady_clock::now() - start > std::chrono::seconds(8))
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    loading.join();

    INFO("loads " << kThreadedLoads << ", blocks " << k << ", overlapped " << overlapped << ", notes " << heard[0]
                  << " + " << heard[1] << ", first mixed note at sample " << firstMixed);
    CHECK(refused == 0);
    CHECK(mixedNotes == 0);
    CHECK(mixedStates == 0);
    CHECK(automationLost == 0);
    CHECK(loader->unresolvedNotes() == 0u);
    CHECK((engine->cacheHits() > 100u) == cached);
    // Self-checks: both presets sounded, and loads did run while blocks ran.
    CHECK(heard[0] > kThreadedLoads / 10);
    CHECK(heard[1] > kThreadedLoads / 10);
    CHECK(overlapped > kThreadedLoads / 100);
    CHECK(quiet > kThreadedLoads / 100);
    if (allocCounterActive())
        CHECK(audioThreadAllocations() - allocations == 0);
}
