// P5-PAR-006 rows 1, 3 and 4 (docs/contracts/P5-PAR-006.md, D-689): macro
// mappings that add. Without the field everything is as before; with it the
// value is what the setting mappings give (or the own value) plus the offsets,
// clamped once; and MovingParam gives at every sample what applyMacros() gives.

#include "EngineHost.h"
#include "MacroAddSupport.h"
#include "PointsHost.h"
#include "PresetCorpus.h"
#include "ProcessRunner.h"
#include "RenderHelpers.h"
#include "TestScratch.h"
#include "WavRead.h"

#include "engine/PluginState.h"
#include "engine/PresetLoader.h"
#include "engine/RunningOutput.h"
#include "engine/Session.h"

#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test;
using namespace km::test::macroadd;
namespace fs = std::filesystem;

namespace {

ParamValues applied(const MacroSet &set, const ParamValues &base) {
  ParamValues out;
  applyMacros(set, base, out);
  return out;
}
float after(const MacroSet &set, const ParamValues &base, const char *key) {
  return applied(set, base).at(indexOf(key));
}

float anyValue(const ParamSpec &spec, std::mt19937 &random) {
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  const auto pick = random() % 8;
  if (pick == 0)
    return spec.min;
  if (pick == 1)
    return spec.max;
  return quantise(spec, fromNormalised(spec, unit(random)));
}
float anyKnob(std::mt19937 &random) {
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  const auto pick = random() % 4;
  return pick == 0 ? 0.0f : pick == 1 ? 1.0f : unit(random);
}

} // namespace

// ---- Row 1 ----

TEST_CASE("without the field every preset, golden state and starter macro set "
          "plays by today's rule",
          "[p5-par-006][engine]") {
  struct Subject {
    std::string name;
    MacroSet macros;
    ParamValues values;
  };
  std::vector<Subject> subjects;
  for (const CorpusEntry &e : corpus()) {
    REQUIRE(e.load.ok);
    CHECK(e.load.warnings.empty());
    subjects.push_back({e.name, e.preset.macros, e.preset.values});
  }
  std::size_t golden = 0;
  for (const auto &file :
       fs::directory_iterator(fs::path(KM_FROZEN_DIR) / "state")) {
    if (file.path().filename().string().find(".expected.") != std::string::npos)
      continue;
    PluginState state;
    REQUIRE(loadState(readFileBytes(file.path()), state).ok);
    subjects.push_back({file.path().filename().string(), state.preset.macros,
                        state.preset.values});
    ++golden;
  }
  CHECK(golden >= 2);
  for (const StyleInfo &style : styles())
    subjects.push_back({style.id, styleMacros(style.id), ParamValues{}});
  REQUIRE(subjects.size() >=
          kExpectedFixtureCount + golden + styles().size() + 6);

  std::mt19937 random(6);
  std::size_t mapped = 0;
  for (const Subject &s : subjects) {
    INFO(s.name);
    for (std::size_t m = 0; m < s.macros.count; ++m)
      for (std::size_t t = 0; t < s.macros.macros[m].targetCount; ++t) {
        REQUIRE(s.macros.macros[m].targets[t].mode == MacroMode::Set);
        ++mapped;
      }
    for (int trial = 0; trial < 40; ++trial) {
      ParamValues base = s.values;
      for (std::uint32_t m = 0; m < pid::kNumMacros; ++m)
        base.set(pid::macro(m), trial == 0   ? 0.0f
                                : trial == 1 ? 1.0f
                                             : anyKnob(random));
      if (trial >= 2) // own values of mapped parameters: ignored, as before
        for (std::size_t m = 0; m < s.macros.count; ++m)
          for (std::size_t t = 0; t < s.macros.macros[m].targetCount; ++t) {
            const std::size_t i =
                *registry().indexOf(s.macros.macros[m].targets[t].param);
            base.setAt(i, anyValue(registry()[i], random));
          }
      const ParamValues got = applied(s.macros, base),
                        want = todaysRule(s.macros, base);
      std::size_t different = 0;
      for (std::size_t i = 0; i < registry().size(); ++i)
        different += sameBits(got.at(i), want.at(i)) ? 0u : 1u;
      INFO("trial " << trial);
      REQUIRE(different == 0u);
    }
  }
  CHECK(mapped > 200u);
}

TEST_CASE("setting mappings still apply the range after each step",
          "[p5-par-006][engine]") {
  // 12, then 12 + 12 cut to 12, then 12 - 24: one clamp at the end would give
  // 0.
  const MacroSet set = setOf(
      {{setting("tail.level", 0.0f, 12.0f), setting("tail.level", 0.0f, 12.0f),
        setting("tail.level", 12.0f, -12.0f)}});
  CHECK(after(set, valuesOf({{"macro1", 1.0f}, {"tail.level", 5.0f}}),
              "tail.level") == -12.0f);
  // An integer parameter is rounded at each step: 0.4 is 0, and 0 + 0.4 is 0
  // again.
  const MacroSet steps = setOf({{setting("punch.coarse", 0.0f, 0.4f),
                                 setting("punch.coarse", 0.0f, 0.4f)}});
  CHECK(after(steps, valuesOf({{"macro1", 1.0f}}), "punch.coarse") == 0.0f);
}

// ---- Row 3 ----

TEST_CASE("an adding mapping moves the own value by its difference",
          "[p5-par-006][engine]") {
  const MacroSet set = setOf({{adding("punch.pitchStart", 36.0f, 60.0f)}});
  const auto at = [&](float own, float knob) {
    return after(set, valuesOf({{"punch.pitchStart", own}, {"macro1", knob}}),
                 "punch.pitchStart");
  };
  CHECK(at(12.0f, 0.5f) == 24.0f);
  CHECK(at(12.0f, 1.0f) == 36.0f);
  CHECK(at(60.0f, 1.0f) == 72.0f); // the range ends at 72
  CHECK(at(72.0f, 1.0f) == 72.0f);
  CHECK(at(0.0f, 1.0f) == 24.0f);
  for (const float own : {0.0f, 0.01f, 12.34f, 35.99f, 36.0f, 71.99f, 72.0f}) {
    INFO(own);
    CHECK(sameBits(at(own, 0.0f),
                   sanitised(registry()[indexOf("punch.pitchStart")], own)));
  }
  // Downwards: from above to, at the lower end of the range.
  const MacroSet down = setOf({{adding("tail.level", 6.0f, -3.0f)}});
  CHECK(after(down, valuesOf({{"tail.level", -60.0f}, {"macro1", 1.0f}}),
              "tail.level") == -60.0f);
  CHECK(after(down, valuesOf({{"tail.level", 0.0f}, {"macro1", 1.0f}}),
              "tail.level") == -9.0f);
  // Only the difference counts.
  const ParamValues base = valuesOf({{"tail.level", -20.0f}, {"macro1", 0.3f}});
  CHECK(sameBits(
      after(setOf({{adding("tail.level", -3.0f, 6.0f)}}), base, "tail.level"),
      after(setOf({{adding("tail.level", -50.0f, -41.0f)}}), base,
            "tail.level")));
}

TEST_CASE("offsets of opposite signs are not clamped on the way",
          "[p5-par-006][engine]") {
  // tail.level is -60 to 12: +72 and -72 cancel. A clamp between them would
  // give -60 or +12.
  const MacroTarget up = adding("tail.level", -60.0f, 12.0f),
                    down = adding("tail.level", 12.0f, -60.0f);
  for (const MacroSet &set : {setOf({{up, down}}), setOf({{down, up}}),
                              setOf({{up}, {down}}), setOf({{down}, {up}})}) {
    for (const float own : {-60.0f, -50.0f, 0.0f, 12.0f}) {
      INFO(own);
      const ParamValues base =
          valuesOf({{"tail.level", own}, {"macro1", 1.0f}, {"macro2", 1.0f}});
      CHECK(after(set, base, "tail.level") == own);
    }
  }
}

TEST_CASE("setting and adding mappings of one parameter, in every order",
          "[p5-par-006][engine]") {
  const MacroTarget set10 = setting("tail.level", -20.0f, -10.0f),
                    add9 = adding("tail.level", -3.0f, 6.0f);
  for (const MacroSet &set :
       {setOf({{set10, add9}}), setOf({{add9, set10}}),
        setOf({{set10}, {add9}}), setOf({{add9}, {set10}}),
        setOf({{add9}, {}, {set10}})}) {
    ParamValues base = valuesOf({{"tail.level", 5.0f},
                                 {"macro1", 1.0f},
                                 {"macro2", 1.0f},
                                 {"macro3", 1.0f}});
    CHECK(after(set, base, "tail.level") ==
          -1.0f); // the own value 5 is ignored
    base.setAt(indexOf("tail.level"), -44.0f);
    CHECK(after(set, base, "tail.level") == -1.0f);
  }
  // What the setting mappings give as today (12, and 12 + 12 cut to 12), then
  // the offset: not 12 + 12 - 9.
  const MacroTarget first = setting("tail.level", 0.0f, 12.0f),
                    second = setting("tail.level", 0.0f, 12.0f),
                    less = adding("tail.level", 0.0f, -9.0f);
  for (const MacroSet &set :
       {setOf({{first, second, less}}), setOf({{less, first, second}}),
        setOf({{first, less, second}}), setOf({{less}, {first}, {second}})})
    CHECK(
        after(set,
              valuesOf({{"macro1", 1.0f}, {"macro2", 1.0f}, {"macro3", 1.0f}}),
              "tail.level") == 3.0f);
  // Offsets on a set value near the end of the range: 10 + 9 - 9, not 12 - 9.
  const MacroSet edge = setOf(
      {{setting("tail.level", -60.0f, 10.0f), adding("tail.level", 0.0f, 9.0f),
        adding("tail.level", 0.0f, -9.0f)}});
  CHECK(after(edge, valuesOf({{"macro1", 1.0f}}), "tail.level") == 10.0f);
}

TEST_CASE("several adding mappings of one parameter all count",
          "[p5-par-006][engine]") {
  const std::vector<MacroTarget> eight(kMaxMacroTargets,
                                       adding("tail.level", -3.0f, -1.5f));
  CHECK(after(setOf({eight}),
              valuesOf({{"tail.level", -20.0f}, {"macro1", 1.0f}}),
              "tail.level") == -8.0f);
  const std::vector<MacroTarget> half(kMaxMacroTargets,
                                      adding("master.gain", 0.0f, 0.5f));
  ParamValues base = valuesOf({{"master.gain", -40.0f}});
  for (std::uint32_t m = 0; m < pid::kNumMacros; ++m)
    base.set(pid::macro(m), 1.0f);
  CHECK(after(setOf(std::vector<std::vector<MacroTarget>>(kMaxMacros, half)),
              base, "master.gain") == -8.0f);
}

TEST_CASE("an integer parameter is rounded once", "[p5-par-006][engine]") {
  const ParamValues base = valuesOf({{"macro1", 1.0f}});
  const MacroTarget small = adding("punch.coarse", 0.0f, 0.4f);
  CHECK(after(setOf({{small}}), base, "punch.coarse") == 0.0f);
  CHECK(after(setOf({{small, small}}), base, "punch.coarse") ==
        1.0f); // 0.8, not 0 + 0 rounded twice
  CHECK(after(setOf({{small, small, small}}), base, "punch.coarse") == 1.0f);
  // A setting mapping of 0.4 gives 0, as today; the offset goes on that.
  CHECK(after(setOf({{setting("punch.coarse", 0.0f, 0.4f), small}}), base,
              "punch.coarse") == 0.0f);
  CHECK(after(setOf({{adding("punch.coarse", -24.0f, 24.0f)}}),
              valuesOf({{"punch.coarse", -5.0f}, {"macro1", 1.0f}}),
              "punch.coarse") == 24.0f);
}

TEST_CASE("the curve shapes the offset", "[p5-par-006][engine]") {
  for (const float curve : {-1.0f, -0.5f, 0.0f, 0.5f, 1.0f}) {
    INFO("curve " << curve);
    const MacroSet set = setOf({{adding("tail.level", -12.0f, 6.0f, curve)}});
    float before = -30.0f;
    for (const float knob : {0.0f, 0.1f, 0.25f, 0.5f, 0.9f, 1.0f}) {
      INFO("knob " << knob);
      const ParamValues base =
          valuesOf({{"tail.level", -30.0f}, {"macro1", knob}});
      const ParamValues got = applied(set, base);
      CHECK(offRule(set, base, got) == "");
      CHECK(got.at(indexOf("tail.level")) >= before);
      before = got.at(indexOf("tail.level"));
    }
    CHECK(before == -12.0f);
  }
  const ParamValues half = valuesOf({{"tail.level", -30.0f}, {"macro1", 0.5f}});
  CHECK(after(setOf({{adding("tail.level", -12.0f, 6.0f, 1.0f)}}), half,
              "tail.level") > -15.0f);
  CHECK(after(setOf({{adding("tail.level", -12.0f, 6.0f, -1.0f)}}), half,
              "tail.level") < -27.0f);
}

TEST_CASE("NaN and infinity in an adding mapping do nothing",
          "[p5-par-006][engine]") {
  const float nan = std::numeric_limits<float>::quiet_NaN(),
              inf = std::numeric_limits<float>::infinity();
  const ParamValues base = valuesOf({{"tail.level", -20.0f}, {"macro1", 0.5f}});
  const MacroTarget good = adding("tail.level", -3.0f, 6.0f);
  for (const float bad : {nan, inf, -inf})
    for (int field = 0; field < 3; ++field) {
      INFO("field " << field << " = " << bad);
      MacroTarget broken = adding("tail.level", -12.0f, 3.0f),
                  brokenSet = setting("tail.level", -12.0f, 3.0f);
      (field == 0 ? broken.from : field == 1 ? broken.to : broken.curve) = bad;
      (field == 0   ? brokenSet.from
       : field == 1 ? brokenSet.to
                    : brokenSet.curve) = bad;
      CHECK(sameBits(after(setOf({{broken}}), base, "tail.level"), -20.0f));
      CHECK(after(setOf({{broken, good}}), base, "tail.level") == -15.5f);
      // A setting mapping that does nothing does not take the own value away.
      CHECK(after(setOf({{brokenSet, good}}), base, "tail.level") == -15.5f);
    }
  // An unknown parameter and a knob as target are skipped.
  MacroTarget unknown = good, knob = good;
  unknown.param = 0xFFFFFFu;
  knob.param = pid::macro(0);
  const MacroSet odd = setOf({{unknown, knob}});
  CHECK(offRule(odd, base, applied(odd, base)) == "");
  CHECK(applied(odd, base).get(pid::macro(0)) == 0.5f);
}

TEST_CASE("a mapping with huge numbers leaves the value alone at knob 0 and in "
          "range elsewhere",
          "[p5-par-006][engine]") {
  const float huge = std::numeric_limits<float>::max();
  for (const MacroSet &set : {setOf({{adding("tail.level", -huge, huge)}}),
                              setOf({{adding("tail.level", huge, -huge)}}),
                              setOf({{adding("tail.level", -huge, huge),
                                      adding("tail.level", huge, -huge)}})}) {
    CHECK(sameBits(after(set,
                         valuesOf({{"tail.level", -20.0f}, {"macro1", 0.0f}}),
                         "tail.level"),
                   -20.0f));
    for (const float k : {0.001f, 0.5f, 1.0f}) {
      const float v = after(
          set, valuesOf({{"tail.level", -20.0f}, {"macro1", k}}), "tail.level");
      CHECK(std::isfinite(v));
      CHECK(v >= -60.0f);
      CHECK(v <= 12.0f);
    }
  }
}

TEST_CASE("any mix of setting and adding mappings follows the written rule",
          "[p5-par-006][engine]") {
  const char *const pool[] = {
      "tail.level", "punch.pitchStart", "master.gain",  "punch.coarse",
      "punch.fine", "tail.ampHold",     "busClip.drive"};
  std::mt19937 random(689);
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  std::size_t moved = 0, cut = 0;
  for (int trial = 0; trial < 4000; ++trial) {
    std::vector<std::vector<MacroTarget>> knobs(1 + random() % kMaxMacros);
    const std::size_t params =
        1 + random() % std::size(pool); // few: many mappings per parameter
    for (auto &targets : knobs)
      for (std::size_t n = random() % (kMaxMacroTargets + 1); n > 0; --n) {
        const char *key = pool[random() % params];
        const ParamSpec &spec = registry()[indexOf(key)];
        MacroTarget t =
            setting(key, anyValue(spec, random), anyValue(spec, random),
                    random() % 2 == 0 ? 0.0f : 2.0f * unit(random) - 1.0f);
        if (random() % 3 != 0)
          t.mode = MacroMode::Add;
        targets.push_back(t);
      }
    const MacroSet set = setOf(knobs);
    ParamValues base;
    for (const char *key : pool)
      base.setAt(indexOf(key), anyValue(registry()[indexOf(key)], random));
    for (std::uint32_t m = 0; m < pid::kNumMacros; ++m)
      base.set(pid::macro(m), anyKnob(random));
    INFO("trial " << trial);
    REQUIRE(offRule(set, base, applied(set, base)) == "");
    for (const Wanted &w : wanted(set, base))
      moved += w.exact ? 0u : 1u;
    for (const char *key : pool) {
      const std::size_t i = indexOf(key);
      const Wanted w = wanted(set, base)[i];
      cut += !w.exact && (w.value == registry()[i].min ||
                          w.value == registry()[i].max)
                 ? 1u
                 : 0u;
    }
  }
  CHECK(moved > 4000u);
  CHECK(cut > 200u);
}

TEST_CASE(
    "the own value of an adding mapping is the one from the list or the host",
    "[p5-par-006][engine]") {
  EngineHost host;
  REQUIRE(host.prepared);
  host.load(addingPreset()); // list: tail.level -12, punch.pitchStart 20,
                             // busClip.drive 3
  const auto effective = [&](const char *key) {
    host.block(16);
    return host.engine->effectiveValues().at(indexOf(key));
  };
  CHECK(effective("tail.level") == -12.0f);
  CHECK(effective("busClip.drive") == 3.0f);
  CHECK(effective("punch.pitchStart") ==
        30.0f); // set: the list's 20 is ignored
  host.set("macro1", 0.5f);
  CHECK(effective("tail.level") == -7.5f);
  host.set("tail.level", -20.0f); // the host
  CHECK(effective("tail.level") == -15.5f);
  host.set("punch.pitchStart", 50.0f);
  CHECK(effective("punch.pitchStart") == 35.0f);
  host.set("macro1", 0.0f);
  CHECK(effective("tail.level") == -20.0f);
}

TEST_CASE("render_cli plays an adding preset as the plugin does",
          "[p5-par-006][engine][cli]") {
  Preset p = addingPreset();
  p.values.setAt(indexOf("voice.length"), 0.5f);
  p.values.setAt(indexOf("macro1"), 1.0f);
  p.values.setAt(indexOf("macro2"), 1.0f);
  ParamValues want = p.values; // written out: -12 + 9, the set 40, 3 + 18
  want.setAt(indexOf("tail.level"), -3.0f);
  want.setAt(indexOf("punch.pitchStart"), 40.0f);
  want.setAt(indexOf("busClip.drive"), 21.0f);

  const ScratchDir dir("adding");
  const fs::path preset = dir / "adding.json", out = dir / "adding.wav";
  writeFileBytes(preset, savePreset(p));
  const ProcessResult run = runProcess(
      fs::path(KM_RENDER_CLI_PATH),
      {"--preset", preset.string(), "--note", "F1", "--out", out.string()});
  INFO(run.output);
  REQUIRE(run.started);
  REQUIRE(run.exitCode == 0);
  const WavFile wav = readWav(out);
  REQUIRE(wav.ok);
  const auto reference = renderReference(want, 29, 127, 150.0, 48000.0, true);
  REQUIRE(reference.ok);
  CHECK(sameBytes(wav.samples(), reference.x));
  // Control: with the knobs off it is another kick.
  const auto plain = renderReference(p.values, 29, 127, 150.0, 48000.0, true);
  CHECK_FALSE(sameBytes(plain.x, reference.x));
}

// ---- Row 4 ----

namespace {

struct MovingCase {
  const char *what;
  const char *key;
  MacroSet set;
};

std::vector<MovingCase> movingCases() {
  const ParamSpec &freq = registry()[indexOf("widener.freq")];
  return {
      {"one adding", "tail.level",
       setOf({{adding("tail.level", -3.0f, 6.0f)}})},
      {"opposite signs beyond the range", "tail.level",
       setOf({{adding("tail.level", -60.0f, 12.0f)},
              {adding("tail.level", 12.0f, -60.0f)}})},
      {"two adding one way, one the other", "tail.level",
       setOf({{adding("tail.level", -30.0f, 12.0f, 0.6f),
               adding("tail.level", -40.0f, 0.0f)},
              {adding("tail.level", 0.0f, -48.0f, -0.4f)}})},
      {"setting then adding", "tail.level",
       setOf({{setting("tail.level", -20.0f, 8.0f)},
              {adding("tail.level", -3.0f, 12.0f)}})},
      {"adding then setting", "tail.level",
       setOf({{adding("tail.level", 12.0f, -30.0f)},
              {setting("tail.level", -40.0f, 12.0f, 0.5f)}})},
      {"two setting then adding", "tail.level",
       setOf({{setting("tail.level", 0.0f, 12.0f),
               setting("tail.level", 0.0f, 12.0f)},
              {adding("tail.level", 0.0f, -30.0f)}})},
      {"setting only", "tail.level",
       setOf({{setting("tail.level", -20.0f, 12.0f)},
              {setting("tail.level", 12.0f, -40.0f)}})},
      {"an integer parameter", "punch.coarse",
       setOf({{adding("punch.coarse", -3.0f, 7.0f)},
              {adding("punch.coarse", 0.0f, 0.4f),
               adding("punch.coarse", 0.0f, 0.4f)}})},
      {"the master gain", "master.gain",
       setOf({{adding("master.gain", 0.0f, 9.0f)}})},
      {"a logarithmic parameter", "widener.freq",
       setOf({{adding("widener.freq", fromNormalised(freq, 0.2f),
                      fromNormalised(freq, 0.7f))},
              {adding("widener.freq", fromNormalised(freq, 0.9f),
                      fromNormalised(freq, 0.6f), 0.3f)}})},
  };
}

/// Lines with corners and jumps at places no block size is made for.
Automation::Lane anyLane(std::mt19937 &random, int total) {
  std::uniform_real_distribution<double> unit(0.0, 1.0);
  Automation::Lane lane;
  lane.before = unit(random);
  int x = static_cast<int>(random() % 40);
  while (x < total) {
    lane.points.emplace_back(x, random() % 5 == 0
                                    ? static_cast<double>(random() % 2)
                                    : unit(random));
    x += random() % 6 == 0 ? 1 : 1 + static_cast<int>(random() % 300);
  }
  return lane;
}

} // namespace

TEST_CASE("MovingParam gives at every sample what applyMacros gives",
          "[p5-par-006][engine]") {
  constexpr int total = 1536;
  for (const MovingCase &c : movingCases()) {
    const std::size_t index = indexOf(c.key);
    const ParamSpec &spec = registry()[index];
    for (int pattern = 0; pattern < 4;
         ++pattern) { // 0 nothing moves, 1 the own value, 2 the knobs, 3 both
      std::mt19937 random(static_cast<std::uint32_t>(100 * pattern) + 7u);
      Automation automation;
      const Automation::Lane own = anyLane(random, total),
                             first = anyLane(random, total),
                             second = anyLane(random, total);
      if ((pattern & 1) != 0)
        automation.lanes[hostSlot(c.key)] = own;
      if ((pattern & 2) != 0) {
        automation.lanes[hostSlot("macro1")] = first;
        automation.lanes[hostSlot("macro2")] = second;
      }
      for (const int blockSize : {1, 7, 32, 64, 128, 511, 512}) {
        INFO(c.what << ", pattern " << pattern << ", blocks of " << blockSize);
        auto points = std::make_unique<HostPoints>();
        auto moving = std::make_unique<MovingParam>(spec.id);
        std::vector<float> values = defaults();
        values[hostSlot(c.key)] = quantise(spec, fromNormalised(spec, 0.4f));
        values[hostSlot("macro1")] = 0.7f;
        values[hostSlot("macro2")] = 0.45f;
        std::map<std::size_t, double> last;
        for (const auto &[slot, lane] : automation.lanes) {
          last[slot] = lane.before;
          values[slot] = hostFromNormalised(hostParams()[slot],
                                            static_cast<float>(lane.before));
        }
        int wrong = 0, offTheRule = 0, moved = 0;
        std::string first_;
        for (int pos = 0; pos < total; pos += blockSize) {
          const int n = std::min(blockSize, total - pos);
          auto queues = automation.cut(pos, n);
          points->clear();
          for (auto &[slot, q] : queues) {
            points->addQueue(slot, static_cast<float>(last[slot]), queueOf(q));
            last[slot] = q.back().second;
            values[slot] = hostFromNormalised(
                hostParams()[slot], static_cast<float>(q.back().second));
          }
          points->setLast(values.data());
          ParamValues base;
          for (std::size_t s = 0; s < hostParams().size(); ++s)
            base.setAt(hostParams()[s].index, values[s]);
          moving->begin(*points, c.set, base);
          for (int i = 0; i < n; ++i) {
            ParamValues at = base;
            // Only the curves the engine took: a queue that repeats the value
            // before is left out, and at() knows nothing of it.
            const float *now = points->at(static_cast<std::size_t>(i));
            for (const auto &[slot, q] : queues)
              if (HostCurve curve; points->curveOf(slot, curve))
                at.setAt(hostParams()[slot].index, now[slot]);
            const float want = quantise(spec, applied(c.set, at).at(index));
            const float got =
                moving->moves()
                    ? moving->at(static_cast<std::size_t>(i))
                    : quantise(spec, applied(c.set, base).at(index));
            if (got != want && wrong++ == 0)
              first_ = "sample " + std::to_string(pos + i) + ": " +
                       std::to_string(got) + " for " + std::to_string(want);
            const float ruled = wanted(c.set, at)[index].value;
            const float room =
                0.5f * (spec.type == ParamType::Float ? spec.step : 1.0f) +
                4.0f * std::numeric_limits<float>::epsilon() *
                    std::max(1.0f, std::abs(ruled));
            offTheRule += std::abs(got - ruled) <= room ? 0 : 1;
            moved += moving->moves() ? 1 : 0;
          }
          moving->end();
        }
        INFO(first_);
        REQUIRE(wrong == 0);
        REQUIRE(offTheRule == 0);
        if (pattern == 3)
          CHECK(moved > total / 2);
        if (pattern == 0)
          CHECK(moved == 0);
      }
    }
  }
}

// ---- Row 4, heard: the master gain with an adding mapping under a sounding
// kick ----

namespace {

/// master.gain 0 (or `own`) on the host's line, under one kick, through the
/// loader as the glue calls it.
std::vector<float> heard(const Preset &p, const Automation &automation,
                         float knob) {
  constexpr int total = 12000, block = 128;
  auto engine = std::make_unique<KickEngine>();
  REQUIRE(engine->prepare(48000.0, 1024));
  PresetLoader loader(*engine);
  auto points = std::make_unique<HostPoints>();
  std::vector<float> values = defaults();
  const LoadPlan plan = Session::planOf(p);
  REQUIRE(loader.load(plan.snapshot, values.data()));
  values = plan.hostValues;
  values.resize(kMaxAutomatable, 0.0f);
  values[hostSlot("macro1")] = knob;
  loader.hostValuesWritten();
  std::vector<float> left(total), right(total);
  std::map<std::size_t, double> last;
  for (const auto &[slot, lane] : automation.lanes) {
    last[slot] = lane.before;
    values[slot] =
        hostFromNormalised(hostParams()[slot], static_cast<float>(lane.before));
  }
  for (int pos = 0; pos < total; pos += block) {
    const int n = std::min(block, total - pos);
    auto queues = automation.cut(pos, n);
    points->clear();
    for (auto &[slot, q] : queues) {
      points->addQueue(slot, static_cast<float>(last[slot]), queueOf(q));
      last[slot] = q.back().second;
      values[slot] = hostFromNormalised(hostParams()[slot],
                                        static_cast<float>(q.back().second));
    }
    points->setLast(values.data());
    std::vector<MidiEvent> events;
    if (pos == 0)
      events.push_back(noteAt(0));
    loader.beginBlock();
    const AudioThreadScope audio;
    loader.processBlock(AudioOut(left.data() + pos, right.data() + pos),
                        static_cast<std::size_t>(n), values.data(), 150.0,
                        events.data(), events.size(), points.get());
  }
  return left;
}

/// master.gain from one value to another, between samples 2000 and 6000.
Automation ramp(float from, float to) {
  const HostParam &gain = hostParams()[hostSlot("master.gain")];
  const auto norm = [&](float v) {
    return static_cast<double>(hostToNormalised(gain, v));
  };
  Automation a;
  a.lanes[hostSlot("master.gain")] = {norm(from),
                                      {{2000, norm(from)}, {6000, norm(to)}}};
  return a;
}

} // namespace

TEST_CASE("the host's line on a parameter with an adding mapping is heard "
          "under the kick",
          "[p5-par-006][engine]") {
  Preset plain;
  plain.values.setAt(indexOf("master.gain"), -12.0f);
  Preset knob = plain;
  knob.macros = setOf({{adding("master.gain", 0.0f, 6.0f)}});

  const auto moved = heard(plain, ramp(-12.0f, -24.0f), 0.0f);
  REQUIRE(moved != heard(plain, ramp(-12.0f, -12.0f),
                         0.0f)); // the line is heard without macros
  // Knob at 0: the own line, bit for bit.
  CHECK(firstMismatch(heard(knob, ramp(-12.0f, -24.0f), 0.0f), moved) == -1);
  // Knob at 1: the line 6 dB higher.
  const auto higher = heard(knob, ramp(-12.0f, -24.0f), 1.0f),
             want = heard(plain, ramp(-6.0f, -18.0f), 0.0f);
  const float peak = largest(want);
  REQUIRE(peak > 0.05f);
  float off = 0.0f;
  for (std::size_t i = 0; i < want.size(); ++i)
    off = std::max(off, std::abs(higher[i] - want[i]));
  CHECK(off <
        0.003f *
            peak); // 0.02 dB: each side snaps its line to the steps of the gain
}
