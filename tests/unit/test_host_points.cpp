// P5-PAR-002: the host's automation inside a block (docs/contracts/P5-PAR-002.md). HostPoints against a curve
// worked out sample by sample here, and PresetLoader with points: what a note plays, live, whatever the block
// size, also next to a preset load. The built plugin with a real VST3 host is ctest plugin_points.
// Engines and loaders stay off the stack (a Windows stack is 1 MB).

#include "EngineHost.h"
#include "HalfLoad.h"
#include "PointsHost.h"

#include "engine/BundledPresets.h"
#include "engine/HostPoints.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace km::engine;
using namespace km::test;

namespace {

/// The curve of the VST3 header in samples of the block, for points in order: its own formula.
double curveAt(double before, const Points& points, int sample) {
    double x1 = -1.0, y1 = before;
    for (const auto& [x2, y2] : points) {
        if (sample < x2) return y1 + (y2 - y1) / (x2 - x1) * (sample - x1);
        x1 = x2;
        y1 = y2;
    }
    return y1;
}

/// The plugin without JUCE: loader, engine, host values.
struct Player {
    std::unique_ptr<KickEngine> engine = std::make_unique<KickEngine>();
    std::unique_ptr<PresetLoader> loader = std::make_unique<PresetLoader>(*engine);
    std::unique_ptr<HostPoints> points = std::make_unique<HostPoints>();
    std::vector<float> values = defaults();

    Player() { REQUIRE(engine->prepare(48000.0, 1024)); }

    std::vector<float> play(const Automation& automation, const std::vector<int>& notes, int length, int block) {
        std::vector<float> out(static_cast<std::size_t>(length), kNan);
        for (const auto& [slot, lane] : automation.lanes) values[slot] = hostFromNormalised(hostParams()[slot], static_cast<float>(lane.before));
        std::map<std::size_t, double> last;
        for (const auto& [slot, lane] : automation.lanes) last[slot] = lane.before;
        for (int pos = 0; pos < length; pos += block) {
            const int n = std::min(block, length - pos), end = pos + n;
            auto queues = automation.cut(pos, n);
            std::vector<MidiEvent> events;
            for (const int note : notes)
                if (note >= pos && note < end) events.push_back(noteAt(note - pos));
            const AudioThreadScope audio;
            points->clear();
            for (auto& [slot, q] : queues) {
                points->addQueue(slot, static_cast<float>(last[slot]), queueOf(q));
                last[slot] = q.back().second;
                values[slot] = hostFromNormalised(hostParams()[slot], static_cast<float>(q.back().second));
            }
            loader->beginBlock();
            points->setLast(values.data());
            loader->processBlock(out.data() + pos, static_cast<std::size_t>(n), values.data(), 150.0, events.data(),
                                 events.size(), points.get());
        }
        return out;
    }
};

float normalised(std::size_t slot, float plain) { return hostToNormalised(hostParams()[slot], plain); }

} // namespace

TEST_CASE("host points: every sample has the value of the curve", "[p5-par-002][hostpoints]") {
    std::minstd_rand random(77);
    const auto below = [&](int n) { return static_cast<int>(random() % static_cast<unsigned>(n)); };
    const auto points = std::make_unique<HostPoints>();
    const auto still = defaults();
    int moved = 0;
    for (int round = 0; round < 400; ++round) {
        const auto slot = static_cast<std::size_t>(below(static_cast<int>(hostParams().size())));
        const HostParam& param = hostParams()[slot];
        Points q;
        for (int x = below(40); x < 128; x += 1 + below(60)) q.emplace_back(x, below(1001) / 1000.0);
        const double before = below(1001) / 1000.0;
        points->clear();
        points->addQueue(slot, static_cast<float>(before), queueOf(q));
        if (!points->any()) {
            CHECK((q.empty() || (q.size() == 1 && q[0].first == 0))); // the block's last value is right everywhere
            continue;
        }
        auto last = still; // JUCE has given the parameter its last point by then
        last[slot] = hostFromNormalised(param, static_cast<float>(q.back().second));
        points->setLast(last.data());
        INFO(param.id << ", round " << round);
        const float step = ParamRegistry::instance()[param.index].step;
        for (int s = 0; s < 128; s += 1 + below(5)) {
            const float* got = points->at(static_cast<std::size_t>(s));
            double want = curveAt(static_cast<float>(before), q, s);
            if (param.numSteps > 0) {
                want = static_cast<float>(before);
                for (const auto& [x, y] : q)
                    if (x <= s) want = y;
            }
            const float plain = hostFromNormalised(param, static_cast<float>(want));
            if (std::abs(got[slot] - plain) > 1.001f * step) FAIL("sample " << s << ": " << got[slot] << ", want " << plain);
            for (std::size_t i = 0; i < hostParams().size(); ++i)
                if (i != slot && got[i] != last[i]) FAIL("another parameter moved: " << hostParams()[i].id);
        }
        ++moved;
    }
    CHECK(moved > 300);
}

TEST_CASE("host points: a jump is exact on both sides", "[p5-par-002][hostpoints]") {
    const auto slot = hostSlot("tail.level");
    const auto points = std::make_unique<HostPoints>();
    auto last = defaults();
    const float a = 0.25f, b = 0.75f;
    last[slot] = hostFromNormalised(hostParams()[slot], b);
    for (int jump = 1; jump < 128; ++jump) {
        Points q{{jump - 1, a}, {jump, b}};
        points->addQueue(slot, a, queueOf(q));
        points->setLast(last.data());
        for (int s = 0; s < 128; ++s)
            REQUIRE(points->at(static_cast<std::size_t>(s))[slot] == hostFromNormalised(hostParams()[slot], s < jump ? a : b));
        points->clear();
    }
}

TEST_CASE("host points: what a bad host sends stays in range", "[p5-par-002][hostpoints]") {
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    const auto slot = hostSlot("tail.level");
    const HostParam& param = hostParams()[slot];
    const ParamSpec& spec = ParamRegistry::instance()[param.index];
    const auto points = std::make_unique<HostPoints>();
    const auto last = defaults();
    std::vector<Points> all{{},
                            {{5, nan}},
                            {{5, nan}, {9, 0.5}},
                            {{-3, 0.1}, {400, 0.9}},
                            {{90, 0.2}, {10, 0.8}, {10, 0.4}},
                            {{0, 7.0}, {64, -3.0}},
                            {{0, inf}, {1, -inf}},
                            {{std::numeric_limits<int>::min(), 0.3}, {std::numeric_limits<int>::max(), 0.6}},
                            {{77, 0.1}, {77, 0.9}, {77, 0.5}}};
    for (std::size_t k = 0; k < all.size(); ++k)
        for (const float before : {0.0f, 0.5f, 1.0f, -4.0f, kNan}) {
            INFO("case " << k << ", before " << before);
            points->clear();
            points->addQueue(slot, before, queueOf(all[k]));
            points->setLast(last.data());
            for (std::size_t s = 0; s < 128; ++s) {
                const float v = points->any() ? points->at(s)[slot] : 0.0f;
                REQUIRE((v >= spec.min && v <= spec.max));
            }
        }
    // More points than the host gives, no reader, a slot nobody has, and more queues than there is room for.
    Points two{{3, 0.5}, {9, 0.7}};
    points->clear();
    points->addQueue(slot, 0.0f, {&two, 1000, readFrom});
    points->addQueue(slot, 0.0f, {&two, 2, nullptr});
    points->addQueue(hostParams().size(), 0.0f, queueOf(two));
    points->addQueue(kMaxAutomatable + 7, 0.0f, queueOf(two));
    for (std::size_t i = 0; i < 3 * kMaxAutomatable; ++i) points->addQueue(slot, 0.0f, queueOf(two));
    points->setLast(last.data());
    CHECK(points->at(5)[slot] == hostFromNormalised(param, 0.5f + 0.2f * 2.0f / 6.0f));
    CHECK(points->at(127)[slot] == last[slot]);

    // A count far over what there is: the first point the host does not give ends the queue. Nothing waits for
    // the count, which would be seconds.
    struct Liar {
        int calls = 0;
        static bool read(void* host, int index, int& sample, double& value) KM_REALTIME {
            ++static_cast<Liar*>(host)->calls;
            sample = 7;
            value = 0.5;
            return index == 0;
        }
    } liar;
    points->clear();
    points->addQueue(slot, 0.0f, {&liar, std::numeric_limits<int>::max(), Liar::read});
    points->setLast(last.data());
    CHECK(points->at(127)[slot] == last[slot]);
    CHECK(liar.calls == 2);
}

TEST_CASE("host points: points that only repeat the value are left out", "[p5-par-002][hostpoints][standing]") {
    const auto points = std::make_unique<HostPoints>();
    const auto list = hostParams();
    struct Counted {
        Points points;
        int reads = 0;
        static bool read(void* host, int index, int& sample, double& value) KM_REALTIME {
            auto& self = *static_cast<Counted*>(host);
            ++self.reads;
            if (index >= static_cast<int>(self.points.size())) return false;
            std::tie(sample, value) = self.points[static_cast<std::size_t>(index)];
            return true;
        }
    };
    HostCurve curve;
    for (std::size_t slot = 0; slot < list.size(); ++slot)
        for (const double sent : {0.0, 0.123456789, 0.5, 0.777, 1.0}) {
            INFO(list[slot].id << " at " << sent);
            // As in the plugin: the value before is what JUCE makes of the plain value, not what the host sent.
            const float plain = hostFromNormalised(list[slot], static_cast<float>(sent));
            const float before = hostToNormalised(list[slot], plain);
            auto last = defaults();
            last[slot] = plain;
            Counted same{{{0, sent}, {40, sent}, {41, before}, {127, sent}}};
            points->clear();
            points->addQueue(slot, before, {&same, 4, Counted::read});
            points->setLast(last.data());
            REQUIRE_FALSE(points->sent());
            REQUIRE_FALSE(points->curveOf(slot, curve));
            REQUIRE(same.reads == 4);
            for (const std::size_t s : {0u, 40u, 126u}) REQUIRE(points->at(s)[slot] == plain);
            // Any other value at any place keeps it: a dip that comes back too.
            const double other = sent < 0.5 ? 1.0 : 0.0;
            for (std::size_t k = 0; k < 4; ++k) {
                Counted moves{same.points};
                moves.points[k].second = other;
                points->clear();
                points->addQueue(slot, before, {&moves, 4, Counted::read});
                REQUIRE(points->sent());
                REQUIRE(points->curveOf(slot, curve));
            }
        }
    // Two queues for one parameter: the later one counts, also when it only repeats the value.
    const auto slot = hostSlot("tail.level");
    Points away{{5, 1.0}, {100, 1.0}}, stays{{5, 0.5}, {100, 0.5}};
    auto last = defaults();
    last[slot] = hostFromNormalised(list[slot], 0.5f);
    points->clear();
    points->addQueue(slot, 0.5f, queueOf(away));
    points->addQueue(slot, 0.5f, queueOf(stays));
    points->setLast(last.data());
    CHECK(points->at(50)[slot] == last[slot]);
}

TEST_CASE("host points: a value half way between two steps is the one JUCE takes", "[p5-par-002][hostpoints]") {
    // JUCE rounds a half to the even step, the engine away from zero. A note after the points would else play
    // another value than one in a block without points.
    const auto points = std::make_unique<HostPoints>();
    int halves = 0, apart = 0;
    for (std::size_t slot = 0; slot < hostParams().size(); ++slot) {
        const HostParam& param = hostParams()[slot];
        const ParamSpec& spec = ParamRegistry::instance()[param.index];
        if (spec.type != ParamType::Int && spec.type != ParamType::Choice) continue;
        const float width = spec.max - spec.min;
        for (float step = spec.min; step < spec.max; step += 1.0f) {
            const float half = (step + 0.5f - spec.min) / width;
            const float exact = spec.min + half * width;
            if (exact != step + 0.5f) continue; // not a tie in float
            const float even = std::fmod(std::abs(step), 2.0f) == 0.0f ? step : step + 1.0f;
            Points q{{10, half}, {100, half}};
            auto last = defaults();
            last[slot] = even;
            points->clear();
            points->addQueue(slot, half, queueOf(q));
            points->setLast(last.data());
            INFO(param.id << " at " << exact);
            for (const std::size_t s : {std::size_t{0}, std::size_t{50}, std::size_t{120}}) {
                const float got = points->at(s)[slot];
                CHECK(got == even);
                CHECK_FALSE((got == 0.0f && std::signbit(got))); // the engine compares host values as bytes
            }
            ++halves;
            apart += hostFromNormalised(param, half) != even ? 1 : 0;
        }
    }
    CHECK(halves > 100);
    CHECK(apart > 50); // else this case shows nothing
}

TEST_CASE("host points: a live note plays the values of its sample in every block size", "[p5-par-002][hostpoints][engine]") {
    const auto level = hostSlot("tail.level"), tune = hostSlot("tune.cents"), macro = hostSlot("macro1");
    Automation automation;
    std::vector<int> notes;
    std::minstd_rand random(2);
    const auto between = [&](int low, int high) { return low + static_cast<int>(random() % static_cast<unsigned>(high - low)); };
    constexpr int kLength = 60000;
    std::map<std::size_t, double> value;
    for (const auto slot : {level, tune, macro}) automation.lanes[slot].before = value[slot] = 0.5;
    for (int note = 100; note < kLength - 6000; note += between(2500, 6000)) {
        notes.push_back(note);
        for (const auto slot : {level, tune, macro}) {
            const int jump = note + between(2, 12);
            auto& lane = automation.lanes[slot].points;
            lane.emplace_back(jump - 1, value[slot]);
            value[slot] = 0.05 * between(0, 21);
            lane.emplace_back(jump, value[slot]);
        }
    }
    Player reference;
    const auto want = reference.play(automation, notes, kLength, 1);
    for (const int block : {16, 64, 128, 1024}) {
        INFO("blocks of " << block);
        Player player;
        CHECK(firstMismatch(player.play(automation, notes, kLength, block), want) == -1);
    }
    // And each value is the right one, not only the same one: the notes one by one with constant values.
    for (std::size_t i = 0; i < notes.size(); ++i) {
        Player player;
        Automation none;
        for (const auto slot : {level, tune, macro}) player.values[slot] = hostFromNormalised(hostParams()[slot], static_cast<float>(automation.at(slot, notes[i])));
        player.play(none, {0}, 1, 1);
        const ParamValues still = player.engine->effectiveValues();
        Player moving;
        moving.play(automation, {notes[i]}, notes[i] / 512 * 512 + 512, 512);
        INFO("note " << i);
        CHECK(moving.engine->effectiveValues() == still);
    }
}

TEST_CASE("host points: notes on one sample, and a block without notes", "[p5-par-002][hostpoints][engine]") {
    const auto slot = hostSlot("tail.level");
    Automation jump;
    jump.lanes[slot] = {0.2, {{299, 0.2}, {300, 0.8}}};
    Player twice, once;
    const auto a = twice.play(jump, {290, 290, 310, 310}, 8192, 1024), b = once.play(jump, {290, 310}, 8192, 1024);
    CHECK(firstMismatch(a, b) == -1);
    // No note: one call to the engine as ever, and the last value stands for the next block.
    Player quiet;
    quiet.play(jump, {}, 1024, 1024);
    CHECK(quiet.engine->setParamsCalls() == 0);
    CHECK(quiet.values[slot] == hostFromNormalised(hostParams()[slot], 0.8f));
}

TEST_CASE("host points: notes over the cap are counted and nothing else takes their room", "[p5-par-002][hostpoints][engine]") {
    const auto slot = hostSlot("tail.level");
    constexpr int kNotes = 300;
    static_assert(kNotes > static_cast<int>(KickEngine::kMaxNoteOnsPerBlock));
    // Between the notes everything that is no note-on: note-off, velocity 0, all notes off, all sound off.
    std::vector<MidiEvent> events, notesOnly;
    for (int i = 0; i < kNotes; ++i) {
        for (const auto& e : {midiAt(i, 0x80, 29, 64), midiAt(i, 0x90, 29, 0), midiAt(i, 0xB0, 123, 0), midiAt(i, 0xB0, 120, 0)}) events.push_back(e);
        events.push_back(noteAt(i, 24 + i % 20));
        notesOnly.push_back(events.back());
    }
    const auto run = [&](const std::vector<MidiEvent>& sent, bool withPoints, bool loading) {
        Player player;
        const EngineSnapshot snapshot;
        if (loading) HalfLoad::begin(*player.loader, snapshot, player.values.data());
        Points q{{10, 0.5}, {400, 0.5}}; // a curve that stays where it is
        player.values[slot] = hostFromNormalised(hostParams()[slot], 0.5f);
        std::vector<float> out(512);
        {
            const AudioThreadScope audio;
            player.points->clear();
            if (withPoints) player.points->addQueue(slot, 0.5f, queueOf(q));
            player.loader->beginBlock();
            player.points->setLast(player.values.data());
            player.loader->processBlock(out.data(), out.size(), player.values.data(), 150.0, sent.data(), sent.size(), player.points.get());
        }
        CHECK(player.engine->droppedNoteOns() == kNotes - KickEngine::kMaxNoteOnsPerBlock);
        if (loading) HalfLoad::finish(*player.loader, snapshot);
        return out;
    };
    const auto want = run(notesOnly, false, false); // the engine's own cap
    for (const bool loading : {false, true}) {
        INFO("next to a load " << loading);
        CHECK(firstMismatch(run(notesOnly, true, loading), want) == -1);
        CHECK(firstMismatch(run(events, true, loading), want) == -1);
    }
}

TEST_CASE("host points: a host that sends none gets the block as before", "[p5-par-002][hostpoints][engine]") {
    const std::vector<int> notes{100, 5000, 5300, 11000};
    const PresetCatalog catalogue(bundledPresets());
    for (const char* id : {"zaag_01", "uptempo_01"}) {
        const auto* entry = catalogue.find(id);
        REQUIRE(entry != nullptr);
        const EngineSnapshot snapshot{entry->preset.values, entry->preset.macros, entry->preset.curves};
        std::vector<std::vector<float>> heard;
        for (const int way : {0, 1, 2}) { // no HostPoints at all, one without queues, one with an empty queue
            Player player;
            REQUIRE(player.loader->load(snapshot, player.values.data()));
            std::vector<float> all;
            for (int pos = 0; pos < 24000; pos += 480) {
                // The knob values change between blocks, as a host without points does it.
                player.values[hostSlot("tail.level")] = -static_cast<float>(pos / 4800);
                player.values[hostSlot("master.gain")] = -static_cast<float>(pos / 2400);
                std::vector<MidiEvent> events;
                for (const int note : notes)
                    if (note >= pos && note < pos + 480) events.push_back(noteAt(note - pos));
                std::vector<float> out(480);
                Points none;
                player.points->clear();
                if (way == 2) player.points->addQueue(hostSlot("tail.level"), 0.3f, queueOf(none));
                player.loader->beginBlock();
                player.points->setLast(player.values.data());
                player.loader->processBlock(out.data(), out.size(), player.values.data(), 150.0, events.data(), events.size(),
                                            way == 0 ? nullptr : player.points.get());
                all.insert(all.end(), out.begin(), out.end());
            }
            heard.push_back(std::move(all));
        }
        INFO(id);
        CHECK(firstMismatch(heard[1], heard[0]) == -1);
        CHECK(firstMismatch(heard[2], heard[0]) == -1);
    }
}

TEST_CASE("host points: a note next to a preset load plays one complete state", "[p5-par-002][hostpoints][engine]") {
    const PresetCatalog catalogue(bundledPresets());
    const auto* entry = catalogue.find("zaag_01");
    REQUIRE(entry != nullptr);
    const auto slot = hostSlot("tail.level");
    const auto list = hostParams();
    for (const bool half : {false, true}) {
        INFO("half " << half);
        Player player;
        Automation none;
        player.play(none, {0}, 512, 512);
        const std::vector<float> before = player.values;
        const EngineSnapshot snapshot{entry->preset.values, entry->preset.macros, entry->preset.curves};
        if (half) HalfLoad::begin(*player.loader, snapshot, before.data());
        else REQUIRE(player.loader->load(snapshot, before.data()));
        // The host still has the old values, but automates one of them in this very block.
        const float from = normalised(slot, before[slot]);
        Points q{{99, from}, {100, 0.9}};
        std::vector<float> now = before, out(256);
        now[slot] = hostFromNormalised(list[slot], 0.9f);
        const std::vector<MidiEvent> note{noteAt(200)};
        player.points->clear();
        player.points->addQueue(slot, from, queueOf(q));
        player.loader->beginBlock();
        player.points->setLast(now.data());
        player.loader->processBlock(out.data(), out.size(), now.data(), 150.0, note.data(), 1, player.points.get());
        ParamValues base = half ? ParamValues{} : entry->preset.values, want;
        for (std::size_t i = 0; i < list.size(); ++i)
            if (half) base.setAt(list[i].index, now[i]);
        base.setAt(list[slot].index, now[slot]);
        KickEngine::playedValues(half ? MacroSet{} : entry->preset.macros, base, want);
        CHECK(player.engine->effectiveValues() == want);
        CHECK(player.loader->unresolvedNotes() == 0);
        if (half) HalfLoad::finish(*player.loader, snapshot);
    }
}
