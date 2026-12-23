// P5-PAR-004 rows 1 to 7: the macro knobs as host parameters, seen through the
// engine facade (docs/contracts/P5-PAR-004.md with its amendments, D-483). The
// oracle does its own arithmetic: it calls neither applyMacros nor
// macroTargetValue nor Envelope::shape. Rows that load a preset over another
// one go through engine/PresetLoader (amendment A2).

#include "EngineHost.h"
#include "PresetCorpus.h"

#include "engine/Macros.h"
#include "engine/PresetLoader.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test;

namespace {

constexpr std::size_t kKnobs = 8;

std::string knobKey(std::size_t k) { return "macro" + std::to_string(k + 1); }

std::size_t indexOfKey(std::string_view key) { return *ParamRegistry::instance().indexOf(key); }

ParamId idOf(std::string_view key) { return ParamRegistry::instance()[indexOfKey(key)].id; }

struct Case {
    std::string name;
    Preset preset;
};

/// The 37 style mappings on the default patch, then the bundled presets as
/// their files hold them.
const std::vector<Case>& cases() {
    static const std::vector<Case> all = [] {
        std::vector<Case> v;
        for (const auto& s : styles()) {
            Case c{std::string("style ") + s.id, {}};
            c.preset.macros = styleMacros(s.id);
            v.push_back(c);
        }
        for (const auto& path : listJson(pluginPresetDir())) {
            const auto e = loadCorpusEntry(path, false);
            if (e.load.ok)
                v.push_back({"preset " + e.name, e.preset});
        }
        return v;
    }();
    return all;
}

std::vector<const Case*> bundledCases() {
    std::vector<const Case*> v;
    for (const auto& c : cases())
        if (c.name.rfind("preset ", 0) == 0)
            v.push_back(&c);
    return v;
}

/// Places of the parameters a macro set maps, in first-mapping order.
std::vector<std::size_t> mapped(const MacroSet& set) {
    std::vector<std::size_t> v;
    for (std::size_t m = 0; m < set.count; ++m)
        for (std::size_t t = 0; t < set.macros[m].targetCount; ++t) {
            const std::size_t i = *ParamRegistry::instance().indexOf(set.macros[m].targets[t].param);
            if (std::find(v.begin(), v.end(), i) == v.end())
                v.push_back(i);
        }
    return v;
}

/// The mapping of one parameter for linear curves, in double: the first mapping
/// sets from + (to - from) * knob, later ones add (to - from) * knob, each step
/// clamped to the range. Not rounded.
double wanted(const MacroSet& set, std::size_t index, const std::array<double, kKnobs>& knob) {
    const auto& spec = ParamRegistry::instance()[index];
    double value = 0.0;
    bool first = true;
    for (std::size_t m = 0; m < set.count; ++m) {
        for (std::size_t t = 0; t < set.macros[m].targetCount; ++t) {
            const auto& tg = set.macros[m].targets[t];
            if (tg.param != spec.id)
                continue;
            REQUIRE(tg.curve == 0.0f);
            const double offset = (static_cast<double>(tg.to) - static_cast<double>(tg.from)) * knob[m];
            value = first ? static_cast<double>(tg.from) + offset : value + offset;
            value = std::clamp(value, static_cast<double>(spec.min), static_cast<double>(spec.max));
            if (spec.type != ParamType::Float)
                value = std::round(value);
            first = false;
        }
    }
    return value;
}

bool matches(const ParamSpec& spec, float got, double want) {
    if (spec.type != ParamType::Float)
        return static_cast<double>(got) == want;
    return std::abs(static_cast<double>(got) - want) <= 1e-4 * (static_cast<double>(spec.max) - spec.min);
}

std::array<double, kKnobs> knobsOf(const EngineHost& h) {
    std::array<double, kKnobs> k{};
    for (std::size_t i = 0; i < kKnobs; ++i)
        k[i] = static_cast<double>(h.values[hostSlot(knobKey(i))]);
    return k;
}

/// What the effective values must be for the host's present array: empty, or
/// the first wrong key.
class Expectation {
public:
    explicit Expectation(const Preset& p) : set_(p.macros), base_(p.values), targets_(mapped(p.macros)) {
        isTarget_.assign(ParamRegistry::instance().size(), false);
        for (const auto i : targets_)
            isTarget_[i] = true;
    }

    std::string check(const EngineHost& h) const {
        const auto& reg = ParamRegistry::instance();
        const auto list = hostParams();
        const ParamValues& got = h.engine->effectiveValues();
        ParamValues base = base_;
        for (std::size_t i = 0; i < list.size(); ++i)
            base.setAt(list[i].index, h.values[i]);
        for (std::size_t i = 0; i < reg.size(); ++i)
            if (!isTarget_[i] && got.at(i) != base.at(i))
                return reg[i].key + " is not its host or preset value";
        const auto knobs = knobsOf(h);
        for (const auto i : targets_) {
            const double want = wanted(set_, i, knobs);
            if (!matches(reg[i], got.at(i), want))
                return reg[i].key + "=" + std::to_string(got.at(i)) + ", want " + std::to_string(want);
        }
        return {};
    }

private:
    MacroSet set_;
    ParamValues base_;
    std::vector<std::size_t> targets_;
    std::vector<bool> isTarget_;
};

float onKnobStep(float m) { return quantise(ParamRegistry::instance()[indexOfKey("macro1")], m); }

/// The preset without its macros, every mapped target at the display step of
/// the oracle's value.
Preset frozen(const Preset& p, const std::array<double, kKnobs>& knobs) {
    Preset out = p;
    out.macros = MacroSet{};
    for (const auto i : mapped(p.macros)) {
        const auto& spec = ParamRegistry::instance()[i];
        out.values.setAt(i, quantise(spec, static_cast<float>(wanted(p.macros, i, knobs))));
    }
    return out;
}

/// True when a mapped value lies within 1 percent of a display step from a
/// rounding tie.
bool nearTie(const MacroSet& set, const std::array<double, kKnobs>& knobs) {
    for (const auto i : mapped(set)) {
        const auto& spec = ParamRegistry::instance()[i];
        const double steps = wanted(set, i, knobs) / static_cast<double>(spec.step);
        if (std::abs(steps - std::floor(steps) - 0.5) < 0.01)
            return true;
    }
    return false;
}

} // namespace

TEST_CASE("a macro ramp moves its targets", "[p5-par-004][engine]") {
    REQUIRE(cases().size() >= 43);
    for (const auto& c : cases()) {
        INFO(c.name);
        REQUIRE_FALSE(mapped(c.preset.macros).empty());
        const Expectation expect(c.preset);
        for (const std::size_t block : {std::size_t{128}, std::size_t{1}, std::size_t{2048}}) {
            INFO("block " << block);
            EngineHost host;
            host.load(c.preset);
            for (std::size_t ramped = 0; ramped < kKnobs; ++ramped) {
                // The other knobs stand at places of their own, so a knob read from the
                // wrong host parameter shows.
                for (std::size_t k = 0; k < kKnobs; ++k)
                    host.set(knobKey(k), onKnobStep(0.11f * static_cast<float>(k + 1)));
                for (int step = 0; step <= 100; ++step) {
                    host.set(knobKey(ramped), onKnobStep(static_cast<float>(step) / 100.0f));
                    host.block(block);
                    const std::string wrong = expect.check(host);
                    if (!wrong.empty())
                        FAIL(knobKey(ramped) << " step " << step << ": " << wrong);
                }
            }
        }
    }
}

TEST_CASE("the next hit plays the mapped values", "[p5-par-004][engine]") {
    constexpr std::array<float, 5> kPositions{0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
    REQUIRE(bundledCases().size() >= 6);
    for (const Case* c : bundledCases()) {
        const MacroSet& set = c->preset.macros;
        for (std::size_t j = 0; j < kPositions.size(); ++j) {
            INFO(c->name << ", position set " << j);
            // Every knob sees every position, and no two neighbours the same one.
            std::array<float, kKnobs> knob{};
            std::array<double, kKnobs> exact{};
            for (std::size_t k = 0; k < kKnobs; ++k) {
                knob[k] = onKnobStep(kPositions[(j + k) % kPositions.size()]);
                exact[k] = static_cast<double>(knob[k]);
            }
            for (int tries = 0; nearTie(set, exact); ++tries) {
                REQUIRE(tries < 20);
                for (std::size_t k = 0; k < kKnobs; ++k) {
                    knob[k] = onKnobStep(knob[k] < 0.5f ? knob[k] + 0.001f : knob[k] - 0.001f);
                    exact[k] = static_cast<double>(knob[k]);
                }
            }
            const auto turn = [&knob](EngineHost& h) {
                for (std::size_t k = 0; k < kKnobs; ++k)
                    h.set(knobKey(k), knob[k]);
            };

            EngineHost still, moved;
            still.load(c->preset);
            moved.load(c->preset);
            ParamValues before;
            applyMacros(set, c->preset.values,
                        before); // only for the length of the first kick
            const std::int64_t first = kickLength(before) + 75 + 256;
            const auto unmoved = still.render(first, {noteOn(0)});

            Preset target = frozen(c->preset, exact);
            const std::int64_t second = kickLength(target.values) + 75 + 64;
            EngineHost fresh;
            fresh.load(target);
            turn(fresh); // without macros the knobs move nothing
            const auto want = fresh.render(second, {noteOn(0)});

            const auto got =
                moved.render(first + second, {noteOn(0), noteOn(first)}, Chunking::of(128), {Between{2000, turn}});
            REQUIRE(largest(unmoved) > 0.01f);
            REQUIRE(largest(want) > 0.01f);
            CHECK(firstMismatch(slice(got, 0, first), unmoved) == -1);
            CHECK(firstMismatch(slice(got, first, second), want) == -1);
        }
    }
}

TEST_CASE("every style mapping stays in range and moves", "[p5-par-004][engine]") {
    const auto& reg = ParamRegistry::instance();
    for (const auto& c : cases()) {
        INFO(c.name);
        const MacroSet& set = c.preset.macros;
        REQUIRE(set.count >= kMinStyleMacros);
        EngineHost host;
        host.load(c.preset);
        for (std::size_t k = 0; k < set.count; ++k) {
            INFO(knobKey(k) << " " << std::string(set.macros[k].name()));
            for (std::size_t o = 0; o < kKnobs; ++o)
                host.set(knobKey(o), 0.0f);
            const Macro& macro = set.macros[k];
            const std::vector<std::size_t> targets = mapped([&] {
                MacroSet one;
                one.add(macro);
                return one;
            }());
            std::vector<std::vector<float>> seen(targets.size());
            for (int step = 0; step <= 100; ++step) {
                host.set(knobKey(k), onKnobStep(static_cast<float>(step) / 100.0f));
                host.block(64);
                for (std::size_t t = 0; t < targets.size(); ++t)
                    seen[t].push_back(host.engine->effectiveValues().at(targets[t]));
            }
            bool moves = false;
            for (std::size_t t = 0; t < targets.size(); ++t) {
                const auto& spec = reg[targets[t]];
                INFO(spec.key);
                const auto& v = seen[t];
                CHECK(std::all_of(v.begin(), v.end(), [&](float x) { return x >= spec.min && x <= spec.max; }));
                moves = moves || v.front() != v.back();

                // Mapped once in the whole set: monotone, from at 0 and to at 1.
                std::size_t times = 0;
                const MacroTarget* own = nullptr;
                for (std::size_t m = 0; m < set.count; ++m)
                    for (std::size_t n = 0; n < set.macros[m].targetCount; ++n)
                        if (set.macros[m].targets[n].param == spec.id) {
                            ++times;
                            own = &set.macros[m].targets[n];
                        }
                if (times != 1)
                    continue;
                const bool up = own->to >= own->from;
                CHECK(std::is_sorted(v.begin(), v.end(), [&](float a, float b) { return up ? a < b : a > b; }));
                CHECK(matches(spec, v.front(), static_cast<double>(std::clamp(own->from, spec.min, spec.max))));
                CHECK(matches(spec, v.back(), static_cast<double>(std::clamp(own->to, spec.min, spec.max))));
            }
            CHECK(moves);
        }
    }
}

TEST_CASE("curved mappings by their properties", "[p5-par-004][engine]") {
    constexpr std::array<float, 4> kCurves{-1.0f, -0.5f, 0.5f, 1.0f};
    const std::array<const char*, 4> keys{"eq01.freq", "eq02.freq", "eq03.freq", "eq04.freq"};
    for (const bool rising : {true, false}) {
        INFO((rising ? "rising" : "falling"));
        const float from = rising ? 100.0f : 900.0f, to = rising ? 900.0f : 100.0f;
        Preset p;
        for (std::size_t m = 0; m < 4; ++m) {
            Macro macro{"c"};
            macro.addTarget({idOf(keys[m]), from, to, kCurves[m]});
            p.macros.add(macro);
        }
        EngineHost host;
        host.load(p);
        std::array<std::vector<float>, 4> seen;
        for (int step = 0; step <= 1000; ++step) {
            const float knob = onKnobStep(static_cast<float>(step) / 1000.0f);
            for (std::size_t m = 0; m < 4; ++m)
                host.set(knobKey(m), knob);
            host.block(64);
            for (std::size_t m = 0; m < 4; ++m)
                seen[m].push_back(host.engine->effectiveValues().at(indexOfKey(keys[m])));
        }
        std::array<float, 4> mid{};
        for (std::size_t m = 0; m < 4; ++m) {
            INFO("curve " << kCurves[m]);
            const auto& v = seen[m];
            CHECK(v.front() == from);
            CHECK(v.back() == to);
            CHECK(std::is_sorted(v.begin(), v.end(), [&](float a, float b) { return rising ? a < b : a > b; }));
            mid[m] = v[500];
            CHECK(std::abs(mid[m] - 500.0f) > 8.0f); // it bends
        }
        // Opposite curves bend to opposite sides of the straight line.
        CHECK((mid[0] - 500.0f) * (mid[3] - 500.0f) < 0.0f);
        CHECK((mid[1] - 500.0f) * (mid[2] - 500.0f) < 0.0f);
    }
}

TEST_CASE("hostile mappings", "[p5-par-004][engine]") {
    const auto& reg = ParamRegistry::instance();

    SECTION("falling, empty and stacked mappings, Int, Bool, Choice and Log "
            "targets") {
        Preset p;
        const std::array<const char*, 8> eight{"eq02.gain",      "punch.coarse",    "tail.enabled", "punch.waveform",
                                               "tail.pitchTime", "punch.pitchTime", "tail.level",   "punch.fine"};
        REQUIRE(reg[indexOfKey("punch.coarse")].type == ParamType::Int);
        REQUIRE(reg[indexOfKey("tail.enabled")].type == ParamType::Bool);
        REQUIRE(reg[indexOfKey("punch.waveform")].type == ParamType::Choice);
        REQUIRE(reg[indexOfKey("tail.pitchTime")].scale == ParamScale::Log);
        // Eight macros with eight targets each. The first one sets, the others only
        // add upwards, so the ranges are left at the top and it does not matter at
        // which step the clamp bites.
        const std::array<std::array<float, 2>, 8> first{{{20.0f, -20.0f}, // falling
                                                         {-20.0f, -3.0f},
                                                         {0.0f, 0.0f},
                                                         {1.0f, 1.0f},    // empty
                                                         {10.0f, 900.0f}, // Log, linear in plain units
                                                         {900.0f, 10.0f},
                                                         {-30.0f, -10.0f},
                                                         {5.0f, 5.0f}}};
        const std::array<float, 8> add{9.0f, 6.0f, 1.0f, 1.0f, 40.0f, 0.0f, 4.0f, 30.0f};
        for (std::size_t m = 0; m < kKnobs; ++m) {
            Macro macro{"h"};
            for (std::size_t t = 0; t < kMaxMacroTargets; ++t) {
                const float from = m == 0 ? first[t][0] : 0.0f;
                const float to = m == 0 ? first[t][1] : add[t];
                REQUIRE(macro.addTarget({idOf(eight[t]), from, to, 0.0f}));
            }
            REQUIRE(p.macros.add(macro));
        }
        const Expectation expect(p);
        EngineHost host;
        host.load(p);
        std::mt19937 rng(5);
        for (int step = 0; step < 400; ++step) {
            for (std::size_t k = 0; k < kKnobs; ++k)
                host.set(knobKey(k), step == 0 ? 0.0f : step == 1 ? 1.0f : static_cast<float>(rng() % 1001) / 1000.0f);
            host.block(64);
            const std::string wrong = expect.check(host);
            if (!wrong.empty())
                FAIL("step " << step << ": " << wrong);
        }
        // A single mapping pinned down: all knobs up leaves eq02.gain at the top.
        for (std::size_t k = 0; k < kKnobs; ++k)
            host.set(knobKey(k), 1.0f);
        host.block(64);
        CHECK(host.engine->effectiveValues().at(indexOfKey("eq02.gain")) == reg[indexOfKey("eq02.gain")].max);
    }

    SECTION("knobs above the preset's macro count move nothing") {
        const Preset* four = nullptr;
        for (const Case* c : bundledCases())
            if (c->preset.macros.count == 4)
                four = &c->preset;
        REQUIRE(four != nullptr);
        const auto run = [&](bool turned, std::vector<ParamValues>& values) {
            EngineHost host;
            host.load(*four);
            std::vector<float> out;
            for (int step = 0; step < 300; ++step) {
                if (turned)
                    for (std::size_t k = 4; k < kKnobs; ++k)
                        host.set(knobKey(k),
                                 onKnobStep(static_cast<float>((step * 7 + static_cast<int>(k) * 13) % 101) / 100.0f));
                std::vector<MidiEvent> events;
                if (step % 100 == 3)
                    events.push_back(noteAt(0));
                const auto part = host.block(128, events);
                out.insert(out.end(), part.begin(), part.end());
                ParamValues v = host.engine->effectiveValues();
                for (std::size_t k = 4; k < kKnobs; ++k)
                    v.set(pid::macro(static_cast<std::uint32_t>(k)), 0.0f);
                values.push_back(v);
            }
            return out;
        };
        std::vector<ParamValues> a, b;
        const auto still = run(false, a);
        const auto turned = run(true, b);
        REQUIRE(largest(still) > 0.01f);
        CHECK(firstMismatch(turned, still) == -1);
        CHECK(a == b);
    }

    SECTION("knob values no host should send") {
        constexpr float inf = std::numeric_limits<float>::infinity();
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const Preset& p = bundledCases().front()->preset;
        const auto at = [&](float knob) {
            EngineHost host;
            host.load(p);
            for (std::size_t k = 0; k < kKnobs; ++k)
                host.set(knobKey(k), 0.3f);
            host.block(64);
            for (std::size_t k = 0; k < kKnobs; ++k)
                host.set(knobKey(k), knob);
            const auto out = host.block(2048, {noteAt(0)});
            CHECK(largest(out) > 0.0f);
            const ParamValues v = host.engine->effectiveValues();
            for (std::size_t i = 0; i < reg.size(); ++i) {
                CHECK(std::isfinite(v.at(i)));
                CHECK(v.at(i) >= reg[i].min);
                CHECK(v.at(i) <= reg[i].max);
            }
            return v;
        };
        const ParamValues zero = at(0.0f), one = at(1.0f);
        REQUIRE_FALSE(zero == one);
        CHECK(at(nan) == zero); // the default of a knob is 0
        CHECK(at(-1.0f) == zero);
        CHECK(at(-0.0f) == zero);
        CHECK(at(-inf) == zero);
        CHECK(at(2.0f) == one);
        CHECK(at(1e30f) == one);
        CHECK(at(inf) == one);
    }

    SECTION("a mapped target ignores its host value until a preset without the "
            "mapping is loaded") {
        const std::size_t slot = hostSlot("punch.level"), at = indexOfKey("punch.level");
        Preset with, without;
        Macro macro{"m"};
        macro.addTarget({idOf("punch.level"), -20.0f, -4.0f, 0.0f});
        with.macros.add(macro);
        without.values.setAt(at, -9.0f);

        EngineHost host;
        auto loader = std::make_unique<PresetLoader>(*host.engine);
        const auto load = [&](const Preset& p) {
            REQUIRE(loader->load({p.values, p.macros, p.curves}, host.values.data()));
            const auto list = hostParams();
            for (std::size_t i = 0; i < list.size(); ++i)
                host.values[i] = p.values.at(list[i].index);
            loader->hostValuesWritten();
        };
        const auto level = [&] {
            std::vector<float> out(64);
            loader->processBlock(out.data(), out.size(), host.values.data(), host.bpm, nullptr, 0);
            return host.engine->effectiveValues().at(at);
        };
        load(with);
        CHECK(level() == -20.0f);
        for (const float own : {-33.0f, 6.0f, -60.0f}) {
            host.values[slot] = own;
            CHECK(level() == -20.0f);
        }
        host.set("macro1", 1.0f);
        host.values[slot] = -12.0f;
        CHECK(level() == -4.0f);
        load(without);
        CHECK(level() == -9.0f);
        host.values[slot] = -17.0f;
        CHECK(level() == -17.0f);
        host.set("macro1", 0.5f);
        CHECK(level() == -17.0f);
        CHECK(loader->unresolvedNotes() == 0u);
    }

    SECTION("every host slot changes in every block for two seconds") {
        const auto list = hostParams();
        const auto notes = [&](const Preset& p) {
            EngineHost host;
            host.load(p);
            std::mt19937 rng(256);
            std::uniform_real_distribution<float> unit(0.0f, 1.0f);
            const long before = audioThreadAllocations();
            for (int step = 0; step < 750; ++step) { // 2 s at 48 kHz
                for (std::size_t i = 0; i < host.values.size(); ++i)
                    host.values[i] = i < list.size() ? fromNormalised(reg[list[i].index], unit(rng)) : unit(rng);
                std::vector<MidiEvent> events;
                if (step % 75 == 1)
                    events.push_back(noteAt(5));
                host.block(128, events);
            }
            CHECK(host.engine->setParamsCalls() >= 9u);
            if (allocCounterActive())
                CHECK(audioThreadAllocations() - before == 0);
        };
        for (const Case* c : bundledCases()) {
            INFO(c->name);
            notes(c->preset);
        }
    }
}

// ---- Row 6b ----

namespace {

/// Every byte that counts, compared as bits.
void requireSameBits(const MacroSet& got, const MacroSet& want) {
    REQUIRE(got.count == want.count);
    const auto bits = [](float f) { return std::bit_cast<std::uint32_t>(f); };
    for (std::size_t m = 0; m < want.count; ++m) {
        INFO("macro " << m);
        REQUIRE(got.macros[m].nameBuf == want.macros[m].nameBuf);
        REQUIRE(got.macros[m].targetCount == want.macros[m].targetCount);
        for (std::size_t t = 0; t < want.macros[m].targetCount; ++t) {
            INFO("target " << t);
            const auto &a = got.macros[m].targets[t], &b = want.macros[m].targets[t];
            REQUIRE(a.param == b.param);
            REQUIRE(bits(a.from) == bits(b.from));
            REQUIRE(bits(a.to) == bits(b.to));
            REQUIRE(bits(a.curve) == bits(b.curve));
        }
    }
}

void roundTrip(const Preset& p) {
    Preset back;
    const auto result = loadPreset(savePreset(p), back);
    INFO(result.error);
    REQUIRE(result.ok);
    CHECK(result.warnings.empty());
    requireSameBits(back.macros, p.macros);
}

} // namespace

TEST_CASE("a macro set survives its JSON", "[p5-par-004][engine]") {
    for (const auto& c : cases()) {
        INFO(c.name);
        Preset p = c.preset;
        roundTrip(p);
    }

    const auto& reg = ParamRegistry::instance();
    std::vector<std::size_t> targets;
    for (const auto& h : hostParams())
        if (!isMacroParam(reg[h.index].id))
            targets.push_back(h.index);
    // 24 bytes of UTF-8 each.
    const std::array<std::string, 4> names{"\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9"
                                           "\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9",
                                           "\xE2\x82\xAC\xE2\x82\xAC\xE2\x82\xAC\xE2\x82\xAC"
                                           "\xE2\x82\xAC\xE2\x82\xAC\xE2\x82\xAC\xE2\x82\xAC",
                                           "\xF0\x9F\xA5\x81\xF0\x9F\xA5\x81\xF0\x9F\xA5\x81"
                                           "\xF0\x9F\xA5\x81\xF0\x9F\xA5\x81\xF0\x9F\xA5\x81",
                                           "Growl \"wide\" & 'deep' 12"};
    std::mt19937 rng(200);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    for (int n = 0; n < 200; ++n) {
        INFO("seeded set " << n);
        Preset p;
        for (std::size_t m = 0; m < kMaxMacros; ++m) {
            const std::string& name = names[rng() % names.size()];
            REQUIRE(name.size() == kMacroNameLength);
            Macro macro{name};
            for (std::size_t t = 0; t < kMaxMacroTargets; ++t) {
                const auto& spec = reg[targets[rng() % targets.size()]];
                const float curve = t == 0 ? -1.0f : t == 1 ? 1.0f : unit(rng) * 2.0f - 1.0f;
                const float from = std::clamp(spec.min + unit(rng) * (spec.max - spec.min), spec.min, spec.max);
                const float to = std::clamp(spec.min + unit(rng) * (spec.max - spec.min), spec.min, spec.max);
                REQUIRE(macro.addTarget({spec.id, from, to, curve}));
            }
            REQUIRE(p.macros.add(macro));
        }
        roundTrip(p);
    }
}

// ---- Row 7 ----

TEST_CASE("the macro knobs are inside the 208", "[p5-par-004][engine]") {
    const auto& reg = ParamRegistry::instance();
    CHECK(reg.automatable().size() == 208);
    CHECK(reg.automatable().size() <= kMaxAutomatable);
    const auto list = hostParams();
    CHECK(list.size() == 208);

    std::vector<std::size_t> found;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].id.rfind("macro", 0) == 0)
            found.push_back(i);
    REQUIRE(found.size() == kKnobs);
    for (std::size_t k = 0; k < kKnobs; ++k) {
        const HostParam& h = list[found[k]];
        CHECK(h.id == knobKey(k));
        CHECK(h.name == "Macro " + std::to_string(k + 1));
        CHECK(h.numSteps == 0);
        const auto& spec = reg[h.index];
        CHECK(spec.id == pid::macro(static_cast<std::uint32_t>(k)));
        CHECK(spec.min == 0.0f);
        CHECK(spec.max == 1.0f);
        CHECK(spec.def == 0.0f);
    }

    const auto golden = pluginPresetDir().parent_path().parent_path() / "tests" / "golden";
    for (const char* file : {"param_schema_v1.json", "param_schema_v2.json"}) {
        INFO(file);
        std::ifstream in(golden / file, std::ios::binary);
        const std::string frozenText{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        REQUIRE_FALSE(frozenText.empty());
        CHECK(checkSchemaCompatible(frozenText, reg).empty());
    }
}
