#pragma once
// P5-PAR-006 row 2: one procedure for the program that wrote these fixtures
// (generate.cpp, linked against the engine of main 7e8de7e) and for the test
// that reads them (tests/unit/test_macro_add_state.cpp). Only names that engine
// already had are used here.
//
// Instance does what the plugin's glue does around a SessionController, without
// JUCE.

#include "../../Sha256.h"

#include "engine/BundledPresets.h"
#include "engine/HostParams.h"
#include "engine/KickEngine.h"
#include "engine/ParamRegistry.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"
#include "engine/ReferenceRenderer.h"
#include "engine/RenderKey.h"
#include "engine/SessionController.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#if defined(__GLIBC__)
#include <gnu/libc-version.h>
#endif

namespace km::test::before_adding {

inline const km::engine::PresetCatalog &catalogue() {
  static const km::engine::PresetCatalog shared(km::engine::bundledPresets());
  return shared;
}

inline std::size_t slotOf(std::string_view key) {
  const auto list = km::engine::hostParams();
  for (std::size_t i = 0; i < list.size(); ++i)
    if (list[i].id == key)
      return i;
  throw std::runtime_error("not a host parameter: " + std::string(key));
}

class Instance {
public:
  explicit Instance(const km::engine::PresetCatalog &presets = catalogue())
      : engine(std::make_unique<km::engine::KickEngine>()), loader(*engine),
        controller(loader, presets,
            {[this](float *v) {
               std::copy_n(host.begin(), km::engine::hostParams().size(), v);
             },
             [this](const float *v, km::engine::SessionController::Write) {
               std::copy_n(v, km::engine::hostParams().size(), host.begin());
             }}) {
    const auto list = km::engine::hostParams();
    for (std::size_t i = 0; i < list.size(); ++i)
      host[i] = km::engine::ParamRegistry::instance()[list[i].index].def;
    if (!engine->prepare(48000.0, 1024))
      throw std::runtime_error("prepare failed");
  }

  void set(std::string_view key, float value) { host[slotOf(key)] = value; }

  std::vector<float>
  block(std::size_t n, const std::vector<km::engine::MidiEvent> &events = {}) {
    std::vector<float> out(n), values(host.begin(), host.end());
    loader.beginBlock();
    loader.processBlock(out.data(), n, values.data(), 150.0, events.data(),
                        events.size());
    return out;
  }

  /// F1 at full velocity, A1 at 64, C2 at 1, live, 0.6 s.
  std::vector<float> kicks() {
    constexpr int gap = 9600, blockSize = 128;
    const int at[3] = {0, gap, 2 * gap}, note[3] = {29, 33, 36},
              velocity[3] = {127, 64, 1};
    std::vector<float> out;
    for (int pos = 0; pos < 3 * gap; pos += blockSize) {
      const int n = std::min(blockSize, 3 * gap - pos);
      std::vector<km::engine::MidiEvent> events;
      for (int k = 0; k < 3; ++k)
        if (at[k] >= pos && at[k] < pos + n) {
          km::engine::MidiEvent e{};
          e.offset = at[k] - pos;
          e.status = 0x90;
          e.data1 = static_cast<std::uint8_t>(note[k]);
          e.data2 = static_cast<std::uint8_t>(velocity[k]);
          events.push_back(e);
        }
      const auto part = block(static_cast<std::size_t>(n), events);
      out.insert(out.end(), part.begin(), part.end());
    }
    return out;
  }

  /// The values the next note plays.
  km::engine::ParamValues effective() {
    block(0);
    return engine->effectiveValues();
  }

  std::unique_ptr<km::engine::KickEngine> engine;
  km::engine::PresetLoader loader;
  std::array<float, km::engine::kMaxAutomatable> host{};
  km::engine::SessionController controller;
};

/// The reference render of F1 at full velocity, 48 kHz, 150 BPM.
inline std::vector<float> reference(const km::engine::ParamValues &effective) {
  km::engine::ReferenceRenderer renderer;
  km::engine::RenderRequest request;
  request.note = 29;
  request.velocity = 127;
  request.bpm = 150.0;
  request.sampleRate = 48000.0;
  std::vector<float> out;
  km::engine::RenderReport report;
  if (!renderer.render(effective, request, out, &report))
    throw std::runtime_error("the reference renderer refused");
  return out;
}

/// The key of that note under the DSP version of the engine that wrote the
/// fixtures.
inline km::engine::RenderKey renderKey(const km::engine::ParamValues &effective,
                                       std::int64_t dspVersion) {
  km::engine::RenderContext context;
  context.note = 29;
  context.velocity = 127;
  context.sampleRate = 48000.0;
  context.quality = km::dsp::RenderQuality::Reference;
  context.bpm = 150.0;
  km::engine::RenderKey key;
  km::engine::makeRenderKey(effective, context, key, dspVersion);
  return key;
}

inline std::string hex(std::uint64_t v) {
  char text[17];
  std::snprintf(text, sizeof text, "%016llx",
                static_cast<unsigned long long>(v));
  return text;
}

inline std::string hashOf(const std::vector<float> &x) {
  return sha256Hex(x.data(), x.size() * sizeof(float));
}

/// Float renders differ between compilers, processors and maths libraries: a
/// recorded hash of samples only holds where this text is the same.
inline std::string platformTag() {
  std::string tag;
#if defined(__linux__)
  tag = "linux";
#elif defined(_WIN32)
  tag = "windows";
#elif defined(__APPLE__)
  tag = "macos";
#else
  tag = "other";
#endif
#if defined(__x86_64__) || defined(_M_X64)
  tag += " x86_64";
#else
  tag += " not x86_64";
#endif
#if defined(__clang__)
  tag += " clang " + std::to_string(__clang_major__) + "." +
         std::to_string(__clang_minor__);
#elif defined(__GNUC__)
  tag +=
      " gcc " + std::to_string(__GNUC__) + "." + std::to_string(__GNUC_MINOR__);
#else
  tag += " msvc";
#endif
#if defined(__GLIBC__)
  tag += std::string(" glibc ") + gnu_get_libc_version();
#endif
#if defined(__SANITIZE_ADDRESS__)
  tag += " asan";
#endif
#if !defined(NDEBUG)
  tag += " debug";
#endif
  return tag;
}

} // namespace km::test::before_adding
