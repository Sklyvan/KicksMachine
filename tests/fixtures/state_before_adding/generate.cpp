// P5-PAR-006 row 2: writes the fixtures of this folder. It was built against
// the engine of main 7e8de7e (before macro mappings that add existed) and is
// not part of the build of this repository: run it again only on a checkout of
// that commit, for a later engine would write what it does itself and prove
// nothing.
//
// To build: clang++ with the flags of the engine (-std=c++20 -O3 -DNDEBUG
// -ffp-contract=off -fno-fast-math -msse2 -DKM_DSP_VERSION=11), the include
// folders plugin/Source of that checkout and those of xsimd and xxhash, and its
// libraries libkm_engine.a, libkm_dsp.a and libkm_presets.a, with -lpthread.
// To run: generate <this folder> <that checkout>.
//
// Synthetic: parameter values only, no audio (renders are kept as SHA-256).

#include "Harness.h"

#include "engine/Json.h"
#include "engine/Macros.h"
#include "engine/Preset.h"

#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>

using namespace km::engine;
using namespace km::test::before_adding;
namespace fs = std::filesystem;

namespace {

constexpr const char *kEngine = "main 7e8de7e";

void write(const fs::path &path, const std::string &text) {
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f.write(text.data(), static_cast<std::streamsize>(text.size())))
    throw std::runtime_error("cannot write " + path.string());
}

std::string read(const fs::path &path) {
  std::ifstream f(path, std::ios::binary);
  if (!f)
    throw std::runtime_error("cannot read " + path.string());
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

std::string sha(const std::string &text) {
  return km::test::sha256Hex(text.data(), text.size());
}

void fixture(const fs::path &dir, const std::string &name,
             const std::function<void(Instance &)> &make,
             const std::vector<std::uint8_t> &recent = {}) {
  Instance source;
  make(source);
  source.block(0);
  std::string state = source.controller.save();
  RecentNotes notes;
  for (const auto n : recent)
    if (!notes.append(n))
      throw std::runtime_error("note not taken");
  state = withRecentNotes(state, notes);
  write(dir / (name + ".state.json"), state);

  Instance opened;
  const auto result = opened.controller.restore(state);
  if (!result.ok || !result.warnings.empty())
    throw std::runtime_error("does not restore cleanly: " + name);
  const Session session = opened.controller.session();
  const auto &reg = ParamRegistry::instance();
  const ParamValues played = opened.effective();

  json::Value expected = json::Value::object();
  expected.set("preset_id", session.current().id);
  expected.set("name", session.current().preset.meta.name);
  expected.set("own_copy", session.isOwnCopy());
  json::Value macros = json::Value::array();
  for (std::size_t m = 0; m < session.macroCount(); ++m)
    macros.push(std::string(session.macroName(m)));
  expected.set("macros", std::move(macros));
  json::Value host = json::Value::object();
  for (std::size_t i = 0; i < hostParams().size(); ++i)
    host.set(reg[hostParams()[i].index].key,
             json::Value::fromFloat(opened.host[i]));
  expected.set("host", std::move(host));
  json::Value effective = json::Value::object();
  for (std::size_t i = 0; i < reg.size(); ++i)
    effective.set(reg[i].key, json::Value::fromFloat(played.at(i)));
  expected.set("effective", std::move(effective));
  expected.set("render_key", hex(renderKey(played, kDspVersion).hash));
  const auto live = opened.kicks();
  const auto stored = reference(played);
  float peak = 0.0f;
  for (const float v : live)
    peak = std::max(peak, std::abs(v));
  if (!(peak > 0.05f) || stored.empty())
    throw std::runtime_error("silent fixture: " + name);
  expected.set("live_sha256", hashOf(live));
  expected.set("reference_sha256", hashOf(stored));
  write(dir / (name + ".expected.json"), json::write(expected));
}

void load(Instance &x, std::string_view id) {
  if (!x.controller.loadPreset(id))
    throw std::runtime_error("does not load: " + std::string(id));
}

} // namespace

int main(int argc, char **argv) {
  if (argc != 3)
    return 2;
  const fs::path dir = argv[1], checkout = argv[2];

  fixture(dir, "init_untouched", [](Instance &x) { load(x, kInitPresetId); });
  fixture(dir, "init_knobs_full", [](Instance &x) {
    load(x, kInitPresetId);
    for (int m = 1; m <= 8; ++m)
      x.set("macro" + std::to_string(m), 1.0f);
  });
  // Values below the ranges the knobs of the new Init have, and knobs that did
  // nothing.
  fixture(dir, "init_moved",
          [](Instance &x) {
            load(x, kInitPresetId);
            x.set("punch.pitchStart", 14.25f);
            x.set("tail.level", -14.5f);
            x.set("busClip.drive", 2.0f);
            x.set("tail.ampHold", 40.0f);
            x.set("tail.ampDecay", 700.0f);
            x.set("punch.coarse", 3.0f);
            x.set("punch.fine", -37.5f);
            x.set("master.gain", -6.0f);
            x.set("macro1", 0.25f);
            x.set("macro2", 1.0f);
            x.set("macro3", 0.5f);
            x.set("macro4", 0.75f);
            x.set("macro7", 0.1f);
          },
          {29, 36});
  fixture(dir, "raw_01_untouched", [](Instance &x) { load(x, "raw_01"); });
  fixture(dir, "zaag_01_moved", [](Instance &x) {
    load(x, "zaag_01");
    const Session session = x.controller.session();
    for (std::size_t m = 0; m < session.macroCount(); ++m)
      x.set("macro" + std::to_string(m + 1),
            0.15f + 0.1f * static_cast<float>(m));
    x.set("punch.fine", 12.5f);
    x.set("master.gain", -3.0f);
    x.set("punch.level", -4.0f);
    // A mapped parameter: kept by the state, ignored by the sound.
    const ParamId mapped =
        session.current().preset.macros.macros[0].targets[0].param;
    const ParamSpec &spec = *ParamRegistry::instance().find(mapped);
    x.set(spec.key, quantise(spec, fromNormalised(spec, 0.37f)));
  });

  // A preset that gets a home note after this state was written (P5-PAR-006).
    fixture(dir, "uptempo_07_untouched", [](Instance& x) { load(x, "uptempo_07"); });

    // Row 1: what the saver of this engine writes.
  json::Value saved = json::Value::object();
  const auto add = [&saved](const std::string &name, const std::string &input,
                            const Preset &preset) {
    json::Value e = json::Value::object();
    e.set("input", input.empty() ? std::string() : sha(input));
    e.set("saved", sha(savePreset(preset)));
    saved.set(name, std::move(e));
  };
  add("init", {}, Preset{});
  std::vector<fs::path> files;
  for (const auto &folder : {checkout / "tests" / "fixtures" / "presets",
                             checkout / "plugin" / "presets"})
    for (const auto &e : fs::directory_iterator(folder))
      if (e.path().extension() == ".json")
        files.push_back(e.path());
  std::sort(files.begin(), files.end());
  for (const auto &path : files) {
    Preset p;
    const std::string text = read(path);
    if (!loadPreset(text, p).ok)
      throw std::runtime_error("does not load: " + path.string());
    add("file " + path.stem().string(), text, p);
  }
  for (const auto &style : styles()) {
    Preset p;
    p.meta.style = style.id;
    p.macros = styleMacros(style.id);
    add(std::string("macros of ") + style.id, {}, p);
  }

  json::Value root = json::Value::object();
  root.set("engine", kEngine);
  root.set("platform", platformTag());
  root.set("dsp_version", static_cast<int>(kDspVersion));
  root.set("schema_version", static_cast<int>(kParamSchemaVersion));
  root.set("parameters", static_cast<int>(ParamRegistry::instance().size()));
  root.set("saved", std::move(saved));
  write(dir / "written_by.json", json::write(root));
  return 0;
}
