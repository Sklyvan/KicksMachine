// P5-PAR-002, second half: a kick that already sounds follows the host's points (docs/contracts/P5-PAR-002.md,
// rows 1b, 1c, 2, 5 to 7; D-651). master.gain, widener.width, widener.freq, widener.lowBypass, monoBelow.freq
// and the macros that move them. The change begins at its sample and is complete 4/3 ms later; the output is
// latencySamples() late, as for a note. Oracles are kicks with a constant value and a ramp worked out here.

#include "CacheHost.h"
#include "EngineHost.h"
#include "HalfLoad.h"
#include "PointsHost.h"
#include "TestUtils.h"

#include "engine/BundledPresets.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"
#include "engine/Session.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <vector>

using namespace km::engine;
using namespace km::test;
using km::test::cached::ManualExecutor;

namespace {

Preset entry(std::string_view id) {
    static const PresetCatalog catalogue(bundledPresets());
    const auto* e = catalogue.find(id);
    REQUIRE(e != nullptr);
    return e->preset;
}

void put(Preset& p, std::string_view key, float v) {
    const auto i = ParamRegistry::instance().indexOf(key);
    INFO(key);
    REQUIRE(i.has_value());
    p.values.setAt(*i, v);
}

/// Audible width, and quiet enough that neither limiter nor side reduction works.
Preset wide(Preset p, float gain = -14.0f) {
    put(p, "widener.enabled", 1.0f);
    put(p, "widener.width", 1.5f);
    put(p, "widener.freq", 1500.0f);
    put(p, "widener.lowBypass", 100.0f);
    put(p, "monoBelow.freq", 120.0f);
    put(p, "master.gain", gain);
    return p;
}

/// One long sine, `peak` high at a master gain of 0 dB.
Preset tone(float gain, float peakDb) {
    Preset p;
    for (const char* off : {"punch.enabled", "busClip.enabled"}) put(p, off, 0.0f);
    put(p, "voice.length", 3.0f);
    put(p, "tail.level", peakDb);
    put(p, "tail.ampHold", 2000.0f);
    put(p, "tail.ampDecay", 1000.0f);
    put(p, "master.gain", gain);
    return p;
}

enum class Way { Live, Stored, Offline };
constexpr Way kWays[] = {Way::Live, Way::Stored, Way::Offline};
const char* nameOf(Way w) { return w == Way::Live ? "live" : w == Way::Stored ? "stored" : "offline"; }

struct Pair {
    std::vector<float> left, right;
};

/// The plugin without JUCE, with one stream of automation.
struct Stream {
    explicit Stream(Way how, double rate = 48000.0)
        : way(how), sr(rate), engine(std::make_unique<KickEngine>(how == Way::Live ? nullptr : &exec)),
          loader(std::make_unique<PresetLoader>(*engine)), points(std::make_unique<HostPoints>()) {
        REQUIRE(engine->prepare(sr, 1024));
    }
    /// Loads; with Way::Stored the renders of these notes are stored and the engine is idle again.
    void load(const Preset& p, const std::vector<int>& notes = {29}) {
        const LoadPlan plan = Session::planOf(p);
        REQUIRE(loader->load(plan.snapshot, values.data()));
        values = plan.hostValues;
        values.resize(kMaxAutomatable, 0.0f);
        loader->hostValuesWritten();
        play({}, {}, 64);
        if (way != Way::Stored) return;
        for (const int note : notes) {
            play({}, {noteOn(0, note)}, 64);
            serve();
        }
        while (!engine->isIdle()) play({}, {}, 1024);
        serve();
    }
    void serve() {
        while (exec.render()) {
            exec.deliver();
            play({}, {}, 1);
        }
    }
    Pair play(const Automation& automation, const std::vector<Midi>& notes, int total, int block = 128) {
        Pair out{std::vector<float>(static_cast<std::size_t>(total), kNan), std::vector<float>(static_cast<std::size_t>(total), kNan)};
        std::map<std::size_t, double> last;
        for (const auto& [slot, lane] : automation.lanes) last[slot] = lane.before;
        for (int pos = 0; pos < total; pos += block) {
            const int n = std::min(block, total - pos);
            if (const auto change = between.find(pos); change != between.end()) change->second(*this);
            auto queues = automation.cut(pos, n);
            std::vector<MidiEvent> events;
            for (const Midi& m : notes)
                if (m.at >= pos && m.at < pos + n) events.push_back(midiAt(static_cast<int>(m.at) - pos, m.status, m.data1, m.data2));
            points->clear();
            for (auto& [slot, q] : queues) {
                points->addQueue(slot, static_cast<float>(last[slot]), queueOf(q));
                last[slot] = q.back().second;
                values[slot] = hostFromNormalised(hostParams()[slot], static_cast<float>(q.back().second));
            }
            const AudioOut at(out.left.data() + pos, out.right.data() + pos);
            loader->beginBlock();
            points->setLast(values.data());
            if (way == Way::Offline) {
                loader->processBlockOffline(at, static_cast<std::size_t>(n), values.data(), 150.0, events.data(), events.size(), points.get());
            } else {
                const AudioThreadScope audio;
                loader->processBlock(at, static_cast<std::size_t>(n), values.data(), 150.0, events.data(), events.size(), points.get());
            }
        }
        return out;
    }

    ManualExecutor exec; // outlives the engine
    Way way;
    double sr;
    std::unique_ptr<KickEngine> engine;
    std::unique_ptr<PresetLoader> loader;
    std::unique_ptr<HostPoints> points;
    std::vector<float> values = defaults();
    std::map<int, std::function<void(Stream&)>> between; ///< by sample: done before the block that starts there
};

double norm(const char* key, float plain) { return hostToNormalised(hostParams()[hostSlot(key)], plain); }

/// key goes from one plain value to another at a sample, as two points.
Automation jump(const char* key, float from, float to, int at) {
    Automation a;
    a.lanes[hostSlot(key)] = {norm(key, from), {{at - 1, norm(key, from)}, {at, norm(key, to)}}};
    return a;
}

/// First sample from which on both channels differ, or -1.
std::int64_t firstDifference(const Pair& a, const Pair& b, std::size_t from = 0) {
    for (std::size_t i = from; i < a.left.size(); ++i)
        if (!(a.left[i] == b.left[i] && a.right[i] == b.right[i])) return static_cast<std::int64_t>(i);
    return -1;
}
std::vector<float> sideOf(const Pair& s) {
    std::vector<float> x(s.left.size());
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = 0.5f * (s.left[i] - s.right[i]);
    return x;
}
double largestStep(const std::vector<float>& x, std::size_t from, std::size_t to) {
    double worst = 0.0;
    for (std::size_t i = std::max<std::size_t>(from, 1); i < std::min(to, x.size()); ++i) {
        const double step = std::abs(static_cast<double>(x[i]) - x[i - 1]);
        if (!(step <= worst)) worst = step; // a NaN stays
    }
    return worst;
}
double rms(const std::vector<float>& x, std::size_t from, std::size_t to) {
    double sum = 0.0;
    for (std::size_t i = from; i < to; ++i) sum += static_cast<double>(x[i]) * x[i];
    return std::sqrt(sum / static_cast<double>(to - from));
}
double truePeakDb(const std::vector<float>& x) {
    km::dsp::TruePeakMeter m;
    m.prepare(48000.0, 4096);
    m.process(x.data(), x.size());
    return m.peakDb();
}
float gainOf(float db) { return static_cast<float>(std::pow(10.0, static_cast<double>(db) / 20.0)); }

const std::vector<Midi> kOne{noteOn(0)};

} // namespace

TEST_CASE("running output: a gain jump begins at its sample in a sounding kick", "[p5-par-002][running]") {
    // Sample 77 of a block of 128. At 0 dB or less the gain is the last thing done to the kick, so the
    // ramp between the two constant kicks can be checked sample by sample.
    for (const Way way : kWays)
        for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
            if (sr != 48000.0 && way == Way::Offline) continue;
            const char* id = way == Way::Stored ? "zaag_01" : "uptempo_01";
            const int at = 32 * 128 + 77, total = 9000, ramp = static_cast<int>(std::lround(sr * 0.004 / 3.0));
            INFO(nameOf(way) << " at " << sr);
            Preset p = entry(id);
            put(p, "master.gain", -6.0f);
            Stream moved(way, sr), old(way, sr), next(way, sr);
            moved.load(p);
            old.load(p);
            put(p, "master.gain", -15.0f);
            next.load(p);
            const auto got = moved.play(jump("master.gain", -6.0f, -15.0f, at), kOne, total);
            const auto a = old.play({}, kOne, total), b = next.play({}, kOne, total);
            if (way == Way::Stored) CHECK(moved.engine->cacheHits() > 0);
            const int heard = at + moved.engine->latencySamples();
            const auto first = firstDifference(got, a);
            CHECK(first >= heard);
            CHECK(first <= heard + 1);
            CHECK(firstDifference(got, b, static_cast<std::size_t>(heard + ramp)) == -1);
            double worst = 0.0;
            for (int i = 0; i < ramp; ++i) {
                const auto k = static_cast<std::size_t>(heard + i);
                const double share = (i + 1.0) / ramp, want = a.left[k] * (1.0 - share) + b.left[k] * share;
                const double off = std::abs(got.left[k] - want);
                if (!(off <= worst)) worst = off;
            }
            CHECK(worst <= 1e-6);
        }
}

TEST_CASE("running output: each value of the width begins at its sample", "[p5-par-002][running][width]") {
    struct Move {
        const char* key;
        float from, to;
    };
    for (const Way way : kWays)
        for (const Move m : {Move{"widener.width", 1.5f, 1.9f}, Move{"widener.width", 1.5f, 0.4f}, Move{"widener.width", 1.0f, 2.0f},
                             Move{"widener.freq", 1500.0f, 9000.0f}, Move{"widener.lowBypass", 100.0f, 450.0f},
                             Move{"monoBelow.freq", 120.0f, 500.0f}}) {
            INFO(nameOf(way) << ", " << m.key << " to " << m.to);
            const int at = 24 * 128 + 77, total = 12000, ramp = 64;
            Preset p = wide(entry("zaag_01"));
            put(p, m.key, m.from);
            Stream moved(way), old(way), next(way);
            moved.load(p);
            old.load(p);
            put(p, m.key, m.to);
            next.load(p);
            const auto got = moved.play(jump(m.key, m.from, m.to, at), kOne, total);
            const auto a = old.play({}, kOne, total), b = next.play({}, kOne, total);
            const int heard = at + moved.engine->latencySamples();
            const auto first = firstDifference(got, a);
            CHECK(first >= heard);
            CHECK(first <= heard + 1);
            // The mid is no business of the width.
            for (std::size_t i = 0; i < got.left.size(); ++i)
                if (std::abs(static_cast<double>(got.left[i]) + got.right[i] - a.left[i] - a.right[i]) > 1e-6) FAIL("the mid moved at " << i);
            // Then it is the kick that had the value from the start: at once where only the level of the
            // side moved, else as soon as the filters have forgotten.
            const auto s = sideOf(got), t = sideOf(b);
            const bool level = std::string_view(m.key) == "widener.width" && m.from > 1.0f;
            const std::size_t from = static_cast<std::size_t>(heard + ramp + (level ? 0 : 4800));
            double worst = 0.0;
            for (std::size_t i = from; i < s.size(); ++i) {
                const double off = std::abs(static_cast<double>(s[i]) - t[i]);
                if (!(off <= worst)) worst = off;
            }
            CHECK(worst <= (level ? 1e-6 : 2e-4));
        }
}

TEST_CASE("running output: a gain that crosses 0 dB makes no step and stays under the ceiling", "[p5-par-002][running]") {
    // A stored kick at 0 dB or less has no smoothing stage of its own and gets one on the way up.
    struct Range {
        float low, high;
    };
    for (const Way way : kWays)
        for (const char* id : {"zaag_01", "uptempo_01"})
          for (const Range g : {Range{-6.0f, 12.0f}, Range{-0.3f, 0.3f}}) {
            INFO(nameOf(way) << ", " << id << ", up to " << g.high);
            const int up = 20 * 128 + 77, down = up + 5000, total = 16000;
            Preset p = entry(id);
            put(p, "master.gain", g.low);
            Stream moved(way), low(way), high(way);
            moved.load(p);
            low.load(p);
            put(p, "master.gain", g.high);
            high.load(p);
            Automation a = jump("master.gain", g.low, g.high, up);
            auto& lane = a.lanes.begin()->second.points;
            lane.emplace_back(down - 1, norm("master.gain", g.high));
            lane.emplace_back(down, norm("master.gain", g.low));
            const auto got = moved.play(a, kOne, total), quiet = low.play({}, kOne, total), loud = high.play({}, kOne, total);
            CHECK(truePeakDb(got.left) <= -0.1 + 0.001);
            const auto lat = static_cast<std::size_t>(moved.engine->latencySamples());
            const std::size_t u = static_cast<std::size_t>(up) + lat, d = static_cast<std::size_t>(down) + lat;
            // The smoothing stage looks ahead: it may turn down what is just before a sudden peak.
            const auto first = firstDifference(got, quiet);
            CHECK(first >= static_cast<std::int64_t>(u) - 40);
            CHECK(first <= static_cast<std::int64_t>(u) + 1);
            // Loud means loud: as the kick that was loud from the start.
            CHECK(std::abs(20.0 * std::log10(rms(got.left, u + 500, d) / rms(loud.left, u + 500, d))) < 0.5);
            // And back: only the release of the smoothing stage lasts (80 ms), so the kick is never louder.
            const double back = 20.0 * std::log10(rms(got.left, total - 2000, total) / rms(quiet.left, total - 2000, total));
            CHECK(back < 0.01);
            CHECK(back > -1.5);
            const double own = std::max(largestStep(loud.left, u - 100, d + 300), largestStep(quiet.left, u - 100, d + 300));
            for (const std::size_t at : {u, d}) CHECK(largestStep(got.left, at - 60, at + 200) <= own + 0.02);
        }
    // On a tone that lasts, half a second later nothing of it is left.
    for (const Way way : {Way::Live, Way::Stored}) {
        INFO(nameOf(way));
        Preset p = tone(-6.0f, 0.0f);
        Stream moved(way), still(way);
        moved.load(p);
        still.load(p);
        Automation a = jump("master.gain", -6.0f, 12.0f, 9000);
        auto& lane = a.lanes.begin()->second.points;
        lane.emplace_back(19999, norm("master.gain", 12.0f));
        lane.emplace_back(20000, norm("master.gain", -6.0f));
        const auto got = moved.play(a, kOne, 60000), want = still.play({}, kOne, 60000);
        CHECK(rms(got.left, 10000, 19000) > 1.5 * rms(want.left, 10000, 19000));
        CHECK(std::abs(rms(got.left, 48000, 60000) / rms(want.left, 48000, 60000) - 1.0) < 0.005);
    }
}

TEST_CASE("running output: a full jump stays under the click limit", "[p5-par-002][running]") {
    // The limit of P5-PAR-003: 0.02 from sample to sample at -6 dBFS. On a tone the step is the tone's own and
    // the ramp's; every place of the jump in the period is tried, one per kick would be luck.
    double worstTone = 0.0;
    for (const Way way : {Way::Live, Way::Stored})
        for (const int note : {31, 50}) // 49 and 147 Hz
            for (const auto& [from, to] : {std::pair{-48.0f, 0.0f}, std::pair{0.0f, -48.0f}, std::pair{-48.0f, 12.0f}, std::pair{12.0f, -48.0f}}) {
                const float loudest = std::max(from, to);
                const Preset p = tone(from, -6.02f - loudest);
                Stream s(way);
                s.load(p, {note});
                Automation a;
                auto& lane = a.lanes[hostSlot("master.gain")];
                lane.before = norm("master.gain", from);
                bool there = false;
                for (int at = 6000; at < 90000; at += 1531) { // back and forth
                    lane.points.emplace_back(at - 1, norm("master.gain", there ? to : from));
                    there = !there;
                    lane.points.emplace_back(at, norm("master.gain", there ? to : from));
                }
                const auto got = s.play(a, {noteOn(0, note)}, 90000);
                const double peak = largest(got.left, 6000), step = largestStep(got.left, 6000, 90000);
                INFO(nameOf(way) << ", note " << note << ", " << from << " to " << to << " dB");
                CHECK(peak > 0.45);
                CHECK(peak < 0.51);
                CHECK(step < 0.02);
                worstTone = std::max(worstTone, step);
            }
    std::printf("KM_READING gain_jump_tone_step %.4f max 0.02\n", worstTone);
}

TEST_CASE("running output: full jumps in bundled kicks add less than the click limit", "[p5-par-002][running]") {
    // A kick has steps of its own far over the limit, so the measure is what the jump adds at -6 dBFS: the
    // step of got minus the kick with the gain worked out here.
    for (const char* id : {"zaag_01", "euphoric_01"}) {
        Preset p = wide(entry(id), -48.0f);
        Stream s(Way::Stored), high(Way::Stored);
        s.load(p);
        put(p, "master.gain", -14.0f); // nothing is limited, so the kick with a constant gain is the measure
        high.load(p);
        const int total = 24000;
        const auto loud = high.play({}, kOne, total);
        const float scale = 0.5f / std::max(largest(loud.left), largest(loud.right));
        double worst = 0.0;
        for (int at = 2000; at < 16000; at += 977) {
            const auto got = s.play(jump("master.gain", -48.0f, -14.0f, at), kOne, total);
            while (!s.engine->isIdle()) s.play({}, {}, 1024);
            s.values[hostSlot("master.gain")] = -48.0f;
            const std::size_t from = static_cast<std::size_t>(at + s.engine->latencySamples());
            // Largest change of the gain itself times the kick there.
            for (std::size_t i = from; i < from + 64; ++i) {
                const double had = static_cast<double>(got.left[i - 1]) , now = got.left[i];
                const double own = static_cast<double>(loud.left[i] - loud.left[i - 1]);
                const double added = scale * (std::abs(now - had) - std::abs(own));
                if (!(added <= worst)) worst = added;
            }
        }
        INFO(id);
        CHECK(worst < 0.02);
        std::printf("KM_READING gain_jump_%s_added %.4f max 0.02\n", id, worst);
    }
}

TEST_CASE("running output: full jumps of the width add no click", "[p5-par-002][running][width]") {
    struct Move {
        const char* key;
        float from, to;
    };
    double worst = 0.0;
    for (const char* id : {"zaag_01", "euphoric_01"})
        for (const Move m : {Move{"widener.width", 1.0f, 2.0f}, Move{"widener.width", 2.0f, 0.0f}, Move{"widener.freq", 500.0f, 16000.0f},
                             Move{"widener.freq", 16000.0f, 500.0f}, Move{"widener.lowBypass", 20.0f, 500.0f}, Move{"widener.lowBypass", 500.0f, 20.0f}}) {
            Preset p = wide(entry(id));
            put(p, "widener.width", 2.0f);
            put(p, "widener.freq", 500.0f);
            put(p, "widener.lowBypass", 20.0f);
            put(p, "monoBelow.freq", 50.0f);
            put(p, m.key, m.from);
            Stream s(Way::Stored), a(Way::Stored), b(Way::Stored);
            s.load(p);
            a.load(p);
            put(p, m.key, m.to);
            b.load(p);
            const auto first = a.play({}, kOne, 16000), second = b.play({}, kOne, 16000);
            const auto before = sideOf(first), after = sideOf(second);
            const double scale = 0.5 / std::max({largest(first.left), largest(first.right), largest(second.left), largest(second.right)});
            for (int at = 1500; at < 12000; at += 1499) {
                const auto got = sideOf(s.play(jump(m.key, m.from, m.to, at), kOne, 16000));
                while (!s.engine->isIdle()) s.play({}, {}, 1024);
                s.values[hostSlot(m.key)] = hostFromNormalised(hostParams()[hostSlot(m.key)], static_cast<float>(norm(m.key, m.from)));
                const auto from = static_cast<std::size_t>(at + s.engine->latencySamples());
                const double own = std::max(largestStep(before, from - 64, from + 400), largestStep(after, from - 64, from + 400));
                const double added = scale * (largestStep(got, from - 1, from + 200) - own);
                INFO(id << ", " << m.key << " to " << m.to << " at " << at);
                CHECK(added < 0.02);
                worst = std::max(worst, added);
            }
        }
    std::printf("KM_READING width_jump_added %.4f max 0.02\n", worst);
}

TEST_CASE("running output: points that stay where they are change no bit", "[p5-par-002][running]") {
    // The path with points and the one without must be one and the same as long as nothing moves: rolls, taken
    // kicks, fades, stereo.
    std::vector<Midi> roll;
    std::minstd_rand random(5);
    for (int at = 0; at < 40000; at += 100 + static_cast<int>(random() % 4000)) roll.push_back(noteOn(at, 29 + static_cast<int>(random() % 3), 60 + static_cast<int>(random() % 68)));
    for (const Way way : kWays)
        for (const float gain : {-14.0f, 5.0f}) {
            INFO(nameOf(way) << " at " << gain);
            const Preset p = wide(entry("zaag_01"), gain);
            Stream a(way), b(way);
            a.load(p, {29, 30, 31});
            b.load(p, {29, 30, 31});
            Automation still;
            for (const char* key : {"master.gain", "widener.width", "widener.freq", "widener.lowBypass", "monoBelow.freq"}) {
                auto& lane = still.lanes[hostSlot(key)];
                lane.before = hostToNormalised(hostParams()[hostSlot(key)], a.values[hostSlot(key)]);
                for (int x = 13; x < 48000; x += 97) lane.points.emplace_back(x, lane.before);
            }
            CHECK(firstDifference(a.play(still, roll, 48000), b.play({}, roll, 48000)) == -1);
        }
}

TEST_CASE("running output: the same song in every block size", "[p5-par-002][running]") {
    constexpr int kLength = 50000;
    std::minstd_rand random(11);
    const auto between = [&](int low, int high) { return low + static_cast<int>(random() % static_cast<unsigned>(high - low)); };
    std::vector<Midi> notes;
    for (int at = 50; at < kLength; at += between(300, 9000)) notes.push_back(noteOn(at, 29 + between(0, 3), between(70, 128)));
    const char* const keys[] = {"master.gain", "widener.width", "widener.freq", "widener.lowBypass", "monoBelow.freq"};
    for (const bool lines : {false, true}) {
        Automation song;
        for (const char* key : keys) {
            auto& lane = song.lanes[hostSlot(key)];
            double value = lane.before = 0.7;
            lane.points.emplace_back(0, value); // the first line begins here in every block size
            for (int at = between(1, 900); at < kLength; at += between(3, 3000)) {
                if (!lines) lane.points.emplace_back(at - 1, value);
                value = 0.001 * between(300, 1001);
                lane.points.emplace_back(at, value);
                ++at;
            }
        }
        for (const Way way : kWays)
            for (const char* id : {"zaag_01", "uptempo_01"}) {
                Preset p = wide(entry(id));
                for (const char* key : keys) put(p, key, hostFromNormalised(hostParams()[hostSlot(key)], 0.7f));
                const auto run = [&](int block) {
                    Stream s(way);
                    s.load(p, {29, 30, 31});
                    return s.play(song, notes, kLength, block);
                };
                const auto want = run(1);
                for (const int block : {16, 64, 128, 1024}) {
                    const auto got = run(block);
                    INFO(nameOf(way) << ", " << id << (lines ? ", lines" : ", jumps") << ", blocks of " << block);
                    if (!lines) {
                        CHECK(firstDifference(got, want) == -1);
                        continue;
                    }
                    // A point on the block's end is rounded, so the value is one display step off at the most.
                    double worst = 0.0;
                    for (std::size_t i = 0; i < want.left.size(); ++i) {
                        const double off = std::max(std::abs(static_cast<double>(got.left[i]) - want.left[i]), std::abs(static_cast<double>(got.right[i]) - want.right[i]));
                        if (!(off <= worst)) worst = off;
                    }
                    CHECK(worst <= 0.004);
                }
            }
    }
}

TEST_CASE("running output: the same song in odd blocks at every rate", "[p5-par-002][running]") {
    // Jumps closer together than the ramp and the stage's delay are long, notes on them, the side coming and going.
    constexpr int kLength = 24000;
    for (const double sr : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        std::minstd_rand random(static_cast<unsigned>(sr));
        const auto between = [&](int low, int high) { return low + static_cast<int>(random() % static_cast<unsigned>(high - low)); };
        Automation song;
        std::vector<Midi> notes{noteOn(0)};
        Preset p = wide(entry("zaag_01"));
        for (const char* key : {"master.gain", "widener.width", "widener.freq", "widener.lowBypass", "monoBelow.freq"}) {
            put(p, key, hostFromNormalised(hostParams()[hostSlot(key)], 0.4f));
            auto& lane = song.lanes[hostSlot(key)];
            double value = lane.before = 0.4;
            for (int at = between(1, 900); at < kLength; at += between(2, random() % 4 == 0 ? 3000 : 90)) {
                lane.points.emplace_back(at - 1, value);
                value = 0.001 * between(250, 1001);
                lane.points.emplace_back(at, value);
                if (random() % 40 == 0) notes.push_back(noteOn(at + between(-3, 4), 29 + between(0, 2)));
                ++at;
            }
        }
        std::sort(notes.begin(), notes.end(), [](const Midi& a, const Midi& b) { return a.at < b.at; });
        const auto run = [&](int block) {
            Stream s(Way::Stored, sr);
            s.load(p, {29, 30});
            return s.play(song, notes, kLength, block);
        };
        const auto want = run(1);
        for (const int block : {7, 333, 1000}) {
            INFO(sr << " in blocks of " << block << ", " << notes.size() << " notes");
            CHECK(firstDifference(run(block), want) == -1);
        }
    }
}

TEST_CASE("running output: one point at the first sample of a block counts", "[p5-par-002][running]") {
    // Many hosts send no more than that. The block has one value, and the kick that sounds moves to it.
    const auto slot = hostSlot("master.gain");
    Preset p = entry("zaag_01");
    put(p, "master.gain", -6.0f);
    Stream s(Way::Live), two(Way::Live);
    s.load(p);
    two.load(p);
    Automation a;
    a.lanes[slot] = {norm("master.gain", -6.0f), {{4096, norm("master.gain", -20.0f)}}};
    // Cut by hand: no line before the point, only the point.
    const auto head = s.play({}, kOne, 4096);
    Automation tail;
    tail.lanes[slot] = {norm("master.gain", -6.0f), {{0, norm("master.gain", -20.0f)}}};
    const auto rest = s.play(tail, {}, 4096);
    const auto want = two.play(jump("master.gain", -6.0f, -20.0f, 4096), kOne, 8192);
    for (std::size_t i = 0; i < 4096; ++i) {
        REQUIRE(head.left[i] == want.left[i]);
        REQUIRE(rest.left[i] == want.left[4096 + i]);
    }
    CHECK(rms(rest.left, 1000, 4000) > 0.0);
}

TEST_CASE("running output: a knob does not reach a sounding kick, also beside points of another value", "[p5-par-002][running]") {
    for (const Way way : {Way::Live, Way::Stored}) {
        INFO(nameOf(way));
        Stream a(way), b(way);
        const Preset p = wide(entry("zaag_01"));
        a.load(p);
        b.load(p);
        // Knobs of the window: gain and frequency. Then the host moves the width.
        a.between[2048] = [](Stream& s) {
            s.values[hostSlot("master.gain")] = -3.0f;
            s.values[hostSlot("widener.freq")] = 9000.0f;
        };
        const auto song = jump("widener.width", 1.5f, 1.9f, 3333);
        CHECK(firstDifference(a.play(song, kOne, 9000), b.play(song, kOne, 9000)) == -1);
        // Points of the gain itself: the kick moves where they move, not at the start of their block.
        Stream c(way), d(way);
        c.load(p);
        d.load(p);
        c.between[2048] = [](Stream& s) { s.values[hostSlot("master.gain")] = -3.0f; };
        const auto got = c.play(jump("master.gain", -3.0f, -25.0f, 3333), kOne, 9000), want = d.play({}, kOne, 9000);
        const auto first = firstDifference(got, want);
        CHECK(first >= 3333 + c.engine->latencySamples());
        CHECK(first <= 3334 + c.engine->latencySamples());
    }
}

TEST_CASE("running output: a macro moves its targets in the sounding kick, and only those that may", "[p5-par-002][running][macros]") {
    Preset p = wide(entry("zaag_01"));
    p.macros = MacroSet{};
    Macro m("Out");
    REQUIRE(m.addTarget({pid::kMasterGain, -20.0f, -8.0f, 0.0f}));
    REQUIRE(m.addTarget({pid::fx(pid::Fx::Widener, pid::kWidenerWidth), 1.2f, 1.8f, 0.4f}));
    REQUIRE(m.addTarget({pid::kTuneCents, -50.0f, 0.0f, 0.0f}));
    Macro n("Also");
    REQUIRE(n.addTarget({pid::kMasterGain, 0.0f, -4.0f, 0.0f})); // adds to the first
    REQUIRE(p.macros.add(m));
    REQUIRE(p.macros.add(n));
    put(p, "macro1", 1.0f);
    put(p, "macro2", 0.0f);
    for (const Way way : kWays) {
        INFO(nameOf(way));
        const int at = 3000;
        Stream byMacro(way), direct(way);
        byMacro.load(p);
        // The same values without macros. The kick keeps the pitch of its note.
        const auto effective = [&](float one, float two) {
            Preset q = p;
            put(q, "macro1", one);
            put(q, "macro2", two);
            ParamValues v;
            applyMacros(p.macros, q.values, v);
            return v;
        };
        Preset plain = p;
        plain.values = effective(1.0f, 0.0f);
        plain.macros = MacroSet{};
        direct.load(plain);
        Automation both = jump("macro1", 1.0f, 0.25f, at);
        both.lanes[hostSlot("macro2")] = {0.0, {{at - 1, 0.0}, {at, 0.5}}};
        const auto id = pid::fx(pid::Fx::Widener, pid::kWidenerWidth);
        const ParamValues to = effective(0.25f, 0.5f), from = effective(1.0f, 0.0f);
        Automation same = jump("master.gain", from.get(pid::kMasterGain), to.get(pid::kMasterGain), at);
        same.lanes.merge(jump("widener.width", from.get(id), to.get(id), at).lanes);
        const auto got = byMacro.play(both, kOne, 9000), want = direct.play(same, kOne, 9000);
        CHECK(largest(got.left) > 0.05f);
        CHECK(firstDifference(got, direct.play({}, kOne, 9000)) != -1); // it moved
        double worst = 0.0;
        for (std::size_t i = 0; i < got.left.size(); ++i) {
            const double off = std::max(std::abs(static_cast<double>(got.left[i]) - want.left[i]), std::abs(static_cast<double>(got.right[i]) - want.right[i]));
            if (!(off <= worst)) worst = off;
        }
        CHECK(worst <= 0.0008); // one display step of each
    }
}

TEST_CASE("running output: a note at the jump has the new value whole", "[p5-par-002][running]") {
    for (const Way way : kWays)
        for (const int late : {-1, 0, 1, 40}) { // the note against the jump
            INFO(nameOf(way) << ", note " << late);
            const int at = 5000, note = at + late, total = 14000;
            Preset p = wide(entry("zaag_01"));
            Stream moved(way), next(way);
            moved.load(p);
            put(p, "master.gain", -26.0f);
            put(p, "widener.width", 1.9f);
            next.load(p);
            Automation a = jump("master.gain", -14.0f, -26.0f, at);
            a.lanes.merge(jump("widener.width", 1.5f, 1.9f, at).lanes);
            const auto got = moved.play(a, {noteOn(0), noteOn(note)}, total);
            const auto want = next.play({}, {noteOn(0), noteOn(note)}, total);
            // Once the old kick has faded out (5 ms at the most), and with it the ramp.
            const auto from = static_cast<std::size_t>(note + 75 + 240 + 64);
            // The side also carries what the filters keep of the louder kick before, for 100 ms.
            double mid = 0.0, all = 0.0;
            for (std::size_t i = from; i < got.left.size(); ++i) {
                const double l = static_cast<double>(got.left[i]) - want.left[i], r = static_cast<double>(got.right[i]) - want.right[i];
                if (!(std::abs(l + r) <= mid)) mid = std::abs(l + r);
                if (i > from + 4800 && !(std::max(std::abs(l), std::abs(r)) <= all)) all = std::max(std::abs(l), std::abs(r));
            }
            CHECK(mid <= 1e-6);
            CHECK(all <= 2e-5);
            // Never louder than the louder of the two kicks: nothing overshoots in between.
            CHECK(largest(got.left, static_cast<std::size_t>(at), static_cast<std::size_t>(at + 600)) < 2.0f * gainOf(-14.0f) * 1.7f);
        }
}

TEST_CASE("running output: a second jump inside the ramp of the first begins at its sample too", "[p5-par-002][running]") {
    for (const char* key : {"master.gain", "widener.width", "widener.freq", "widener.lowBypass"})
        for (const int later : {1, 7, 23, 40, 63}) {
            INFO(key << ", " << later << " samples later");
            const int at = 3000;
            const auto& param = hostParams()[hostSlot(key)];
            const double a = 0.6, b = 0.75, c = 0.65; // under 0 dB
            Preset p = wide(entry("zaag_01"));
            put(p, key, hostFromNormalised(param, static_cast<float>(a)));
            if (std::string_view(key) == "widener.lowBypass") put(p, "monoBelow.freq", 50.0f);
            Stream one(Way::Stored), two(Way::Stored);
            one.load(p);
            two.load(p);
            Automation first, both;
            first.lanes[hostSlot(key)] = {a, {{at - 1, a}, {at, b}}};
            both.lanes[hostSlot(key)] = {a, {{at - 1, a}, {at, b}, {at + later - 1, b}, {at + later, c}}};
            const auto want = one.play(first, kOne, 6000), got = two.play(both, kOne, 6000);
            const int heard = at + later + two.engine->latencySamples();
            if (std::string_view(key) == "master.gain") {
                CHECK(firstDifference(got, want) >= heard);
                CHECK(firstDifference(got, want) <= heard + 1);
                continue;
            }
            // The width goes in straight pieces, and one that is cut short differs from a whole one by a trace.
            double early = 0.0, late = 0.0;
            for (int i = 0; i < heard + 16; ++i) {
                const double off = std::abs(static_cast<double>(got.left[static_cast<std::size_t>(i)]) - want.left[static_cast<std::size_t>(i)]);
                double& most = i < heard ? early : late;
                if (!(off <= most)) most = off;
            }
            CHECK(late > 0.0);
            CHECK(early <= 0.1 * late);
        }
}

TEST_CASE("running output: the width moves right after a note has set it", "[p5-par-002][running][width]") {
    // The note's own change is still on its way through the stage, or fading. A point that hardly moves the
    // width must hardly change anything, and nothing at all before its sample.
    for (const int after : {0, 5, 30, 36, 50, 120, 170, 230}) {
        INFO("the point " << after << " samples after the note");
        const int note = 4000, at = note + after;
        Stream plain(Way::Stored), moved(Way::Stored);
        const Preset p = wide(entry("zaag_01"));
        for (Stream* s : {&plain, &moved}) {
            s->load(p);
            s->between[128 * 31] = [](Stream& x) { // knobs, for the next note
                x.values[hostSlot("widener.width")] = 1.1f;
                x.values[hostSlot("widener.freq")] = 6000.0f;
            };
        }
        const std::vector<Midi> notes{noteOn(0), noteOn(note)};
        const auto want = plain.play({}, notes, 9000), got = moved.play(jump("widener.width", 1.1f, 1.102f, at), notes, 9000);
        const auto differs = firstDifference(got, want);
        CHECK(differs >= at + moved.engine->latencySamples());
        double worst = 0.0;
        for (std::size_t i = 0; i < want.left.size(); ++i) {
            const double off = std::abs(static_cast<double>(got.left[i]) - want.left[i]);
            if (!(off <= worst)) worst = off;
        }
        CHECK(worst > 0.0);
        CHECK(worst < 0.002);
    }
}

TEST_CASE("running output: a note in or behind the ramp does not hold the width up", "[p5-par-002][running][width]") {
    // Only the level of the side moves, so from the end of the ramp on it is the side of kicks that had the new
    // width all along, wherever the note is.
    for (const int late : {-20, 0, 20, 63, 64, 66, 80, 99, 101, 115, 117, 140}) {
        INFO("note " << late);
        const int at = 5000;
        Preset p = wide(entry("zaag_01"));
        Stream moved(Way::Stored), next(Way::Stored);
        moved.load(p);
        put(p, "widener.width", 1.9f);
        next.load(p);
        const std::vector<Midi> notes{noteOn(0), noteOn(at + late)};
        // A note takes up what is left of the change with its own fade of 3 ms, to the end of a straight piece.
        const auto got = moved.play(jump("widener.width", 1.5f, 1.9f, at), notes, 9000), want = next.play({}, notes, 9000);
        const int end = at + (late >= 0 && late < 64 ? late + 144 + 16 : 64) + moved.engine->latencySamples();
        double worst = 0.0;
        for (std::size_t i = static_cast<std::size_t>(end); i < got.left.size(); ++i) {
            const double off = std::abs(static_cast<double>(got.left[i]) - want.left[i]);
            if (!(off <= worst)) worst = off;
        }
        CHECK(worst <= 1e-6);
    }
}

TEST_CASE("running output: a kick taken from its player in the ramp ends without a step", "[p5-par-002][running]") {
    // Four kicks inside one fade: the fourth takes a player, whose rest is played out ahead with the gain of
    // its samples. The tone starts at zero, so every step is the ramp's or a fault.
    for (const Way way : {Way::Live, Way::Stored})
        for (int take = -20; take <= 90; take += 11) {
            INFO(nameOf(way) << ", taken " << take << " samples after the jump");
            const int at = 9000 - take;
            Stream s(way);
            s.load(tone(0.0f, -6.02f), {31});
            const std::vector<Midi> notes{noteOn(0, 31), noteOn(8910, 31), noteOn(8955, 31), noteOn(9000, 31)};
            const auto got = s.play(jump("master.gain", 0.0f, -48.0f, at), notes, 10000);
            CHECK(largestStep(got.left, 8800, 9400) < 0.02);
        }
}

TEST_CASE("running output: a stored kick keeps its level when it gets its smoothing stage", "[p5-par-002][running]") {
    // From just under 0 dB to just over it, all through a hot kick. A stage filled wrongly sees a peak that is
    // not there and turns the kick down for as long as its release lasts.
    for (const char* id : {"zaag_01", "uptempo_01"}) {
        INFO(id);
        Preset p = entry(id);
        put(p, "master.gain", -0.01f);
        Stream s(Way::Stored), same(Way::Stored);
        s.load(p);
        same.load(p);
        const auto want = same.play({}, kOne, 12000);
        double least = 10.0;
        for (int at = 1000; at < 9000; at += 173) {
            const auto got = s.play(jump("master.gain", -0.01f, 0.01f, at), kOne, 12000);
            while (!s.engine->isIdle()) s.play({}, {}, 1024);
            s.values[hostSlot("master.gain")] = -0.01f;
            for (std::size_t i = static_cast<std::size_t>(at); i < want.left.size(); ++i)
                if (std::abs(want.left[i]) > 0.2f) least = std::min(least, static_cast<double>(got.left[i]) / want.left[i]);
        }
        CHECK(least > 0.975);
    }
}

TEST_CASE("running output: points beside a load that is not written yet do not play the new macros", "[p5-par-002][running]") {
    // The new preset maps macro 1 to the gain. The host still has the old value of the knob, and moves it, while
    // the preset's stands in front of it: the sounding kick hears neither.
    Stream a(Way::Live), b(Way::Live);
    const Preset p = wide(entry("zaag_01"));
    a.load(p);
    b.load(p);
    Preset q = p;
    q.macros = MacroSet{};
    Macro m("Gain");
    REQUIRE(m.addTarget({pid::kMasterGain, -40.0f, 0.0f, 0.0f}));
    REQUIRE(q.macros.add(m));
    put(q, "macro1", 0.9f);
    const LoadPlan plan = Session::planOf(q);
    a.between[2048] = [&](Stream& s) { REQUIRE(s.loader->load(plan.snapshot, s.values.data())); }; // hostValuesWritten() comes later
    Automation still;
    const auto slot = hostSlot("macro1");
    const double old = hostToNormalised(hostParams()[slot], a.values[slot]);
    REQUIRE(old != 0.2);
    still.lanes[slot] = {old, {}};
    for (int x = 2060; x < 4000; x += 128) // away and back inside a block: at its end the knob is where it was
        for (const auto& [d, v] : {std::pair{0, old}, std::pair{1, 0.2}, std::pair{40, 0.2}, std::pair{41, old}}) still.lanes[slot].points.emplace_back(x + d, v);
    CHECK(firstDifference(a.play(still, kOne, 4096), b.play({}, kOne, 4096)) == -1);
}

TEST_CASE("running output: a line that goes on behind the last kick lets the engine rest", "[p5-par-002][running]") {
    // A value on every sample, so that every cutting gives the engine the same ones. The second kick starts from
    // silence, whatever the line did meanwhile, and so it is the same in every cutting.
    constexpr int kSecond = 60000, kTotal = 72000;
    for (const Way way : {Way::Stored, Way::Live})
        for (const char* key : {"widener.width", "widener.freq", "widener.lowBypass", "master.gain"}) {
            INFO(nameOf(way) << ", " << key);
            const auto slot = hostSlot(key);
            const auto stair = [](int x) { // up and down by 1/4096 per sample; the width crosses 1, where the side ends
                const int k = x % 4096;
                return 0.25 + static_cast<double>(k < 2048 ? k : 4096 - k) / 4096.0;
            };
            Automation line;
            line.lanes[slot].before = stair(0);
            for (int x = 1; x < kTotal; ++x) line.lanes[slot].points.emplace_back(x, stair(x));
            Preset p = wide(entry("zaag_01"));
            put(p, key, hostFromNormalised(hostParams()[slot], static_cast<float>(stair(0))));
            const auto run = [&](int block) {
                Stream s(way);
                s.load(p);
                std::vector<int> rests; // the engine's state before each block of the last quarter in front of the second kick
                for (int pos = 0; pos < kTotal; pos += block)
                    if (pos > 45000 && pos <= kSecond) s.between[pos] = [&rests](Stream& at) { rests.push_back(at.engine->isIdle() ? 1 : 0); };
                Pair out = s.play(line, {noteOn(0), noteOn(kSecond)}, kTotal, block);
                CHECK(rests.size() > 10);
                CHECK(std::all_of(rests.begin(), rests.end(), [](int v) { return v == 1; }));
                return out;
            };
            const auto want = run(128);
            CHECK(*std::max_element(want.left.begin() + kSecond, want.left.end()) > 0.1f);
            for (const int block : {441, 512, 1000}) {
                INFO("blocks of " << block);
                CHECK(firstDifference(run(block), want) == -1);
            }
        }
}

TEST_CASE("running output: a knob after a dip, then points that only repeat it", "[p5-par-002][running]") {
    // That the gain has moved counts for its own block only. In a later one the host says nothing new, so the
    // kick must not take up the knob.
    for (const Way way : {Way::Live, Way::Stored}) {
        INFO(nameOf(way));
        Preset p = wide(entry("zaag_01"));
        put(p, "master.gain", -6.0f);
        Stream a(way), b(way);
        a.load(p);
        b.load(p);
        const auto slot = hostSlot("master.gain");
        Automation dip;
        const double from = norm("master.gain", -6.0f), to = norm("master.gain", -20.0f), knob = norm("master.gain", -3.0f);
        dip.lanes[slot] = {from, {{1999, from}, {2000, to}, {2400, to}, {2401, from}}};
        CHECK(firstDifference(a.play(dip, kOne, 4096), b.play(dip, kOne, 4096)) == -1);
        a.values[slot] = -3.0f;
        Automation repeat;
        repeat.lanes[slot] = {knob, {{600, knob}, {640, knob}, {900, knob}}};
        // The block in which it moves again: not before its sample.
        repeat.lanes[slot].points.insert(repeat.lanes[slot].points.end(), {{3000, knob}, {3001, to}});
        const auto got = a.play(repeat, {}, 5000, 1000), want = b.play({}, {}, 5000);
        CHECK(largest(want.left) > 0.05f);
        const auto first = firstDifference(got, want);
        CHECK(first >= 3001 + a.engine->latencySamples());
        CHECK(first <= 3002 + a.engine->latencySamples());
    }
}

TEST_CASE("running output: a note on every sample of a block with a jump", "[p5-par-002][running]") {
    // The first example of the feature, at every offset: from sample 77 on the new value, before it the old one.
    const auto slot = hostSlot("tune.cents"); // the preset has no tail to hear
    const float a = 0.25f, b = 0.75f;
    for (const Way way : {Way::Live, Way::Offline}) {
        Stream s(way), old(way), fresh(way);
        for (Stream* x : {&s, &old, &fresh}) x->load(wide(entry("zaag_01")));
        old.values[slot] = hostFromNormalised(hostParams()[slot], a);
        fresh.values[slot] = hostFromNormalised(hostParams()[slot], b);
        const auto rest = [](Stream& x) {
            while (!x.engine->isIdle()) x.play({}, {}, 1024);
        };
        CHECK(firstDifference(old.play({}, {noteOn(0)}, 2048), fresh.play({}, {noteOn(0)}, 2048)) != -1); // it can be heard
        rest(old);
        rest(fresh);
        for (int offset = 0; offset < 128; ++offset) {
            INFO(nameOf(way) << ", offset " << offset);
            s.values[slot] = hostFromNormalised(hostParams()[slot], a);
            Automation jumps;
            jumps.lanes[slot] = {a, {{76, a}, {77, b}}};
            Stream& like = offset < 77 ? old : fresh;
            CHECK(firstDifference(s.play(jumps, {noteOn(offset)}, 2048), like.play({}, {noteOn(offset)}, 2048)) == -1);
            rest(s);
            rest(like);
        }
    }
}

TEST_CASE("running output: moving points allocate nothing on the audio thread", "[p5-par-002][running]") {
    Automation all;
    for (const char* key : {"master.gain", "widener.width", "widener.freq", "widener.lowBypass", "monoBelow.freq", "tune.cents"}) {
        auto& lane = all.lanes[hostSlot(key)];
        lane.before = 0.3;
        for (int x = 40; x < 20000; x += 97) lane.points.emplace_back(x, x % 2 == 0 ? 0.3 : 0.8);
    }
    for (const Way way : {Way::Live, Way::Stored}) {
        Stream s(way);
        s.load(wide(entry("zaag_01")));
        const long allocations = audioThreadAllocations(), frees = audioThreadDeallocations();
        (void)s.play(all, {noteOn(0), noteOn(5000), noteOn(5400), noteOn(5800), noteOn(6200)}, 20000);
        CHECK(audioThreadAllocations() == allocations);
        CHECK(audioThreadDeallocations() == frees);
    }
}

TEST_CASE("running output: a dip that ends on the sample of a note", "[p5-par-002][running]") {
    // The value comes back to exactly the one before the block, on the sample where a note cuts the block. The
    // kick that fades out there has to come back too, as it does in blocks of one sample.
    const int block = 128, start = 128 * 40;
    for (const Way way : {Way::Live, Way::Stored, Way::Offline})
        for (const char* key : {"master.gain", "widener.width", "widener.freq", "macro1"}) {
            Preset p = wide(entry("zaag_01"));
            put(p, "master.gain", -6.0f);
            if (std::string_view(key) == "macro1") {
                p.macros = MacroSet{};
                Macro m("Gain");
                REQUIRE(m.addTarget({pid::kMasterGain, -36.0f, -6.0f, 0.0f}));
                REQUIRE(p.macros.add(m));
                put(p, "macro1", 1.0f);
            }
            const auto slot = hostSlot(key);
            const auto index = ParamRegistry::instance().indexOf(key);
            const double from = norm(key, p.values.at(*index)), to = from > 0.5 ? from - 0.4 : from + 0.4;
            for (const int dip : {5, 40}) // with and without a note between the dip and its end
                for (const std::vector<Midi>& notes : {std::vector<Midi>{noteOn(0), noteOn(start + 90)},
                                                       std::vector<Midi>{noteOn(0), noteOn(start + 30), noteOn(start + 90)}}) {
                    INFO(nameOf(way) << ", " << key << ", dip at " << dip << ", " << notes.size() << " notes");
                    Automation a;
                    a.lanes[slot] = {from, {{start + dip - 1, from}, {start + dip, to}, {start + 89, to}, {start + 90, from}}};
                    const auto run = [&](int size) {
                        Stream s(way);
                        s.load(p);
                        return s.play(a, notes, start + 3000, size);
                    };
                    const auto want = run(1);
                    CHECK(firstDifference(run(block), want) == -1);
                    CHECK(firstDifference(run(1000), want) == -1);
                }
        }
}

TEST_CASE("running output: dense moves in a fast roll stay finite and under the ceiling", "[p5-par-002][running]") {
    for (const Way way : {Way::Live, Way::Stored})
        for (const double sr : {44100.0, 48000.0, 192000.0}) {
            INFO(nameOf(way) << " at " << sr);
            std::minstd_rand random(9);
            const auto between = [&](int low, int high) { return low + static_cast<int>(random() % static_cast<unsigned>(high - low)); };
            std::vector<Midi> roll;
            for (int at = 0; at < 30000; at += between(1, 1200)) roll.push_back(noteOn(at, 29 + between(0, 3), between(40, 128)));
            Automation wild;
            for (const char* key : {"master.gain", "widener.width", "widener.freq", "widener.lowBypass", "monoBelow.freq"}) {
                auto& lane = wild.lanes[hostSlot(key)];
                lane.before = 0.5;
                for (int at = between(0, 50); at < 30000; at += between(1, 90)) lane.points.emplace_back(at, 0.001 * between(0, 1001));
            }
            Stream s(way, sr);
            s.load(wide(entry("uptempo_01")), {29, 30, 31});
            const auto got = s.play(wild, roll, 32768, 333);
            for (const auto* x : {&got.left, &got.right})
                for (std::size_t i = 0; i < x->size(); ++i)
                    if (!(std::abs((*x)[i]) <= 1.0f)) FAIL("sample " << i << " is " << (*x)[i]);
            CHECK(truePeakDb(got.left) <= 0.0);
            CHECK(truePeakDb(got.right) <= 0.0);
        }
}

TEST_CASE("running output: a preset load beside points leaves the sounding kick alone", "[p5-par-002][running]") {
    // The load brings another gain and width. The kick keeps its own until the host sends the next point.
    for (const bool half : {false, true}) {
        INFO("half " << half);
        Stream a(Way::Live), b(Way::Live);
        const Preset p = wide(entry("zaag_01"));
        a.load(p);
        b.load(p);
        Preset q = wide(entry("uptempo_01"), 3.0f);
        put(q, "widener.width", 1.1f);
        const LoadPlan plan = Session::planOf(q);
        a.between[2048] = [&](Stream& s) {
            if (half) HalfLoad::begin(*s.loader, plan.snapshot, s.values.data());
            else REQUIRE(s.loader->load(plan.snapshot, s.values.data()));
        };
        const auto still = jump("tail.level", 0.0f, 0.0f, 2100); // a point of a value that belongs to the note
        CHECK(firstDifference(a.play(still, kOne, 6000), b.play(still, kOne, 6000)) == -1);
        if (half) HalfLoad::finish(*a.loader, plan.snapshot);
    }
}
