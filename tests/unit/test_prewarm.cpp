// P4-CCH-010 acceptance tests (docs/contracts/P4-CCH-008.md, rules W1 to W6 and
// Amendment 2, D-605, D-614): the renders a note will need are asked for before
// it is played. Rows 15 to 20 and 22 to 24 of the contract's table and the
// amendment's cases.
//
// A KickEngine is driven through a PresetLoader on a RenderPool, as the plugin
// does. The oracle of a hit is ReferenceRenderer at the values KickEngine::
// playedValues() gives for the preset. Where only counts and order matter the
// pool's render is replaced (Renders): its samples are a function of the values
// the job carries, so an entry filed under the key of one state and made from
// the values of another shows.
//
// Every wait has a deadline that fails the test, no render is held for ever,
// and an Opener declared after the rigs releases all renders before anything is
// destroyed. Catch2 macros run on the main thread only.

#include "CacheHost.h"
#include "EngineHost.h"
#include "HalfLoad.h"
#include "PresetCorpus.h"

#include "engine/BundledPresets.h"
#include "engine/InstanceRenders.h"
#include "engine/Json.h"
#include "engine/KickLength.h"
#include "engine/KickVoice.h"
#include "engine/PluginState.h"
#include "engine/PresetCatalog.h"
#include "engine/PresetLoader.h"
#include "engine/RecentNotes.h"
#include "engine/ReferenceRenderer.h"
#include "engine/RenderPool.h"
#include "engine/Session.h"
#include "engine/SessionController.h"
#include "engine/TempoTime.h"
#include "engine/Velocity.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#if defined(__SANITIZE_THREAD__)
#define KM_TEST_TSAN 1
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define KM_TEST_TSAN 1
#endif
#endif

#if defined(__GLIBC__)
#include <malloc.h>
#endif

namespace {

using km::engine::CachedRender;
using km::engine::CurvePoint;
using km::engine::HalfLoad;
using km::engine::InstanceRenders;
using km::engine::KickEngine;
using km::engine::LoadPlan;
using km::engine::Macro;
using km::engine::ParamRegistry;
using km::engine::ParamValues;
using km::engine::PluginState;
using km::engine::PooledExecutor;
using km::engine::Preset;
using km::engine::PresetCatalog;
using km::engine::PresetLoader;
using km::engine::RecentNotes;
using km::engine::ReferenceRenderer;
using km::engine::RenderCache;
using km::engine::RenderClient;
using km::engine::RenderExecutor;
using km::engine::RenderHandoff;
using km::engine::RenderJob;
using km::engine::RenderKey;
using km::engine::RenderPool;
using km::engine::RenderReport;
using km::engine::Session;
using km::engine::SessionController;
using km::test::EngineHost;
using km::test::firstMismatch;
using km::test::noteAt;
using km::test::cached::Product;
namespace cached = km::test::cached;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

/// False under ASan, TSan and RTSan: times and allocation counts say nothing.
bool plainBuild() { return km::test::allocCounterActive(); }

/// No progress for this long is a failure.
Clock::duration stall() {
  return plainBuild() ? Clock::duration(8s) : Clock::duration(40s);
}
/// Nothing new for this long: the pool has done what it was asked for.
Clock::duration quiet() {
  return plainBuild() ? Clock::duration(200ms) : Clock::duration(2s);
}

template <class Predicate>
bool waitUntil(Predicate done, Clock::duration most = 30s) {
  const auto deadline = Clock::now() + most;
  while (!done()) {
    if (Clock::now() > deadline)
      return false;
    std::this_thread::sleep_for(200us);
  }
  return true;
}

// ---- values and notes ----

std::size_t indexOf(std::string_view key) {
  return *ParamRegistry::instance().indexOf(key);
}
void put(Preset &p, std::string_view key, float value) {
  p.values.setAt(indexOf(key), value);
}

/// The default kick with its own length and tail level.
Preset tone(float lengthSec, float tailDb = -12.0f) {
  Preset p;
  put(p, "voice.length", lengthSec);
  put(p, "tail.level", tailDb);
  return p;
}

/// What the engine plays once it holds this preset: all the render key sees.
struct Heard {
  ParamValues values;
  std::uint64_t curves = 0;
  double bpm = 150.0;
  double sr = 48000.0;
};
Heard heard(const Preset &p, double bpm = 150.0, double sr = 48000.0) {
  const LoadPlan plan = Session::planOf(p);
  Heard h;
  KickEngine::playedValues(plan.snapshot.macros, plan.snapshot.values,
                           h.values);
  h.curves = km::engine::hashCurves(p.curves);
  h.bpm = bpm;
  h.sr = sr;
  return h;
}
RenderKey keyOf(const Heard &h, int note, int velocity = 127) {
  return cached::keyOf(h.values, note, velocity, h.sr, h.bpm, h.curves);
}

RecentNotes notesOf(std::initializer_list<int> list) {
  RecentNotes r;
  for (const int n : list)
    r.append(static_cast<std::uint8_t>(n));
  return r;
}
std::vector<int> listed(const RecentNotes &r) {
  return std::vector<int>(r.notes.begin(), r.notes.begin() + r.count);
}
/// W1: up to 12, the notes played last (newest first), then the octave 24 to 35
/// from the bottom, no repeats.
std::vector<int> wanted(std::vector<int> recent) {
  for (int n = 24; n <= 35; ++n)
    if (std::find(recent.begin(), recent.end(), n) == recent.end())
      recent.push_back(n);
  recent.resize(std::min<std::size_t>(recent.size(), 12));
  return recent;
}
const std::vector<int> kOctave{24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35};

// ---- the pool's render, replaced ----

/// A number made of what the key holds of a job, taken from the job's own
/// values.
std::uint64_t tagOf(const ParamValues &effective, int note, double bpm,
                    double sr) {
  const auto &reg = ParamRegistry::instance();
  std::uint64_t tag = 1469598103934665603ull;
  const auto mix = [&tag](std::int64_t word) {
    tag = (tag ^ static_cast<std::uint64_t>(word)) * 1099511628211ull;
  };
  for (std::size_t i = 0; i < reg.size(); ++i)
    if (reg[i].keyed)
      mix(km::engine::quantisedSteps(reg[i], effective.at(i)));
  mix(note);
  mix(std::llround(sr));
  if (km::engine::usesTempo(effective))
    mix(std::llround(bpm * 1000.0));
  return tag;
}
float sampleOf(std::uint64_t tag, std::size_t i) {
  return static_cast<float>(((tag >> 7) + i * 2654435761ull) % 4001ull) /
             8002.0f -
         0.25f;
}

/// Options::render. Records every render and holds it while hold() is in force.
/// Without `real` it fills voice.length of samples made of the job's values.
class Renders {
public:
  struct Made {
    int note;
    std::uint64_t tag;
  };
  bool real = false;

  void hold(std::chrono::milliseconds most = 20s) {
    const std::lock_guard lock(mutex_);
    holding_ = true;
    permits_ = 0;
    most_ = most;
  }
  void allow() {
    const std::lock_guard lock(mutex_);
    ++permits_;
    released_.notify_all();
  }
  void open() {
    const std::lock_guard lock(mutex_);
    holding_ = false;
    released_.notify_all();
  }
  void forget() {
    const std::lock_guard lock(mutex_);
    log_.clear();
  }
  [[nodiscard]] int starts() const {
    const std::lock_guard lock(mutex_);
    return static_cast<int>(log_.size());
  }
  [[nodiscard]] int running() const {
    const std::lock_guard lock(mutex_);
    return running_;
  }
  [[nodiscard]] std::vector<Made> log() const {
    const std::lock_guard lock(mutex_);
    return log_;
  }
  std::function<bool(const RenderJob &, std::vector<float> &, RenderReport &)>
  function() {
    return [this](const RenderJob &job, std::vector<float> &out,
                  RenderReport &report) { return render(job, out, report); };
  }

private:
  bool render(const RenderJob &job, std::vector<float> &out,
              RenderReport &report) {
    const std::uint64_t tag = tagOf(job.effective, job.request.note,
                                    job.request.bpm, job.request.sampleRate);
    {
      std::unique_lock lock(mutex_);
      log_.push_back({job.request.note, tag});
      ++running_;
      if (holding_) {
        released_.wait_for(lock, most_,
                           [this] { return !holding_ || permits_ > 0; });
        if (holding_ && permits_ > 0)
          --permits_;
      }
    }
    struct Running {
      Renders &r;
      ~Running() {
        const std::lock_guard lock(r.mutex_);
        --r.running_;
      }
    } const running{*this};
    if (real) {
      const auto renderer = std::make_unique<ReferenceRenderer>();
      return renderer->render(job.effective, job.request, out, &report);
    }
    const float length = job.effective.quantised().at(indexOf("voice.length"));
    out.resize(static_cast<std::size_t>(
        std::llround(static_cast<double>(length) * job.request.sampleRate)));
    for (std::size_t i = 0; i < out.size(); ++i)
      out[i] = sampleOf(tag, i);
    report.lengthSamples = report.soundingSamples =
        static_cast<std::int64_t>(out.size());
    return true;
  }

  mutable std::mutex mutex_;
  std::condition_variable released_;
  std::vector<Made> log_;
  std::chrono::milliseconds most_{20s};
  int running_ = 0, permits_ = 0;
  bool holding_ = false;
};

struct Opener {
  Renders &renders;
  ~Opener() { renders.open(); }
};

std::shared_ptr<RenderPool> makePool(Renders *renders = nullptr,
                                     unsigned cores = 8) {
  RenderPool::Options options;
  options.cores = cores;
  if (renders != nullptr)
    options.render = renders->function();
  return std::make_shared<RenderPool>(std::move(options));
}

// ---- an instance ----

/// Passes everything on to another executor and keeps the client, to look into
/// its cache between blocks.
class Probe final : public RenderExecutor {
public:
  explicit Probe(RenderExecutor &inner) noexcept : inner_(inner) {}
  bool start(RenderClient &client) noexcept override {
    forward_.real = &client;
    return inner_.start(forward_);
  }
  void stop(RenderClient &client) noexcept override {
    if (forward_.real == &client)
      inner_.stop(forward_);
  }
  [[nodiscard]] RenderCache &cache() { return forward_.real->cache(); }
  [[nodiscard]] int warmTaken() const { return forward_.warm.load(); }

private:
  struct Forward final : RenderClient {
    CachedRender *renderNext() noexcept override { return real->renderNext(); }
    bool takeJob(RenderJob &job) noexcept override {
      return real->takeJob(job);
    }
    void jobDone(bool made) noexcept override { real->jobDone(made); }
    void useWorkFlag(std::atomic<bool> *flag) noexcept override {
      real->useWorkFlag(flag);
    }
    bool takeWarmJob(RenderJob &job) noexcept override {
      const bool got = real->takeWarmJob(job);
      if (got)
        ++warm;
      return got;
    }
    RenderHandoff &handoff() noexcept override { return real->handoff(); }
    RenderCache &cache() noexcept override { return real->cache(); }
    RenderClient *real = nullptr;
    std::atomic<int> warm{0};
  };
  Forward forward_;
  RenderExecutor &inner_;
};

/// Engine, loader and host parameters, wired as the glue wires them.
class Rig {
public:
  explicit Rig(std::shared_ptr<RenderPool> renderPool,
               double sampleRate = 48000.0)
      : pool(std::move(renderPool)), pooled(pool) {
    REQUIRE(prepare(sampleRate));
  }

  bool prepare(double sampleRate) {
    rate = sampleRate;
    return host.prepare(sampleRate, 512);
  }

  std::vector<float>
  block(std::size_t n, const std::vector<km::engine::MidiEvent> &events = {}) {
    std::vector<float> out(n, 0.0f);
    {
      const km::test::AudioThreadScope audio;
      loader.beginBlock();
      loader.processBlock(out.data(), n, host.values.data(), host.bpm,
                          events.data(), events.size());
    }
    return out;
  }
  void offline(std::size_t n,
               const std::vector<km::engine::MidiEvent> &events = {}) {
    std::vector<float> out(n, 0.0f);
    loader.beginBlock();
    loader.processBlockOffline(out.data(), n, host.values.data(), host.bpm,
                               events.data(), events.size());
  }
  /// `total` samples in blocks of 512 with one note on the first.
  std::vector<float> play(std::int64_t total, int note, int velocity = 127) {
    std::vector<float> out;
    for (std::int64_t at = 0; at < total; at += 512) {
      const auto part = block(
          static_cast<std::size_t>(std::min<std::int64_t>(512, total - at)),
          at == 0
              ? std::vector<km::engine::MidiEvent>{noteAt(0, note, velocity)}
              : std::vector<km::engine::MidiEvent>{});
      out.insert(out.end(), part.begin(), part.end());
    }
    return out;
  }
  /// A note from silence.
  void tap(int note, int velocity = 127) {
    host.engine->reset();
    block(64, {noteAt(0, note, velocity)});
  }
  void toIdle() {
    for (int i = 0; i < 4000 && !host.engine->isIdle(); ++i)
      block(512);
    REQUIRE(host.engine->isIdle());
  }

  void load(const Preset &p) {
    const LoadPlan plan = Session::planOf(p);
    REQUIRE(loader.load(plan.snapshot, host.values.data()));
    write(plan);
  }
  void restore(const Preset &p, const RecentNotes &recent) {
    const LoadPlan plan = Session::planOf(p);
    REQUIRE(loader.restore(plan.snapshot, host.values.data(), recent));
    write(plan);
  }
  void write(const LoadPlan &plan) {
    std::copy(plan.hostValues.begin(), plan.hostValues.end(),
              host.values.begin());
    loader.hostValuesWritten();
  }

  [[nodiscard]] std::size_t size() { return probe.cache().size(); }
  [[nodiscard]] CachedRender *find(const Heard &h, int note,
                                   int velocity = 127) {
    return probe.cache().find(keyOf(h, note, velocity));
  }
  /// The entry of this note holds the replaced render of exactly these values.
  [[nodiscard]] bool holds(const Heard &h, int note) {
    const CachedRender *const e = find(h, note);
    if (e == nullptr)
      return false;
    const std::uint64_t tag = tagOf(h.values, note, h.bpm, h.sr);
    for (std::size_t i = 0; i < e->frames(); ++i)
      if (!(e->samples()[i] == sampleOf(tag, i)))
        return false;
    return e->frames() > 0;
  }
  [[nodiscard]] std::uint64_t warmups() { return host.engine->warmupsPosted(); }
  [[nodiscard]] std::uint64_t jobs() { return host.engine->jobsPosted(); }
  [[nodiscard]] std::uint64_t hits() { return host.engine->cacheHits(); }

  double rate = 48000.0;
  std::shared_ptr<RenderPool> pool;
  PooledExecutor pooled;
  Probe probe{pooled};
  EngineHost host{EngineHost::Unprepared{}, &probe};
  PresetLoader loader{*host.engine};
};

/// Blocks until `done`. False when the pool begins nothing and the cache does
/// not change for stall().
template <class Predicate>
bool blocksUntil(Rig &r, Predicate done, std::size_t *most = nullptr) {
  const auto end = Clock::now() + 4 * stall();
  auto since = Clock::now();
  std::size_t size = r.size();
  std::uint64_t begun = r.pool->stats().renders;
  for (;;) {
    r.block(128);
    const std::size_t now = r.size();
    if (most != nullptr && now > *most)
      *most = now;
    if (done())
      return true;
    const std::uint64_t renders = r.pool->stats().renders;
    if (now != size || renders != begun) {
      size = now;
      begun = renders;
      since = Clock::now();
    }
    if (Clock::now() - since > stall() || Clock::now() > end)
      return false;
    std::this_thread::sleep_for(200us);
  }
}
bool fill(Rig &r, std::size_t entries, std::size_t *most = nullptr) {
  return blocksUntil(r, [&] { return r.size() >= entries; }, most);
}
bool arrive(Rig &r, const Heard &h, int note, int velocity = 127) {
  return blocksUntil(r, [&] { return r.find(h, note, velocity) != nullptr; });
}
/// Every one of these notes is stored.
bool arriveAll(Rig &r, const Heard &h, const std::vector<int> &notes) {
  return blocksUntil(r, [&] {
    return std::all_of(notes.begin(), notes.end(),
                       [&](int n) { return r.find(h, n) != nullptr; });
  });
}
/// Blocks in about real time until nothing new happens for quiet().
void settle(Rig &r, std::size_t *most = nullptr) {
  const auto end = Clock::now() + 4 * stall();
  auto since = Clock::now();
  std::size_t size = r.size();
  std::uint64_t begun = r.pool->stats().renders;
  while (Clock::now() - since < quiet() && Clock::now() < end) {
    r.block(128);
    std::this_thread::sleep_for(1ms);
    const std::size_t now = r.size();
    if (most != nullptr && now > *most)
      *most = now;
    const std::uint64_t renders = r.pool->stats().renders;
    if (now != size || renders != begun) {
      size = now;
      begun = renders;
      since = Clock::now();
    }
  }
}
/// This much audio in blocks of n, slow enough for the pool to poll.
void run(Rig &r, double seconds, std::size_t n = 480) {
  const auto samples = static_cast<std::int64_t>(seconds * r.rate);
  for (std::int64_t at = 0; at < samples; at += static_cast<std::int64_t>(n)) {
    r.block(n);
    std::this_thread::sleep_for(1ms);
  }
}

std::vector<float> samplesOf(const CachedRender &e) {
  return {e.samples(), e.samples() + e.frames()};
}

/// The stored render is the reference render of this note.
void checkEntry(Rig &r, const Heard &h, int note, int velocity = 127) {
  INFO("note " << note << ", velocity " << velocity);
  const CachedRender *const e = r.find(h, note, velocity);
  REQUIRE(e != nullptr);
  const Product p = cached::product(h.values, note, velocity, h.sr, h.bpm);
  REQUIRE(e->frames() == p.samples.size());
  CHECK(e->soundingFrames() ==
        static_cast<std::size_t>(p.report.soundingSamples));
  CHECK(firstMismatch(samplesOf(*e), p.samples) == -1);
}

/// The note plays at once from the store, and sounds as the reference render
/// does.
void checkHit(Rig &r, const Heard &h, int note) {
  INFO("note " << note);
  const Product p = cached::product(h.values, note, 127, h.sr, h.bpm);
  const float gain =
      km::engine::velocityGain(127,
                               h.values.get(km::engine::pid::kVelGainDepth)) *
      std::pow(10.0f, h.values.get(km::engine::pid::kMasterGain) / 20.0f);
  REQUIRE(gain <= 1.0f);
  r.host.engine->reset();
  const auto hits = r.hits(), jobs = r.jobs();
  const std::int64_t latency = r.host.engine->latencySamples();
  const auto total =
      static_cast<std::int64_t>(p.samples.size()) + latency + 256;
  const auto out = r.play(total, note);
  CHECK(r.hits() == hits + 1);
  CHECK(r.jobs() == jobs);
  CHECK(firstMismatch(out, cached::hitOracle(p, gain, total, latency)) == -1);
}

struct Named {
  std::string name;
  Preset preset;
  double bpm = 150.0;
};
/// The bundled presets, one kick that holds the tempo and one with drawn
/// curves.
std::vector<Named> restoredStates() {
  std::vector<Named> out;
  for (const auto &e : km::test::corpus())
    if (!e.fixture)
      out.push_back({e.name, e.preset});
  Named synced{"tempo-synced", tone(0.4f), 174.0};
  put(synced.preset, "tail.lengthMode", 1.0f);
  put(synced.preset, "tail.ampHoldBeats", 0.5f);
  out.push_back(std::move(synced));
  Named drawn{"drawn curves", tone(0.35f, -10.0f)};
  const std::array<CurvePoint, 3> curve{
      {{-1.0f, -0.4f, 0.0f}, {0.1f, 0.0f, 0.3f}, {1.0f, 0.7f, 0.0f}}};
  drawn.preset.curves.set(0, curve);
  out.push_back(std::move(drawn));
  return out;
}

} // namespace

// ---- row 15: restore ----

TEST_CASE(
    "after a restore the cache is empty, then fills with at most 12 entries",
    "[p4-cch-010][threads]") {
  const auto states = restoredStates();
  REQUIRE(states.size() == 20u); // the generators below name every index
#if defined(KM_TEST_TSAN)
  const std::size_t which = GENERATE(as<std::size_t>{}, 0u, 18u, 19u);
#else
  const std::size_t which = GENERATE(range(std::size_t{0}, std::size_t{20}));
#endif
  const Named &s = states[which];
  CAPTURE(s.name);
  Rig r(makePool());
  r.host.bpm = s.bpm;
  const Preset before = tone(0.3f, -18.0f);
  r.load(before);
  r.tap(29); // one job at a time: the newest replaces one not yet taken
  REQUIRE(arrive(r, heard(before, s.bpm), 29));
  r.tap(45);
  REQUIRE(arrive(r, heard(before, s.bpm), 45));
  r.toIdle();
  settle(r);
  REQUIRE(r.size() >= 2u);

  const auto warmups = r.warmups(), jobs = r.jobs();
  const auto stats = r.pool->stats();
  r.restore(s.preset, notesOf({41, 29, 50, 24}));
  CHECK(r.warmups() == warmups);
  r.block(64);
  CHECK(r.size() == 0u);
  std::size_t most = 0;
  REQUIRE(fill(r, 12, &most));
  settle(r, &most);
  CHECK(most == 12u);
  CHECK(r.size() == 12u);
  CHECK(r.warmups() == warmups + 1);
  CHECK(r.pool->stats().renders - stats.renders == 12u);
  CHECK(r.pool->stats().warmed - stats.warmed == 12u);
  CHECK(r.jobs() == jobs);

  const Heard h = heard(s.preset, s.bpm);
  const auto notes = wanted({41, 29, 50, 24});
  for (const int n : notes)
    checkEntry(r, h, n);
  for (const int n : notes)
    checkHit(r, h, n);
  CHECK(r.find(h, 34) == nullptr);
  CHECK(r.find(h, 35) == nullptr);
  CHECK(r.find(h, 45) ==
        nullptr); // played before the restore: replaced by the restored list
  CHECK(r.size() == 12u);
}

TEST_CASE("a knob that is not in the stored kick does not stop the warming", "[p4-cch-010][threads]") {
  const auto &reg = ParamRegistry::instance();
  Rig r(makePool());
  r.load(tone(0.25f));
  REQUIRE(arriveAll(r, heard(tone(0.25f)), kOctave));
  settle(r);
  std::size_t tried = 0;
  for (std::size_t p = 0; p < reg.size(); ++p) {
    // The others change with a load only, and a load warms. The macros move parameters that are looked at.
    if (reg[p].keyed || !reg[p].automatable || reg[p].key.starts_with("macro"))
      continue;
    INFO(reg[p].key);
    const auto warmups = r.warmups();
    r.host.set(reg[p].key, reg[p].def == reg[p].max ? reg[p].min : reg[p].max);
    run(r, 0.3);
    CHECK(r.warmups() == warmups);
    ++tried;
  }
  CHECK(tried >= 5u); // the width at least
  const auto warmups = r.warmups();
  r.host.set("tail.level", -20.0f); // the control
  run(r, 0.3);
  CHECK(r.warmups() == warmups + 1);
}

// What a host does with a saved set: the state arrives before prepareToPlay.
TEST_CASE("a state restored before prepare() is warmed after it",
          "[p4-cch-010][threads]") {
  const Preset b = tone(0.25f, -18.0f);
  Renders renders;
  Rig r(makePool(&renders, 4));
  r.host.engine->release();
  r.restore(b, notesOf({57}));
  REQUIRE(r.prepare(48000.0));
  CHECK(r.warmups() == 0u);
  r.block(64);
  CHECK(r.warmups() == 1u);
  const auto notes = wanted({57});
  REQUIRE(arriveAll(r, heard(b), notes));
  settle(r);
  CHECK(r.size() == 12u);
  std::vector<int> order;
  for (const auto &made : renders.log())
    order.push_back(made.note);
  CHECK(order == notes);
  for (const int n : notes)
    CHECK(r.holds(heard(b), n));
}

TEST_CASE("a kick that sounds during a restore ends as it would have, and 13 "
          "entries are never held",
          "[p4-cch-010][threads]") {
  const Preset longKick = tone(2.5f), next = tone(0.25f, -18.0f);
  const Heard was = heard(longKick);
  Rig r(makePool()), still(makePool());
  for (Rig *x : {&r, &still}) {
    x->load(longKick);
    x->tap(29);
    REQUIRE(arrive(*x, was, 29));
    settle(*x);
    x->toIdle();
    x->host.engine->reset();
  }
  std::vector<float> got, want;
  const auto both = [&](std::size_t n,
                        const std::vector<km::engine::MidiEvent> &events) {
    const auto a = r.block(n, events), b = still.block(n, events);
    got.insert(got.end(), a.begin(), a.end());
    want.insert(want.end(), b.begin(), b.end());
  };
  const auto hits = r.hits();
  both(64, {noteAt(0, 29)});
  REQUIRE(r.hits() == hits + 1);

  r.restore(next, {});
  both(64, {});
  // From here on no render of the old state can begin.
  const auto renders = r.pool->stats().renders;
  std::size_t most = 0;
  for (int i = 0; i < 100;
       ++i) { // 6400 samples of the 120000 that sound, in half a second
    both(64, {});
    most = r.size() > most ? r.size() : most;
    std::this_thread::sleep_for(5ms);
  }
  CHECK(most <= 1u); // the one that sounds, if it is counted
  CHECK(r.pool->stats().renders == renders);
  for (int i = 0; i < 300; ++i)
    both(512, {});
  REQUIRE(km::test::largest(want) > 0.05f);
  CHECK(firstMismatch(got, want) == -1);

  most = r.size();
  REQUIRE(fill(r, 12, &most));
  settle(r, &most);
  CHECK(most == 12u);
  CHECK(r.size() == 12u);
  const Heard h = heard(next);
  for (const int n : kOctave)
    checkEntry(r, h, n);
  CHECK(r.find(was, 29) == nullptr);
}

// Only a note that waits for its end keeps the old render, and no new one may find it.
TEST_CASE("the same state restored while its kick sounds plays live at first", "[p4-cch-010][threads]") {
  const Preset p = tone(2.5f);
  const Heard h = heard(p);
  Rig r(makePool());
  r.load(p);
  r.tap(29);
  REQUIRE(arrive(r, h, 29));
  settle(r);
  r.host.engine->reset();
  const auto hits = r.hits();
  r.block(64, {noteAt(0, 29)});
  REQUIRE(r.hits() == hits + 1);
  r.restore(p, {});
  r.block(64);
  REQUIRE(r.find(h, 29) != nullptr); // it sounds
  r.block(64, {noteAt(0, 29)});
  CHECK(r.hits() == hits + 1);
}

TEST_CASE("a render of the time before a restore is dropped, under way or "
          "waiting to be taken",
          "[p4-cch-010][threads]") {
  const bool delivered = GENERATE(false, true);
  const bool sameState = GENERATE(false, true);
  CAPTURE(delivered, sameState);
  const Preset a = tone(0.3f), b = sameState ? a : tone(0.25f, -18.0f);
  Renders renders;
  renders.real = true;
  Rig r(makePool(&renders));
  const Opener opener{renders};
  r.load(a);
  if (!delivered)
    renders.hold();
  r.block(64, {noteAt(0, 57)});
  REQUIRE(waitUntil([&] { return renders.starts() >= 1; }));
  if (delivered) {
    REQUIRE(waitUntil([&] { return renders.running() == 0; }));
    std::this_thread::sleep_for(50ms); // into the queue; no block has taken it
  }
  r.restore(b, {});
  r.block(64);
  CHECK(r.size() == 0u);
  renders.open();
  std::size_t most = 0;
  REQUIRE(fill(r, 12, &most));
  settle(r, &most);
  CHECK(most == 12u);
  CHECK(r.size() == 12u);
  CHECK(r.find(heard(a), 57) == nullptr);
  const Heard h = heard(b);
  for (const int n : kOctave)
    checkEntry(r, h, n);
}

TEST_CASE("a job of the time before a restore is not rendered any more",
          "[p4-cch-010][threads]") {
  const Preset a = tone(0.3f), b = tone(0.25f, -18.0f), c = tone(0.2f);
  Renders renders;
  const auto pool = makePool(&renders, 4);
  REQUIRE(pool->threads() == 1);
  Rig other(pool), r(pool);
  const Opener opener{renders};
  r.load(a);
  REQUIRE(arriveAll(r, heard(a), kOctave));
  settle(r);
  renders.hold();
  other.load(c);
  other.block(64);
  REQUIRE(waitUntil([&] { return renders.running() == 1; })); // the only thread is taken
  const auto jobs = r.jobs();
  r.block(64, {noteAt(0, 57)});
  REQUIRE(r.jobs() == jobs + 1);
  r.restore(b, {});
  r.block(64);
  renders.open();
  REQUIRE(arriveAll(r, heard(b), kOctave));
  settle(r);
  const auto old = tagOf(heard(a).values, 57, 150.0, 48000.0);
  for (const auto &made : renders.log())
    CHECK(made.tag != old);
}

TEST_CASE("after a restore of the same state a note asks anew for the render "
          "that is dropped on arrival",
          "[p4-cch-010][threads]") {
  const Preset a = tone(0.3f);
  Renders renders;
  Rig r(makePool(&renders));
  const Opener opener{renders};
  r.load(a);
  REQUIRE(arriveAll(r, heard(a), kOctave));
  settle(r);
  renders.hold();
  r.block(64, {noteAt(0, 57)});
  REQUIRE(waitUntil([&] { return renders.running() == 1; }));
  r.restore(a, {});
  r.block(64);
  REQUIRE(r.size() == 0u);
  const auto jobs = r.jobs();
  r.block(64, {noteAt(0, 57)}); // not among the notes that were asked for above
  CHECK(r.jobs() == jobs + 1);
  renders.open();
  REQUIRE(arrive(r, heard(a), 57));
  CHECK(r.holds(heard(a), 57));
}

TEST_CASE("while a dropped kick still sounds no job is posted, and that note "
          "is warmed first",
          "[p4-cch-010][threads]") {
  const Preset longKick = tone(4.0f), next = tone(0.25f, -18.0f);
  Renders renders;
  Rig r(makePool(&renders, 4));
  r.load(longKick);
  r.tap(29);
  REQUIRE(arrive(r, heard(longKick), 29));
  settle(r);
  r.toIdle();
  const auto before = r.hits();
  r.tap(29);
  REQUIRE(r.hits() == before + 1);
  r.restore(next, {});
  r.block(64);
  const auto jobs = r.jobs(), hits = r.hits();
  renders.forget();
  r.block(64, {noteAt(0, 57)});
  CHECK(r.jobs() == jobs);
  CHECK(r.hits() == hits);
  const Heard h = heard(next);
  const auto notes = wanted({57});
  REQUIRE(arriveAll(r, h, notes));
  settle(r);
  REQUIRE_FALSE(renders.log().empty());
  CHECK(renders.log().front().note == 57);
  for (const int n : notes)
    CHECK(r.holds(h, n));
  CHECK(r.find(h, 35) == nullptr);
  CHECK(r.size() == 12u);
}

TEST_CASE("a preset load keeps the stored kicks, and going back hits at once",
          "[p4-cch-010][threads]") {
  const Preset a = tone(0.3f), b = tone(0.25f, -18.0f);
  Renders renders;
  Rig r(makePool(&renders));
  r.load(a);
  REQUIRE(arriveAll(r, heard(a), kOctave));
  r.load(b);
  r.block(64);
  CHECK(r.size() >= 12u);
  REQUIRE(arriveAll(r, heard(b), kOctave));
  settle(r);
  const auto begun = r.pool->stats().renders;
  r.load(a);
  const auto hits = r.hits(), jobs = r.jobs();
  r.block(64, {noteAt(0, 29)});
  CHECK(r.hits() == hits + 1);
  CHECK(r.jobs() == jobs);
  settle(r);
  CHECK(r.pool->stats().renders == begun);
  CHECK(r.size() == 24u);
}

TEST_CASE("prepare() empties the cache and posts nothing; the first block "
          "warms at the new rate",
          "[p4-cch-010][threads]") {
  const double rate = GENERATE(48000.0, 96000.0);
  CAPTURE(rate);
  const Preset p = tone(0.3f);
  Renders renders;
  renders.real = true;
  Rig r(makePool(&renders));
  r.load(p);
  r.tap(57);
  REQUIRE(arriveAll(r, heard(p), wanted({57})));
  settle(r);
  const auto warmups = r.warmups();
  REQUIRE(r.prepare(rate));
  CHECK(r.warmups() == warmups);
  CHECK(r.size() == 0u);
  r.block(64);
  CHECK(r.warmups() == warmups + 1);
  const Heard h = heard(p, 150.0, rate);
  std::size_t most = 0;
  REQUIRE(fill(r, 12, &most));
  settle(r, &most);
  CHECK(most == 12u);
  CHECK(r.warmups() == warmups + 1);
  for (const int n : wanted({57}))
    checkEntry(r, h, n);
}

// ---- row 16: prepare() does not block ----

TEST_CASE("prepare() and release() do not wait for a pre-warm render",
          "[p4-cch-010][threads]") {
  Renders renders;
  Rig r(makePool(&renders, 16));
  const Opener opener{renders};
  renders.hold();
  r.load(tone(0.3f));
  r.block(64);
  REQUIRE(waitUntil([&] { return renders.running() >= 1; }, stall()));
  REQUIRE(r.prepare(96000.0));
  CHECK(renders.running() >= 1);
  r.block(64);
  r.host.engine->release();
  CHECK(renders.running() >= 1);
  renders.open();
  CHECK(waitUntil([&] { return renders.running() == 0; }));
}

TEST_CASE("pre-warm does not block prepareToPlay",
          "[p4-cch-010][threads][perf]") {
  const double rate = GENERATE(48000.0, 192000.0);
  CAPTURE(rate);
  Renders renders;
  Rig r(makePool(&renders, 16), rate);
  const Opener opener{renders};
  renders.hold(150ms); // every render takes that long
  r.load(tone(0.3f));
  std::mt19937 rng(16);
  std::vector<double> took;
  for (int call = 0; call < 41; ++call) {
    r.block(64);
    const bool underWay = waitUntil(
        [&] {
          r.block(64);
          return renders.running() >= 1;
        },
        stall());
    REQUIRE(underWay);
    std::this_thread::sleep_for(std::chrono::milliseconds(rng() % 120));
    r.block(64);
    REQUIRE(waitUntil(
        [&] {
          r.block(64);
          return renders.running() >= 1;
        },
        stall()));
    const auto start = Clock::now();
    const bool prepared = r.prepare(rate);
    took.push_back(
        std::chrono::duration<double, std::milli>(Clock::now() - start)
            .count());
    REQUIRE(prepared);
  }
  for (std::size_t call = 0; call < took.size(); ++call) {
    if (!plainBuild())
      std::cout << "prepare() " << call << ": " << took[call] << " ms\n";
    else {
      INFO("call " << call);
      CHECK(took[call] < 5.0);
    }
  }
}

// ---- row 17: priority ----

TEST_CASE("a played note goes before every pre-warm", "[p4-cch-010][threads]") {
  const std::size_t player = GENERATE(as<std::size_t>{}, 0u, 9u, 19u);
  CAPTURE(player);
  Renders renders;
  const auto pool = makePool(&renders, 4);
  REQUIRE(pool->threads() == 1);
  std::vector<std::unique_ptr<Rig>> rigs;
  std::vector<Preset> states;
  for (int i = 0; i < 20; ++i) {
    rigs.push_back(std::make_unique<Rig>(pool));
    states.push_back(tone(0.25f + 0.001f * static_cast<float>(i),
                          -12.0f - 0.1f * static_cast<float>(i)));
  }
  const Opener opener{renders};
  renders.hold();
  for (std::size_t i = 0; i < rigs.size(); ++i) {
    if (i == player)
      continue;
    rigs[i]->load(states[i]);
    rigs[i]->block(64);
  }
  REQUIRE(waitUntil([&] { return renders.starts() >= 1; }, stall()));
  rigs[player]->load(states[player]);
  rigs[player]->block(64, {noteAt(0, 57)});
  REQUIRE(rigs[player]->jobs() == 1u);
  renders.allow();
  REQUIRE(waitUntil([&] { return renders.starts() >= 2; }, stall()));
  const Heard h = heard(states[player]);
  CHECK(renders.log()[1].note == 57);
  CHECK(renders.log()[1].tag == tagOf(h.values, 57, 150.0, 48000.0));
  renders.open();
  // The nineteen were warming.
  CHECK(waitUntil(
      [&] {
        for (auto &rig : rigs)
          rig->block(64);
        return pool->stats().warmed >= 19u * 2u;
      },
      4 * stall()));
}

// ---- row 18: given up, taken up again ----

TEST_CASE("a moved knob ends the pre-warm and a resting one starts it again",
          "[p4-cch-010][threads]") {
  const int knob = GENERATE(
      0, 1, 2); // 0: a parameter, 1: a macro, 2: moved inside one display step
  CAPTURE(knob);
  Preset p = tone(0.3f);
  Macro punch("Punch");
  punch.addTarget({ParamRegistry::instance()[indexOf("punch.level")].id, -15.0f,
                   0.0f, 0.0f});
  p.macros.add(punch);
  Renders renders;
  Rig r(makePool(&renders, 4));
  const Opener opener{renders};
  const auto move = [&](int i) {
    if (knob == 0)
      r.host.set("tail.level", -30.0f + 0.05f * static_cast<float>(i));
    else if (knob == 1)
      r.host.set("macro1", 0.1f + 0.004f * static_cast<float>(i));
    else
      r.host.set("tail.level", -12.0f + (i % 2 == 0 ? 0.002f : 0.0f));
  };
  if (knob == 2) {
    const auto &spec = ParamRegistry::instance()[indexOf("tail.level")];
    REQUIRE(-12.0f + 0.002f != -12.0f);
    REQUIRE(km::engine::quantise(spec, -12.0f + 0.002f) ==
            km::engine::quantise(spec, -12.0f));
  }
  renders.hold();
  r.load(p);
  r.block(480);
  REQUIRE(waitUntil([&] { return renders.starts() >= 1; }, stall()));
  const auto warmups = r.warmups();

  move(0);
  r.block(480);
  renders.allow(); // the render under way is finished, and no other begins
  for (int i = 1; i <= 200; ++i) {
    move(i);
    r.block(480);
    std::this_thread::sleep_for(1ms);
  }
  CHECK(renders.starts() == 1);
  CHECK(renders.running() == 0);
  CHECK(r.warmups() == warmups);
  CHECK(r.size() <= 1u);

  renders.open();
  move(200);
  run(r, 1.0);
  CHECK(r.warmups() == warmups + 1);
  Preset now = p;
  if (knob == 0)
    put(now, "tail.level", r.host.values[km::test::hostSlot("tail.level")]);
  if (knob == 1)
    put(now, "macro1", r.host.values[km::test::hostSlot("macro1")]);
  const Heard h = heard(now);
  REQUIRE(arriveAll(r, h, kOctave));
  for (const int n : kOctave)
    CHECK(r.holds(h, n));
}

TEST_CASE("the rest is 200 ms of played blocks, and one request follows it",
          "[p4-cch-010][threads]") {
  const double rate = GENERATE(48000.0, 96000.0);
  const std::size_t n = GENERATE(as<std::size_t>{}, 64u, 512u, 4096u);
  CAPTURE(rate, n);
  Renders renders;
  Rig r(makePool(&renders), rate);
  r.load(tone(0.3f));
  REQUIRE(arriveAll(r, heard(tone(0.3f), 150.0, rate), kOctave));
  settle(r);
  const auto warmups = r.warmups();
  r.host.set("tail.level", -20.0f);
  const auto rest = static_cast<std::size_t>(0.2 * rate);
  std::size_t played = 0;
  while (played + n < rest) { // the first block is the one that takes the move
    r.block(n);
    played += n;
    REQUIRE(r.warmups() == warmups);
  }
  while (played < rest + 2 * n) {
    r.block(n);
    played += n;
  }
  CHECK(r.warmups() == warmups + 1);
  for (int i = 0; i < 400; ++i)
    r.block(n);
  CHECK(r.warmups() == warmups + 1);
  CHECK(arriveAll(r, heard(tone(0.3f, -20.0f), 150.0, rate), kOctave));
}

TEST_CASE("after a rest the notes played last are warmed first, and no old "
          "kick is played",
          "[p4-cch-010][threads]") {
  const Preset p = tone(0.3f);
  Renders renders;
  Rig r(makePool(&renders, 4));
  r.load(p);
  REQUIRE(arriveAll(r, heard(p), kOctave));
  r.tap(41);
  REQUIRE(arrive(r, heard(p), 41));
  r.tap(50);
  REQUIRE(arrive(r, heard(p), 50));
  r.toIdle();
  settle(r);
  const auto warmups = r.warmups(), hits = r.hits();
  for (int i = 0; i < 200; ++i) {
    r.host.set("tail.level", -30.0f + 0.05f * static_cast<float>(i));
    r.block(480, i == 100   ? std::vector<km::engine::MidiEvent>{noteAt(0, 41)}
                 : i == 150 ? std::vector<km::engine::MidiEvent>{noteAt(0, 50)}
                            : std::vector<km::engine::MidiEvent>{});
    std::this_thread::sleep_for(1ms);
  }
  CHECK(r.hits() == hits);
  CHECK(r.warmups() == warmups);
  REQUIRE(waitUntil([&] { return renders.running() == 0; }));
  renders.forget();
  const Heard h = heard(tone(0.3f, -30.0f + 0.05f * 199.0f));
  const auto notes = wanted({50, 41});
  REQUIRE(arriveAll(r, h, notes));
  settle(r);
  CHECK(r.warmups() == warmups + 1);
  std::vector<int> order;
  for (const auto &made : renders.log())
    order.push_back(made.note);
  CHECK(order == notes);
  for (const int note : notes)
    CHECK(r.holds(h, note));
  const auto before = r.hits(), jobs = r.jobs();
  r.tap(50);
  CHECK(r.hits() == before + 1);
  CHECK(r.jobs() == jobs);
}

TEST_CASE(
    "a changed tempo starts a pre-warm only for a kick that holds the tempo",
    "[p4-cch-010][threads]") {
  const bool synced = GENERATE(false, true);
  CAPTURE(synced);
  Preset p = tone(0.3f);
  if (synced) {
    put(p, "tail.lengthMode", 1.0f);
    put(p, "tail.ampHoldBeats", 0.5f);
  }
  REQUIRE(km::engine::usesTempo(heard(p).values) == synced);
  Renders renders;
  Rig r(makePool(&renders));
  r.load(p);
  REQUIRE(arriveAll(r, heard(p), kOctave));
  settle(r);
  const auto warmups = r.warmups();
  const auto begun = r.pool->stats().renders;
  for (int i = 0; i < 200; ++i) {
    r.host.bpm = 150.0 + 0.1 * i;
    r.block(480);
    std::this_thread::sleep_for(1ms);
  }
  CHECK(r.warmups() == warmups);
  CHECK(r.pool->stats().renders == begun);
  r.host.bpm = 174.0;
  run(r, 0.6);
  CHECK(r.warmups() == warmups + (synced ? 1u : 0u));
  const Heard h = heard(p, 174.0);
  REQUIRE(arriveAll(r, h, kOctave));
  settle(r);
  CHECK(r.pool->stats().renders - begun == (synced ? 12u : 0u));
  for (const int n : kOctave)
    CHECK(r.holds(h, n));
}

// ---- row 19: a load per block ----

TEST_CASE("a load per block", "[p4-cch-010][threads]") {
  constexpr int kLoads = 200;
  Renders renders;
  Rig r(makePool(&renders, 4));
  std::mt19937 rng(19);
  std::vector<Preset> presets;
  for (int i = 0; i < kLoads; ++i)
    presets.push_back(tone(0.25f + 0.001f * static_cast<float>(i % 50),
                           -24.0f + 0.1f * static_cast<float>(i)));
  std::vector<std::size_t> loaded;
  const std::array<int, 3> played{29, 31, 43};
  for (int i = 0; i < kLoads; ++i) {
    std::size_t next = rng() % presets.size();
    if (loaded.size() > 3 && rng() % 3 == 0)
      next = loaded[loaded.size() - 1 - rng() % 3]; // back again
    loaded.push_back(next);
    r.load(presets[next]);
    const int note = played[rng() % played.size()];
    const auto hits = r.hits();
    r.block(64 + rng() % 449,
            rng() % 4 == 0
                ? std::vector<km::engine::MidiEvent>{}
                : std::vector<km::engine::MidiEvent>{noteAt(0, note)});
    REQUIRE(r.probe.cache().bytesUsed() <= r.probe.cache().capBytes());
    if (r.hits() != hits)
      REQUIRE(r.holds(heard(presets[next]), note));
    std::this_thread::sleep_for(std::chrono::milliseconds(rng() % 13));
  }
  const Heard last = heard(presets[loaded.back()]);
  const bool warm = blocksUntil(r, [&] {
    return r.find(last, 24) != nullptr && r.find(last, 25) != nullptr &&
           r.find(last, 26) != nullptr;
  });
  CHECK(warm);
  settle(r);
  CHECK(r.pool->stats().renders <= kLoads + 12u);
  CHECK(r.pool->stats().warmed > 0u);
  CHECK(r.probe.cache().bytesUsed() <= r.probe.cache().capBytes());
  // No entry is filed under the key of one state and made from another: every
  // one of them is found under a loaded state, with that state's samples.
  std::sort(loaded.begin(), loaded.end());
  loaded.erase(std::unique(loaded.begin(), loaded.end()), loaded.end());
  std::size_t found = 0;
  for (const std::size_t i : loaded) {
    const Heard h = heard(presets[i]);
    for (const int n : {24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 43}) {
      if (r.find(h, n) == nullptr)
        continue;
      ++found;
      INFO("preset " << i << ", note " << n);
      CHECK(r.holds(h, n));
    }
  }
  CHECK(found == r.size());
}

// ---- rows 22 and 23: half a load, two loads ----

TEST_CASE("a load that is half way starts no pre-warm",
          "[p4-cch-010][threads]") {
  const bool fresh =
      GENERATE(false, true); // fresh: before any block after prepare()
  CAPTURE(fresh);
  const Preset a = tone(0.3f), b = tone(0.25f, -18.0f);
  Renders renders;
  Rig r(makePool(&renders));
  if (!fresh) {
    r.load(a);
    REQUIRE(arriveAll(r, heard(a), kOctave));
    settle(r);
  }
  const auto warmups = r.warmups();
  const LoadPlan plan = Session::planOf(b);
  HalfLoad::begin(r.loader, plan.snapshot, r.host.values.data());
  for (int i = 0; i < 100; ++i) {
    r.block(480, i == 10 ? std::vector<km::engine::MidiEvent>{noteAt(0, 57)}
                         : std::vector<km::engine::MidiEvent>{});
    std::this_thread::sleep_for(1ms);
  }
  CHECK(r.warmups() == warmups);
  CHECK(r.pool->stats().warmed == (fresh ? 0u : 12u));
  REQUIRE(waitUntil([&] { return renders.running() == 0; }));
  renders.forget();
  HalfLoad::finish(r.loader, plan.snapshot);
  r.write(plan);
  r.block(64);
  CHECK(r.warmups() == warmups + 1);
  const Heard h = heard(b);
  const auto notes = wanted({57});
  REQUIRE(arriveAll(r, h, notes));
  run(r, 0.5);
  CHECK(r.warmups() == warmups + 1);
  for (const auto &made : renders.log())
    CHECK(made.tag == tagOf(h.values, made.note, 150.0, 48000.0));
  for (const int n : notes)
    CHECK(r.holds(h, n));
}

// The engine takes the restored state inside a block, at a note: that note is played after the restore.
TEST_CASE("a note that starts with a restored state half way is the one played last", "[p4-cch-010][threads]") {
  const Preset a = tone(0.3f), b = tone(0.25f, -18.0f);
  Renders renders;
  Rig r(makePool(&renders));
  r.load(a);
  r.block(64, {noteAt(0, 40)});
  REQUIRE(listed(r.loader.recentNotes()) == std::vector<int>{40});
  const LoadPlan plan = Session::planOf(b);
  const RecentNotes recent = notesOf({45, 31});
  HalfLoad::begin(r.loader, plan.snapshot, r.host.values.data(), &recent);
  CHECK(listed(r.loader.recentNotes()) == std::vector<int>{45, 31});
  r.host.engine->publish(plan.snapshot); // and no more: the load is not finished
  r.block(64, {noteAt(0, 57)});
  CHECK(listed(r.loader.recentNotes()) == std::vector<int>{57, 45, 31});
  HalfLoad::finish(r.loader, plan.snapshot);
  r.write(plan);
  r.block(64);
  CHECK(listed(r.loader.recentNotes()) == std::vector<int>{57, 45, 31});
  REQUIRE(arriveAll(r, heard(b), wanted({57, 45, 31})));
}

TEST_CASE("a restore followed by a preset load still empties the cache",
          "[p4-cch-010][threads]") {
  const int order = GENERATE(
      0, 1,
      2); // restore then load, load then restore, restore then half a load
  CAPTURE(order);
  const Preset a = tone(0.3f), b = tone(0.35f, -15.0f), c = tone(0.25f, -18.0f);
  Renders renders;
  Rig r(makePool(&renders));
  r.load(a);
  REQUIRE(arriveAll(r, heard(a), kOctave));
  settle(r);
  const auto warmups = r.warmups();
  const LoadPlan plan = Session::planOf(c);
  if (order == 0) {
    r.restore(b, notesOf({57}));
    r.load(c);
  } else if (order == 1) {
    r.load(b);
    r.restore(c, notesOf({57}));
  } else {
    r.restore(b, notesOf({57}));
    HalfLoad::begin(r.loader, plan.snapshot, r.host.values.data());
  }
  r.block(64);
  CHECK(r.size() == 0u);
  if (order == 2) {
    CHECK(r.warmups() == warmups);
    HalfLoad::finish(r.loader, plan.snapshot);
    r.write(plan);
    r.block(64);
  }
  const Heard h = heard(c);
  const auto notes = wanted({57});
  std::size_t most = 0;
  REQUIRE(fill(r, 12, &most));
  settle(r, &most);
  CHECK(most == 12u);
  CHECK(r.warmups() == warmups + 1);
  for (const int n : kOctave)
    CHECK(r.find(heard(a), n) == nullptr);
  for (const int n : notes)
    CHECK(r.holds(h, n));
}

// ---- row 24: offline ----

TEST_CASE("a restore in an offline block warms later",
          "[p4-cch-010][threads]") {
  const Preset a = tone(0.3f), b = tone(0.25f, -18.0f);
  Renders renders;
  Rig r(makePool(&renders));
  r.load(a);
  REQUIRE(arriveAll(r, heard(a), kOctave));
  settle(r);
  const auto warmups = r.warmups();
  const auto warmed = r.pool->stats().warmed;
  r.restore(b, notesOf({45}));
  r.offline(1024);
  CHECK(r.size() == 0u);
  for (int i = 0; i < 40; ++i) { // 850 ms, more than any rest
    r.offline(1024, i % 10 == 5
                        ? std::vector<km::engine::MidiEvent>{noteAt(7, 47)}
                        : std::vector<km::engine::MidiEvent>{});
    std::this_thread::sleep_for(1ms);
  }
  r.host.set("tail.level", -16.0f);
  for (int i = 0; i < 20; ++i)
    r.offline(1024);
  CHECK(r.warmups() == warmups);
  CHECK(r.pool->stats().warmed == warmed);
  r.block(64);
  CHECK(r.warmups() == warmups + 1);
  const Heard h = heard(tone(0.25f, -16.0f));
  REQUIRE(arriveAll(r, h, wanted({47, 45})));
  run(r, 0.5);
  CHECK(r.warmups() == warmups + 1);
  for (const int n : wanted({47, 45}))
    CHECK(r.holds(h, n));
}

// A kick of the state before still sounds, so not all of its renders have gone. Offline that is no reason to
// play a note live (P4-CCH-009).
TEST_CASE("a restore in an offline block leaves no note live", "[p4-cch-010][threads]") {
  const bool sameState = GENERATE(false, true);
  CAPTURE(sameState);
  const Preset a = tone(1.5f), b = sameState ? a : tone(0.25f, -18.0f);
  Renders renders;
  Rig r(makePool(&renders));
  r.load(a);
  REQUIRE(arriveAll(r, heard(a), kOctave));
  settle(r);
  auto &engine = *r.host.engine;
  const auto stored = engine.cacheHits();
  r.block(64, {noteAt(0, 29)});
  REQUIRE(engine.cacheHits() == stored + 1); // it is pinned for 1.5 s
  r.restore(b, notesOf({45}));
  for (const int note : {29, 45, 29, 60}) {
    const auto hits = engine.cacheHits();
    r.offline(256, {noteAt(3, note)});
    INFO("note " << note);
    CHECK(engine.cacheHits() > hits);
  }
  // Back in real time everything of before is dropped, and the notes are warmed again.
  r.block(64);
  REQUIRE(arriveAll(r, heard(b), wanted({60, 29, 45})));
  CHECK(r.size() <= RecentNotes::kMax);
}

// The second half of a load arrives after the block has begun and before its note starts.
TEST_CASE("a restore that lands inside an offline block leaves its note stored", "[p4-cch-010][threads]") {
  const bool restored = GENERATE(false, true); // false: a preset load, the control
  CAPTURE(restored);
  const Preset a = tone(0.3f);
  Preset b = tone(0.3f);
  Macro louder("Louder"); // a macro reaches the engine with the snapshot, not with the host values
  louder.addTarget({ParamRegistry::instance()[indexOf("tail.level")].id, -20.0f, -20.0f, 0.0f});
  b.macros.add(louder);
  Renders renders;
  Rig r(makePool(&renders));
  r.load(a);
  r.offline(256, {noteAt(0, 40)});
  auto &engine = *r.host.engine;
  const LoadPlan plan = Session::planOf(b);
  const RecentNotes recent = notesOf({45});
  HalfLoad::begin(r.loader, plan.snapshot, r.host.values.data(), restored ? &recent : nullptr);
  engine.publish(plan.snapshot);
  const auto hits = engine.cacheHits();
  r.offline(256, {noteAt(0, 57)});
  REQUIRE(engine.effectiveValues() == heard(b).values);
  CHECK(engine.cacheHits() == hits + 1);
  HalfLoad::finish(r.loader, plan.snapshot);
  r.write(plan);
}

/// Bytes the C heap has in use. Plain glibc builds only.
std::optional<double> heapInUse() {
#if defined(__GLIBC__)
#if __GLIBC_PREREQ(2, 33)
  if (plainBuild()) {
    const auto info = ::mallinfo2();
    return static_cast<double>(info.uordblks + info.hblkhd);
  }
#endif
#endif
  return std::nullopt;
}

// Without a worker nobody else frees what a restore dropped.
TEST_CASE("restores during an offline render without a worker keep no memory", "[p4-cch-010]") {
  if (!heapInUse())
    SKIP("needs mallinfo2 of the GNU C library, in a build without a sanitizer");
  EngineHost host(48000.0, 512);
  REQUIRE(host.prepared);
  PresetLoader loader(*host.engine);
  std::vector<float> out(64);
  double after3 = 0.0;
  for (int i = 0; i < 23; ++i) {
    const LoadPlan plan = Session::planOf(tone(1.0f, -12.0f - 0.1f * static_cast<float>(i)));
    REQUIRE(loader.restore(plan.snapshot, host.values.data(), {}));
    std::copy(plan.hostValues.begin(), plan.hostValues.end(), host.values.begin());
    loader.hostValuesWritten();
    host.engine->reset(); // nothing of before sounds
    loader.beginBlock();
    const auto note = noteAt(0, 40);
    loader.processBlockOffline(out.data(), out.size(), host.values.data(), 150.0, &note, 1);
    if (i == 2)
      after3 = *heapInUse();
  }
  const double kick = static_cast<double>(CachedRender::bytesFor(48000, 1));
  CHECK(*heapInUse() - after3 < 3.0 * kick); // twenty more were made
}

// ---- row 20: the saved state ----

TEST_CASE("recent notes survive a saved state", "[p4-cch-010]") {
  const bool moved = GENERATE(false, true);
  CAPTURE(moved);
  PluginState state{"some_preset", tone(0.3f)};
  if (moved) {
    state.loaded = state.preset.values;
    state.loaded->setAt(indexOf("tail.level"), -5.0f);
  }
  const std::string plain = km::engine::saveState(state);
  CHECK(km::engine::withRecentNotes(plain, {}) == plain);
  REQUIRE(plain.substr(plain.size() - 3) == "\n}\n");

  for (const RecentNotes &notes :
       {notesOf({29, 31}),
        notesOf({127, 0, 64, 1, 126, 2, 3, 4, 5, 6, 7, 8})}) {
    const std::string with = km::engine::withRecentNotes(plain, notes);
    // The same bytes, with one field more at the end.
    const std::string open = plain.substr(0, plain.size() - 3);
    REQUIRE(with.size() > plain.size());
    REQUIRE(with.substr(0, open.size()) == open);
    REQUIRE(with.substr(with.size() - 3) == "\n}\n");
    const std::string added =
        with.substr(open.size(), with.size() - 3 - open.size());
    REQUIRE(added.substr(0, 1) == ",");
    km::engine::json::Value field;
    REQUIRE(km::engine::json::parse("{" + added.substr(1) + "}", field).ok);
    REQUIRE(field.size() == 1u);
    CHECK(field.keyAt(0) == "recent_notes");

    PluginState back;
    const auto result = km::engine::loadState(with, back);
    REQUIRE(result.ok);
    CHECK(result.warnings.empty());
    CHECK(result.version == 2);
    CHECK(listed(back.recent) == listed(notes));
    CHECK(km::engine::saveState(back) ==
          plain); // saveState() leaves the notes out
  }
  CHECK(km::engine::withRecentNotes(plain, notesOf({29, 31}))
            .find("\"recent_notes\": [29, 31]") != std::string::npos);

  PluginState none;
  none.recent = notesOf({1});
  const auto result = km::engine::loadState(plain, none);
  REQUIRE(result.ok);
  CHECK(result.warnings.empty());
  CHECK(none.recent.count == 0u);
  // Why the version stays 2: a key the reader does not know changes nothing.
  PluginState unknown;
  const std::string later = plain.substr(0, plain.size() - 3) +
                            ",\n  \"a_later_field\": [29, {\"x\": 1}]\n}\n";
  const auto ignored = km::engine::loadState(later, unknown);
  CHECK(ignored.ok);
  CHECK(km::engine::saveState(unknown) == plain);
}

TEST_CASE("unusable recent notes are skipped with a warning, never a refusal",
          "[p4-cch-010]") {
  const std::string plain = km::engine::saveState({"some_preset", tone(0.3f)});
  REQUIRE(plain.substr(plain.size() - 3) == "\n}\n");
  const std::string open =
      plain.substr(0, plain.size() - 3) + ",\n  \"recent_notes\": ";
  const auto load = [&](const std::string &value, PluginState &out) {
    return km::engine::loadState(open + value + "\n}\n", out);
  };
  struct Bad {
    const char *value;
    std::vector<int> kept;
  };
  const std::vector<Bad> bad{{"[29, \"31\", 33]", {29, 33}},
                             {"[29.5, 31, 0.001]", {31}},
                             {"[-1, 31, -127]", {31}},
                             {"[128, 127, 1e300, 256, 4294967325]", {127}},
                             {"[[29], 31, {\"note\": 33}, null, true]", {31}},
                             {"3", {}},
                             {"\"29\"", {}},
                             {"{\"0\": 29}", {}},
                             {"null", {}},
                             {"true", {}}};
  for (const Bad &b : bad) {
    INFO(b.value);
    PluginState state;
    const auto result = load(b.value, state);
    REQUIRE(result.ok);
    CHECK_FALSE(result.warnings.empty());
    CHECK(listed(state.recent) == b.kept);
    CHECK(km::engine::saveState(state) == plain);
  }
  for (const int count : {13, 100000}) {
    INFO(count << " notes");
    std::string value = "[";
    for (int i = 0; i < count; ++i)
      value += std::to_string(i % 128) + (i + 1 < count ? "," : "]");
    PluginState state;
    const auto result = load(value, state);
    REQUIRE(result.ok);
    CHECK_FALSE(result.warnings.empty());
    // All of it ignored, or the first twelve kept.
    for (std::size_t i = 0; i < state.recent.count; ++i)
      CHECK(state.recent.notes[i] == i);
    CHECK((state.recent.count == 0u || state.recent.count == 12u));
  }
  PluginState twelve;
  const auto full = load("[0,1,2,3,4,5,6,7,8,9,10,11]", twelve);
  CHECK(full.warnings.empty());
  CHECK(twelve.recent.count == 12u);
  PluginState repeated;
  REQUIRE(load("[29, 29, 31, 29]", repeated).ok);
  CHECK(listed(repeated.recent) == std::vector<int>{29, 31});
  PluginState empty;
  const auto nothing = load("[]", empty);
  CHECK(nothing.warnings.empty());
  CHECK(empty.recent.count == 0u);
}

TEST_CASE(
    "a restored state warms its notes first, through the session controller",
    "[p4-cch-010][threads]") {
  const PresetCatalog catalogue(km::engine::bundledPresets());
  Renders renders;
  Rig r(makePool(&renders, 4));
  SessionController controller(
      r.loader, catalogue,
      {[&](float *v) {
         std::copy_n(r.host.values.begin(), km::engine::hostParams().size(), v);
       },
       [&](const float *v, SessionController::Write) {
         std::copy_n(v, km::engine::hostParams().size(), r.host.values.begin());
       }});
  REQUIRE(controller.loadPreset("raw_01"));
  PluginState raw;
  REQUIRE(km::engine::loadState(controller.save(), raw).ok);
  const Heard h = heard(raw.preset);
  const std::string plain = controller.save();
  const std::string saved =
      km::engine::withRecentNotes(plain, notesOf({62, 38}));
  REQUIRE(controller.loadPreset("zaag_01"));
  r.tap(55);
  settle(r);
  r.toIdle();

  REQUIRE(controller.restore(saved).ok);
  CHECK(controller.save() == plain); // its bytes do not hold the notes
  CHECK(listed(r.loader.recentNotes()) == std::vector<int>{62, 38});
  renders.forget();
  r.block(64);
  CHECK(r.size() == 0u);
  REQUIRE(arriveAll(r, h, wanted({62, 38})));
  settle(r);
  std::vector<int> order;
  for (const auto &made : renders.log())
    order.push_back(made.note);
  CHECK(order == wanted({62, 38}));
  CHECK(r.size() == 12u);
  CHECK(km::engine::withRecentNotes(controller.save(),
                                    r.loader.recentNotes()) == saved);

  // A state without notes: what was played before it is not its own.
  r.tap(57);
  REQUIRE(arrive(r, h, 57)); // no job is left over
  settle(r);
  r.toIdle();
  REQUIRE(controller.restore(plain).ok);
  CHECK(r.loader.recentNotes().count == 0u);
  renders.forget();
  r.block(64);
  REQUIRE(arriveAll(r, h, kOctave));
  settle(r);
  order.clear();
  for (const auto &made : renders.log())
    order.push_back(made.note);
  CHECK(order == kOctave);
}

TEST_CASE("the notes of a restore that no block has played are saved again",
          "[p4-cch-010][threads]") {
  const bool prepared = GENERATE(false, true);
  CAPTURE(prepared);
  Renders renders;
  const auto pool = makePool(&renders);
  PooledExecutor executor(pool);
  Probe probe(executor);
  EngineHost host(EngineHost::Unprepared{}, &probe);
  PresetLoader loader(*host.engine);
  if (prepared)
    REQUIRE(host.prepare(48000.0, 512));
  const auto block = [&](const std::vector<km::engine::MidiEvent> &events) {
    std::array<float, 64> out{};
    loader.beginBlock();
    loader.processBlock(out.data(), out.size(), host.values.data(), 150.0,
                        events.data(), events.size());
  };
  const LoadPlan plan = Session::planOf(tone(0.3f));
  const RecentNotes notes = notesOf({70, 20, 33});
  REQUIRE(loader.restore(plan.snapshot, host.values.data(), notes));
  CHECK(listed(loader.recentNotes()) == listed(notes));
  std::copy(plan.hostValues.begin(), plan.hostValues.end(),
            host.values.begin());
  loader.hostValuesWritten();
  CHECK(listed(loader.recentNotes()) == listed(notes));
  // A preset load does not take them away, before a block or after it.
  REQUIRE(loader.load(plan.snapshot, host.values.data()));
  loader.hostValuesWritten();
  CHECK(listed(loader.recentNotes()) == listed(notes));
  if (!prepared)
    REQUIRE(host.prepare(48000.0, 512));
  block({});
  CHECK(listed(host.engine->recentNotes()) == listed(notes));
  CHECK(listed(loader.recentNotes()) == listed(notes));
  block({noteAt(0, 20)});
  CHECK(listed(loader.recentNotes()) == std::vector<int>{20, 70, 33});
}

TEST_CASE("the engine lists the notes played last, newest first, while another "
          "thread reads",
          "[p4-cch-010][threads]") {
  Renders renders;
  Rig r(makePool(&renders));
  r.load(tone(0.25f));
  std::atomic<bool> done{false};
  std::atomic<int> wrong{0};
  std::thread reader([&] {
    while (!done.load()) {
      for (const RecentNotes &seen :
           {r.host.engine->recentNotes(), r.loader.recentNotes()}) {
        if (seen.count > RecentNotes::kMax)
          ++wrong;
        for (std::size_t i = 0; i < std::min(seen.count, RecentNotes::kMax);
             ++i) {
          if (seen.notes[i] < 30 || seen.notes[i] > 49)
            ++wrong;
          for (std::size_t j = 0; j < i; ++j)
            if (seen.notes[i] == seen.notes[j])
              ++wrong;
        }
      }
      std::this_thread::sleep_for(50us);
    }
  });
  for (int round = 0; round < 50; ++round)
    for (int n = 30; n < 50; ++n)
      r.block(64, {noteAt(0, n)});
  done = true;
  reader.join();
  CHECK(wrong.load() == 0);
  std::vector<int> want{49, 48, 47, 46, 45, 44, 43, 42, 41, 40, 39, 38};
  CHECK(listed(r.host.engine->recentNotes()) == want);
  r.block(64, {noteAt(0, 40)});
  r.block(64, {noteAt(0, 41), noteAt(3, 90)});
  want = {90, 41, 40, 49, 48, 47, 46, 45, 44, 43, 42, 39};
  CHECK(listed(r.host.engine->recentNotes()) == want);
  CHECK(listed(r.loader.recentNotes()) == want);
  r.offline(64, {noteAt(0, 39)}); // offline notes are played notes
  CHECK(r.host.engine->recentNotes().notes[0] == 39);
}

// ---- W1: velocity ----

TEST_CASE("a played note is warmed with the velocity it had",
          "[p4-cch-010][threads]") {
  Preset p = tone(0.3f);
  put(p, "vel.timbreDepth", 0.6f);
  Preset moved = p;
  put(moved, "tail.level", -20.0f);
  const Heard was = heard(p), now = heard(moved);
  REQUIRE_FALSE(keyOf(now, 57, 30) == keyOf(now, 57, 127));
  Renders renders;
  renders.real = true;
  Rig r(makePool(&renders));
  r.load(p);
  REQUIRE(arriveAll(r, was, kOctave));
  r.tap(57, 30);
  REQUIRE(arrive(r, was, 57, 30));
  r.tap(59, 80);
  REQUIRE(arrive(r, was, 59, 80));
  r.toIdle();
  r.host.set("tail.level", -20.0f);
  run(r, 0.5);
  REQUIRE(arrive(r, now, 57, 30));
  REQUIRE(arrive(r, now, 59, 80));
  settle(r);
  checkEntry(r, now, 57, 30);
  checkEntry(r, now, 59, 80);
  checkEntry(r, now, 24);
  const auto hits = r.hits(), jobs = r.jobs();
  r.tap(57, 30);
  r.tap(59, 80);
  CHECK(r.hits() == hits + 2);
  CHECK(r.jobs() == jobs);
}

// ---- W5: length and the cap ----

TEST_CASE("the length of a kick is known before a note starts", "[p4-cch-010]") {
  const auto &reg = ParamRegistry::instance();
  std::mt19937 rng(20261226);
  const auto unit = [&rng] { return static_cast<float>(rng() % 10001) / 10000.0f; };
  auto voice = std::make_unique<km::engine::KickVoice>();
  int extended = 0;
  for (const double rate : {44100.0, 48000.0, 192000.0}) {
    voice->prepare(rate, 512, km::dsp::RenderQuality::Live);
    const auto check = [&](const ParamValues &values, double bpm, const std::string &name) {
      INFO(name << " at " << bpm << " BPM and " << rate);
      voice->reset();
      voice->setParams(values);
      voice->setTempo(bpm);
      for (const int note : {24, 60}) {
        voice->noteOn(note, 100);
        CHECK(km::engine::kickLengthSamples(values.quantised(), bpm, rate) == voice->lengthSamples());
      }
      extended += static_cast<double>(voice->lengthSamples()) > 1.01 * rate * static_cast<double>(values.at(indexOf("voice.length")));
    };
    for (const auto &entry : km::test::corpus())
      for (const double bpm : {20.0, 133.3337, 200.0})
        check(entry.preset.values, bpm, entry.name);
    for (int i = 0; i < 300; ++i) { // every parameter anywhere in its range
      ParamValues values;
      for (std::size_t p = 0; p < reg.size(); ++p)
        values.setAt(p, reg[p].min + unit() * (reg[p].max - reg[p].min));
      check(values, 20.0 + 300.0 * static_cast<double>(unit()), "random " + std::to_string(i));
    }
  }
  CHECK(extended > 100); // beats and retriggers did count
}

TEST_CASE("a kick too long for an entry is not warmed",
          "[p4-cch-010][threads]") {
  constexpr double kRate = 192000.0;
  REQUIRE(CachedRender::bytesFor(static_cast<std::size_t>(3.0 * kRate), 1) >
          InstanceRenders::kMaxEntryBytes);
  Renders renders;
  Rig r(makePool(&renders), kRate);
  r.load(tone(1.0f)); // the control: this one fits
  REQUIRE(arriveAll(r, heard(tone(1.0f), 150.0, kRate), kOctave));
  settle(r);
  r.restore(tone(3.0f), notesOf({60}));
  const auto warmups = r.warmups();
  const auto begun = r.pool->stats().renders;
  r.block(64);
  CHECK(r.size() == 0u);
  run(r, 0.6);
  settle(r);
  CHECK(r.warmups() == warmups);
  CHECK(r.pool->stats().renders == begun);
  CHECK(r.size() == 0u);
  r.load(tone(1.0f, -20.0f)); // and a shorter kick is warmed again
  CHECK(arriveAll(r, heard(tone(1.0f, -20.0f), 150.0, kRate), wanted({60})));
}

TEST_CASE(
    "beat-held layers count: a kick they make too long is not even begun",
    "[p4-cch-010][threads]") {
  Preset p = tone(0.25f);
  put(p, "tail.lengthMode", 1.0f);
  put(p, "tail.ampHoldBeats", 1.0f);
  Rig r(makePool());
  r.host.bpm = 150.0;
  r.load(p);
  const Heard fits = heard(p, 150.0);
  const Product product = cached::product(fits.values, 24, 127, 48000.0, 150.0);
  REQUIRE(product.samples.size() > 12000u); // longer than voice.length
  REQUIRE(CachedRender::bytesFor(product.samples.size(), 1) <=
          InstanceRenders::kMaxEntryBytes);
  REQUIRE(arriveAll(r, fits, kOctave));
  for (const int n : {24, 35})
    checkEntry(r, fits, n);
  settle(r);

  put(p, "tail.ampHoldBeats",
      4.0f); // 12 s at 20 BPM, with voice.length at 0.25 s
  r.host.bpm = 20.0;
  const Product tooLong =
      cached::product(heard(p, 20.0).values, 24, 127, 48000.0, 20.0);
  REQUIRE(CachedRender::bytesFor(tooLong.samples.size(), 1) >
          InstanceRenders::kMaxEntryBytes);
  r.restore(p, {});
  const auto begun = r.pool->stats().renders;
  r.block(64);
  for (int i = 0; i < 3; ++i)
    settle(r);
  CHECK(r.pool->stats().renders == begun); // not even begun: 12 s take memory
  CHECK(r.size() == 0u);
  put(p, "tail.ampHoldBeats", 1.0f);
  r.host.bpm = 150.0;
  r.load(p);
  CHECK(arriveAll(r, fits, kOctave));
}

TEST_CASE(
    "one request ends before the kick that would take the cache over its cap",
    "[p4-cch-010][threads]") {
  constexpr double kRate = 192000.0;
  const std::size_t bytes = CachedRender::bytesFor(
      static_cast<std::size_t>(std::llround(2.2 * kRate)), 1);
  REQUIRE(bytes <= InstanceRenders::kMaxEntryBytes);
  const std::size_t fit = InstanceRenders::kCacheBytes / bytes;
  REQUIRE(fit == 11u);
  Renders renders;
  Rig r(makePool(&renders), kRate);
  r.restore(tone(2.2f), notesOf({61, 60}));
  std::size_t most = 0;
  CHECK(fill(r, fit, &most));
  for (int i = 0; i < 3; ++i)
    settle(r, &most);
  CHECK(most == fit);
  CHECK(r.size() == fit);
  CHECK(r.pool->stats().renders <= fit + 1);
  CHECK(r.probe.cache().bytesUsed() <= r.probe.cache().capBytes());
  const auto notes = wanted({61, 60});
  const Heard h = heard(tone(2.2f), 150.0, kRate);
  for (std::size_t i = 0; i < notes.size(); ++i) {
    INFO("note " << notes[i]);
    CHECK((r.find(h, notes[i]) != nullptr) == (i < fit));
  }
}

// ---- who asks, and what the audio thread does ----

TEST_CASE("an engine without a loader warms nothing", "[p4-cch-010][threads]") {
  Renders renders;
  const auto pool = makePool(&renders);
  PooledExecutor executor(pool);
  Probe probe(executor);
  EngineHost host(48000.0, 512, &probe);
  host.setInternal("voice.length", 0.25f);
  const auto blocks = [&](int count) {
    for (int i = 0; i < count; ++i) {
      host.block(480);
      std::this_thread::sleep_for(1ms);
    }
  };
  host.block(64, {noteAt(0, 29)});
  blocks(100);
  host.set("tail.level", -20.0f);
  blocks(100);
  REQUIRE(host.prepare(96000.0, 512));
  blocks(100);
  CHECK(host.engine->warmupsPosted() == 0u);
  CHECK(probe.warmTaken() == 0);
  CHECK(pool->stats().warmed == 0u);
  CHECK(pool->stats().renders == host.engine->jobsPosted());

  Rig r(makePool(&renders)); // the control: the same with a loader
  r.load(tone(0.25f));
  CHECK(fill(r, 12));
  CHECK(r.warmups() == 1u);
  CHECK(r.probe.warmTaken() == 12);
}

TEST_CASE("the audio thread allocates and frees nothing while kicks are warmed "
          "and dropped",
          "[p4-cch-010][threads]") {
  if (!plainBuild())
    SKIP("allocations are not counted in this build");
  const Preset a = tone(1.5f), b = tone(0.25f, -18.0f);
  Renders renders;
  Rig r(makePool(&renders));
  const long allocations = km::test::audioThreadAllocations();
  const long frees = km::test::audioThreadDeallocations();
  r.load(a);
  REQUIRE(arriveAll(r, heard(a), kOctave));
  r.tap(29);
  REQUIRE(r.hits() == 1u);
  r.restore(b, notesOf({57, 58})); // with a stored kick sounding
  REQUIRE(arriveAll(r, heard(b), wanted({57, 58})));
  r.host.set("tail.level", -25.0f);
  run(r, 0.5);
  REQUIRE(arriveAll(r, heard(tone(0.25f, -25.0f)), wanted({57, 58})));
  r.load(a);
  r.block(64, {noteAt(0, 57)});
  REQUIRE(arriveAll(r, heard(a), wanted({57, 58})));
  REQUIRE(r.prepare(48000.0));
  r.block(64);
  REQUIRE(arriveAll(r, heard(a), wanted({57, 58})));
  CHECK(r.warmups() >= 5u);
  CHECK(km::test::audioThreadAllocations() == allocations);
  CHECK(km::test::audioThreadDeallocations() == frees);
}
