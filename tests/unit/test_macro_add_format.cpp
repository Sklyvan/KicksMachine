// P5-PAR-006 rows 5 and 6: the field "mode", the format name
// "kicksmachine.preset.2" in preset files and saved sets, and that the builds
// of today refuse it.

#include "MacroAddSupport.h"
#include "fixtures/state_before_adding/Harness.h"

#include "engine/Json.h"
#include "engine/PluginState.h"
#include "engine/Preset.h"
#include "engine/Session.h"

#include <catch2/catch_test_macros.hpp>

#include <span>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test::macroadd;
using km::test::before_adding::Instance;

namespace {

constexpr const char *kNewer = "made by a newer version of KicksMachine";

json::Value parsed(const std::string &text) {
  json::Value v;
  REQUIRE(json::parse(text, v).ok);
  return v;
}
std::string formatOf(const json::Value &preset) {
  const json::Value *f = preset.get("format");
  return f != nullptr && f->isString() ? f->asString() : std::string("(none)");
}

/// Every key "mode" below v gets `mode`.
json::Value withMode(const json::Value &v, const json::Value &mode) {
  if (v.isObject()) {
    json::Value out = json::Value::object();
    for (std::size_t i = 0; i < v.size(); ++i)
      out.set(v.keyAt(i),
              v.keyAt(i) == "mode" ? mode : withMode(v.valueAt(i), mode));
    return out;
  }
  if (v.isArray()) {
    json::Value out = json::Value::array();
    for (std::size_t i = 0; i < v.size(); ++i)
      out.push(withMode(v.at(i), mode));
    return out;
  }
  return v;
}
json::Value withFormat(json::Value preset, const char *name) {
  preset.set("format", json::Value(name));
  return preset;
}

/// "mode" of every target in file order; "(none)" where there is none.
std::vector<std::string> modesIn(const json::Value &preset) {
  std::vector<std::string> out;
  const json::Value *macros = preset.get("macros");
  REQUIRE(macros != nullptr);
  for (std::size_t m = 0; m < macros->size(); ++m) {
    const json::Value *targets = macros->at(m).get("targets");
    REQUIRE(targets != nullptr);
    for (std::size_t t = 0; t < targets->size(); ++t) {
      const json::Value *mode = targets->at(t).get("mode");
      out.push_back(mode == nullptr    ? "(none)"
                    : mode->isString() ? mode->asString()
                                       : "(not a word)");
    }
  }
  return out;
}

bool mentions(const std::vector<std::string> &warnings, const char *word) {
  for (const auto &w : warnings)
    if (w.find(word) != std::string::npos)
      return true;
  return false;
}

Preset settingPreset() {
  Preset p = addingPreset();
  for (std::size_t m = 0; m < p.macros.count; ++m)
    for (std::size_t t = 0; t < p.macros.macros[m].targetCount; ++t)
      p.macros.macros[m].targets[t].mode = MacroMode::Set;
  return p;
}

/// The check of the loader of main 7e8de7e on the format name, written out
/// (engine/Preset.cpp there).
bool todayRefuses(const json::Value &preset) {
  const json::Value *f = preset.get("format");
  return f != nullptr &&
         (!f->isString() || f->asString() != "kicksmachine.preset");
}

} // namespace

TEST_CASE("a preset with an adding mapping is saved under the new format name",
          "[p5-par-006][engine]") {
  CHECK(std::string(kPresetFormat) == "kicksmachine.preset");
  CHECK(std::string(kPresetFormatAdding) == "kicksmachine.preset.2");
  const Preset p = addingPreset();
  const std::string text = savePreset(p);
  const json::Value root = parsed(text);
  CHECK(formatOf(root) == "kicksmachine.preset.2");
  CHECK(modesIn(root) ==
        std::vector<std::string>{"add", "(none)", "add"}); // never "set"
  CHECK(formatOf(presetToJson(p)) == "kicksmachine.preset.2");

  Preset back;
  const PresetResult result = loadPreset(text, back);
  REQUIRE(result.ok);
  CHECK(result.warnings.empty());
  CHECK(sameMappings(back.macros, p.macros));
  CHECK(savePreset(back) == text);
  Preset fromValue;
  REQUIRE(presetFromJson(presetToJson(p), fromValue).ok);
  CHECK(sameMappings(fromValue.macros, p.macros));

  // The last of eight macros and targets is enough for the new name.
  Preset last = settingPreset();
  Macro macro("Late");
  macro.addTarget(adding("punch.fine", 0.0f, 10.0f));
  while (last.macros.count < kMaxMacros - 1) {
    Macro filler("Filler");
    filler.addTarget(setting("master.gain", -6.0f, 0.0f));
    REQUIRE(last.macros.add(filler));
  }
  REQUIRE(last.macros.add(macro));
  CHECK(formatOf(parsed(savePreset(last))) == "kicksmachine.preset.2");
}

TEST_CASE("every other preset keeps the old name and no field",
          "[p5-par-006][engine]") {
  Preset none;
  for (const Preset &p : {none, settingPreset()}) {
    const std::string text = savePreset(p);
    CHECK(formatOf(parsed(text)) == "kicksmachine.preset");
    CHECK(text.find("\"mode\"") == std::string::npos);
  }
  // Taking the adding mappings away gives the old name back.
  Preset loaded;
  REQUIRE(loadPreset(savePreset(addingPreset()), loaded).ok);
  loaded.macros = settingPreset().macros;
  CHECK(savePreset(loaded) == savePreset(settingPreset()));
}

TEST_CASE("the loader takes both names", "[p5-par-006][engine]") {
  SECTION("an adding mapping under the old name loads, with a warning") {
    const json::Value root =
        withFormat(parsed(savePreset(addingPreset())), "kicksmachine.preset");
    Preset p;
    const PresetResult result = loadPreset(json::write(root), p);
    REQUIRE(result.ok);
    CHECK_FALSE(result.warnings.empty());
    CHECK(sameMappings(p.macros, addingPreset().macros));
    CHECK(formatOf(parsed(savePreset(p))) == "kicksmachine.preset.2");
  }
  SECTION("the new name without an adding mapping loads") {
    const json::Value root = withFormat(parsed(savePreset(settingPreset())),
                                        "kicksmachine.preset.2");
    Preset p;
    const PresetResult result = loadPreset(json::write(root), p);
    REQUIRE(result.ok);
    CHECK(result.warnings.empty());
    CHECK(savePreset(p) == savePreset(settingPreset()));
  }
}

TEST_CASE("an unknown newer format name is refused and nothing changes",
          "[p5-par-006][engine]") {
  const Preset adds = addingPreset();
  for (const char *name : {"kicksmachine.preset.3", "kicksmachine.preset.1",
                           "kicksmachine.preset.22", "kicksmachine.preset.10",
                           "kicksmachine.preset.2x", "kicksmachine.preset.02",
                           "kicksmachine.preset.2.1", "kicksmachine.preset.",
                           "kicksmachine.preset.add"}) {
    INFO(name);
    Preset out = settingPreset();
    out.meta.name = "Before";
    const std::string before = savePreset(out);
    const PresetResult result = loadPreset(
        json::write(withFormat(parsed(savePreset(adds)), name)), out);
    CHECK_FALSE(result.ok);
    CHECK(result.error.find(kNewer) != std::string::npos);
    CHECK(savePreset(out) == before);
  }
  // Names that are not of this kind are refused as today.
  for (const char *name :
       {"kicksmachine.presets", "kicksmachine.preset2", "KicksMachine.preset.2",
        "kicksmachine.preset ", ""}) {
    INFO(name);
    Preset out;
    CHECK_FALSE(
        loadPreset(json::write(withFormat(parsed(savePreset(adds)), name)), out)
            .ok);
  }
}

TEST_CASE("a wrong mode is warned about and taken as setting",
          "[p5-par-006][engine]") {
  const json::Value saved = parsed(savePreset(addingPreset()));
  const std::vector<json::Value> wrong = {
      json::Value(1),      json::Value(0.0),     json::Value(true),
      json::Value(),       json::Value::array(), json::Value::object(),
      json::Value("Add"),  json::Value("ADD"),   json::Value("add "),
      json::Value(" add"), json::Value("adds"),  json::Value("sub"),
      json::Value("Set"),  json::Value("")};
  for (std::size_t i = 0; i < wrong.size(); ++i)
    for (const char *name : {"kicksmachine.preset.2", "kicksmachine.preset"}) {
      INFO("value " << i << " under " << name);
      Preset p;
      const PresetResult result = loadPreset(
          json::write(withFormat(withMode(saved, wrong[i]), name)), p);
      REQUIRE(result.ok);
      CHECK(mentions(result.warnings, "mode"));
      CHECK(sameMappings(p.macros, settingPreset().macros));
      CHECK(savePreset(p) == savePreset(settingPreset()));
    }
  // "set" is a right one.
  Preset p;
  const PresetResult result =
      loadPreset(json::write(withMode(saved, json::Value("set"))), p);
  REQUIRE(result.ok);
  CHECK(result.warnings.empty());
  CHECK(sameMappings(p.macros, settingPreset().macros));
}

TEST_CASE("a saved set holds the preset in the same form",
          "[p5-par-006][engine]") {
  const std::string text = saveState({"", addingPreset()});
  const json::Value root = parsed(text);
  REQUIRE(root.get("preset") != nullptr);
  REQUIRE(root.get("state_version") != nullptr);
  CHECK(root.get("state_version")->asNumber() == 2.0);
  CHECK(kStateVersion == 2);
  CHECK(formatOf(*root.get("preset")) == "kicksmachine.preset.2");
  PluginState back;
  const StateResult result = loadState(text, back);
  REQUIRE(result.ok);
  CHECK(result.warnings.empty());
  CHECK(sameMappings(back.preset.macros, addingPreset().macros));
  CHECK(saveState(back) == text);

  const std::string plain = saveState({"", settingPreset()});
  CHECK(formatOf(*parsed(plain).get("preset")) == "kicksmachine.preset");
  CHECK(plain.find("\"mode\"") == std::string::npos);
}

TEST_CASE(
    "a set from a newer version is refused and the instance stays as it was",
    "[p5-par-006][engine]") {
  json::Value root = parsed(saveState({"", addingPreset()}));
  root.set("preset", withFormat(*root.get("preset"), "kicksmachine.preset.3"));
  const std::string newer = json::write(root);

  PluginState out{"zaag_01", settingPreset()};
  const std::string before = saveState(out);
  CHECK_FALSE(loadState(newer, out).ok);
  CHECK(saveState(out) == before);

  Instance x;
  REQUIRE(x.controller.loadPreset("zaag_01"));
  x.set("macro1", 0.7f);
  const std::string was = x.controller.save();
  const auto host = x.host;
  const ParamValues played = x.effective();
  const StateResult result = x.controller.restore(newer);
  CHECK_FALSE(result.ok);
  CHECK(result.error.find(kNewer) != std::string::npos);
  CHECK(x.controller.save() == was);
  CHECK(x.host == host);
  const ParamValues now = x.effective();
  std::size_t different = 0;
  for (std::size_t i = 0; i < registry().size(); ++i)
    different += now.at(i) != played.at(i) ? 1u : 0u;
  CHECK(different == 0u);
  CHECK(x.controller.session().current().id == "zaag_01");
}

TEST_CASE("a reopened set knows its own preset by the mode too",
          "[p5-par-006][engine]") {
  const std::string text = savePreset(addingPreset());
  const BundledPreset bundled{"adding_01", text};
  const PresetCatalog catalogue(std::span(&bundled, 1));
  REQUIRE(catalogue.rejected() == 0u);
  const PresetEntry *entry = catalogue.find("adding_01");
  REQUIRE(entry != nullptr);

  Session session(catalogue);
  session.restore({"adding_01", entry->preset});
  CHECK_FALSE(session.isOwnCopy());
  for (std::size_t m = 0; m < entry->preset.macros.count; ++m)
    for (std::size_t t = 0; t < entry->preset.macros.macros[m].targetCount;
         ++t) {
      INFO("macro " << m << ", target " << t);
      Preset other = entry->preset;
      MacroMode &mode = other.macros.macros[m].targets[t].mode;
      mode = mode == MacroMode::Add ? MacroMode::Set : MacroMode::Add;
      session.restore({"adding_01", other});
      CHECK(session.isOwnCopy());
    }
}

// ---- Row 6 ----

TEST_CASE(
    "the builds of today refuse a preset and a set with an adding mapping",
    "[p5-par-006][engine]") {
  CHECK_FALSE(todayRefuses(parsed(
      savePreset(settingPreset())))); // control: they read what has no adding
  CHECK_FALSE(todayRefuses(parsed(savePreset(Preset{}))));
  const json::Value preset = parsed(savePreset(addingPreset()));
  REQUIRE(preset.get("format") !=
          nullptr); // without the name they would read it, with a warning
  CHECK(todayRefuses(preset));
  const json::Value state = parsed(saveState({"", addingPreset()}));
  REQUIRE(state.get("preset") != nullptr);
  REQUIRE(state.get("preset")->get("format") != nullptr);
  CHECK(todayRefuses(*state.get("preset")));

  Instance x;
  REQUIRE(x.controller.loadPreset("init")); // the knobs of the new Init add
  const json::Value init = parsed(x.controller.save());
  REQUIRE(init.get("preset") != nullptr);
  CHECK(todayRefuses(*init.get("preset")));
}
