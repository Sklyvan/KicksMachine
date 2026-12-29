// P4-CCH-008, Amendment 6, "an idle poll that visits nobody"
// (docs/contracts/P4-CCH-008.md, rules F1 to F4): T1, T2, T2b, T2c, T3 and T6
// of its table. T4 and T5 are in test_render_pool.cpp beside row 12.
//
// How "the next pass" is told, without time: RenderPool::Options::onPass counts
// the passes. A pass that begins after a store has an index of at most count +
// 1, with count read after the store.
//
// Stand-ins raise their flag as F2 says the audio side does: after the data,
// one store(true, release), when they post a job or take or hand back a render.
// Catch2 macros run on the main thread only.
//
// Not judged here, because x86 cannot show it: the memory order of the pool's
// own look at a flag and of its exchange.

#include "CacheHost.h"
#include "EngineHost.h"
#include "ThreadCpuTime.h"

#include "engine/RenderPool.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

using km::engine::CachedRender;
using km::engine::ParamRegistry;
using km::engine::PooledExecutor;
using km::engine::Preset;
using km::engine::RenderCache;
using km::engine::RenderClient;
using km::engine::RenderExecutor;
using km::engine::RenderHandoff;
using km::engine::RenderJob;
using km::engine::RenderKey;
using km::engine::RenderPool;
using km::engine::RenderReport;
using km::test::EngineHost;
using km::test::noteAt;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

/// No progress for this long is a failure.
constexpr auto kWait = 30s;
/// For what takes a few passes of 10 ms.
constexpr auto kSoon = 5s;

bool plainBuild() { return km::test::allocCounterActive(); }

template <class Predicate>
bool waitUntil(Predicate done, Clock::duration most = kWait) {
  const auto deadline = Clock::now() + most;
  while (!done()) {
    if (Clock::now() > deadline)
      return false;
    std::this_thread::sleep_for(100us);
  }
  return true;
}

// ---- the passes of the pool ----

/// Something done once, at a point of the pool's work that the test picks.
class Shot {
public:
  void arm(std::function<void()> what) {
    const std::lock_guard lock(mutex_);
    what_ = std::move(what);
  }
  void fire() {
    std::function<void()> now;
    {
      const std::lock_guard lock(mutex_);
      now.swap(what_);
    }
    if (now)
      now();
  }

private:
  std::mutex mutex_;
  std::function<void()> what_;
};

/// The hook of the pool's test options: counts the passes and can stop the
/// leader at the start of one.
class Passes {
public:
  Shot atPass; ///< on the pool thread, under the pool's mutex
  /// Also in every pass, under the pool's mutex. Set before the pool is made.
  std::function<void()> everyPass;

  std::function<void()> hook() {
    return [this] { begin(); };
  }
  [[nodiscard]] std::uint64_t count() const { return count_.load(); }
  [[nodiscard]] bool wait(std::uint64_t more,
                          Clock::duration most = kWait) const {
    const std::uint64_t target = count() + more;
    return waitUntil([&] { return count() >= target; }, most);
  }
  /// The next pass stops at its start until release(). The pool's mutex is held
  /// meanwhile: the test may not call the pool.
  [[nodiscard]] bool hold() {
    std::unique_lock lock(mutex_);
    armed_ = true;
    return changed_.wait_for(lock, kWait, [this] { return held_; });
  }
  void release() {
    const std::lock_guard lock(mutex_);
    armed_ = false;
    changed_.notify_all();
  }

private:
  void begin() {
    count_.fetch_add(1);
    if (everyPass)
      everyPass();
    atPass.fire();
    std::unique_lock lock(mutex_);
    if (!armed_)
      return;
    held_ = true;
    changed_.notify_all();
    changed_.wait_for(lock, 20s, [this] { return !armed_; });
    armed_ = held_ = false;
  }

  std::atomic<std::uint64_t> count_{0};
  std::mutex mutex_;
  std::condition_variable changed_;
  bool armed_ = false, held_ = false;
};

/// Declared after the executors: releases the leader before anything goes.
struct Released {
  Passes &passes;
  ~Released() { passes.release(); }
};

// ---- every call the pool makes ----

enum class Call { Handoff, TakeJob, TakeWarm, Done, Cache, Flag, RenderNext };
struct Record {
  Call call;
  std::uint64_t pass; ///< the pass that was the newest when it was made
  bool got;           ///< a job was handed out; for Done: made
};

class Log {
public:
  explicit Log(const Passes &passes) : passes_(passes) {
    records_.reserve(1u << 14);
  }
  std::atomic<bool> recording{true};

  void add(Call call, bool got = false) {
    if (!recording.load())
      return;
    const std::lock_guard lock(mutex_);
    records_.push_back({call, passes_.count(), got});
  }
  [[nodiscard]] std::size_t size() const {
    const std::lock_guard lock(mutex_);
    return records_.size();
  }
  [[nodiscard]] std::vector<Record> from(std::size_t first) const {
    const std::lock_guard lock(mutex_);
    return {records_.begin() +
                static_cast<std::ptrdiff_t>(std::min(first, records_.size())),
            records_.end()};
  }

private:
  const Passes &passes_;
  mutable std::mutex mutex_;
  std::vector<Record> records_;
};

std::vector<Record> only(const std::vector<Record> &records, Call call,
                         std::optional<bool> got = std::nullopt) {
  std::vector<Record> out;
  for (const Record &r : records)
    if (r.call == call && (!got || r.got == *got))
      out.push_back(r);
  return out;
}

/// The first call of this kind from record `first` on. mustGet: one that handed
/// out a job.
std::optional<Record> nextCall(const Log &log, std::size_t first, Call call,
                               bool mustGet, Clock::duration most = kSoon) {
  std::optional<Record> found;
  (void)waitUntil(
      [&] {
        const auto calls =
            only(log.from(first), call,
                 mustGet ? std::optional<bool>(true) : std::nullopt);
        if (!calls.empty())
          found = calls.front();
        return found.has_value();
      },
      most);
  return found;
}

/// No call of any kind reaches the client for `span` passes: it is not due.
bool quiet(const Log &log, const Passes &passes, std::uint64_t span = 8) {
  const auto deadline = Clock::now() + kSoon;
  while (Clock::now() < deadline) {
    const std::size_t before = log.size();
    if (!passes.wait(span, kSoon))
      return false;
    if (log.size() == before)
      return true;
  }
  return false;
}

// ---- jobs and the pool's render, replaced ----

constexpr int kEndlessNote = 1; ///< renders of this note fail at once
constexpr std::size_t kFrames = 64;

std::uint64_t mix(std::uint64_t x) noexcept {
  x += 0x9E3779B97F4A7C15ull;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
  return x ^ (x >> 31);
}

RenderJob fakeJob(std::uint64_t id, int note = 29) {
  RenderJob job;
  job.number = id;
  job.key.words = static_cast<std::uint32_t>(RenderKey::kHeaderWords);
  job.key.data[1] = static_cast<std::int64_t>(id);
  job.key.data[3] = 48'000'000; // sample rate word, mHz
  job.key.hash = mix(id);
  job.request.note = note;
  job.request.sampleRate = 48000.0;
  return job;
}

class Fake {
public:
  /// On the pool thread, after the hold. Set before the job is asked for.
  std::function<void(const RenderJob &)> inRender;
  std::atomic<bool> failing{false};

  void hold() {
    const std::lock_guard lock(mutex_);
    holding_ = true;
  }
  void release() {
    const std::lock_guard lock(mutex_);
    holding_ = false;
    released_.notify_all();
  }
  [[nodiscard]] int starts() const {
    const std::lock_guard lock(mutex_);
    return static_cast<int>(order_.size());
  }
  [[nodiscard]] int countOf(const RenderKey &key) const {
    const std::lock_guard lock(mutex_);
    return static_cast<int>(std::count(order_.begin(), order_.end(), key.hash));
  }
  std::function<bool(const RenderJob &, std::vector<float> &, RenderReport &)>
  function() {
    return [this](const RenderJob &job, std::vector<float> &out,
                  RenderReport &report) { return render(job, out, report); };
  }

private:
  bool render(const RenderJob &job, std::vector<float> &out,
              RenderReport &report) {
    if (job.request.note == kEndlessNote) {
      // Not a sleep: Windows ends one at a tick of its clock, up to 15.6 ms
      // later, and the passes would be no longer back to back.
      const auto end = Clock::now() + 20us;
      while (Clock::now() < end)
        std::this_thread::yield();
      return false;
    }
    {
      std::unique_lock lock(mutex_);
      order_.push_back(job.key.hash);
      released_.wait_for(lock, 20s, [this] { return !holding_; });
    }
    if (inRender)
      inRender(job);
    out.assign(kFrames, 0.25f);
    report.lengthSamples = report.soundingSamples =
        static_cast<std::int64_t>(kFrames);
    return !failing.load();
  }

  mutable std::mutex mutex_;
  std::condition_variable released_;
  std::vector<std::uint64_t> order_;
  bool holding_ = false;
};

struct Opener {
  Fake &fake;
  ~Opener() { fake.release(); }
};

std::shared_ptr<RenderPool> makePool(Passes &passes, Fake &fake,
                                     unsigned cores) {
  RenderPool::Options options;
  options.cores = cores;
  options.render = fake.function();
  options.onPass = passes.hook();
  return std::make_shared<RenderPool>(std::move(options));
}

// ---- an instance without an engine ----

/// An instance as the pool sees it, with a work flag (F2, F4). post() is its
/// audio side.
class StandIn final : public RenderClient {
public:
  explicit StandIn(const Passes &passes, std::size_t finishedCapacity = 64)
      : log(passes), passes_(passes), handoff_(finishedCapacity) {}

  // The audio side.
  /// The data alone, without the flag.
  void leave(const RenderJob &job, bool warm = false) {
    const std::lock_guard lock(mutex_);
    (warm ? warm_ : played_).push_back(job);
  }
  void post(const RenderJob &job, bool warm = false) {
    leave(job, warm);
    raise(); // after the data
  }
  /// The flag alone, with no job behind it (T3b).
  void raise() noexcept {
    if (auto *const flag = flag_.load())
      flag->store(true, std::memory_order_release);
  }
  /// Raises the flag when it took a render or handed one back.
  std::size_t drain() {
    const bool handsBack = handoff_.retiredWaiting() > 0;
    const std::size_t took = drainUnsaid();
    if (took > 0 || handsBack)
      raise();
    return took;
  }
  /// Takes without saying so. Only for the case that judges the pool's own
  /// "holds a render" (F3): it may not wait to be told that there is room.
  std::size_t drainUnsaid() { return handoff_.drain(cache_); }
  bool has(const RenderKey &key) {
    drain();
    return cache_.find(key) != nullptr;
  }
  [[nodiscard]] std::size_t entries() const { return cache_.size(); }
  /// Only when no pool serves it.
  void forget() {
    const std::lock_guard lock(mutex_);
    played_.clear();
    warm_.clear();
  }

  // The pool's side.
  CachedRender *renderNext() noexcept override {
    log.add(Call::RenderNext);
    return nullptr;
  }
  bool takeJob(RenderJob &job) noexcept override {
    return take(played_, job, Call::TakeJob, taken, takenPass, afterNoPlayed);
  }
  bool takeWarmJob(RenderJob &job) noexcept override {
    return take(warm_, job, Call::TakeWarm, warmTaken, warmPass, afterNoWarm);
  }
  void jobDone(bool madeIt) noexcept override {
    log.add(Call::Done, madeIt);
    ++(madeIt ? made : failed);
    onDone.fire();
  }
  void useWorkFlag(std::atomic<bool> *flag) noexcept override {
    log.add(Call::Flag, flag != nullptr);
    if (flag != nullptr && flag->load())
      ++handedUp;
    flag_.store(flag);
  }
  RenderHandoff &handoff() noexcept override {
    log.add(Call::Handoff);
    onHandoff.fire();
    return handoff_;
  }
  RenderCache &cache() noexcept override {
    log.add(Call::Cache);
    return cache_;
  }

  [[nodiscard]] std::atomic<bool> *flag() const { return flag_.load(); }
  [[nodiscard]] std::uint64_t done() const {
    return made.load() + failed.load();
  }

  Log log;
  Shot onHandoff, afterNoPlayed, afterNoWarm, onDone;
  std::atomic<std::uint64_t> taken{0}, warmTaken{0}, made{0}, failed{0};
  std::atomic<std::uint64_t> takenPass{0}, warmPass{0}, handedUp{0};
  std::atomic<std::uint64_t> asked{0}, askedWarm{0}; ///< with or without a job

private:
  bool take(std::vector<RenderJob> &from, RenderJob &job, Call call,
            std::atomic<std::uint64_t> &counter,
            std::atomic<std::uint64_t> &pass, Shot &whenNone) noexcept {
    bool got = false;
    {
      const std::lock_guard lock(mutex_);
      if (!from.empty()) {
        job = from.front();
        from.erase(from.begin());
        got = true;
      }
    }
    log.add(call, got);
    ++(call == Call::TakeJob ? asked : askedWarm);
    if (got) {
      pass.store(passes_.count());
      ++counter;
    } else {
      whenNone.fire();
    }
    return got;
  }

  const Passes &passes_;
  std::mutex mutex_;
  std::vector<RenderJob> played_, warm_;
  std::atomic<std::atomic<bool> *> flag_{nullptr};
  RenderHandoff handoff_;
  RenderCache cache_;
};

/// A stand-in with an executor of its own; the executor goes first.
struct Member {
  Member(const Passes &passes, const std::shared_ptr<RenderPool> &pool,
         std::size_t finishedCapacity = 64)
      : client(passes, finishedCapacity), executor(pool) {}
  StandIn client;
  PooledExecutor executor;
  bool start() { return executor.start(client); }
  void stop() { executor.stop(client); }
};

// ---- engines on the pool ----

/// Passes every call on and records it.
class Recorder final : public RenderExecutor {
public:
  Recorder(const Passes &passes, RenderExecutor &inner)
      : forward_(passes, *this), inner_(inner) {}
  bool start(RenderClient &client) noexcept override {
    forward_.real = &client;
    return inner_.start(forward_);
  }
  void stop(RenderClient &client) noexcept override {
    if (forward_.real == &client)
      inner_.stop(forward_);
  }
  [[nodiscard]] Log &log() { return forward_.log; }
  [[nodiscard]] bool flagged() const { return forward_.flagged.load(); }
  [[nodiscard]] RenderCache &cache() { return forward_.real->cache(); }
  /// Run on the pool thread after a pre-warm job was handed out, and at the
  /// next call after that. Set while nothing is asked of the client.
  std::function<void()> afterWarm, atNextCall;

private:
  struct Forward final : RenderClient {
    Forward(const Passes &passes, Recorder &recorder)
        : owner(recorder), log(passes) {}
    CachedRender *renderNext() noexcept override {
      log.add(Call::RenderNext);
      return real->renderNext();
    }
    bool takeJob(RenderJob &job) noexcept override {
      next();
      const bool got = real->takeJob(job);
      log.add(Call::TakeJob, got);
      return got;
    }
    bool takeWarmJob(RenderJob &job) noexcept override {
      next();
      const bool got = real->takeWarmJob(job);
      log.add(Call::TakeWarm, got);
      if (got && owner.afterWarm)
        owner.afterWarm();
      return got;
    }
    void jobDone(bool made) noexcept override {
      log.add(Call::Done, made);
      real->jobDone(made);
    }
    void useWorkFlag(std::atomic<bool> *flag) noexcept override {
      log.add(Call::Flag, flag != nullptr);
      if (flag != nullptr)
        flagged.store(true);
      real->useWorkFlag(flag);
    }
    RenderHandoff &handoff() noexcept override {
      log.add(Call::Handoff);
      next();
      return real->handoff();
    }
    RenderCache &cache() noexcept override {
      log.add(Call::Cache);
      return real->cache();
    }
    void next() noexcept {
      if (owner.atNextCall)
        owner.atNextCall();
    }
    Recorder &owner;
    RenderClient *real = nullptr;
    Log log;
    std::atomic<bool> flagged{false};
  };
  Forward forward_;
  RenderExecutor &inner_;
};

/// One engine on the pool.
struct Instance {
  Instance(const Passes &passes, const std::shared_ptr<RenderPool> &pool,
           double sampleRate = 48000.0)
      : pooled(pool), probe(passes, pooled), host(sampleRate, 512, &probe) {}
  PooledExecutor pooled;
  Recorder probe;
  EngineHost host;
};

void shortKick(EngineHost &h) { h.setInternal("voice.length", 0.25f); }

/// Prepared, flagged, and not due: from here on only its flag brings the pool.
void requireNotDue(Instance &i, const Passes &passes) {
  INFO("the pool gave the engine's client no work flag, or asks it although "
       "it has raised none");
  REQUIRE(i.probe.flagged());
  i.host.block(64);
  REQUIRE(quiet(i.probe.log(), passes));
}

/// `act` is one section of the audio side that leaves something for the worker:
/// the first call of this kind after it is made by the next pass.
template <class Act>
void askedInTheNextPass(Instance &i, const Passes &passes, Call call,
                        bool mustGet, Act act) {
  const std::size_t from = i.probe.log().size();
  const long allocations = km::test::audioThreadAllocations();
  const long frees = km::test::audioThreadDeallocations();
  act();
  const std::uint64_t stored = passes.count();
  CHECK(km::test::audioThreadAllocations() == allocations);
  CHECK(km::test::audioThreadDeallocations() == frees);
  const auto asked = nextCall(i.probe.log(), from, call, mustGet);
  REQUIRE(asked.has_value());
  CHECK(asked->pass <= stored + 1);
}

/// Blocks until the cache holds `entries`.
bool blocksUntilStored(Instance &i, std::size_t entries) {
  return waitUntil(
      [&] {
        i.host.block(64);
        return i.probe.cache().size() >= entries;
      },
      kSoon * 4);
}

bool toIdle(EngineHost &h, std::size_t block = 512) {
  for (int n = 0; n < 4000 && !h.engine->isIdle(); ++n)
    h.block(block);
  return h.engine->isIdle();
}

void put(Preset &p, const std::string &key, float value) {
  p.values.setAt(*ParamRegistry::instance().indexOf(key), value);
}

/// A kick held in beats: about 20 s at 20 BPM.
Preset longKick() {
  Preset p;
  put(p, "voice.length", 8.0f);
  for (const std::string layer : {"tail", "punch"}) {
    put(p, layer + ".lengthMode", 1.0f);
    put(p, layer + ".ampHoldBeats", 4.0f);
    put(p, layer + ".ampDecay", 8000.0f);
  }
  return p;
}

/// Two long kicks made offline and playing: the first is stored, the cache has
/// no room for the second beside it (P4-CCH-009). Real time from here on.
void playOversized(Instance &i) {
  EngineHost &h = i.host;
  h.load(longKick());
  h.bpm = 20.0;
  h.block(64);
  h.engine->setOffline(true);
  for (const int note : {29, 30}) {
    h.block(0, {noteAt(0, note)});
    REQUIRE(h.engine->renderMissed());
    h.block(0, {noteAt(0, note)});
    h.block(4096);
  }
  h.engine->setOffline(false);
  REQUIRE(h.engine->cacheHits() == 2u);
  REQUIRE(h.engine->jobsPosted() == 0u);
  REQUIRE(i.probe.cache().size() == 1u); // the second one lies beside it
}

// ---- an executor that is the test ----

/// Hands its own flag to the client, as the pool would.
class FlagExecutor final : public RenderExecutor {
public:
  bool start(RenderClient &c) noexcept override {
    if (refuse)
      return false;
    client = &c;
    c.useWorkFlag(&flag);
    return true;
  }
  void stop(RenderClient &c) noexcept override {
    if (client != &c)
      return;
    c.useWorkFlag(nullptr);
    c.handoff().releaseAll(c.cache());
    client = nullptr;
  }
  /// The flag was up; it is down now.
  bool raised() { return flag.exchange(false, std::memory_order_acquire); }
  /// The render of this job, as a pool delivers it.
  bool deliver(const RenderJob &job) {
    CachedRender *const entry = CachedRender::create(job.key, kFrames, 1);
    if (entry == nullptr)
      return false;
    client->jobDone(true);
    if (client->handoff().tryDeliver(entry))
      return true;
    CachedRender::destroy(entry);
    return false;
  }

  std::atomic<bool> flag{false};
  RenderClient *client = nullptr;
  bool refuse = false;
};

} // namespace

// =============================================================================
// T1: each reason and each section of F2 on its own, after an idle stretch
// =============================================================================

TEST_CASE("idle poll T1: a posted job is asked for in the next pass",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 8);
  Instance i(passes, pool);
  shortKick(i.host);
  requireNotDue(i, passes);
  askedInTheNextPass(i, passes, Call::TakeJob, true,
                     [&] { i.host.block(64, {noteAt(0, 29)}); });
  CHECK(i.host.engine->jobsPosted() == 1u);
  CHECK(blocksUntilStored(i, 1));
}

TEST_CASE("idle poll T1: a render taken by a block brings the pool back",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 8);
  Instance i(passes, pool);
  shortKick(i.host);
  requireNotDue(i, passes);
  i.host.block(64, {noteAt(0, 29)});
  REQUIRE(nextCall(i.probe.log(), 0, Call::Done, true));
  REQUIRE(quiet(i.probe.log(), passes));
  REQUIRE(i.probe.cache().size() == 0u); // no block since: not taken yet
  askedInTheNextPass(i, passes, Call::TakeJob, false,
                     [&] { i.host.block(64); });
  CHECK(i.probe.cache().size() == 1u);
}

TEST_CASE("idle poll T1: a job posted during a render is taken with the block "
          "that takes the render",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 8);
  Instance i(passes, pool);
  const Opener opener{fake};
  REQUIRE(pool->threads() == 2);
  shortKick(i.host);
  requireNotDue(i, passes);
  fake.hold();
  i.host.block(64, {noteAt(0, 29)});
  REQUIRE(nextCall(i.probe.log(), 0, Call::TakeJob, true));
  i.host.block(64, {noteAt(0, 31)}); // a second job, during the render
  REQUIRE(i.host.engine->jobsPosted() == 2u);
  REQUIRE(passes.wait(4));
  fake.release();
  REQUIRE(nextCall(i.probe.log(), 0, Call::Done, true));
  // No callbacks: the pool looks, finds the render not taken, and lets go.
  REQUIRE(quiet(i.probe.log(), passes));
  REQUIRE(only(i.probe.log().from(0), Call::TakeJob, true).size() == 1u);
  askedInTheNextPass(i, passes, Call::TakeJob, true, [&] { i.host.block(64); });
  CHECK(blocksUntilStored(i, 2));
  CHECK(fake.starts() == 2);
}

TEST_CASE("idle poll T1: what a restore retired is handed back by a block "
          "without an arrival",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 8);
  Instance i(passes, pool);
  shortKick(i.host);
  requireNotDue(i, passes);
  i.host.block(64, {noteAt(0, 29)});
  REQUIRE(blocksUntilStored(i, 1));
  REQUIRE(toIdle(i.host));
  REQUIRE(quiet(i.probe.log(), passes));
  {
    const km::test::AudioThreadScope audio;
    (void)i.host.engine->forgetRenders({});
  }
  REQUIRE(quiet(i.probe.log(), passes));
  REQUIRE(i.probe.cache().size() == 0u);
  REQUIRE(pool->stats().blocks == 1u); // retired, not yet handed back
  askedInTheNextPass(i, passes, Call::Handoff, false,
                     [&] { i.host.block(64); });
  CHECK(waitUntil([&] { return pool->stats().blocks == 0u; }, kSoon));
}

TEST_CASE(
    "idle poll T1: a stored kick that sounded through a restore is handed "
    "back",
    "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 8);
  Instance i(passes, pool);
  shortKick(i.host);
  requireNotDue(i, passes);
  i.host.block(64, {noteAt(0, 29)});
  REQUIRE(blocksUntilStored(i, 1));
  REQUIRE(toIdle(i.host));
  i.host.block(64, {noteAt(0, 29)});
  REQUIRE(i.host.engine->cacheHits() == 1u);
  {
    const km::test::AudioThreadScope audio;
    (void)i.host.engine->forgetRenders({});
  }
  REQUIRE(i.probe.cache().size() == 1u); // it plays on
  REQUIRE(toIdle(i.host, 64));
  i.host.block(64); // retires it
  REQUIRE(quiet(i.probe.log(), passes));
  REQUIRE(pool->stats().blocks == 1u);
  askedInTheNextPass(i, passes, Call::Handoff, false,
                     [&] { i.host.block(64); });
  CHECK(waitUntil([&] { return pool->stats().blocks == 0u; }, kSoon));
}

TEST_CASE("idle poll T1: an oversized render that has played is handed back by "
          "a block",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 8);
  Instance i(passes, pool, 192000.0);
  REQUIRE(i.probe.flagged());
  playOversized(i);
  REQUIRE(quiet(i.probe.log(), passes));
  askedInTheNextPass(i, passes, Call::TakeJob, false,
                     [&] { REQUIRE(toIdle(i.host, 4096)); });
}

TEST_CASE("idle poll T1: an oversized render that reset() ends is handed back",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 8);
  Instance i(passes, pool, 192000.0);
  REQUIRE(i.probe.flagged());
  playOversized(i);
  REQUIRE(quiet(i.probe.log(), passes));
  askedInTheNextPass(i, passes, Call::TakeJob, false, [&] {
    const km::test::AudioThreadScope audio;
    i.host.engine->reset();
  });
}

TEST_CASE("idle poll T1: a pre-warm request is asked for in the next pass",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 8);
  Instance i(passes, pool);
  shortKick(i.host);
  requireNotDue(i, passes);
  bool ran = false;
  askedInTheNextPass(i, passes, Call::TakeWarm, true, [&] {
    const km::test::AudioThreadScope audio;
    ran = i.host.engine->prewarm(true);
  });
  CHECK(ran);
  CHECK(i.host.engine->warmupsPosted() == 1u);
}

TEST_CASE("idle poll T1: forgetRenders() alone brings the pool back",
          "[p4-cch-008][threads]") {
  const bool stored = GENERATE(false, true);
  CAPTURE(stored);
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 8);
  Instance i(passes, pool);
  shortKick(i.host);
  requireNotDue(i, passes);
  if (stored) {
    i.host.block(64, {noteAt(0, 29)});
    REQUIRE(blocksUntilStored(i, 1));
    REQUIRE(toIdle(i.host));
    REQUIRE(quiet(i.probe.log(), passes));
  }
  bool ran = false;
  askedInTheNextPass(i, passes, Call::TakeJob, false, [&] {
    const km::test::AudioThreadScope audio;
    ran = i.host.engine->forgetRenders({});
  });
  CHECK(ran);
}

// =============================================================================
// T2: no wake is lost
// =============================================================================

TEST_CASE("idle poll T2: work left at any point of a pass is taken by the next",
          "[p4-cch-008][threads]") {
  enum class Point {
    PassStart, // as the pass begins
    Handoff,   // at the first call of the visit, before the jobs are asked for
    NoPlayed,  // after takeJob found nothing
    NoWarm, // after takeWarmJob found nothing: the last look before letting go
    OtherVisit, // while another client is visited
    Render,     // while its own render runs
    Done        // in finish()
  };
  const Point point =
      GENERATE(Point::PassStart, Point::Handoff, Point::NoPlayed, Point::NoWarm,
               Point::OtherVisit, Point::Render, Point::Done);
  const bool warm = GENERATE(false, true);
  CAPTURE(static_cast<int>(point), warm);
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 4);
  Member a(passes, pool), b(passes, pool);
  const Opener opener{fake};
  REQUIRE(pool->threads() == 1);
  REQUIRE(a.start());
  REQUIRE(b.start());
  REQUIRE(a.client.flag() != nullptr);
  REQUIRE(quiet(a.client.log, passes));
  REQUIRE(quiet(b.client.log, passes));

  const RenderJob first = fakeJob(101), late = fakeJob(102);
  std::atomic<std::uint64_t> stored{0};
  std::atomic<bool> posted{false};
  const auto post = [&] {
    a.client.post(late, warm);
    stored = passes.count();
    posted = true;
  };
  // Without a job of its own before it.
  const bool alone = point == Point::PassStart || point == Point::OtherVisit;
  switch (point) {
  case Point::PassStart:
    passes.atPass.arm(post);
    break;
  case Point::Handoff:
    a.client.onHandoff.arm(post);
    break;
  case Point::NoPlayed:
    a.client.afterNoPlayed.arm(post);
    break;
  case Point::NoWarm:
    a.client.afterNoWarm.arm(post);
    break;
  case Point::OtherVisit:
    b.client.onHandoff.arm(post);
    break;
  case Point::Render:
    fake.inRender = [&](const RenderJob &job) {
      if (job.key == first.key)
        post();
    };
    break;
  case Point::Done:
    a.client.onDone.arm(post);
    break;
  }
  if (point == Point::OtherVisit)
    b.client.post(first);
  else if (!alone)
    a.client.post(first);

  REQUIRE(waitUntil([&] { return posted.load(); }, kSoon));
  auto &count = warm ? a.client.warmTaken : a.client.taken;
  const std::uint64_t want = !warm && !alone ? 2u : 1u;
  REQUIRE(waitUntil([&] { return count.load() == want; }, kSoon));
  // The pool does not ask a client that waits for a render, so "next" counts
  // from the end of its own render where it has one.
  std::uint64_t from = stored.load();
  if (!alone) {
    const auto done = only(a.client.log.from(0), Call::Done);
    REQUIRE_FALSE(done.empty());
    from = std::max(from, done.front().pass);
  }
  CHECK((warm ? a.client.warmPass : a.client.takenPass).load() <= from + 1);
  CHECK(waitUntil([&] { return a.client.has(late.key); }, kSoon));
}

// F3: a job answered from the table ends the visit without a render, so the
// pass goes on to its second round. It found a job, so the client stays due.
TEST_CASE("idle poll T2: two jobs behind one flag, the first of them answered "
          "without a render",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 4);
  Member a(passes, pool), b(passes, pool);
  const Opener opener{fake};
  const Released released{passes};
  REQUIRE(a.start());
  REQUIRE(b.start());
  const RenderJob shared = fakeJob(111), own = fakeJob(112);
  b.client.post(shared);
  REQUIRE(waitUntil([&] { return b.client.has(shared.key); }, kSoon));
  REQUIRE(quiet(a.client.log, passes));

  REQUIRE(passes.hold());
  a.client.leave(shared);
  a.client.leave(own);
  a.client.raise(); // once, and drain() must not raise it again before the end
  passes.release();
  CHECK(waitUntil([&] { return a.client.taken.load() == 2u; }, kSoon));
  CHECK(fake.countOf(shared.key) == 1);
  CHECK(waitUntil([&] { return a.client.has(own.key); }, kSoon));
  CHECK(a.client.has(shared.key));
}

TEST_CASE("idle poll T2: a client that leaves with its flag up costs the next "
          "one nothing but its first visit",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 4);
  Member a(passes, pool), b(passes, pool);
  REQUIRE(a.start());
  REQUIRE(a.client.flag() != nullptr);
  // Post and leave between two passes.
  bool between = false;
  for (int attempt = 0; attempt < 100 && !between; ++attempt) {
    if (attempt > 0)
      REQUIRE(a.start());
    REQUIRE(quiet(a.client.log, passes));
    const std::uint64_t taken = a.client.taken.load();
    const std::uint64_t before = passes.count();
    a.client.post(fakeJob(201 + static_cast<std::uint64_t>(attempt) * 1000));
    a.stop();
    between = passes.count() == before && a.client.taken.load() == taken;
    a.client.forget();
  }
  REQUIRE(between);
  CHECK(a.client.flag() == nullptr); // taken back
  const std::size_t calls = a.client.log.size();
  const int renders = fake.starts();

  REQUIRE(b.start());
  CHECK(b.client.handedUp.load() == 0u);
  REQUIRE(nextCall(b.client.log, 0, Call::TakeJob, false));
  REQUIRE(quiet(b.client.log, passes));
  // One visit: it starts due, and the leftover costs no more than that.
  CHECK(only(b.client.log.from(0), Call::TakeJob).size() == 1u);
  CHECK(fake.starts() == renders);
  b.client.post(fakeJob(202));
  const std::uint64_t stored = passes.count();
  REQUIRE(waitUntil([&] { return b.client.taken.load() == 1u; }, kSoon));
  CHECK(b.client.takenPass.load() <= stored + 1);
  CHECK(a.client.log.size() == calls);
}

TEST_CASE("idle poll T2: a client that is added is visited once without a flag "
          "up",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 4);
  Member other(passes, pool), a(passes, pool);
  REQUIRE(other.start());
  REQUIRE(quiet(other.client.log, passes));
  a.client.leave(fakeJob(211)); // no flag yet, and none is raised
  const std::uint64_t added = passes.count();
  REQUIRE(a.start());
  REQUIRE(a.client.flag() != nullptr);
  REQUIRE(waitUntil([&] { return a.client.taken.load() == 1u; }, kSoon));
  CHECK(a.client.takenPass.load() <= passes.count());
  CHECK(a.client.takenPass.load() >= added);
  CHECK(waitUntil([&] { return a.client.has(fakeJob(211).key); }, kSoon));
  CHECK(quiet(a.client.log, passes));
}

TEST_CASE("idle poll T2: the flags stay where they are and lie close",
          "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 4);
  std::vector<std::unique_ptr<Member>> members;
  for (int i = 0; i < 220; ++i) {
    members.push_back(std::make_unique<Member>(passes, pool));
    REQUIRE(members.back()->start());
    REQUIRE(members.back()->client.flag() != nullptr);
  }
  std::set<std::uintptr_t> lines, addresses;
  for (std::size_t i = 0; i < members.size(); ++i) {
    CAPTURE(i);
    const auto at = reinterpret_cast<std::uintptr_t>(members[i]->client.flag());
    addresses.insert(at);
    if (i < 20)
      lines.insert(at / 64);
    CHECK(members[i]->client.handedUp.load() == 0u);
  }
  CHECK(addresses.size() == members.size()); // one each
  CHECK(lines.size() <= 2u);                 // F1: the first twenty
  // The first one's flag still reaches the pool after 219 more came.
  for (const std::size_t i :
       {std::size_t{0}, std::size_t{63}, std::size_t{64}, std::size_t{219}}) {
    CAPTURE(i);
    StandIn &client = members[i]->client;
    REQUIRE(quiet(client.log, passes));
    client.post(fakeJob(1000 + i));
    const std::uint64_t stored = passes.count();
    REQUIRE(waitUntil([&] { return client.taken.load() == 1u; }, kSoon));
    CHECK(client.takenPass.load() <= stored + 1);
  }
}

TEST_CASE("idle poll T2: the pool never writes a flag up",
          "[p4-cch-008][threads]") {
  const bool fails = GENERATE(false, true);
  CAPTURE(fails);
  Passes passes;
  Fake fake;
  // Neither client raises a flag at any time, so a flag that is up at the start
  // of a pass was written by the pool.
  std::atomic<std::atomic<bool> *> flagA{nullptr}, flagB{nullptr};
  std::atomic<int> up{0};
  passes.everyPass = [&] {
    for (const auto *flag : {&flagA, &flagB})
      if (auto *const f = flag->load(); f != nullptr && f->load())
        ++up;
  };
  fake.failing = fails;
  auto pool = makePool(passes, fake, 8);
  Member a(passes, pool), b(passes, pool);
  const Opener opener{fake};
  REQUIRE(pool->threads() == 2);
  const RenderJob job = fakeJob(221);
  fake.hold();
  a.client.leave(job);
  REQUIRE(a.start()); // found by the visit that add() brings
  flagA = a.client.flag();
  REQUIRE(flagA.load() != nullptr);
  REQUIRE(waitUntil([&] { return fake.countOf(job.key) == 1; }, kSoon));
  b.client.leave(job);
  REQUIRE(b.start());
  flagB = b.client.flag();
  REQUIRE(flagB.load() != nullptr);
  REQUIRE(waitUntil([&] { return b.client.taken.load() == 1u; }, kSoon));
  REQUIRE(passes.wait(4));
  const std::size_t askedA = only(a.client.log.from(0), Call::TakeJob).size();
  const std::size_t askedB = only(b.client.log.from(0), Call::TakeJob).size();
  fake.release();
  REQUIRE(waitUntil(
      [&] { return a.client.done() == 1u && b.client.done() == 1u; }, kSoon));
  REQUIRE(quiet(a.client.log, passes));
  REQUIRE(quiet(b.client.log, passes));
  CHECK(up.load() == 0);
  // Both are asked again after finish(), made or not, by the pool's own mark.
  CHECK(only(a.client.log.from(0), Call::TakeJob).size() == askedA + 1);
  CHECK(only(b.client.log.from(0), Call::TakeJob).size() == askedB + 1);
  CHECK(fake.countOf(job.key) == 1);
}

TEST_CASE(
    "idle poll T2: a client stays due while its finished render waits for "
    "room",
    "[p4-cch-008][threads]") {
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 4);
  Member a(passes, pool, 1); // room for one finished render
  REQUIRE(a.start());
  REQUIRE(a.client.flag() != nullptr);
  REQUIRE(quiet(a.client.log, passes));
  a.client.post(fakeJob(231));
  REQUIRE(waitUntil([&] { return a.client.done() == 1u; }, kSoon));
  a.client.post(fakeJob(232));
  REQUIRE(waitUntil([&] { return a.client.done() == 2u; }, kSoon));
  const std::size_t held = a.client.log.size();
  REQUIRE(passes.wait(6));
  CHECK(a.client.log.size() > held); // it is visited while its render waits
  a.client.drainUnsaid();            // and no flag says that there is room
  CHECK(waitUntil([&] { return a.client.has(fakeJob(232).key); }, kSoon));
  CHECK(a.client.entries() == 2u);
  CHECK(quiet(a.client.log, passes));
}

namespace {

/// Never without a job, so the pool goes from pass to pass and finish() runs
/// all the time. Its renders fail at once. It takes no flag. It alternates
/// between a played job and a warm one, so both rounds of a pass are reached.
class Endless final : public RenderClient {
public:
  CachedRender *renderNext() noexcept override { return nullptr; }
  bool takeJob(RenderJob &job) noexcept override { return next(job, false); }
  bool takeWarmJob(RenderJob &job) noexcept override { return next(job, true); }
  void jobDone(bool) noexcept override { ++done; }
  /// Never raised: it always has a job in one of the two rounds, so it stays
  /// due.
  void useWorkFlag(std::atomic<bool> *) noexcept override {}
  RenderHandoff &handoff() noexcept override { return handoff_; }
  RenderCache &cache() noexcept override { return cache_; }
  std::atomic<std::uint64_t> done{0};

private:
  bool next(RenderJob &job, bool warm) noexcept {
    if (warm != warm_)
      return false;
    warm_ = !warm_;
    job = fakeJob(++id_ + (std::uint64_t{1} << 48), kEndlessNote);
    return true;
  }
  bool warm_ = false;
  std::uint64_t id_ = 0;
  RenderHandoff handoff_;
  RenderCache cache_;
};

} // namespace

TEST_CASE("idle poll T2: no wake is lost in 100,000 rounds",
          "[p4-cch-008][threads]") {
  const int clients = GENERATE(1, 8);
  const bool leaving = GENERATE(false, true);
  constexpr int kRounds = 100'000; // of all clients together
  constexpr unsigned kSeed = 60'008u;
  const int each = (leaving ? kRounds / 10 : kRounds) / clients;
  // A pass ends at the first job that needs a render, so another client's
  // render or the endless one's may come first, a few times at the most.
  const std::uint64_t late = 8u + 4u * static_cast<std::uint64_t>(clients);
  CAPTURE(clients, leaving, each, kSeed);
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 8);
  Member holder(passes, pool);
  Endless endless;
  PooledExecutor endlessExecutor(pool);
  std::vector<std::unique_ptr<Member>> members;
  for (int c = 0; c < clients; ++c)
    members.push_back(std::make_unique<Member>(passes, pool));
  REQUIRE(holder.start());
  REQUIRE(holder.client.flag() != nullptr);
  const RenderJob shared = fakeJob(301); // most jobs: answered from the table
  holder.client.post(shared);
  REQUIRE(waitUntil([&] { return holder.client.has(shared.key); }, kSoon));
  for (auto &m : members) {
    m->client.log.recording = false;
    REQUIRE(m->start());
    REQUIRE(m->client.flag() != nullptr);
  }
  REQUIRE(endlessExecutor.start(endless));
  // It keeps the passes back to back. Without that each round costs a wait of
  // 10 ms, and 100,000 of them outlast any time limit.
  REQUIRE(waitUntil([&] { return endless.done.load() >= 16u; }, kSoon));
  const auto begun = Clock::now();
  const auto giveUp = begun + 300s; // whatever else makes a round slow
  const std::uint64_t passesBefore = passes.count();
  std::atomic<bool> tooSlow{false};

  std::atomic<int> lost{0}, tardy{0}, lostRound{-1}, lostClient{-1}, up{0};
  std::atomic<std::uint64_t> churned{0}, rounds{0};
  std::vector<std::thread> threads;
  for (int c = 0; c < clients; ++c) {
    threads.emplace_back([&, c] {
      Member &m = *members[static_cast<std::size_t>(c)];
      std::mt19937 rng(kSeed + static_cast<unsigned>(c));
      std::uint64_t id = static_cast<std::uint64_t>(c + 1) << 32;
      const auto never = [&](int round) {
        ++lost;
        lostRound = round;
        lostClient = c;
      };
      for (int round = 0; round < each && lost.load() == 0; ++round) {
        if (Clock::now() > giveUp) {
          tooSlow = true;
          return;
        }
        const bool warm = rng() % 4 == 0;
        const RenderJob job = rng() % 16 == 0 ? fakeJob(++id) : shared;
        auto &taken = warm ? m.client.warmTaken : m.client.taken;
        const std::uint64_t before = taken.load();
        const std::uint64_t done = m.client.done();
        for (auto spin = rng() % 64; spin > 0; --spin)
          std::this_thread::yield();
        m.client.post(job, warm);
        const std::uint64_t stored = passes.count();
        if (leaving && rng() % 4 == 0) { // leaves with its flag up, or later
          if (rng() % 2 == 0)
            (void)waitUntil([&] { return taken.load() > before; }, kSoon);
          m.stop();
          m.client.forget();
          if (!m.start())
            return never(round);
          up += static_cast<int>(m.client.handedUp.exchange(0));
          ++churned;
          continue;
        }
        const auto deadline = Clock::now() + 20s;
        while (taken.load() == before || m.client.done() == done) {
          if (Clock::now() > deadline)
            return never(round);
          std::this_thread::yield();
        }
        if ((warm ? m.client.warmPass : m.client.takenPass).load() >
            stored + late)
          ++tardy;
        m.client.drain();
        ++rounds;
      }
    });
  }
  for (auto &t : threads)
    t.join();
  const double seconds =
      std::chrono::duration<double>(Clock::now() - begun).count();
  const auto played = static_cast<double>(rounds.load() + churned.load());
  // How far it came and how fast, also when it gives up.
  std::cout << "KM_READING pool_idle_rounds_" << clients
            << (leaving ? "_leaving" : "") << " " << played << " rounds max "
            << each * clients << "\nKM_READING pool_idle_round_us_" << clients
            << (leaving ? "_leaving" : "") << " "
            << seconds * 1e6 / std::max(played, 1.0)
            << " us none\nKM_READING pool_idle_round_passes_" << clients
            << (leaving ? "_leaving" : "") << " "
            << static_cast<double>(passes.count() - passesBefore) / seconds
            << " per s none" << std::endl;
  CAPTURE(lostRound.load(), lostClient.load(), churned.load());
  REQUIRE_FALSE(tooSlow.load());
  CHECK(lost.load() == 0);
  CHECK(tardy.load() == 0);
  CHECK(up.load() == 0);
  CHECK(endless.done.load() > 0u); // finish() ran beside them
  if (!leaving)
    CHECK(rounds.load() == static_cast<std::uint64_t>(each) *
                               static_cast<std::uint64_t>(clients));
  else
    CHECK(churned.load() > 0u);
}

namespace {

/// A thread that does the worker's visit the moment the flag rises, beside the
/// audio thread: once per rise, so what was stored before its data is not
/// found.
class Visitor {
public:
  explicit Visitor(FlagExecutor &exec) : exec_(exec) {
    thread_ = std::thread([this] { run(); });
  }
  ~Visitor() {
    stop_ = true;
    thread_.join();
  }
  Visitor(const Visitor &) = delete;
  Visitor &operator=(const Visitor &) = delete;
  /// No rise is waiting and no visit is under way.
  void settle() {
    while (exec_.flag.load() || busy_.load())
      std::this_thread::yield();
  }
  std::atomic<bool> mayTake{true}; ///< no render of a job is outstanding
  RenderJob job, warm;             ///< read after settle()
  std::atomic<int> jobs{0}, warms{0};
  std::atomic<std::size_t> freed{0};

private:
  void run() {
    while (!stop_.load()) {
      if (!exec_.flag.load(std::memory_order_relaxed)) {
        std::this_thread::yield();
        continue;
      }
      busy_ = true; // before the flag goes down
      if (exec_.raised()) {
        RenderClient &client = *exec_.client;
        freed += client.handoff().freeRetired();
        if (mayTake.load()) {
          if (client.takeJob(job)) {
            ++jobs;
            mayTake = false;
          } else if (client.takeWarmJob(warm)) {
            ++warms;
            mayTake = false;
          }
        }
      }
      busy_ = false;
    }
  }

  FlagExecutor &exec_;
  std::atomic<bool> busy_{false}, stop_{false};
  std::thread thread_;
};

} // namespace

TEST_CASE("idle poll T2: the flag rises after what it stands for",
          "[p4-cch-008][threads]") {
  const int cycles = plainBuild() ? 20'000 : 2'000; // five rises each
  FlagExecutor exec;
  EngineHost h(48000.0, 512, &exec);
  REQUIRE(exec.client != nullptr);
  shortKick(h);
  h.block(64);
  REQUIRE_FALSE(exec.raised());
  Visitor visitor(exec);
  const auto block = [&](const std::vector<km::engine::MidiEvent> &events) {
    h.block(64, events);
    visitor.settle();
  };
  int cycle = 0, failedAt = -1;
  const char *what = "";
  const auto fail = [&](const char *why) {
    what = why;
    failedAt = cycle;
  };
  for (; cycle < cycles && failedAt < 0; ++cycle) {
    const float level = -30.0f + 0.01f * static_cast<float>(cycle % 997);
    // A job.
    h.set("tail.level", level);
    int jobs = visitor.jobs.load();
    block({noteAt(0, 29)});
    if (visitor.jobs.load() != jobs + 1 || visitor.job.request.note != 29) {
      fail("a posted job");
      break;
    }
    const RenderJob first = visitor.job;
    // A second one behind it, and the block that takes the first.
    h.set("tail.level", level + 0.01f);
    block({noteAt(0, 31)});
    if (!exec.deliver(first)) {
      fail("delivery");
      break;
    }
    jobs = visitor.jobs.load();
    visitor.mayTake = true;
    block({});
    if (visitor.jobs.load() != jobs + 1 || visitor.job.request.note != 31) {
      fail("the job behind a render");
      break;
    }
    if (!exec.deliver(visitor.job)) {
      fail("delivery");
      break;
    }
    visitor.mayTake = true;
    block({});
    // A pre-warm request, told from older ones by its tempo.
    h.bpm = 100.0 + static_cast<double>(cycle % 500);
    block({});
    const int warms = visitor.warms.load();
    {
      const km::test::AudioThreadScope audio;
      (void)h.engine->prewarm(true);
    }
    visitor.settle();
    if (visitor.warms.load() != warms + 1 ||
        visitor.warm.request.bpm != h.bpm) {
      fail("a pre-warm request");
      break;
    }
    exec.client->jobDone(false);
    visitor.mayTake = true;
    // What a restore retired.
    const std::size_t freed = visitor.freed.load();
    {
      const km::test::AudioThreadScope audio;
      (void)h.engine->forgetRenders({});
    }
    visitor.settle();
    block({});
    if (visitor.freed.load() != freed + 2)
      fail("retired renders");
  }
  CAPTURE(failedAt, what);
  CHECK(failedAt < 0);
  CHECK(cycle == cycles);
}

// =============================================================================
// T2b: a pass that ends early
// =============================================================================

TEST_CASE("idle poll T2b: a pre-warm and a played note before the same pass",
          "[p4-cch-008][threads]") {
  constexpr unsigned kSeed = 61'008u;
  constexpr int kRounds = 1000;
  CAPTURE(kSeed);
  std::mt19937 rng(kSeed);
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 4);
  std::array<std::unique_ptr<Member>, 5> members;
  for (auto &m : members)
    m = std::make_unique<Member>(passes, pool);
  const Released released{passes};
  std::array<std::size_t, 5> order{0, 1, 2, 3, 4};
  std::shuffle(order.begin(), order.end(), rng);
  for (const std::size_t i : order) {
    REQUIRE(members[i]->start());
    REQUIRE(members[i]->client.flag() != nullptr);
  }
  REQUIRE(pool->threads() == 1);
  StandIn &a = members[0]->client, &b = members[1]->client;
  std::uint64_t id = 5000;
  for (int round = 0; round < kRounds; ++round) {
    CAPTURE(round);
    // Turns: a bystander's job of either kind moves them.
    if (rng() % 2 == 0) {
      StandIn &c = members[2 + rng() % 3]->client;
      const std::uint64_t done = c.done();
      c.post(fakeJob(++id), rng() % 2 == 0);
      REQUIRE(waitUntil([&] { return c.done() == done + 1; }, kSoon));
    }
    const RenderJob warm = fakeJob(++id), played = fakeJob(++id);
    const std::uint64_t warmDone = a.done(), playedDone = b.done();
    const std::uint64_t warmTaken = a.warmTaken.load();
    const std::size_t others = rng() % 3; // bystanders with a played note
    std::array<std::uint64_t, 2> before{};
    REQUIRE(passes.hold());
    if (rng() % 2 == 0) {
      a.post(warm, true);
      b.post(played);
    } else {
      b.post(played);
      a.post(warm, true);
    }
    for (std::size_t c = 0; c < others; ++c) {
      before[c] = members[2 + c]->client.done();
      members[2 + c]->client.post(fakeJob(++id));
    }
    passes.release();
    REQUIRE(waitUntil([&] { return a.warmTaken.load() == warmTaken + 1; },
                      kSoon)); // never lost
    REQUIRE(waitUntil(
        [&] { return a.done() == warmDone + 1 && b.done() == playedDone + 1; },
        kSoon));
    std::uint64_t lastPlayed = b.takenPass.load();
    for (std::size_t c = 0; c < others; ++c) {
      REQUIRE(waitUntil(
          [&] { return members[2 + c]->client.done() == before[c] + 1; },
          kSoon));
      lastPlayed =
          std::max(lastPlayed, members[2 + c]->client.takenPass.load());
    }
    CHECK(a.warmPass.load() <= lastPlayed + 1);
    CHECK(fake.countOf(warm.key) == 1);
    CHECK(fake.countOf(played.key) == 1);
    for (auto &m : members)
      m->client.drain();
    if (round % 40 == 39) // start afresh before the caches fill
      for (auto &m : members) {
        m->stop();
        REQUIRE(m->start());
      }
  }
}

// =============================================================================
// T2c: a pre-warm of several notes, all of them already in the table
// =============================================================================

TEST_CASE(
    "idle poll T2c: every note of a pre-warm is answered, or may be asked "
    "for again",
    "[p4-cch-008][threads]") {
  // Entries that cannot be made: none, the third one, all.
  const int failing = GENERATE(0, 1, 12);
  CAPTURE(failing);
  if (failing > 0 && !plainBuild())
    SKIP("allocation failures cannot be injected under the sanitizers");
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 4);
  Instance holder(passes, pool), a(passes, pool);
  const auto warm = [](Instance &i) {
    shortKick(i.host);
    i.host.block(64);
    const km::test::AudioThreadScope audio;
    return i.host.engine->prewarm(true);
  };
  REQUIRE(warm(holder));
  REQUIRE(blocksUntilStored(holder, 12));
  REQUIRE(fake.starts() == 12);
  REQUIRE(a.probe.flagged());
  shortKick(a.host);
  a.host.block(64);
  REQUIRE(quiet(a.probe.log(), passes));

  std::atomic<int> answered{0};
  a.probe.afterWarm = [&] { // the pool thread: the entry of this note fails
    const int n = answered++;
    if (failing == 12 || (failing == 1 && n == 2))
      km::test::failAllocation(sizeof(CachedRender));
  };
  a.probe.atNextCall = [] { km::test::failAllocation(0); };
  const std::size_t from = a.probe.log().size();
  {
    const km::test::AudioThreadScope audio;
    REQUIRE(a.host.engine->prewarm(true));
  }
  // Silent blocks only: nothing asks a second time.
  const bool all = waitUntil(
      [&] {
        a.host.block(64);
        return only(a.probe.log().from(from), Call::TakeWarm, true).size() ==
               12u;
      },
      kSoon * 2);
  CHECK(all);
  for (int k = 0; k < 8; ++k) {
    REQUIRE(passes.wait(1));
    a.host.block(64);
  }
  CHECK(only(a.probe.log().from(from), Call::Done, false).size() ==
        static_cast<std::size_t>(failing));
  CHECK(a.probe.cache().size() == static_cast<std::size_t>(12 - failing));
  CHECK(fake.starts() == 12); // all of them were in the table
  REQUIRE(quiet(a.probe.log(), passes));
  a.probe.afterWarm = nullptr;

  // What failed may be asked for again, by playing it.
  std::size_t stored = a.probe.cache().size();
  for (int note = 24; note <= 35 && stored < 12; ++note) {
    a.host.engine->reset();
    const std::uint64_t jobs = a.host.engine->jobsPosted();
    a.host.block(64, {noteAt(0, note)});
    if (a.host.engine->jobsPosted() == jobs)
      continue; // stored already
    REQUIRE(blocksUntilStored(a, ++stored));
  }
  CHECK(stored == 12u);
}

// =============================================================================
// T3: idle clients are not touched
// =============================================================================

TEST_CASE("idle poll T3: clients with nothing to do get no call of any kind",
          "[p4-cch-008][threads]") {
  constexpr unsigned kSeed = 62'008u;
  constexpr std::size_t kClients = 20;
  CAPTURE(kSeed);
  std::mt19937 rng(kSeed);
  Passes passes;
  Fake fake;
  auto pool = makePool(passes, fake, 16);
  std::array<std::unique_ptr<Member>, kClients> members;
  for (auto &m : members)
    m = std::make_unique<Member>(passes, pool);
  const Opener opener{fake};
  for (auto &m : members) {
    REQUIRE(m->start());
    REQUIRE(m->client.flag() != nullptr);
  }
  REQUIRE(pool->threads() == 4);
  // Past the visit that add() brings, by count: a pool that visits everybody
  // goes on to the counts below and fails there.
  REQUIRE(passes.wait(16, kSoon));
  std::array<std::size_t, kClients> calls{};
  for (std::size_t i = 0; i < kClients; ++i)
    calls[i] = members[i]->client.log.size();

  const std::uint64_t idleFrom = passes.count();
  std::this_thread::sleep_for(2000ms);
  REQUIRE(passes.count() - idleFrom >= 40u);
  for (std::size_t i = 0; i < kClients; ++i) {
    CAPTURE(i);
    CHECK(members[i]->client.log.size() == calls[i]);
  }

  std::uint64_t id = 7000;
  for (int event = 0; event < 10; ++event) {
    const bool warm = event % 2 == 1;
    const bool held = event % 4 >= 2; // the render runs over several passes
    const std::size_t who = rng() % kClients;
    CAPTURE(event, warm, held, who);
    std::this_thread::sleep_for(std::chrono::milliseconds(rng() % 60));
    StandIn &client = members[who]->client;
    const std::size_t from = client.log.size();
    CHECK(from == calls[who]);
    const std::uint64_t done = client.done();
    if (held)
      fake.hold();
    const std::uint64_t before = passes.count();
    client.post(fakeJob(++id), warm);
    const std::uint64_t after = passes.count();
    if (held) {
      REQUIRE(nextCall(client.log, from, warm ? Call::TakeWarm : Call::TakeJob,
                       true));
      REQUIRE(passes.wait(4, kSoon));
      fake.release();
    }
    REQUIRE(waitUntil([&] { return client.done() == done + 1; }, kSoon));
    REQUIRE(quiet(client.log, passes));
    const auto records = client.log.from(from);
    const auto played = only(records, Call::TakeJob);
    const auto warmed = only(records, Call::TakeWarm);
    // The pass that finds the job, and one more after the render. A pass that
    // ends at a played job does not come to the pre-warm round.
    REQUIRE(played.size() == 2u);
    REQUIRE(warmed.size() == (warm ? 2u : 1u));
    const auto &found = warm ? warmed : played;
    CHECK(found.front().got);
    CHECK_FALSE(found.back().got);
    CHECK(only(records, Call::TakeJob, true).size() == (warm ? 0u : 1u));
    CHECK(only(records, Call::TakeWarm, true).size() == (warm ? 1u : 0u));
    CHECK(found.front().pass >= before);
    CHECK(found.front().pass <= after + 1);
    const std::uint64_t last = played.back().pass;
    for (const Record &r : records) {
      CAPTURE(static_cast<int>(r.call), r.pass, last);
      CHECK(r.pass <= last); // from the end of that pass on, nothing
    }
    calls[who] = client.log.size();
    for (std::size_t i = 0; i < kClients; ++i) {
      CAPTURE(i);
      CHECK(members[i]->client.log.size() == calls[i]);
    }
    // The block that takes the render raises the flag: one visit, then nothing.
    const std::size_t atRest = client.log.size();
    client.drain();
    REQUIRE(quiet(client.log, passes));
    const auto again = client.log.from(atRest);
    CHECK(only(again, Call::TakeJob).size() == 1u);
    CHECK(only(again, Call::TakeWarm).size() == 1u);
    CHECK(only(again, Call::TakeJob, true).empty());
    CHECK(only(again, Call::TakeWarm, true).empty());
    calls[who] = client.log.size();
  }
}

// =============================================================================
// T3b: a pass that visits everybody
// =============================================================================

TEST_CASE("idle poll T3b: twenty flags before one pass: each client is asked "
          "once, and not in the next",
          "[p4-cch-008][threads]") {
  constexpr std::size_t kClients = 20;
  constexpr int kRounds = 50;
  (void)km::bench::threadCpuMs(); // calibrates once (Windows) on this thread
  Passes passes;
  Fake fake;
  // For the reading at the end: every flag raised in every pass, by the hook.
  std::array<StandIn *, kClients> all{};
  std::atomic<bool> raising{false};
  std::mutex mutex;
  std::uint64_t samples = 0;
  double firstCpu = 0.0, lastCpu = 0.0;
  Clock::time_point firstWall{}, lastWall{};
  passes.everyPass = [&] {
    if (!raising.load(std::memory_order_acquire))
      return;
    for (StandIn *client : all)
      client->raise();
    const std::lock_guard lock(mutex);
    lastCpu = km::bench::threadCpuMs();
    lastWall = Clock::now();
    if (samples++ == 0) {
      firstCpu = lastCpu;
      firstWall = lastWall;
    }
  };
  auto pool = makePool(passes, fake, 16);
  std::array<std::unique_ptr<Member>, kClients> members;
  for (auto &m : members)
    m = std::make_unique<Member>(passes, pool);
  const Released released{passes};
  for (std::size_t i = 0; i < kClients; ++i) {
    REQUIRE(members[i]->start());
    all[i] = &members[i]->client;
    REQUIRE(all[i]->flag() != nullptr);
  }
  REQUIRE(pool->threads() == 4);
  REQUIRE(passes.wait(16, kSoon)); // past the visit that add() brings

  for (int round = 0; round < kRounds; ++round) {
    CAPTURE(round);
    std::array<std::size_t, kClients> first{};
    REQUIRE(passes.hold());
    const std::uint64_t held = passes.count();
    for (std::size_t i = 0; i < kClients; ++i)
      first[i] = all[i]->log.size();
    for (StandIn *client : all)
      client->raise();
    passes.release();
    REQUIRE(passes.wait(3, kSoon)); // the visiting pass and the next are over
    std::uint64_t visited = 0;
    for (std::size_t i = 0; i < kClients; ++i) {
      CAPTURE(i);
      const auto records = all[i]->log.from(first[i]);
      const auto played = only(records, Call::TakeJob);
      REQUIRE(played.size() == 1u);
      REQUIRE(only(records, Call::TakeWarm).size() == 1u);
      if (i == 0)
        visited = played.front().pass;
      for (const Record &r : records) // all in one pass, none in the next
        CHECK(r.pass == visited);
    }
    CHECK(visited >= held);
    CHECK(visited <= held + 1);
  }

  // The only figure left for a pass that visits everybody. Printed, not judged.
  std::array<std::uint64_t, kClients> before{};
  for (std::size_t i = 0; i < kClients; ++i) {
    all[i]->log.recording = false;
    before[i] = all[i]->asked.load();
  }
  raising.store(true, std::memory_order_release);
  std::this_thread::sleep_for(2000ms);
  raising.store(false, std::memory_order_release);
  REQUIRE(passes.wait(2, kSoon));
  {
    const std::lock_guard lock(mutex);
    const double wall =
        std::chrono::duration<double, std::milli>(lastWall - firstWall).count();
    std::cout << "KM_READING pool_idle_all_due_wake "
              << (samples > 1 ? (lastCpu - firstCpu) * 1000.0 /
                                    static_cast<double>(samples - 1)
                              : 0.0)
              << " us none" << "\nKM_READING pool_idle_all_due "
              << (wall > 0.0 ? (lastCpu - firstCpu) / wall * 100.0 : 0.0)
              << " percent none" << std::endl;
  }
  for (std::size_t i = 0; i < kClients; ++i) {
    CAPTURE(i);
    CHECK(all[i]->asked.load() - before[i] >= 40u);
  }
}

// =============================================================================
// T6: the audio thread stores nothing without a reason
// =============================================================================

TEST_CASE("idle poll T6: a section of the audio side raises the flag only for "
          "what it leaves to the worker",
          "[p4-cch-008]") {
  FlagExecutor exec;
  EngineHost h(48000.0, 512, &exec);
  REQUIRE(exec.client != nullptr);
  shortKick(h);
  const long allocations = km::test::audioThreadAllocations();
  const long frees = km::test::audioThreadDeallocations();
  const auto block =
      [&](std::size_t n = 64,
          const std::vector<km::engine::MidiEvent> &events = {}) {
        h.block(n, events);
        return exec.raised();
      };
  const auto warm = [&] {
    const km::test::AudioThreadScope audio;
    (void)h.engine->prewarm(false);
    return exec.raised();
  };
  const auto reset = [&] {
    const km::test::AudioThreadScope audio;
    h.engine->reset();
    return exec.raised();
  };
  const auto forget = [&] {
    const km::test::AudioThreadScope audio;
    (void)h.engine->forgetRenders({});
    return exec.raised();
  };

  // Silent blocks.
  for (int k = 0; k < 3; ++k)
    CHECK_FALSE(block());
  // A miss that posts.
  CHECK(block(64, {noteAt(0, 29)}));
  REQUIRE(h.engine->jobsPosted() == 1u);
  CHECK_FALSE(block());
  // The same note again while its job is not settled: nothing posted.
  CHECK_FALSE(block(64, {noteAt(0, 29)}));
  REQUIRE(h.engine->jobsPosted() == 1u);
  RenderJob job;
  REQUIRE(exec.client->takeJob(job));
  CHECK_FALSE(exec.raised()); // the worker's side raises nothing
  CHECK_FALSE(block());
  REQUIRE(exec.deliver(job));
  CHECK_FALSE(exec.raised());
  // The block that takes the render, and none after it.
  CHECK(block());
  for (int k = 0; k < 3; ++k)
    CHECK_FALSE(block());
  // A hit, played to its end.
  CHECK_FALSE(reset());
  CHECK_FALSE(block(64, {noteAt(0, 29)}));
  REQUIRE(h.engine->cacheHits() == 1u);
  for (int k = 0; k < 4000 && !h.engine->isIdle(); ++k)
    CHECK_FALSE(block(512));
  REQUIRE(h.engine->isIdle());

  // Pre-warm: a request is a reason, giving one up is not.
  CHECK(warm()); // the first after prepare()
  REQUIRE(h.engine->warmupsPosted() == 1u);
  CHECK_FALSE(warm());
  REQUIRE(exec.client->takeWarmJob(job));
  exec.client->jobDone(false);
  CHECK_FALSE(exec.raised());
  for (int k = 0; k < 30; ++k) { // a knob that moves all the time
    h.set("tail.level", -20.0f + 0.1f * static_cast<float>(k));
    CHECK_FALSE(block());
    CHECK_FALSE(warm());
  }
  REQUIRE(h.engine->warmupsPosted() == 1u);
  int rises = 0;
  for (int k = 0; k < 40; ++k) { // 0.4 s: the values rest
    CHECK_FALSE(block(480));
    rises += warm() ? 1 : 0;
  }
  CHECK(rises == 1);
  CHECK(h.engine->warmupsPosted() == 2u);

  // reset() with no oversized render.
  CHECK_FALSE(reset());
  // A restore: dropAll(), then the retired entry goes back.
  CHECK(forget());
  CHECK(block());
  CHECK(exec.client->handoff().freeRetired() == 1u);
  CHECK_FALSE(block());
  CHECK(forget()); // with nothing stored, too
  CHECK_FALSE(block());

  // Offline: nothing is posted.
  h.engine->setOffline(true);
  CHECK_FALSE(block(64, {noteAt(0, 29)}));
  REQUIRE(h.engine->renderMissed());
  CHECK_FALSE(exec.raised());
  CHECK_FALSE(block(64, {noteAt(0, 29)}));
  h.engine->setOffline(false);
  CHECK_FALSE(reset());

  // A kick too long to store: a miss that posts nothing.
  h.load(longKick());
  h.bpm = 20.0;
  CHECK_FALSE(block());
  const std::uint64_t jobs = h.engine->jobsPosted();
  CHECK_FALSE(block(64, {noteAt(0, 29)}));
  CHECK(h.engine->jobsPosted() == jobs);
  if (plainBuild()) {
    CHECK(km::test::audioThreadAllocations() == allocations);
    CHECK(km::test::audioThreadDeallocations() == frees);
  }

  // The flag is forgotten with the worker: offline blocks go on without one.
  exec.refuse = true;
  h.bpm = 150.0;
  h.load(Preset{});
  shortKick(h);
  REQUIRE(h.prepare(48000.0, 512));
  h.engine->setOffline(true);
  CHECK_FALSE(block(64, {noteAt(0, 29)}));
  REQUIRE(h.engine->renderMissed());
  CHECK_FALSE(block(64, {noteAt(0, 29)}));
  CHECK_FALSE(forget());
  CHECK_FALSE(block());
  CHECK_FALSE(reset());
  h.engine->setOffline(false);
}
