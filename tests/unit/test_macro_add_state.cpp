// P5-PAR-006 rows 1 (saved bytes) and 2: what the engine of main 7e8de7e wrote,
// committed in tests/fixtures/state_before_adding/ by generate.cpp there. A set
// saved then opens the same now: values, render key and the bytes of a render.
//
// Renders are compared inside this build, against an instance that plays the
// recorded values without macros: float samples differ between platforms. The
// recorded hashes of samples are checked where the platform is the one that
// wrote them.

#include "MacroAddSupport.h"
#include "PresetCorpus.h"
#include "Sha256.h"
#include "TestScratch.h"
#include "fixtures/state_before_adding/Harness.h"

#include "engine/Json.h"
#include "engine/Macros.h"
#include "engine/Preset.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace km::engine;
using namespace km::test;
using namespace km::test::macroadd;
using km::test::before_adding::hashOf;
using km::test::before_adding::Instance;
namespace old = km::test::before_adding;
namespace fs = std::filesystem;

namespace {

const fs::path &folder() {
  static const fs::path dir(KM_BEFORE_ADDING_DIR);
  return dir;
}

json::Value fileJson(const fs::path &path) {
  json::Value v;
  REQUIRE(json::parse(readFileBytes(path), v).ok);
  return v;
}
const json::Value &child(const json::Value &v, const char *key) {
  const json::Value *c = v.get(key);
  INFO(key);
  REQUIRE(c != nullptr);
  return *c;
}

const json::Value &writtenBy() {
  static const json::Value v = fileJson(folder() / "written_by.json");
  return v;
}

} // namespace

TEST_CASE("sets saved by today's build open the same", "[p5-par-006][engine]") {
  CHECK(child(writtenBy(), "engine").asString() == "main 7e8de7e");
  const auto dspVersion =
      static_cast<std::int64_t>(child(writtenBy(), "dsp_version").asNumber());
  const bool samePlatform =
      child(writtenBy(), "platform").asString() == old::platformTag() &&
      dspVersion == static_cast<std::int64_t>(kDspVersion);
  if (!samePlatform)
    WARN("recorded sample hashes are of "
         << child(writtenBy(), "platform").asString() << ", not checked here");

  for (const char *name : {"init_untouched", "init_knobs_full", "init_moved",
                           "raw_01_untouched", "zaag_01_moved", "uptempo_07_untouched"}) {
    INFO(name);
    const std::string state =
        readFileBytes(folder() / (std::string(name) + ".state.json"));
    REQUIRE_FALSE(state.empty());
    const json::Value expected =
        fileJson(folder() / (std::string(name) + ".expected.json"));

    Instance opened;
    const StateResult result = opened.controller.restore(state);
    REQUIRE(result.ok);
    CHECK(result.warnings.empty());

    // The preset the window shows.
    const Session session = opened.controller.session();
    CHECK(session.current().id == child(expected, "preset_id").asString());
    CHECK(session.current().preset.meta.name ==
          child(expected, "name").asString());
    CHECK(session.isOwnCopy() == child(expected, "own_copy").asBool());
    const json::Value &macros = child(expected, "macros");
    REQUIRE(session.macroCount() == macros.size());
    for (std::size_t m = 0; m < macros.size(); ++m)
      CHECK(session.macroName(m) == macros.at(m).asString());

    // The values.
    const json::Value &host = child(expected, "host");
    REQUIRE(host.size() == hostParams().size());
    for (std::size_t i = 0; i < host.size(); ++i) {
      INFO("host " << host.keyAt(i));
      CHECK(opened.host[old::slotOf(host.keyAt(i))] ==
            static_cast<float>(host.valueAt(i).asNumber()));
    }
    const ParamValues played = opened.effective();
    const json::Value &effective = child(expected, "effective");
    REQUIRE(effective.size() == registry().size());
    ParamValues recorded;
    for (std::size_t i = 0; i < effective.size(); ++i) {
      const std::size_t at = indexOf(effective.keyAt(i));
      INFO(effective.keyAt(i));
      const float want = static_cast<float>(effective.valueAt(i).asNumber());
      CHECK(sameBits(played.at(at), want));
      recorded.setAt(at, want);
    }

    // The render key.
    const RenderKey key = old::renderKey(played, dspVersion);
    CHECK(key == old::renderKey(recorded, dspVersion));
    if (static_cast<std::size_t>(child(writtenBy(), "parameters").asNumber()) ==
            registry().size() &&
        static_cast<int>(child(writtenBy(), "schema_version").asNumber()) ==
            static_cast<int>(kParamSchemaVersion))
      CHECK(old::hex(key.hash) == child(expected, "render_key").asString());

    // The bytes of a render: the same as the recorded values give without any
    // macro.
    Instance plain;
    EngineSnapshot snapshot;
    snapshot.values = recorded;
    plain.block(0);
    REQUIRE(plain.loader.load(snapshot, plain.host.data()));
    for (std::size_t i = 0; i < hostParams().size(); ++i)
      plain.host[i] = recorded.at(hostParams()[i].index);
    plain.loader.hostValuesWritten();
    const std::vector<float> live = opened.kicks(),
                             stored = old::reference(played);
    CHECK(live == plain.kicks());
    CHECK(stored == old::reference(recorded));
    if (samePlatform) {
      CHECK(hashOf(live) == child(expected, "live_sha256").asString());
      CHECK(hashOf(stored) == child(expected, "reference_sha256").asString());
    }
  }
}

TEST_CASE("without an adding mapping the saver writes the bytes of today",
          "[p5-par-006][engine]") {
  if (static_cast<std::size_t>(child(writtenBy(), "parameters").asNumber()) !=
          registry().size() ||
      static_cast<int>(child(writtenBy(), "schema_version").asNumber()) !=
          static_cast<int>(kParamSchemaVersion))
    SKIP("the parameter schema changed since the hashes were written: they say "
         "nothing about this one");
  const json::Value &saved = child(writtenBy(), "saved");
  std::size_t compared = 0;
  const auto compare = [&](const std::string &name, const std::string &input,
                           const Preset &preset) {
    const json::Value *e = saved.get(name);
    if (e == nullptr)
      return;
    // A preset file that was revised since says nothing about the saver.
    if (!input.empty() &&
        sha256Hex(input.data(), input.size()) != child(*e, "input").asString())
      return;
    INFO(name);
    const std::string text = savePreset(preset);
    CHECK(sha256Hex(text.data(), text.size()) == child(*e, "saved").asString());
    ++compared;
  };
  compare("init", {}, Preset{});
  for (const CorpusEntry &entry : corpus()) {
    REQUIRE(entry.load.ok);
    compare("file " + entry.name, readFileBytes(entry.path), entry.preset);
  }
  for (const StyleInfo &style : styles()) {
    Preset p;
    p.meta.style = style.id;
    p.macros = styleMacros(style.id);
    compare(std::string("macros of ") + style.id, {}, p);
  }
  CHECK(compared >= 1 + kExpectedFixtureCount + styles().size());
}
