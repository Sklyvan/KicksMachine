// P5-PLG-004: versioned state (docs/contracts/P5-PLG-004.md, D-485, D-540 to D-544). A saved set gives the
// same preset name, the same knobs and the same samples in a new instance, also when a later release
// ships another preset under that name; version 1 states still load; bad input changes nothing.
//
// Instance does what the plugin's glue does around a SessionController. The built plugin itself is
// checked by km_plugin_probe --state-roundtrip.

#include "CacheHost.h"
#include "EngineHost.h"
#include "LimiterSplitStages.h"
#include "PresetCorpus.h"
#include "RetiredPresets.h"
#include "Sha256.h"

#include "engine/BundledPresets.h"
#include "engine/Json.h"
#include "engine/PluginState.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"
#include "engine/RenderKey.h"
#include "engine/Session.h"
#include "engine/SessionController.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <random>
#include <span>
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

const ParamRegistry& reg() { return ParamRegistry::instance(); }

/// The bundled presets and the retired ones.
const PresetCatalog& shipped() {
    static const PresetCatalog catalogue(testPresets());
    return catalogue;
}

/// Engine, loader, controller and host parameters, wired as the glue wires them.
class Instance {
public:
    explicit Instance(const PresetCatalog& catalogue = shipped(), double rate = 48000.0, int maxBlock = 1024,
                      RenderExecutor* executor = nullptr)
        : engine(std::make_unique<KickEngine>(executor)), loader(*engine), controller(loader, catalogue,
                                      {[this](float* v) { read(v); },
                                       [this](const float* v, SessionController::Write how) { write(v, how); }}) {
        for (std::size_t i = 0; i < hostParams().size(); ++i) host[i] = reg()[hostParams()[i].index].def;
        if (rate > 0.0) REQUIRE(engine->prepare(rate, maxBlock));
    }

    void set(std::string_view key, float value) { host[hostSlot(key)] = value; }

    std::vector<float> block(std::size_t n, const std::vector<MidiEvent>& events = {}) {
        std::vector<float> out(n), values(kMaxAutomatable);
        const AudioThreadScope audio;
        loader.beginBlock();
        read(values.data());
        loader.processBlock(out.data(), n, values.data(), 150.0, events.data(), events.size());
        return out;
    }

    /// F1 at full velocity, A1 at 64, C2 at 1.
    std::vector<float> kicks(std::size_t blockSize = 128) {
        constexpr std::int64_t gap = 9600;
        const std::vector<Midi> notes{noteOn(0, 29, 127), noteOn(gap, 33, 64), noteOn(2 * gap, 36, 1)};
        std::vector<float> out;
        for (std::int64_t at = 0; at < 3 * gap;) {
            const auto n = std::min<std::int64_t>(static_cast<std::int64_t>(blockSize), 3 * gap - at);
            std::vector<MidiEvent> events;
            for (const Midi& m : notes)
                if (m.at >= at && m.at < at + n) events.push_back(noteAt(static_cast<int>(m.at - at), m.data1, m.data2));
            const auto part = block(static_cast<std::size_t>(n), events);
            out.insert(out.end(), part.begin(), part.end());
            at += n;
        }
        return out;
    }

    /// The values the next note plays.
    ParamValues effective() {
        block(0);
        return engine->effectiveValues();
    }

    std::unique_ptr<KickEngine> engine;
    PresetLoader loader;
    std::array<std::atomic<float>, kMaxAutomatable> host{};
    std::function<void()> duringWrite; ///< called half way through
    int gestures = 0, silent = 0;
    std::atomic<std::uint64_t> handovers{0};  ///< odd while a restore of a marked thread is in PresetLoader::load()
    inline static thread_local bool restoring = false;
    SessionController controller;

private:
    void read(float* v) {
        if (restoring) ++handovers;
        for (std::size_t i = 0; i < hostParams().size(); ++i) v[i] = host[i].load(std::memory_order_relaxed);
    }
    void write(const float* v, SessionController::Write how) {
        if (restoring) ++handovers;
        ++(how == SessionController::Write::Gestures ? gestures : silent);
        for (std::size_t i = 0; i < hostParams().size(); ++i) {
            if (i == hostParams().size() / 2 && duringWrite) duringWrite();
            host[i].store(v[i], std::memory_order_relaxed);
        }
    }
};

std::string hashOf(const std::vector<float>& x) { return sha256Hex(x.data(), x.size() * sizeof(float)); }

std::string differing(const ParamValues& got, const ParamValues& want) {
    std::string out;
    for (std::size_t i = 0; i < reg().size(); ++i)
        if (got.at(i) != want.at(i) && out.size() < 200)
            out += reg()[i].key + "=" + std::to_string(got.at(i)) + " (want " + std::to_string(want.at(i)) + ") ";
    return out;
}

/// One note from silence.
std::vector<float> hit(Instance& x) {
    x.engine->reset();
    std::vector<float> out;
    for (int i = 0; i < 40; ++i) {
        const auto part = x.block(256, i == 0 ? std::vector<MidiEvent>{noteAt(0, 29, 127)} : std::vector<MidiEvent>{});
        out.insert(out.end(), part.begin(), part.end());
    }
    return out;
}

/// Any preset, whatever the catalogue holds.
void put(Instance& instance, const Preset& preset, std::string id = "some_preset") {
    REQUIRE(instance.controller.restore(saveState({std::move(id), preset})).ok);
}

struct Named {
    std::string name;
    Preset preset;
};

/// Init, the fixtures, the shipped presets and the starter macros of every style.
std::vector<Named> namedPresets() {
    std::vector<Named> out{{"init", Preset{}}};
    for (const auto& files : {listJson(fixtureDir()), presetFiles()})
        for (const auto& path : files) {
            Named n{path.stem().string(), {}};
            REQUIRE(loadPresetFile(path, n.preset).ok);
            out.push_back(std::move(n));
        }
    REQUIRE(out.size() > 20);
    for (const auto& style : styles()) {
        Named n{std::string("macros of ") + style.id, {}};
        n.preset.meta.style = style.id;
        n.preset.macros = styleMacros(style.id);
        out.push_back(std::move(n));
    }
    return out;
}

Preset seeded(std::uint32_t seed) {
    std::mt19937 rng(seed);
    auto unit = [&] { return static_cast<float>(rng() % 1000001u) / 1000000.0f; };
    Preset p;
    p.meta.name = "Kick \xC3\xA9\xE2\x82\xAC \"" + std::to_string(seed) + "\"";
    p.meta.description = "line one\nline two\t\xF0\x9F\xA5\x81";
    p.meta.tags = {"a b", "\xC3\xBC"};
    p.meta.verified = rng() % 2 == 0;
    for (std::size_t i = 0; i < reg().size(); ++i) // off the display step
        p.values.setAt(i, fromNormalised(reg()[i], unit()));
    const auto list = hostParams();
    for (std::size_t m = 0; m < rng() % 9; ++m) {
        Macro macro("Knob " + std::to_string(m));
        for (std::size_t t = 0; t < rng() % 9; ++t) {
            const ParamSpec& spec = reg()[list[rng() % list.size()].index];
            if (isMacroParam(spec.id)) continue;
            macro.addTarget({spec.id, fromNormalised(spec, unit()), fromNormalised(spec, unit()), 2.0f * unit() - 1.0f});
        }
        p.macros.add(macro);
    }
    for (std::size_t g = 0; g < pid::kNumShaperGroups; ++g) {
        std::vector<CurvePoint> points(rng() % 65);
        for (auto& c : points) c = {2.0f * unit() - 1.0f, 8.0f * unit() - 4.0f, 2.0f * unit() - 1.0f};
        std::sort(points.begin(), points.end(), [](const auto& a, const auto& b) { return a.x < b.x; });
        p.curves.set(g, points);
    }
    return p;
}

bool same(const MacroSet& a, const MacroSet& b) {
    bool equal = a.count == b.count;
    for (std::size_t m = 0; m < a.macros.size(); ++m) {
        const Macro &x = a.macros[m], &y = b.macros[m];
        equal = equal && x.nameBuf == y.nameBuf && x.targetCount == y.targetCount;
        for (std::size_t t = 0; t < x.targets.size(); ++t) {
            const MacroTarget &p = x.targets[t], &q = y.targets[t];
            equal = equal && p.param == q.param && p.from == q.from && p.to == q.to && p.curve == q.curve;
        }
    }
    return equal;
}
bool same(const CurveSet& a, const CurveSet& b) {
    bool equal = a.count == b.count;
    for (std::size_t g = 0; g < a.points.size(); ++g)
        for (std::size_t i = 0; i < kMaxCurvePoints; ++i) {
            const CurvePoint &p = a.points[g][i], &q = b.points[g][i];
            equal = equal && p.x == q.x && p.y == q.y && p.tension == q.tension;
        }
    return equal;
}

/// States saved by earlier releases (P5-PAR-005 row 4).
std::filesystem::path stateDir() { return std::filesystem::path(KM_FROZEN_DIR) / "state"; }

std::string bytesOf(const std::filesystem::path& path) {
    INFO("cannot read " << path.filename().string());
    std::ifstream f(path, std::ios::binary);
    REQUIRE(f);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

/// A version 1 block around an XML text.
std::string v1(const std::string& xml) {
    std::string out = "VC2!";
    for (int i = 0; i < 4; ++i) out += static_cast<char>((xml.size() >> (8 * i)) & 0xFFu);
    return out + xml + '\0';
}

} // namespace

TEST_CASE("save, load, save is byte-identical", "[p5-plg-004][engine]") {
    auto check = [](const std::string& name, const Preset& preset) {
        INFO(name);
        const std::string first = saveState({"zaag_01", preset});
        PluginState loaded;
        const auto result = loadState(first, loaded);
        REQUIRE(result.ok);
        CHECK(result.version == kStateVersion);
        // A macro without a target is named (D-551); nothing else is.
        std::size_t empty = 0;
        for (std::size_t m = 0; m < preset.macros.count; ++m) empty += preset.macros.macros[m].targetCount == 0 ? 1u : 0u;
        CHECK(result.warnings.size() == empty);
        for (const auto& w : result.warnings) CHECK(w.find("has no targets") != std::string::npos);
        CHECK(loaded.presetId == "zaag_01");
        CHECK(saveState(loaded) == first);
        CHECK(first.size() < 80u * 1024u);
        CHECK(first.find("favo") == std::string::npos);

        CHECK(loaded.preset.meta == preset.meta);
        CHECK(same(loaded.preset.macros, preset.macros));
        CHECK(same(loaded.preset.curves, preset.curves));
        CHECK(differing(loaded.preset.values, preset.values.quantised()) == "");

        // Through two instances.
        Instance a(shipped(), 0.0), b(shipped(), 0.0);
        put(a, preset);
        const std::string saved = a.controller.save();
        REQUIRE(b.controller.restore(saved).ok);
        CHECK(b.controller.save() == saved);
    };
    for (const auto& n : namedPresets()) check(n.name, n.preset);
    for (std::uint32_t seed = 0; seed < 300; ++seed) check("seed " + std::to_string(seed), seeded(seed));
}

TEST_CASE("values on their display step stay there", "[p5-plg-004][engine]") {
    for (const ParamSpec& spec : reg().all())
        for (int i = 0; i <= 1000; ++i) {
            const float once = quantise(spec, fromNormalised(spec, static_cast<float>(i) / 1000.0f));
            if (quantise(spec, once) != once) FAIL(spec.key << " at " << once);
        }
}

TEST_CASE("a restored instance renders the same samples", "[p5-plg-004][engine]") {
    const long allocations = audioThreadAllocations();
    int loud = 0;
    for (const auto& n : namedPresets()) {
        if (n.name.rfind("macros of", 0) == 0) continue; // the default kick
        INFO(n.name);
        Instance before;
        put(before, n.preset);
        before.set("macro1", 0.35f);
        before.set("tail.level", -7.5f);
        const std::string saved = before.controller.save();
        const auto want = before.kicks();
        loud += largest(want) > 0.01f ? 1 : 0;

        for (const std::size_t blockSize : {std::size_t{128}, std::size_t{32}, std::size_t{1024}}) {
            Instance after;
            REQUIRE(after.controller.restore(saved).ok);
            CHECK(differing(after.effective(), before.engine->effectiveValues()) == "");
            CHECK(hashOf(after.kicks(blockSize)) == hashOf(want));
            RenderKey a, b;
            makeRenderKey(before.engine->effectiveValues(), {}, a);
            makeRenderKey(after.engine->effectiveValues(), {}, b);
            CHECK(a == b);
        }
    }
    CHECK(loud > 15);
    if (allocCounterActive()) CHECK(audioThreadAllocations() == allocations);
}

TEST_CASE("a reopened set keeps its sound when the bundled preset is revised", "[p5-plg-004][engine]") {
    for (const BundledPreset& bundled : testPresets()) {
        INFO(bundled.id);
        const PresetCatalog old(std::span(&bundled, 1));
        Instance before(old);
        REQUIRE(before.controller.loadPreset(bundled.id));
        before.set("macro2", 0.8f);
        const std::string saved = before.controller.save();
        const std::string want = hashOf(before.kicks());
        const Session was = before.controller.session();
        CHECK_FALSE(was.isOwnCopy());

        // The next release: the same id and name, other values inside and outside the host's reach,
        // other macros.
        Preset revised;
        REQUIRE(loadPreset(bundled.json, revised).ok);
        for (std::size_t i = 0; i < reg().size(); ++i)
            if (reg()[i].type == ParamType::Float)
                revised.values.setAt(i, quantise(reg()[i], 0.7f * revised.values.at(i) + 0.3f * reg()[i].min));
        revised.macros.count = 1;
        revised.macros.macros[0].setName("Other");
        const std::string text = savePreset(revised);
        const BundledPreset next{bundled.id, text};
        const PresetCatalog later(std::span(&next, 1));
        REQUIRE(later.rejected() == 0u);

        Instance after(later);
        REQUIRE(after.controller.restore(saved).ok);
        const Session is = after.controller.session();
        CHECK(is.current().id == bundled.id);
        CHECK(is.current().preset.meta.name == was.current().preset.meta.name);
        CHECK(is.isOwnCopy());
        REQUIRE(is.macroCount() == was.macroCount());
        for (std::size_t m = 0; m < is.macroCount(); ++m) CHECK(is.macroName(m) == was.macroName(m));
        for (const HostParam& p : hostParams()) CHECK(is.macroOf(reg()[p.index].id) == was.macroOf(reg()[p.index].id));
        CHECK(hashOf(after.kicks()) == want);
        CHECK(after.controller.save() == saved);

        // Choosing it in the list gives the new one, which does sound different.
        REQUIRE(after.controller.loadPreset(bundled.id));
        CHECK_FALSE(after.controller.session().isOwnCopy());
        CHECK(hashOf(after.kicks()) != want);

        // The unchanged release recognises its own preset.
        Instance again(old);
        REQUIRE(again.controller.restore(saved).ok);
        CHECK_FALSE(again.controller.session().isOwnCopy());
    }
}

TEST_CASE("one revised host value is enough to be named as saved, a moved knob is not", "[p5-plg-004][engine]") {
    const auto level = *reg().indexOf("tail.level");
    for (const BundledPreset& bundled : testPresets()) {
        INFO(bundled.id);
        Preset revised;
        REQUIRE(loadPreset(bundled.json, revised).ok);
        const float old = quantise(reg()[level], revised.values.at(level));
        const float changed = quantise(reg()[level], old > -10.0f ? old - 1.5f : old + 1.5f);
        revised.values.setAt(level, changed);
        const std::string text = savePreset(revised);
        const BundledPreset next{bundled.id, text};
        const PresetCatalog was(std::span(&bundled, 1)), later(std::span(&next, 1));

        for (const bool moved : {false, true}) {
            INFO("knobs moved " << moved);
            Instance before(was);
            REQUIRE(before.controller.loadPreset(bundled.id));
            if (moved) {
                before.set("macro1", 0.123f);
                before.set("tail.level", changed); // by chance onto the revised value
            }
            CHECK_FALSE(before.controller.session().isOwnCopy());
            const std::string saved = before.controller.save();
            CHECK((saved.find("\"moved\"") != std::string::npos) == moved);

            Instance same(was), after(later);
            REQUIRE(same.controller.restore(saved).ok);
            CHECK_FALSE(same.controller.session().isOwnCopy());
            CHECK(same.controller.save() == saved);
            REQUIRE(after.controller.restore(saved).ok);
            CHECK(after.controller.session().isOwnCopy());
            CHECK(after.controller.save() == saved);
            CHECK(after.host[hostSlot("tail.level")].load() == (moved ? changed : old));
            CHECK(hashOf(after.kicks()) == hashOf(before.kicks()));
            // Saved by the later release it is still not that release's preset.
            Instance again(later);
            REQUIRE(again.controller.restore(after.controller.save()).ok);
            CHECK(again.controller.session().isOwnCopy());

            REQUIRE(after.controller.loadPreset(bundled.id));
            CHECK_FALSE(after.controller.session().isOwnCopy());
            CHECK(after.host[hostSlot("tail.level")].load() == changed);
        }
    }
}

namespace {

/// A set saved with `was` is opened by a release whose preset of that id is `now`: named as saved, and
/// saved again with all it had. The entry itself then gives the revised preset.
void checkRevision(const Preset& was, const Preset& now) {
    const std::string wasText = savePreset(was), nowText = savePreset(now);
    REQUIRE(wasText != nowText);
    const BundledPreset old{"raw_01", wasText}, revised{"raw_01", nowText};
    const PresetCatalog earlier(std::span(&old, 1)), later(std::span(&revised, 1));
    Instance before(earlier), after(later), fresh(later);
    REQUIRE(before.controller.loadPreset("raw_01"));
    REQUIRE(fresh.controller.loadPreset("raw_01"));
    const std::string saved = before.controller.save();
    REQUIRE(fresh.controller.save() != saved);

    REQUIRE(after.controller.restore(saved).ok);
    CHECK(after.controller.session().isOwnCopy());
    CHECK(after.controller.save() == saved);
    REQUIRE(after.controller.loadPreset("raw_01"));
    CHECK_FALSE(after.controller.session().isOwnCopy());
    CHECK(after.controller.save() == fresh.controller.save());
}

/// raw_01 with one macro and one drawn curve of known content.
Preset comparisonBase() {
    Preset p = shipped().find("raw_01")->preset;
    Macro macro("Knob");
    REQUIRE(macro.addTarget({reg()[reg().indexOf("tail.level").value()].id, -20.0f, -10.0f, 0.25f}));
    p.macros = MacroSet{};
    REQUIRE(p.macros.add(macro));
    const std::vector<CurvePoint> points{{-1.0f, -1.0f, 0.0f}, {0.25f, 0.5f, 0.25f}, {1.0f, 1.0f, 0.0f}};
    REQUIRE(p.curves.set(1, points));
    return p;
}

} // namespace

TEST_CASE("a preset revised in its macros only is named and kept as saved", "[p5-plg-004][engine]") {
    const Preset was = comparisonBase();
    const std::pair<const char*, std::function<void(MacroSet&)>> changes[] = {
        {"name", [](MacroSet& m) { m.macros[0].setName("Other"); }},
        {"target", [](MacroSet& m) { m.macros[0].targets[0].param = reg()[reg().indexOf("punch.level").value()].id; }},
        {"from", [](MacroSet& m) { m.macros[0].targets[0].from = -15.0f; }},
        {"to", [](MacroSet& m) { m.macros[0].targets[0].to = -5.0f; }},
        {"curve", [](MacroSet& m) { m.macros[0].targets[0].curve = -0.5f; }},
        {"one target less", [](MacroSet& m) { m.macros[0].targetCount = 0; }},
        {"one macro more", [](MacroSet& m) { REQUIRE(m.add(Macro("Second"))); }},
        {"one macro less", [](MacroSet& m) { m = MacroSet{}; }},
    };
    for (const auto& [what, change] : changes) {
        INFO(what);
        Preset now = was;
        change(now.macros);
        checkRevision(was, now);
    }
}

TEST_CASE("a preset revised in its drawn curves only is named and kept as saved", "[p5-plg-004][engine]") {
    const Preset was = comparisonBase();
    const std::pair<const char*, std::function<void(std::vector<CurvePoint>&)>> changes[] = {
        {"x", [](auto& c) { c[1].x = -0.25f; }},
        {"y", [](auto& c) { c[1].y = -0.5f; }},
        {"tension", [](auto& c) { c[1].tension = -0.5f; }},
        {"one point less", [](auto& c) { c.pop_back(); }},
    };
    for (const auto& [what, change] : changes) {
        INFO(what);
        const auto curve = was.curves.curve(1);
        std::vector<CurvePoint> points(curve.begin(), curve.end());
        change(points);
        Preset now = was;
        REQUIRE(now.curves.set(1, points));
        checkRevision(was, now);
    }
    Preset none = was;
    none.curves.clear(1);
    checkRevision(was, none);
    for (std::size_t g = 0; g < pid::kNumShaperGroups; ++g) { // a curve in any group
        if (g == 1) continue;
        INFO("group " << g);
        const std::vector<CurvePoint> points{{-1.0f, -0.5f, 0.0f}, {1.0f, 0.5f, 0.0f}};
        Preset now = was;
        REQUIRE(now.curves.set(g, points));
        checkRevision(was, now);
    }
}

TEST_CASE("a preset revised in one internal value only is named and kept as saved", "[p5-plg-004][engine]") {
    const Preset was = comparisonBase();
    std::size_t tried = 0;
    for (std::size_t i = 0; i < reg().size(); ++i) {
        const ParamSpec& spec = reg()[i];
        if (spec.automatable) continue;
        INFO(spec.key);
        Preset now = was;
        now.values.setAt(i, quantise(spec, was.values.at(i)) == spec.min ? spec.max : spec.min);
        checkRevision(was, now);
        ++tried;
    }
    CHECK(tried == reg().size() - hostParams().size());
    CHECK(tried > 0);
}

TEST_CASE("a preset marked verified or described anew is still the same preset", "[p5-plg-004][engine]") {
    for (const BundledPreset& bundled : testPresets()) {
        INFO(bundled.id);
        Preset revised;
        REQUIRE(loadPreset(bundled.json, revised).ok);
        const PresetCatalog was(std::span(&bundled, 1));
        Instance before(was);
        REQUIRE(before.controller.loadPreset(bundled.id));
        revised.meta.verified = !revised.meta.verified;
        revised.meta.author += "x";
        revised.meta.description += "x";
        revised.meta.tags.push_back("x");
        for (const bool renamed : {false, true}) {
            if (renamed) revised.meta.name += "x";
            const std::string text = savePreset(revised);
            const BundledPreset next{bundled.id, text};
            const PresetCatalog later(std::span(&next, 1));
            Instance after(later);
            REQUIRE(after.controller.restore(before.controller.save()).ok);
            CHECK(after.controller.session().isOwnCopy() == renamed);
        }
    }
}

TEST_CASE("odd entries under moved", "[p5-plg-004][engine]") {
    Instance instance;
    REQUIRE(instance.controller.loadPreset("raw_01"));
    std::string saved = instance.controller.save();
    REQUIRE(saved.substr(saved.size() - 3) == "\n}\n");
    const std::string open = saved.substr(0, saved.size() - 3);
    for (const char* moved : {"[1]", "3", "{\"no.such\": 1}", "{\"macro1\": \"x\"}"}) {
        INFO(moved);
        const auto result = instance.controller.restore(open + ", \"moved\": " + moved + "}");
        CHECK(result.ok);
        CHECK(result.warnings.size() == 1u);
        CHECK(instance.controller.save() == saved);
        CHECK_FALSE(instance.controller.session().isOwnCopy());
    }
    REQUIRE(instance.controller.restore(open + ", \"moved\": {\"macro1\": -1e300}}").ok);
    CHECK(instance.controller.session().isOwnCopy());
}

TEST_CASE("a restore with the audio engine stopped is taken at once", "[p5-plg-004][engine]") {
    Instance source;
    REQUIRE(source.controller.loadPreset("raw_01"));
    const std::string saved = source.controller.save();
    Instance unprepared(shipped(), 0.0), stopped;
    stopped.block(128, {noteAt(0)}); // no block follows
    for (Instance* x : {&unprepared, &stopped}) {
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 20; ++i) REQUIRE(x->controller.restore(saved).ok);
        CHECK(std::chrono::steady_clock::now() - start < std::chrono::milliseconds(900)); // one wait would be 1 s
        CHECK(x->controller.save() == saved);
    }
}

TEST_CASE("a preset this release does not have keeps its name and sound", "[p5-plg-004][engine]") {
    Instance before;
    REQUIRE(before.controller.loadPreset("raw_01"));
    const std::string saved = before.controller.save();
    const PresetCatalog none({});
    Instance after(none);
    REQUIRE(after.controller.restore(saved).ok);
    const Session session = after.controller.session();
    CHECK(session.current().id == "raw_01");
    CHECK(session.current().preset.meta.name == shipped().find("raw_01")->preset.meta.name);
    CHECK(session.isOwnCopy());
    CHECK(hashOf(after.kicks()) == hashOf(before.kicks()));
    REQUIRE(after.controller.loadPreset(kInitPresetId));
    CHECK(session.current().id == "raw_01"); // a copy, not a view
}

TEST_CASE("a project saved with a retired preset opens and sounds as before", "[p5-plg-004][engine]") {
    const PresetCatalog today(bundledPresets());
    for (const RetiredPreset& retired : retiredPresets()) {
        REQUIRE(today.find(retired.id) == nullptr);
        for (const bool moved : {false, true}) {
            INFO(retired.id << (moved ? ", knobs moved" : ""));
            cached::ManualExecutor beforeRenders, afterRenders;
            Instance before(shipped(), 48000.0, 1024, &beforeRenders), after(today, 48000.0, 1024, &afterRenders);
            REQUIRE(before.controller.loadPreset(retired.id));
            if (moved) {
                before.set("macro1", 0.9f);
                before.set("master.gain", -7.0f);
            }
            const std::string saved = before.controller.save();
            const auto result = after.controller.restore(saved);
            REQUIRE(result.ok);
            CHECK(result.warnings.empty());
            CHECK(after.gestures == 0);
            const Session session = after.controller.session();
            CHECK(session.current().id == retired.id);
            CHECK(session.current().preset.meta.name == shipped().find(retired.id)->preset.meta.name);
            CHECK(session.isOwnCopy()); // nothing in the list is selected
            CHECK(session.macroCount() == before.controller.session().macroCount());
            CHECK(after.controller.save() == saved);
            CHECK(differing(after.effective(), before.effective()) == "");

            const auto live = hit(before);
            CHECK(largest(live) > 0.1f);
            CHECK(hit(after) == live);
            for (auto* x : {&beforeRenders, &afterRenders}) REQUIRE(x->serve());
            for (Instance* x : {&before, &after}) x->block(64);
            const auto stored = hit(before);
            CHECK(stored != live);
            CHECK(hit(after) == stored);
            CHECK(after.engine->cacheHits() == 1u);

            CHECK_FALSE(after.controller.loadPreset(retired.id)); // not to be had from the list
            CHECK(after.controller.save() == saved);
        }
    }
}

TEST_CASE("a project of the release that still had zaag_01 opens unchanged", "[p5-plg-004][engine]") {
    // Written by the plugin of cac662d, the last one with zaag_01 in its list.
    const std::string bytes = bytesOf(std::filesystem::path(KM_RETIRED_PRESET_DIR) / "zaag_01.state");
    const PresetCatalog today(bundledPresets());
    cached::ManualExecutor beforeRenders, afterRenders;
    Instance before(shipped(), 48000.0, 1024, &beforeRenders), after(today, 48000.0, 1024, &afterRenders);
    REQUIRE(before.controller.loadPreset("zaag_01"));
    const auto result = after.controller.restore(bytes);
    REQUIRE(result.ok);
    CHECK(result.warnings.empty());
    CHECK(after.controller.session().current().id == "zaag_01");
    CHECK(after.controller.session().current().preset.meta.name == "Zaag 01");
    CHECK(after.controller.session().isOwnCopy());
    for (std::size_t i = 0; i < hostParams().size(); ++i) CHECK(after.host[i].load() == before.host[i].load());
    CHECK(differing(after.effective(), before.effective()) == "");
    const auto live = hit(before);
    CHECK(largest(live) > 0.1f);
    CHECK(hit(after) == live);
    for (auto* x : {&beforeRenders, &afterRenders}) REQUIRE(x->serve());
    for (Instance* x : {&before, &after}) x->block(64);
    const auto stored = hit(before);
    CHECK(stored != live);
    CHECK(hit(after) == stored);
}

TEST_CASE("values under a macro come back, without gestures", "[p5-plg-004][engine]") {
    Instance before;
    REQUIRE(before.controller.loadPreset("zaag_01"));
    CHECK(before.gestures == 1);
    const Session session = before.controller.session();
    int locked = 0;
    for (std::size_t i = 0; i < hostParams().size(); ++i) {
        const ParamSpec& spec = reg()[hostParams()[i].index];
        if (!session.macroOf(spec.id)) continue;
        ++locked;
        before.host[i] = quantise(spec, fromNormalised(spec, 0.37f)); // ignored by the sound, kept by the state
    }
    REQUIRE(locked > 0);
    for (std::size_t m = 0; m < session.macroCount(); ++m)
        before.set("macro" + std::to_string(m + 1), 0.1f + 0.1f * static_cast<float>(m));
    const std::string saved = before.controller.save();

    Instance after;
    REQUIRE(after.controller.restore(saved).ok);
    CHECK(after.gestures == 0);
    CHECK(after.silent == 1);
    for (std::size_t i = 0; i < hostParams().size(); ++i) CHECK(after.host[i].load() == before.host[i].load());
    // The knobs still move what they moved.
    for (int step = 0; step <= 10; ++step) {
        for (Instance* x : {&before, &after}) x->set("macro1", 0.1f * static_cast<float>(step));
        CHECK(differing(after.effective(), before.effective()) == "");
    }
}

TEST_CASE("a restore leaves the sounding kick alone", "[p5-plg-004][engine]") {
    Instance other;
    REQUIRE(other.controller.loadPreset("uptempo_01"));
    const std::string saved = other.controller.save();
    for (const char* damage : {"", "{"}) {
        Instance still, restored;
        for (Instance* x : {&still, &restored}) REQUIRE(x->controller.loadPreset("raw_01"));
        auto want = still.block(1024, {noteAt(0)});
        auto got = restored.block(1024, {noteAt(0)});
        CHECK(restored.controller.restore(damage + saved).ok == (*damage == '\0'));
        for (int i = 0; i < 40; ++i) {
            const auto a = still.block(1024), b = restored.block(1024);
            want.insert(want.end(), a.begin(), a.end());
            got.insert(got.end(), b.begin(), b.end());
        }
        REQUIRE(largest(want) > 0.1f);
        CHECK(firstMismatch(got, want) == -1);
    }
}

TEST_CASE("every committed state fixture loads", "[p5-plg-004][engine]") {
    int fixtures = 0;
    for (const auto& file : std::filesystem::directory_iterator(stateDir())) {
        if (file.path().filename().string().ends_with(".expected.json")) continue;
        ++fixtures;
        INFO(file.path().filename().string());
        json::Value expected;
        auto beside = file.path();
        REQUIRE(json::parse(bytesOf(beside.replace_extension(".expected.json")), expected).ok);
        Instance instance;
        REQUIRE(instance.controller.loadPreset("zaag_01")); // to be replaced
        const auto result = instance.controller.restore(bytesOf(file.path()));
        REQUIRE(result.ok);
        CHECK(result.warnings.empty());

        PluginState state;
        REQUIRE(loadState(instance.controller.save(), state).ok);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            const auto index = reg().indexOf(std::string_view(expected.keyAt(i)));
            REQUIRE(index);
            INFO(expected.keyAt(i));
            CHECK(quantisedSteps(reg()[*index], state.preset.values.at(*index)) ==
                  quantisedSteps(reg()[*index], static_cast<float>(expected.valueAt(i).asNumber())));
        }
        if (result.version == 1) {
            CHECK(expected.size() == 208u);
            CHECK(instance.controller.session().current().id == kInitPresetId);
            CHECK_FALSE(instance.controller.session().isOwnCopy()); // the list shows Init
            CHECK(state.preset.macros.count == 0);
            for (std::size_t i = 0; i < reg().size(); ++i)
                if (!reg()[i].automatable) CHECK(state.preset.values.at(i) == quantise(reg()[i], reg()[i].def));
        }
        // Saved again it is a state of this version with the same values.
        const std::string now = instance.controller.save();
        Instance next;
        const auto second = next.controller.restore(now);
        CHECK(second.ok);
        CHECK(second.version == kStateVersion);
        CHECK(next.controller.save() == now);
    }
    CHECK(fixtures >= 2);
}

TEST_CASE("version 1 states with something odd in them", "[p5-plg-004][engine]") {
    const std::string head = R"(<?xml version="1.0" encoding="UTF-8"?> <!-- > -->)";
    auto load = [&](const std::string& xml, PluginState& state) { return loadState(v1(head + xml), state); };
    const auto at = *reg().indexOf("tail.level");
    PluginState state;
    REQUIRE(load(R"(<KicksMachineState version="99" new='<">'><PARAM id="no.such" value="1"/><NEWER><PARAM id="tail.level" value="-1"/></NEWER>
                 <PARAM id="tail.level" value=" -9.5 "/><PARAM id="tail.level" value="-3"/><PARAM value="3"/></KicksMachineState>)", state).ok);
    CHECK(state.preset.values.at(at) == -9.5f);
    for (const char* value : {"nan", "inf", "abc", "", "1e999"}) {
        INFO(value);
        REQUIRE(load("<KicksMachineState version=\"1\"><PARAM id=\"tail.level\" value=\"" + std::string(value) + "\"/></KicksMachineState>", state).ok);
        CHECK(state.preset.values.at(at) == quantise(reg()[at], reg()[at].def));
    }
    REQUIRE(load("<KicksMachineState version=\"1\"/>", state).ok);
    for (const char* bad : {"", "text", "<Other/>", "<KicksMachineState>", "</KicksMachineState>", "<KicksMachineState></Other>",
                            "<KicksMachineState/><KicksMachineState/>", "<KicksMachineState a=b/>", "<KicksMachineState a=\"b/>",
                            "<!DOCTYPE x><KicksMachineState/>", "<KicksMachineState><PARAM", "<KicksMachineState/><!--"}) {
        INFO(bad);
        CHECK_FALSE(load(bad, state).ok);
    }
}

TEST_CASE("bad state changes nothing", "[p5-plg-004][engine]") {
    Instance source;
    REQUIRE(source.controller.loadPreset("frenchcore_01"));
    const std::string good = source.controller.save();
    const std::string old = bytesOf(stateDir() / "state_v1_minimal.bin");

    Instance victim;
    REQUIRE(victim.controller.loadPreset("raw_01"));
    victim.set("tail.level", -4.5f);
    const std::string before = victim.controller.save();
    const ParamValues effective = victim.effective();
    auto unchanged = [&] { return victim.controller.save() == before && victim.effective() == effective; };
    auto refuse = [&](const std::string& what, const std::string& bytes) {
        INFO(what);
        const auto result = victim.controller.restore(bytes);
        CHECK_FALSE(result.ok);
        CHECK_FALSE(result.error.empty());
        CHECK(unchanged());
    };
    auto replaced = [&](const std::string& from, const std::string& to) {
        std::string s = good;
        const auto at = s.find(from);
        REQUIRE(at != std::string::npos);
        return s.replace(at, from.size(), to);
    };

    refuse("empty", "");
    refuse("one byte", "{");
    refuse("a zero", std::string(1, '\0'));
    refuse("magic only", "VC2!");
    for (std::size_t cut = 0; cut + 2 < good.size(); cut += 97) refuse("cut", good.substr(0, cut)); // the end is "}\n"
    for (std::size_t cut = 0; cut < old.size(); cut += 97) refuse("cut, version 1", old.substr(0, cut));
    refuse("a preset file", std::string(testPresets()[0].json));
    for (const char* version : {"0", "-1", "1", "2.5", "\"2\"", "null", "1e300"})
        refuse(std::string("version ") + version, replaced("\"state_version\": 2", std::string("\"state_version\": ") + version));
    refuse("another format", replaced(kStateFormat, "other.state"));
    refuse("preset of another format", replaced(kPresetFormat, "other.preset"));
    refuse("no parameters", replaced("\"params\"", "\"parms\""));
    refuse("parameters of another type", R"({"format": "kicksmachine.state", "state_version": 2, "preset": {"format": "kicksmachine.preset", "params": []}})");
    refuse("no preset", R"({"format": "kicksmachine.state", "state_version": 2, "preset_id": "raw_01"})");
    refuse("a preset that is a number", R"({"format": "kicksmachine.state", "state_version": 2, "preset": 3})");
    refuse("a path in a text", replaced("\"author\": \"", "\"author\": \"~/kicks "));
    refuse("a URL in a text", replaced("\"description\": \"", "\"description\": \"http://example.com "));
    refuse("too large", good + std::string(kMaxStateBytes, ' '));
    refuse("too large, version 1", v1(std::string(kMaxStateBytes, ' ')));
    refuse("nested", std::string(kMaxStateBytes, '['));
    refuse("nested, version 1", v1("<KicksMachineState>" + [] {
               std::string s;
               while (s.size() < 1000000u) s += "<a>";
               return s;
           }()));

    // A newer version loads as far as it is known.
    const auto newer = victim.controller.restore(replaced("\"state_version\": 2", "\"state_version\": 1000000000, \"new\": [1]"));
    CHECK(newer.ok);
    CHECK_FALSE(newer.warnings.empty());
    CHECK(victim.controller.save() == good);
    CHECK(victim.controller.restore(replaced("\"preset_id\": \"frenchcore_01\"", "\"preset_id\": \"../x\"")).ok);
    CHECK(victim.controller.session().current().id.empty());

    // Damaged somewhere: refused, or one complete state that saves and loads like any other.
    std::mt19937 rng(504);
    REQUIRE(victim.controller.restore(before).ok);
    int refusals = 0;
    for (int i = 0; i < 1000; ++i) {
        std::string bytes = i % 4 == 0 ? old : good;
        bytes[rng() % bytes.size()] ^= static_cast<char>(1u << (rng() % 8));
        if (!victim.controller.restore(bytes).ok) {
            ++refusals;
            if (!unchanged()) FAIL("a refused state changed something, flip " << i);
            continue;
        }
        PluginState again;
        const std::string saved = victim.controller.save();
        if (!loadState(saved, again).ok || saveState(again) != saved) FAIL("not a complete state, flip " << i);
        REQUIRE(victim.controller.restore(before).ok);
    }
    CHECK(refusals > 100);
}

TEST_CASE("a megabyte of keys is read in time", "[p5-plg-004][engine]") {
    std::string keys;
    for (int i = 0; keys.size() < kMaxStateBytes - 400u; ++i) keys += "\"" + std::to_string(i) + "\":0,";
    const std::string text = "{" + keys + R"("format": "kicksmachine.state", "state_version": 2, "preset": {"format": "kicksmachine.preset", "params": {}}})";
    REQUIRE(text.size() < kMaxStateBytes);
    const auto start = std::chrono::steady_clock::now();
    PluginState state;
    CHECK(loadState(text, state).ok);
    // Seconds with a sanitizer; minutes when every key is looked for among all others.
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(20));

    json::Value v;
    REQUIRE(json::parse(R"({"a": 1, "b": 2, "a": 3})", v).ok); // the last one wins, in the first one's place
    REQUIRE(v.size() == 2u);
    CHECK(v.keyAt(0) == "a");
    CHECK(v.valueAt(0).asNumber() == 3.0);
}

TEST_CASE("a state asked for while values are being written is the new one", "[p5-plg-004][engine]") {
    Instance source, instance;
    REQUIRE(source.controller.loadPreset("zaag_01"));
    const std::string a = source.controller.save();
    REQUIRE(source.controller.loadPreset("raw_01"));
    const std::string b = source.controller.save();
    REQUIRE(instance.controller.restore(a).ok);
    std::string seen;
    instance.duringWrite = [&] {
        // From another thread, as by a host that holds its own lock meanwhile: this must not wait.
        std::thread([&] { seen = instance.controller.save(); }).join();
    };
    REQUIRE(instance.controller.restore(b).ok);
    CHECK(seen == b);
    seen.clear();
    REQUIRE(instance.controller.loadPreset("zaag_01"));
    CHECK(seen == a);
}

TEST_CASE("a change from inside a change is refused whole", "[p5-plg-004][engine]") {
    Instance source, instance;
    REQUIRE(source.controller.loadPreset("raw_01"));
    const std::string inner = source.controller.save();
    REQUIRE(source.controller.loadPreset("zaag_01"));
    const std::string outer = source.controller.save();
    bool restored = true, loaded = true;
    std::chrono::steady_clock::duration took{};
    instance.duringWrite = [&] {
        const auto start = std::chrono::steady_clock::now();
        restored = instance.controller.restore(inner).ok;
        loaded = instance.controller.loadPreset("raw_01");
        took = std::chrono::steady_clock::now() - start;
    };
    REQUIRE(instance.controller.restore(outer).ok);
    CHECK(took < std::chrono::milliseconds(1500)); // at once: waiting for itself would take 2 s each
    CHECK_FALSE(restored);
    CHECK_FALSE(loaded);
    CHECK(instance.controller.save() == outer);
    CHECK(hashOf(instance.kicks()) == hashOf(source.kicks()));
    instance.duringWrite = nullptr;
    CHECK(instance.controller.restore(inner).ok); // and works again afterwards
}

TEST_CASE("two changes that wait for each other through a host lock do not hang", "[p5-plg-004][threads][engine]") {
    Instance source, instance;
    REQUIRE(source.controller.loadPreset("raw_01"));
    const std::string saved = source.controller.save();
    bool restored = true;
    instance.duringWrite = [&] {
        // The host answers only when its other thread is done with the restore.
        std::thread([&] { restored = instance.controller.restore(saved).ok; }).join();
    };
    REQUIRE(instance.controller.loadPreset("zaag_01"));
    CHECK_FALSE(restored);
    CHECK(instance.controller.session().current().id == "zaag_01");
}

TEST_CASE("what loads can be saved and loaded again, however many tags", "[p5-plg-004][engine]") {
    std::string text = R"({"format":"kicksmachine.state","state_version":2,"preset":{"format":"kicksmachine.preset","params":{},"metadata":{"tags":["a")";
    while (text.size() < 1000000u) text += ",\"a\"";
    text += "]}}}";
    PluginState state;
    REQUIRE(loadState(text, state).ok);
    const std::string saved = saveState(state);
    PluginState again;
    REQUIRE(loadState(saved, again).ok);
    CHECK(saveState(again) == saved);
}

TEST_CASE("a restored state never plays a stored kick of the old state", "[p5-plg-004][p4-cch-004][engine]") {
    // The hard neighbours of a preset: the same name with one value, one macro mapping or one drawn curve
    // changed, as a later release or a moved knob leaves them; then another preset.
    Preset base;
    REQUIRE(loadPresetFile(presetFile("zaag_01"), base).ok);
    Preset value = base, macros = base, curve = base, other;
    value.values.setAt(*reg().indexOf("punch.fine"), 40.0f); // no macro of the preset drives it
    Macro louder("Louder");
    louder.addTarget({reg()[*reg().indexOf("punch.level")].id, -9.0f, -9.0f, 0.0f});
    macros.macros = {};
    macros.macros.add(louder);
    const std::array<CurvePoint, 3> drawn{{{-1.0f, -0.5f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 0.5f, 0.0f}}};
    curve.curves.set(0, drawn);
    REQUIRE(loadPresetFile(pluginPresetDir() / "raw_01.json", other).ok);

    struct State {
        std::string bytes;
        std::vector<float> live, stored;
    };
    // As a preset load does it: the cache keeps its renders.
    const auto load = [](Instance& x, const Preset& p) {
        const LoadPlan plan = Session::planOf(p);
        std::vector<float> before(kMaxAutomatable);
        for (std::size_t i = 0; i < hostParams().size(); ++i) before[i] = x.host[i].load();
        REQUIRE(x.loader.load(plan.snapshot, before.data()));
        for (std::size_t i = 0; i < hostParams().size(); ++i) x.host[i] = plan.hostValues[i];
        x.loader.hostValuesWritten();
    };
    const std::array<Preset, 5> presets{base, value, macros, curve, other};
    std::vector<State> states;
    for (const Preset& p : presets) {
        cached::ManualExecutor exec;
        Instance x(shipped(), 48000.0, 1024, &exec);
        put(x, p);
        State s{x.controller.save(), hit(x), {}};
        REQUIRE(exec.serve());
        x.block(64);
        s.stored = hit(x);
        REQUIRE(x.engine->cacheHits() == 1u);
        REQUIRE(s.live != s.stored);
        for (const State& before : states) // the curve may be one that no shaper plays
            REQUIRE((states.size() == 3 || before.live != s.live));
        states.push_back(std::move(s));
    }

    // lateRender: the render of the old state is posted, and finishes only after the restore.
    for (const bool lateRender : {false, true})
        for (std::size_t from = 0; from < states.size(); ++from)
            for (std::size_t to = 0; to < states.size(); ++to) {
                if (from == to) continue;
                INFO("state " << from << " to " << to << ", late render " << lateRender);
                cached::ManualExecutor exec;
                Instance x(shipped(), 48000.0, 1024, &exec);
                REQUIRE(x.controller.restore(states[from].bytes).ok);
                CHECK(hit(x) == states[from].live);
                if (!lateRender) {
                    REQUIRE(exec.serve());
                    x.block(64);
                    CHECK(hit(x) == states[from].stored);
                }
                REQUIRE(x.controller.restore(states[to].bytes).ok);
                if (lateRender) {
                    REQUIRE(exec.serve());
                    x.block(64);
                }
                const auto hits = x.engine->cacheHits();
                CHECK(hit(x) == states[to].live);
                CHECK(x.engine->cacheHits() == hits);
                REQUIRE(exec.serve());
                x.block(64);
                CHECK(hit(x) == states[to].stored);
                // Undo: BRIEF 9b lets a restore empty the cache (D-613). The old state is rendered anew.
                REQUIRE(x.controller.restore(states[from].bytes).ok);
                const auto beforeUndo = x.engine->cacheHits();
                CHECK(hit(x) == states[from].live);
                CHECK(x.engine->cacheHits() == beforeUndo);
                REQUIRE(exec.serve());
                x.block(64);
                CHECK(hit(x) == states[from].stored);
                // A restore empties the cache, so only a load shows that the key tells the two apart.
                load(x, presets[to]);
                const auto beforeLoad = x.engine->cacheHits();
                CHECK(hit(x) == states[to].live);
                CHECK(x.engine->cacheHits() == beforeLoad);
                REQUIRE(exec.serve());
                x.block(64);
                CHECK(hit(x) == states[to].stored);
                load(x, presets[from]);
                const auto beforeBack = x.engine->cacheHits();
                CHECK(hit(x) == states[from].stored);
                CHECK(x.engine->cacheHits() == beforeBack + 1);
            }
}

TEST_CASE("state calls from any thread", "[p5-plg-004][threads][engine]") {
#if defined(KM_TEST_TSAN)
    constexpr int kRestores = 40;
#else
    constexpr int kRestores = 300;
#endif
    // Two states without a value in common, switches aside.
    std::array<std::string, 2> blobs;
    std::array<ParamValues, 2> want;
    for (std::size_t s = 0; s < 2; ++s) {
        Preset p;
        for (std::size_t i = 0; i < reg().size(); ++i)
            if (reg()[i].type != ParamType::Bool)
                p.values.setAt(i, quantise(reg()[i], fromNormalised(reg()[i], s == 0 ? 0.2f : 0.8f)));
        Macro m(s == 0 ? "One" : "Two");
        const ParamSpec& spec = reg()[*reg().indexOf(s == 0 ? "tail.level" : "punch.level")];
        m.addTarget({spec.id, -30.0f, -10.0f, 0.0f});
        p.macros.add(m);
        Instance x;
        put(x, p, s == 0 ? "one" : "two");
        blobs[s] = x.controller.save();
        want[s] = x.effective();
    }
    REQUIRE(differing(want[0], want[1]) != "");

    Instance instance;
    REQUIRE(instance.controller.restore(blobs[0]).ok);
    std::atomic<int> refused{0}, wrongSaves{0}, wrongNames{0}, running{2};
    std::atomic<bool> done{false}, heardBoth{false};
    // On a loaded machine nearly every block can meet a hand-over: go on until both states were heard alone.
    auto restoring = [&](std::size_t first) {
        Instance::restoring = true;
        for (int i = 0; i < kRestores || (!heardBoth && i < 50 * kRestores); ++i)
            if (!instance.controller.restore(blobs[(first + static_cast<std::size_t>(i)) % 2]).ok) ++refused;
        --running;
    };
    std::thread one([&] { restoring(0); }), two([&] { restoring(1); });
    std::thread saving([&] {
        while (!done) {
            const std::string s = instance.controller.save();
            if (s != blobs[0] && s != blobs[1]) ++wrongSaves;
            const Session session = instance.controller.session();
            if (session.macroName(0) != (session.current().id == "one" ? "One" : "Two")) ++wrongNames;
        }
    });
    // Every block starts a note. effectiveValues() is as of the end of a block, so it is judged where no
    // hand-over ran; that a note in the others plays one state is what unresolvedNotes() counts, and
    // test_preset_load_atomic.cpp hears it.
    const long allocations = audioThreadAllocations();
    long mixed = 0, blocks = 0, overlapped = 0;
    std::array<long, 2> heard{};
    std::array<float, 64> out{};
    std::array<float, kMaxAutomatable> values{};
    const MidiEvent note = noteAt(0);
    while (running > 0) {
        const auto handover = instance.handovers.load();
        {
            const AudioThreadScope audio;
            instance.loader.beginBlock();
            for (std::size_t i = 0; i < hostParams().size(); ++i) values[i] = instance.host[i].load(std::memory_order_relaxed);
            instance.loader.processBlock(out.data(), out.size(), values.data(), 150.0, &note, 1);
        }
        ++blocks;
        if (handover % 2 == 1 || handover != instance.handovers.load()) {
            ++overlapped;
            continue;
        }
        const auto& got = instance.engine->effectiveValues();
        if (got == want[0]) ++heard[0];
        else if (got == want[1]) ++heard[1];
        else ++mixed;
        heardBoth = heard[0] > 0 && heard[1] > 0;
    }
    done = true;
    one.join();
    two.join();
    saving.join();
    INFO(blocks << " blocks, " << heard[0] << " + " << heard[1] << ", " << overlapped << " next to a hand-over");
    CHECK(refused == 0);
    CHECK(wrongSaves == 0);
    CHECK(wrongNames == 0);
    CHECK(mixed == 0);
    CHECK(heard[0] > 0);
    CHECK(heard[1] > 0);
    CHECK(instance.loader.unresolvedNotes() == 0u);
    if (allocCounterActive()) CHECK(audioThreadAllocations() == allocations);
}

// ---- P5-PLG-005: rates and order of calls ----

TEST_CASE("load, 44.1 to 96 kHz, prepare again, render", "[p5-plg-005][engine]") {
    std::size_t audible = 0, fixtures = 0;
    auto check = [&](const std::string& name, const std::string& saved, bool mustSound) {
        INFO(name);
        Instance moved(shipped(), 44100.0, 128), fresh(shipped(), 96000.0, 256);
        REQUIRE(moved.controller.restore(saved).ok);
        const float before = largest(moved.block(4096, {noteAt(0)}));
        REQUIRE(moved.engine->prepare(96000.0, 256));
        REQUIRE(fresh.controller.restore(saved).ok);
        const auto want = fresh.kicks(256);
        if (mustSound) {
            REQUIRE(before > 0.01f);
            REQUIRE(largest(want) > 0.01f);
        }
        audible += largest(want) > 0.01f ? 1u : 0u;
        CHECK(firstMismatch(moved.kicks(256), want) == -1);
        CHECK(moved.controller.save() == saved);
    };
    for (const auto& entry : shipped().entries()) {
        Instance source(shipped(), 0.0);
        REQUIRE(source.controller.loadPreset(entry.id));
        check(entry.id, source.controller.save(), true);
    }
    for (const auto& path : listJson(fixtureDir())) { // some are silent by design
        Preset preset;
        REQUIRE(loadPresetFile(path, preset).ok);
        check(path.stem().string(), saveState({"some_preset", preset}), false);
        ++fixtures;
    }
    CHECK(fixtures >= 19u);
    CHECK(audible >= shipped().entries().size() + fixtures / 2);
}

TEST_CASE("load, 44.1 to 96 kHz, prepare again: stored kicks play the reference render", "[p5-plg-005][engine]") {
    // The expected sound is ReferenceRenderer's own at the new rate, bit for bit (contract, Amendment 1).
    std::size_t audible = 0, states = 0;
    const auto play = [](Instance& x, std::size_t n, int note, int velocity) { // one kick from silence, in blocks of 256
        x.engine->reset();
        std::vector<float> out;
        while (out.size() < n) {
            const auto part = x.block(std::min<std::size_t>(256, n - out.size()), out.empty() ? std::vector<MidiEvent>{noteAt(0, note, velocity)} : std::vector<MidiEvent>{});
            out.insert(out.end(), part.begin(), part.end());
        }
        return out;
    };
    const auto check = [&](const std::string& name, const std::string& saved, bool mustSound) {
        INFO(name);
        cached::ManualExecutor exec; // outlives the engine
        Instance x(shipped(), 44100.0, 128, &exec);
        REQUIRE(x.controller.restore(saved).ok);
        if (x.host[hostSlot("master.gain")] > 0.0f) x.set("master.gain", 0.0f); // above 0 dB a hit is limited once more
        const auto serveAll = [&] {
            x.block(64);
            while (exec.serve()) x.block(64);
        };
        play(x, 256, 29, 127);
        serveAll();
        const auto oldHits = x.engine->cacheHits();
        play(x, 256, 29, 127);
        REQUIRE(x.engine->cacheHits() == oldHits + 1); // a render of the old rate is stored

        REQUIRE(x.engine->prepare(96000.0, 256));
        const ParamValues values = x.effective();
        for (const auto& [note, velocity] : {std::pair{29, 127}, {33, 64}, {36, 1}}) {
            INFO("note " << note);
            const auto hits = x.engine->cacheHits();
            play(x, 256, note, velocity);
            CHECK(x.engine->cacheHits() == hits); // nothing of the old rate is found
            serveAll();
            const cached::Product want = cached::product(values, note, velocity, 96000.0);
            const auto n = want.samples.size() + 2000;
            const auto got = play(x, n, note, velocity);
            REQUIRE(x.engine->cacheHits() == hits + 1);
            const auto gain = static_cast<float>(want.report.playbackGain);
            REQUIRE(gain <= 1.0f);
            // The stage on the engine's sum only delays a kick, but for a runaway state (P4-CCH-003, row 15).
            const auto expected = split::verificationStage(cached::hitOracle(want, gain, static_cast<std::int64_t>(n), split::smoothingLatency(96000.0)), 96000.0);
            CHECK(firstMismatch(got, expected) == -1);
            if (note != 29) continue;
            if (mustSound) REQUIRE(largest(got) > 0.01f);
            audible += largest(got) > 0.01f ? 1u : 0u;
        }
        ++states;
    };
    for (const auto& entry : shipped().entries()) {
        Instance source(shipped(), 0.0);
        REQUIRE(source.controller.loadPreset(entry.id));
        check(entry.id, source.controller.save(), true);
    }
    for (const auto& path : listJson(fixtureDir())) { // some are silent by design
        Preset preset;
        REQUIRE(loadPresetFile(path, preset).ok);
        check(path.stem().string(), saveState({"some_preset", preset}), false);
    }
    CHECK(states >= shipped().entries().size() + 19u);
    CHECK(audible >= shipped().entries().size() + (states - shipped().entries().size()) / 2);
}

TEST_CASE("any order of prepare, load and reset", "[p5-plg-005][engine]") {
    Instance source;
    REQUIRE(source.controller.loadPreset("raw_01"));
    source.set("tail.level", -6.5f);
    const std::string saved = source.controller.save();
    Instance x(shipped(), 0.0);
    REQUIRE(x.controller.restore(saved).ok); // hosts restore before the first prepare
    CHECK(x.controller.save() == saved);
    struct Step {
        double rate;
        int block;
    };
    for (const Step s : {Step{48000.0, 128}, {48000.0, 128}, {48000.0, 128}, {44100.0, 1}, {96000.0, 4096},
                         {48000.0, 128}, {192000.0, 128}, {44100.0, 4096}}) {
        INFO(s.rate << " Hz, " << s.block);
        REQUIRE(x.engine->prepare(s.rate, s.block));
        CHECK(x.controller.save() == saved);
        x.block(777, {noteAt(0)});
        REQUIRE(x.controller.restore(saved).ok); // while a kick sounds
        x.engine->reset();
        CHECK(x.controller.save() == saved);
        Instance fresh(shipped(), s.rate, s.block);
        REQUIRE(fresh.controller.restore(saved).ok);
        const auto want = fresh.kicks();
        REQUIRE(largest(want) > 0.01f);
        CHECK(firstMismatch(x.kicks(), want) == -1);
    }
}
