// P4-CCH-008 row 8: a shared library that holds the engine and the render pool,
// as the built plugin does, so that a test can load it, run two instances in it
// and unload it again. The entry point makes two engines on the module's own
// pool (the default PooledExecutor), plays until both hit, and destroys
// everything. The loader of this library checks that no thread of the pool is
// left afterwards.
//
// No Catch2 and nothing of the test binary: the library stands alone.

#include "engine/HostParams.h"
#include "engine/KickEngine.h"
#include "engine/ParamRegistry.h"
#include "engine/RenderPool.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <thread>
#include <vector>

#if defined(_WIN32)
#define KM_MODULE_EXPORT __declspec(dllexport)
#else
#define KM_MODULE_EXPORT __attribute__((visibility("default")))
#endif

namespace {

/// What km_pool_module_run returns.
enum Result : int {
  kOk = 0,
  kNotServed = 1,
  kNoHit = 2,
  kSilentHit = 3,
  kException = 4
};

struct Instance {
  km::engine::PooledExecutor executor;
  km::engine::KickEngine engine{&executor};
  std::vector<float> values;
  std::vector<float> out = std::vector<float>(64, 0.0f);

  Instance() {
    const auto &registry = km::engine::ParamRegistry::instance();
    const auto list = km::engine::hostParams();
    values.assign(
        std::max<std::size_t>(list.size(), km::engine::kMaxAutomatable), 0.0f);
    for (std::size_t i = 0; i < list.size(); ++i)
      values[i] = registry[list[i].index].def;
  }

  void block(bool note) {
    km::engine::MidiEvent on{};
    on.status = 0x90;
    on.data1 = 29;
    on.data2 = 127;
    engine.processBlock(out.data(), out.size(), values.data(), 150.0, &on,
                        note ? 1u : 0u);
  }
};

Result run() {
  auto first = std::make_unique<Instance>();
  auto second = std::make_unique<Instance>();
  for (Instance *instance : {first.get(), second.get()}) {
    if (!instance->engine.prepare(48000.0, 64))
      return kException;
    instance->block(true);
    if (instance->engine.jobsPosted() != 1u)
      return kNotServed;
  }
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(8);
  for (Instance *instance : {first.get(), second.get()}) {
    while (instance->engine.cacheHits() == 0u) {
      if (std::chrono::steady_clock::now() > deadline)
        return kNoHit;
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
      instance->engine.reset();
      instance->block(true);
    }
    float peak = 0.0f;
    for (int i = 0; i < 64; ++i) {
      instance->block(false);
      for (const float v : instance->out) {
        if (!std::isfinite(v))
          return kSilentHit;
        if (std::abs(v) > peak)
          peak = std::abs(v);
      }
    }
    if (!(peak > 0.01f))
      return kSilentHit;
  }
  return kOk;
}

} // namespace

extern "C" KM_MODULE_EXPORT int km_pool_module_run() noexcept {
  try {
    return run();
  } catch (...) {
    return kException;
  }
}

/// Makes an engine that nobody serves and destroys it again: the control that
/// shows the library can be unloaded at all, so that a library that stays
/// loaded after km_pool_module_run is the pool's doing.
extern "C" KM_MODULE_EXPORT int km_pool_module_touch() noexcept {
  try {
    auto engine = std::make_unique<km::engine::KickEngine>(nullptr);
    return engine->prepare(48000.0, 64) ? kOk : kException;
  } catch (...) {
    return kException;
  }
}
