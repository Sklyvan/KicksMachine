// P5-PAR-006 rows 14 and 15 (D-710): the home note of a preset,
// metadata.home_note. Kept in files and saved sets, clamped or ignored when
// wrong, and in no value, key or sample. Row 16 (the bundled presets against
// the table of their README) is in tests/scripts/test_preset_home_note.py, row
// 17 in the plugin probe.

#include "MacroAddSupport.h"
#include "fixtures/state_before_adding/Harness.h"

#include "engine/BundledPresets.h"
#include "engine/Json.h"
#include "engine/PluginState.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <span>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test::macroadd;
using km::test::before_adding::Instance;
namespace old = km::test::before_adding;

namespace {

json::Value parsed(const std::string &text) {
  json::Value v;
  REQUIRE(json::parse(text, v).ok);
  return v;
}
const json::Value &metadataOf(const json::Value &preset) {
  const json::Value *m = preset.get("metadata");
  REQUIRE(m != nullptr);
  return *m;
}

Preset named(std::optional<int> note) {
  Preset p;
  p.meta.name = "Home";
  p.meta.author = "somebody";
  p.meta.tags = {"a"};
  p.values = valuesOf({{"tail.level", -12.0f}});
  p.meta.homeNote = note;
  return p;
}

/// The saved text of a preset with `value` written as metadata.home_note.
std::string withHomeNote(const json::Value &value) {
  json::Value root = parsed(savePreset(named(std::nullopt)));
  json::Value meta = metadataOf(root);
  meta.set("home_note", value);
  root.set("metadata", meta);
  return json::write(root);
}

bool mentionsHomeNote(const std::vector<std::string> &warnings) {
  for (const auto &w : warnings)
    if (w.find("home_note") != std::string::npos)
      return true;
  return false;
}

/// Saved: the last key of "metadata", a number, under the old format name.
void checkSaved(const std::string &text, int note) {
  const json::Value root = parsed(text);
  const json::Value &meta = metadataOf(root);
  REQUIRE(meta.size() > 0);
  CHECK(meta.keyAt(meta.size() - 1) == "home_note");
  REQUIRE(meta.get("home_note") != nullptr);
  CHECK(meta.get("home_note")->isNumber());
  CHECK(meta.get("home_note")->asNumber() == static_cast<double>(note));
  REQUIRE(root.get("format") != nullptr);
  CHECK(root.get("format")->asString() ==
        "kicksmachine.preset"); // older builds warn and play it
}

} // namespace

// ---- Row 14 ----

TEST_CASE("a home note is kept through load, save and load",
          "[p5-par-006][engine]") {
  for (const int note : {0, 28, 29, 30, 64, 127}) {
    INFO(note);
    Preset p;
    const PresetResult result = loadPreset(withHomeNote(json::Value(note)), p);
    REQUIRE(result.ok);
    CHECK(result.warnings.empty());
    CHECK(p.meta.homeNote == std::optional<int>(note));
    const std::string saved = savePreset(p);
    checkSaved(saved, note);
    CHECK(saved == savePreset(named(note)));
    Preset again;
    const PresetResult second = loadPreset(saved, again);
    REQUIRE(second.ok);
    CHECK(second.warnings.empty());
    CHECK(again.meta == p.meta);
    CHECK(savePreset(again) == saved);
    Preset fromValue;
    REQUIRE(presetFromJson(presetToJson(p), fromValue).ok);
    CHECK(fromValue.meta.homeNote == std::optional<int>(note));
  }
  // A whole number written with a fraction is one.
  for (const auto &[value, note] :
       {std::pair<double, int>{29.0, 29}, {-0.0, 0}, {127.0, 127}}) {
    Preset p;
    const PresetResult result = loadPreset(withHomeNote(json::Value(value)), p);
    REQUIRE(result.ok);
    CHECK(result.warnings.empty());
    CHECK(p.meta.homeNote == std::optional<int>(note));
  }
}

TEST_CASE("a preset without a home note stays without one",
          "[p5-par-006][engine]") {
  CHECK_FALSE(PresetMetadata{}.homeNote.has_value());
  CHECK_FALSE(Preset{}.meta.homeNote.has_value());
  const std::string text = savePreset(named(std::nullopt));
  CHECK(text.find("home_note") == std::string::npos);
  Preset p;
  p.meta.homeNote = 40; // what a load replaces
  const PresetResult result = loadPreset(text, p);
  REQUIRE(result.ok);
  CHECK(result.warnings.empty());
  CHECK_FALSE(p.meta.homeNote.has_value());
  CHECK(savePreset(p) == text);
}

TEST_CASE("a home note out of range is clamped with a warning",
          "[p5-par-006][engine]") {
  // Past what an int holds too: the conversion must come after the clamp.
  // 4294967325 is 2^32 + 29.
  const std::pair<double, int> cases[] = {
      {-1.0, 0},          {128.0, 127},        {1000.0, 127},
      {1e300, 127},       {-1e300, 0},         {2147483648.0, 127},
      {-2147483649.0, 0}, {4294967325.0, 127}, {-4294967267.0, 0}};
  for (const auto &[value, note] : cases) {
    INFO(value);
    Preset p;
    const PresetResult result = loadPreset(withHomeNote(json::Value(value)), p);
    REQUIRE(result.ok);
    CHECK(mentionsHomeNote(result.warnings));
    CHECK(p.meta.homeNote == std::optional<int>(note));
    checkSaved(savePreset(p), note);
  }
}

TEST_CASE("a home note that is not a whole number is ignored with a warning",
          "[p5-par-006][engine]") {
  json::Value list = json::Value::array();
  list.push(json::Value(29));
  const std::vector<json::Value> wrong = {json::Value(29.5),
                                          json::Value(28.999999),
                                          json::Value(0.5),
                                          json::Value("29"),
                                          json::Value("F1"),
                                          json::Value(""),
                                          json::Value(true),
                                          json::Value(false),
                                          json::Value(),
                                          json::Value::array(),
                                          list,
                                          json::Value::object()};
  for (std::size_t i = 0; i < wrong.size(); ++i) {
    INFO("value " << i);
    Preset p;
    p.meta.homeNote = 40;
    const PresetResult result = loadPreset(withHomeNote(wrong[i]), p);
    REQUIRE(result.ok);
    CHECK(mentionsHomeNote(result.warnings));
    CHECK_FALSE(p.meta.homeNote.has_value());
    CHECK(
        savePreset(p) ==
        savePreset(named(std::nullopt))); // and the rest of the preset is there
  }
}

TEST_CASE("a saved set keeps the home note of its preset",
          "[p5-par-006][engine]") {
  const std::string text = saveState({"", named(30)});
  const json::Value root = parsed(text);
  REQUIRE(root.get("preset") != nullptr);
  checkSaved(json::write(*root.get("preset")), 30);
  PluginState back;
  const StateResult result = loadState(text, back);
  REQUIRE(result.ok);
  CHECK(result.warnings.empty());
  CHECK(back.preset.meta.homeNote == std::optional<int>(30));
  CHECK(saveState(back) == text);
  CHECK(saveState({"", named(std::nullopt)}).find("home_note") ==
        std::string::npos);

  const std::string noted = savePreset(named(30)),
                    plain = savePreset(named(std::nullopt));
  const BundledPreset withNote{"home_01", noted}, without{"home_01", plain};
  const PresetCatalog now(std::span(&withNote, 1)),
      before(std::span(&without, 1));
  REQUIRE(now.rejected() == 0u);
  REQUIRE(before.rejected() == 0u);

  Instance source(now);
  REQUIRE(source.controller.loadPreset("home_01"));
  source.set("macro1", 0.3f);
  source.set("punch.level", -9.0f);
  const std::string saved = source.controller.save();
  Instance opened(now);
  REQUIRE(opened.controller.restore(saved).ok);
  CHECK_FALSE(opened.controller.session().isOwnCopy());
  CHECK(opened.controller.session().current().preset.meta.homeNote ==
        std::optional<int>(30));
  CHECK(opened.controller.save() == saved);

  // Where the list does not have the preset, the set brings the note with it.
  Instance elsewhere;
  REQUIRE(elsewhere.controller.restore(saved).ok);
  CHECK(elsewhere.controller.session().isOwnCopy());
  CHECK(elsewhere.controller.session().current().preset.meta.homeNote ==
        std::optional<int>(30));
  CHECK(elsewhere.controller.save() == saved);

  // A set saved before the preset had its note still is that preset: the note
  // is for display only.
  Instance earlier(before);
  REQUIRE(earlier.controller.loadPreset("home_01"));
  Instance later(now);
  REQUIRE(later.controller.restore(earlier.controller.save()).ok);
  CHECK_FALSE(later.controller.session().isOwnCopy());
  CHECK(later.controller.session().current().preset.meta.homeNote ==
        std::optional<int>(30));
}

// ---- Row 15 ----

TEST_CASE(
    "a home note changes no value, render key or sample of any bundled preset",
    "[p5-par-006][engine]") {
  REQUIRE(bundledPresets().size() >= 6);
  for (const BundledPreset &bundled : bundledPresets()) {
    INFO(bundled.id);
    Preset p;
    REQUIRE(loadPreset(bundled.json, p).ok);
    p.meta.homeNote.reset();
    const std::string plain = savePreset(p);
    p.meta.homeNote = 40; // none of the notes played below
    const std::string noted = savePreset(p);
    REQUIRE(noted != plain);
    const BundledPreset a{bundled.id, plain}, b{bundled.id, noted};
    const PresetCatalog without(std::span(&a, 1)), with(std::span(&b, 1));
    REQUIRE(with.find(bundled.id) != nullptr);
    REQUIRE(with.find(bundled.id)->preset.meta.homeNote ==
            std::optional<int>(40));

    Instance x(without), y(with);
    REQUIRE(x.controller.loadPreset(bundled.id));
    REQUIRE(y.controller.loadPreset(bundled.id));
    CHECK(x.host == y.host);
    const ParamValues first = x.effective(), second = y.effective();
    std::size_t different = 0;
    for (std::size_t i = 0; i < registry().size(); ++i)
      different += sameBits(first.at(i), second.at(i)) ? 0u : 1u;
    CHECK(different == 0u);
    CHECK(old::renderKey(first, kDspVersion) ==
          old::renderKey(second, kDspVersion));
    CHECK(old::hashOf(x.kicks()) == old::hashOf(y.kicks()));
    CHECK(old::hashOf(old::reference(first)) ==
          old::hashOf(old::reference(second)));
  }
}
