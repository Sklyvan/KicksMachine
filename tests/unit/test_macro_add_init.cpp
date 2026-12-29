// P5-PAR-006 rows 7, 8, 9 and 13: the four knobs of Init, the sets saved on the
// old Init, and which rows of the window a macro locks.

#include "EngineHost.h"
#include "MacroAddSupport.h"
#include "RenderHelpers.h"
#include "TestScratch.h"
#include "fixtures/state_before_adding/Harness.h"

#include "engine/Json.h"
#include "engine/PluginState.h"
#include "engine/PresetCatalog.h"
#include "engine/RenderKey.h"
#include "engine/Session.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test;
using namespace km::test::macroadd;
using km::test::before_adding::catalogue;
using km::test::before_adding::Instance;

namespace {

const PresetEntry &initEntry() {
  const PresetEntry *e = catalogue().find(kInitPresetId);
  REQUIRE(e != nullptr);
  return *e;
}

std::string macroKey(std::size_t m) { return "macro" + std::to_string(m + 1); }

std::string fixtureState(const char *name) {
  const std::string text =
      readFileBytes(std::filesystem::path(KM_BEFORE_ADDING_DIR) /
                    (std::string(name) + ".state.json"));
  REQUIRE_FALSE(text.empty());
  return text;
}

std::size_t differences(const ParamValues &a, const ParamValues &b) {
  std::size_t n = 0;
  for (std::size_t i = 0; i < registry().size(); ++i)
    n += sameBits(a.at(i), b.at(i)) ? 0u : 1u;
  return n;
}

} // namespace

// ---- Row 7 ----

TEST_CASE(
    "Init has the knobs Punch, Tail, Drive and Length, all adding and at 0",
    "[p5-par-006][engine]") {
  const PresetEntry &init = initEntry();
  REQUIRE(init.preset.macros.count == 4);
  for (std::size_t m = 0; m < 4; ++m) {
    const InitKnob &want = kInitKnobs[m];
    INFO(want.name);
    const Macro &macro = init.preset.macros.macros[m];
    CHECK(macro.name() == want.name);
    REQUIRE(macro.targetCount == 1);
    CHECK(macro.targets[0].param == idOf(want.key));
    CHECK(macro.targets[0].from == want.from);
    CHECK(macro.targets[0].to == want.to);
    CHECK(macro.targets[0].curve == 0.0f);
    CHECK(macro.targets[0].mode == MacroMode::Add);
  }
  CHECK(validateMacros(init.preset.macros).empty());
  CHECK(init.preset.values == ParamValues{});
  for (std::uint32_t m = 0; m < pid::kNumMacros; ++m)
    CHECK(init.preset.values.get(pid::macro(m)) == 0.0f);
  CHECK(init.preset.meta.name == "Init");
}

TEST_CASE("Init sounds as the default values without macros",
          "[p5-par-006][engine]") {
  const Preset init = initEntry().preset;
  REQUIRE(init.macros.count == 4);
  ParamValues effective;
  applyMacros(init.macros, init.values, effective);
  CHECK(differences(effective, ParamValues{}) == 0u);
  for (const double rate : {44100.0, 48000.0, 96000.0}) {
    INFO(rate);
    const auto rendered =
        renderReference(effective, 29, 127, 150.0, rate, true);
    const auto plain =
        renderReference(ParamValues{}, 29, 127, 150.0, rate, true);
    REQUIRE(plain.ok);
    CHECK(sameBytes(rendered.x, plain.x));

    const auto total = static_cast<std::int64_t>(0.75 * rate);
    const std::vector<Midi> notes = {
        noteOn(0, 29, 127),
        noteOn(static_cast<std::int64_t>(0.3 * rate), 36, 64)};
    EngineHost with(rate, 512), without(rate, 512);
    REQUIRE(with.prepared);
    REQUIRE(without.prepared);
    with.load(init);
    without.load(Preset{});
    const auto a = with.render(total, notes), b = without.render(total, notes);
    REQUIRE(largest(b) > 0.05f);
    CHECK(firstMismatch(a, b) == -1);
  }
}

TEST_CASE("an instance that loaded nothing has working knobs",
          "[p5-par-006][engine]") {
  for (std::size_t m = 0; m < 4; ++m) {
    INFO(kInitKnobs[m].name);
    Instance fresh; // what the plugin starts with: the list shows Init
    REQUIRE(fresh.controller.session().macroCount() == 4);
    fresh.set(macroKey(m), 1.0f);
    CHECK(fresh.effective().at(indexOf(kInitKnobs[m].key)) == kInitKnobs[m].to);
    // Its own saved state, opened again, is the same sound.
    Instance again;
    REQUIRE(again.controller.restore(fresh.controller.save()).ok);
    CHECK_FALSE(again.controller.session().isOwnCopy());
    CHECK(differences(again.effective(), fresh.effective()) == 0u);
  }
  Instance fresh, chosen;
  REQUIRE(chosen.controller.loadPreset(kInitPresetId));
  for (Instance *x : {&fresh, &chosen})
    x->set("macro2", 0.5f);
  CHECK(differences(fresh.effective(), chosen.effective()) == 0u);
}

// ---- Row 8 ----

namespace {

constexpr double kRate = 48000.0;

/// Two seconds of F1 on Init through the engine, with these host values.
std::vector<float>
initKick(const std::vector<std::pair<std::string, float>> &host) {
  EngineHost h(kRate, 512);
  REQUIRE(h.prepared);
  h.load(initEntry().preset);
  for (const auto &[key, value] : host)
    h.set(key, value);
  return h.render(96000, {noteOn(0)});
}

double rmsDb(const std::vector<float> &x, double from, double to) {
  const auto a = static_cast<std::size_t>(from * kRate),
             b = static_cast<std::size_t>(to * kRate);
  double sum = 0.0;
  for (std::size_t i = a; i < b && i < x.size(); ++i)
    sum += static_cast<double>(x[i]) * x[i];
  return 10.0 * std::log10(sum / static_cast<double>(b - a) + 1e-30);
}
/// The click: energy above 700 Hz in the first 20 ms.
double punchDb(const std::vector<float> &x) {
  std::vector<float> y = x;
  const double a = std::exp(-2.0 * 3.14159265358979 * 700.0 / kRate);
  for (int pole = 0; pole < 4; ++pole) {
    double low = 0.0;
    for (float &v : y) {
      low = (1.0 - a) * v + a * low;
      v = static_cast<float>(v - low);
    }
  }
  return rmsDb(y, 0.0, 0.02);
}
double tailDb(const std::vector<float> &x) { return rmsDb(x, 0.2, 0.45); }
double loudnessDb(const std::vector<float> &x) { return rmsDb(x, 0.0, 0.4); }
/// Up to the last sample within 40 dB of the peak.
double lengthMs(const std::vector<float> &x) {
  const float threshold = 0.01f * largest(x);
  std::size_t last = 0;
  for (std::size_t i = 0; i < x.size(); ++i)
    if (std::abs(x[i]) > threshold)
      last = i;
  return 1000.0 * static_cast<double>(last) / kRate;
}

struct Heard {
  std::function<double(const std::vector<float> &)> measure;
  double atLeast; ///< dB, or ms for the length
  float below;    ///< an own value below the default
};
const Heard kHeard[4] = {{punchDb, 1.0, 12.0f},
                         {tailDb, 1.0, -20.0f},
                         {loudnessDb, 1.0, 0.0f},
                         {lengthMs, 100.0, 20.0f}};

} // namespace

TEST_CASE("each knob of Init does what it names", "[p5-par-006][engine]") {
  REQUIRE(initEntry().preset.macros.count == 4);
  const std::vector<float> at0 = initKick({});
  for (std::size_t m = 0; m < 4; ++m) {
    INFO(kInitKnobs[m].name);
    const std::vector<float> at1 = initKick({{macroKey(m), 1.0f}});
    CHECK(kHeard[m].measure(at1) - kHeard[m].measure(at0) > kHeard[m].atLeast);
  }
}

TEST_CASE(
    "the parameters under the knobs of Init still answer below their default",
    "[p5-par-006][engine]") {
  REQUIRE(initEntry().preset.macros.count == 4);
  const std::vector<float> at0 = initKick({});
  for (std::size_t m = 0; m < 4; ++m) {
    const InitKnob &knob = kInitKnobs[m];
    INFO(knob.name << ": " << knob.key);
    const float own = kHeard[m].below;
    REQUIRE(own < knob.from);
    const std::vector<float> lower = initKick({{knob.key, own}});
    CHECK(kHeard[m].measure(at0) - kHeard[m].measure(lower) >
          kHeard[m].atLeast);
    // And the knob goes on top of it: own value plus to - from.
    const std::vector<float> both =
        initKick({{knob.key, own}, {macroKey(m), 1.0f}});
    CHECK(kHeard[m].measure(both) - kHeard[m].measure(lower) >
          kHeard[m].atLeast);
    Instance x;
    REQUIRE(x.controller.loadPreset(kInitPresetId));
    x.set(knob.key, own);
    x.set(macroKey(m), 1.0f);
    CHECK(x.effective().at(indexOf(knob.key)) == own + (knob.to - knob.from));
  }
}

// ---- Row 9 ----

TEST_CASE("Init as it was stays reachable beside the list",
          "[p5-par-006][engine]") {
  const PresetEntry &plain = catalogue().plainInit();
  CHECK(plain.id == kInitPresetId);
  CHECK(plain.preset.meta.name == "Init");
  CHECK(plain.preset.macros.count == 0);
  CHECK(plain.preset.values == ParamValues{});
  CHECK_FALSE(plain.unverified);
  CHECK(plain.family.empty());
  for (const PresetEntry &e : catalogue().entries())
    CHECK(&e != &plain);
  CHECK(catalogue().find(kInitPresetId) != &plain);
  CHECK(catalogue().find(kInitPresetId) == &catalogue().entries().front());
}

TEST_CASE("a set saved on the old Init opens as Init without knobs",
          "[p5-par-006][engine]") {
  for (const char *name : {"init_untouched", "init_knobs_full", "init_moved"}) {
    INFO(name);
    Instance x;
    REQUIRE(x.controller.loadPreset("zaag_01")); // something else before
    const StateResult result = x.controller.restore(fixtureState(name));
    REQUIRE(result.ok);
    CHECK(result.warnings.empty());
    const Session session = x.controller.session();
    CHECK(&session.current() == &catalogue().plainInit());
    CHECK_FALSE(session.isOwnCopy());
    CHECK(session.current().preset.meta.name == "Init");
    REQUIRE(session.macroCount() == 0);
    for (std::size_t m = 0; m < kMaxMacros; ++m)
      CHECK(session.macroName(m).empty());
    for (const InitKnob &k : kInitKnobs)
      CHECK_FALSE(session.macroOf(idOf(k.key)).has_value());

    // The knobs of the host still do nothing.
    const ParamValues was = x.effective();
    for (const float knob : {0.0f, 1.0f, 0.3f}) {
      for (std::size_t m = 0; m < kMaxMacros; ++m)
        x.set(macroKey(m), knob);
      ParamValues now = x.effective();
      for (std::uint32_t m = 0; m < pid::kNumMacros; ++m)
        now.set(pid::macro(m), was.get(pid::macro(m)));
      CHECK(differences(now, was) == 0u);
    }

    // Saved and opened again it is the same.
    const std::string saved = x.controller.save();
    Instance next;
    REQUIRE(next.controller.restore(saved).ok);
    CHECK(&next.controller.session().current() == &catalogue().plainInit());
    CHECK(next.controller.save() == saved);

    // Choosing Init from the list gives the knobs.
    REQUIRE(next.controller.loadPreset(kInitPresetId));
    CHECK(&next.controller.session().current() ==
          catalogue().find(kInitPresetId));
    CHECK(next.controller.session().macroCount() == 4);
    for (std::size_t m = 0; m < kMaxMacros; ++m)
      CHECK(next.host[hostSlot(macroKey(m))] == 0.0f);
    CHECK(differences(next.effective(), ParamValues{}) == 0u);
  }
}

TEST_CASE("only Init as it was or as it is opens as Init",
          "[p5-par-006][engine]") {
  const PresetEntry &init = initEntry();
  REQUIRE(init.preset.macros.count == 4);
  Session session(catalogue());
  CHECK(&session.current() == &init);

  // Saved on the Init of now.
  Instance source;
  REQUIRE(source.controller.loadPreset(kInitPresetId));
  source.set("macro2", 0.5f);
  Instance x;
  REQUIRE(x.controller.restore(source.controller.save()).ok);
  CHECK(&x.controller.session().current() == &init);
  CHECK_FALSE(x.controller.session().isOwnCopy());
  CHECK(x.effective().at(indexOf("tail.level")) == 1.5f);

  const auto ownCopy = [&](const PluginState &state) {
    session.restore(state);
    return session.isOwnCopy();
  };
  Preset other; // the old Init with one value behind the host's reach changed
  other.values.setAt(indexOf("voice.length"), 1.0f);
  CHECK(ownCopy({"init", other}));
  CHECK(session.macroCount() == 0);
  other = Preset{};
  other.meta.name = "Mine";
  CHECK(ownCopy({"init", other}));
  other = init.preset; // four knobs, one with another range
  other.macros.macros[1].targets[0].to = 3.0f;
  CHECK(ownCopy({"init", other}));
  CHECK(session.macroCount() == 4);
  other = init.preset; // four knobs that set
  for (std::size_t m = 0; m < 4; ++m)
    other.macros.macros[m].targets[0].mode = MacroMode::Set;
  CHECK(ownCopy({"init", other}));
  other = init.preset; // three of the four
  other.macros.count = 3;
  CHECK(ownCopy({"init", other}));
  CHECK(ownCopy({"raw_01", Preset{}}));
  CHECK(ownCopy({"", Preset{}}));
}

// ---- Row 13 ----

TEST_CASE("a macro locks a row only through a setting mapping",
          "[p5-par-006][engine]") {
  const MacroTarget sets = setting("tail.level", -20.0f, -10.0f),
                    adds = adding("tail.level", -3.0f, 6.0f);
  const MacroTarget elsewhere = setting("punch.fine", 0.0f, 10.0f);
  Session session(catalogue());
  const auto locked = [&](const std::vector<std::vector<MacroTarget>> &knobs)
      -> std::optional<std::size_t> {
    Preset p;
    p.macros = setOf(knobs);
    session.restore({"", p});
    REQUIRE(session.macroCount() == knobs.size());
    return session.macroOf(idOf("tail.level"));
  };
  const std::optional<std::size_t> none;
  CHECK(locked({{adds}}) == none);
  CHECK(locked({{adds, adds}, {adds}}) == none);
  CHECK(locked({{adds}, {elsewhere}}) == none);
  CHECK(locked({{adds}, {sets}}) == 1u);
  CHECK(locked({{sets}, {adds}}) == 0u);
  CHECK(locked({{adds, sets}}) == 0u);
  CHECK(locked({{sets, adds}}) == 0u);
  CHECK(locked({{adds}, {sets}, {adds}}) == 1u);
  CHECK(locked({{adds}, {elsewhere, adds}, {adds}, {elsewhere, sets}}) == 3u);
  CHECK(locked({{sets}, {sets}}) == 0u); // the first setting one, as today
  // The other parameter of such a set is not touched by the question.
  CHECK(locked({{adds}, {elsewhere}}) == none);
  CHECK(session.macroOf(idOf("punch.fine")) == 1u);
}

TEST_CASE("no row of Init is locked", "[p5-par-006][engine]") {
  Instance x;
  const auto unlocked = [&] {
    const Session s = x.controller.session();
    REQUIRE(s.macroCount() == 4);
    for (const InitKnob &k : kInitKnobs) {
      INFO(k.key);
      CHECK_FALSE(s.macroOf(idOf(k.key)).has_value());
    }
  };
  unlocked();
  REQUIRE(x.controller.loadPreset(kInitPresetId));
  unlocked();
  x.set("macro1", 0.4f);
  REQUIRE(x.controller.restore(x.controller.save()).ok);
  unlocked();
}
