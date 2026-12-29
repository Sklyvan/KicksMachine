// P4-CCH-008 acceptance tests, step 1 (docs/contracts/P4-CCH-008.md, rules R1
// to R11, D-602 to D-604): one render pool for all instances. Rows 1 to 12, 14,
// 21 and 25 of the contract's table, and row 13 for the pool. Rows 15 to 20 and
// 22 to 24 belong to step 2 and are not here.
//
// How time is controlled: RenderPool::Options::render is a render that the test
// holds and releases (RenderControl). No render is held for ever: every hold
// ends by itself, every wait has a deadline, and an Opener declared after the
// executors releases all renders before anything is destroyed. Threads are
// injected through Options::cores, since a machine with four cores gets one by
// the formula.
//
// The oracle for sound is ReferenceRenderer and an engine on
// InstanceRenderThread, never the pool. Counts from Stats are used next to an
// outcome that shows from outside: what plays, what is freed, what returns in
// time. Catch2 macros run on the main thread only.

#include "BenchGate.h"
#include "CacheHost.h"
#include "IdleBudget.h"
#include "TestUtils.h"
#include "ThreadCpuTime.h"

#include "dsp/Denormals.h"
#include "engine/InstanceRenderThread.h"
#include "engine/InstanceRenders.h"
#include "engine/ReferenceRenderer.h"
#include "engine/RenderPool.h"
#include "engine/SharedSamples.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <new>
#include <numeric>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <tlhelp32.h>
#else
#include <dlfcn.h>
#include <time.h>
#endif
#if defined(__APPLE__)
#include <mach/mach.h>
#include <pthread/qos.h>
#endif
#if defined(__GLIBC__)
#include <malloc.h>
#endif

#ifndef KM_POOL_MODULE_PATH
#error "KM_POOL_MODULE_PATH is defined by tests/CMakeLists.txt"
#endif

namespace {

namespace split = km::test::split;
using km::engine::CachedRender;
using km::engine::InstanceRenders;
using km::engine::InstanceRenderThread;
using km::engine::ParamRegistry;
using km::engine::ParamValues;
using km::engine::PooledExecutor;
using km::engine::ReferenceRenderer;
using km::engine::RenderCache;
using km::engine::RenderClient;
using km::engine::RenderExecutor;
using km::engine::RenderHandoff;
using km::engine::RenderJob;
using km::engine::RenderKey;
using km::engine::RenderPool;
using km::engine::RenderReport;
using km::engine::RetiredList;
using km::engine::SampleTable;
using km::engine::SharedSamples;
using km::test::BareWait;
using km::test::EngineHost;
using km::test::firstMismatch;
using km::test::noteAt;
using km::test::cached::keyOf;
using km::test::cached::Product;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

/// No progress for this long is a failure. Progress takes milliseconds, TSan
/// included.
constexpr auto kWait = 30s;

template <class Predicate>
bool waitUntil(Predicate done, Clock::duration most = kWait) {
  const auto deadline = Clock::now() + most;
  while (!done()) {
    if (Clock::now() > deadline)
      return false;
    std::this_thread::sleep_for(200us);
  }
  return true;
}

double millisecondsSince(Clock::time_point t) {
  return std::chrono::duration<double, std::milli>(Clock::now() - t).count();
}

/// False under ASan, TSan and RTSan: heap figures and times then say nothing.
bool plainBuild() { return km::test::allocCounterActive(); }

/// Bytes the C heap has in use, all arenas. Plain glibc builds only.
std::optional<long long> heapInUse() {
#if defined(__GLIBC__)
#if __GLIBC_PREREQ(2, 33)
  if (plainBuild()) {
    const auto info = ::mallinfo2();
    return static_cast<long long>(info.uordblks) +
           static_cast<long long>(info.hblkhd);
  }
#endif
#endif
  return std::nullopt;
}

/// Counts the live blocks of 40 KB and more that were allocated while it lives
/// (0 under sanitizers).
struct LargeBlocks {
  LargeBlocks() { km::test::trackLargeBlocks(40'000); }
  ~LargeBlocks() { km::test::trackLargeBlocks(0); }
  LargeBlocks(const LargeBlocks &) = delete;
  LargeBlocks &operator=(const LargeBlocks &) = delete;
  [[nodiscard]] static long live() { return km::test::liveLargeBlocks(); }
};

// ---- threads of this process
// -------------------------------------------------------------------

int processThreads() {
#if defined(_WIN32)
  const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
  if (snapshot == INVALID_HANDLE_VALUE)
    return -1;
  THREADENTRY32 entry{};
  entry.dwSize = sizeof(entry);
  int count = 0;
  for (BOOL more = Thread32First(snapshot, &entry); more;
       more = Thread32Next(snapshot, &entry))
    if (entry.th32OwnerProcessID == GetCurrentProcessId())
      ++count;
  CloseHandle(snapshot);
  return count;
#elif defined(__APPLE__)
  thread_act_array_t threads = nullptr;
  mach_msg_type_number_t count = 0;
  if (task_threads(mach_task_self(), &threads, &count) != KERN_SUCCESS)
    return -1;
  for (mach_msg_type_number_t i = 0; i < count; ++i)
    mach_port_deallocate(mach_task_self(), threads[i]);
  vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(threads),
                count * sizeof(thread_act_t));
  return static_cast<int>(count);
#else
  std::error_code error;
  int count = 0;
  for (std::filesystem::directory_iterator it("/proc/self/task", error), end;
       !error && it != end; it.increment(error))
    ++count;
  return error ? -1 : count;
#endif
}

/// The number of threads with no pool: taken after one thread was made and
/// joined, so that whatever a sanitizer starts with the first thread is there
/// already.
int settledThreads() {
  std::thread([] {}).join();
  std::this_thread::sleep_for(50ms);
  return processThreads();
}

/// A joined thread may show for a moment longer.
bool threadsBecome(int count) {
  return waitUntil([count] { return processThreads() == count; }, 5s);
}

double processCpuMs() {
#if defined(_WIN32)
  FILETIME made{}, ended{}, kernel{}, user{};
  if (!GetProcessTimes(GetCurrentProcess(), &made, &ended, &kernel, &user))
    return 0.0;
  const auto ms = [](const FILETIME &t) {
    return static_cast<double>(
               (static_cast<std::uint64_t>(t.dwHighDateTime) << 32) |
               t.dwLowDateTime) /
           1.0e4;
  };
  return ms(kernel) + ms(user);
#else
  timespec time{};
  clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &time);
  return static_cast<double>(time.tv_sec) * 1e3 +
         static_cast<double>(time.tv_nsec) * 1e-6;
#endif
}

// ---- fake jobs and fake samples
// ----------------------------------------------------------------

std::uint64_t mix(std::uint64_t x) noexcept {
  x += 0x9E3779B97F4A7C15ull;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
  return x ^ (x >> 31);
}

/// A number made of every word of a key, and not of its hash: keys with equal
/// hashes have other samples.
std::uint64_t tagOf(const RenderKey &key) noexcept {
  std::uint64_t tag = mix(key.words);
  for (std::uint32_t i = 0; i < key.words; ++i)
    tag = mix(tag ^ static_cast<std::uint64_t>(key.data[i]));
  return tag;
}

float sampleOf(std::uint64_t tag, std::size_t i) noexcept {
  return static_cast<float>(mix(tag + i) % 4001u) / 4001.0f - 0.5f;
}

std::size_t soundingOf(std::uint64_t tag, std::size_t frames) noexcept {
  return frames - 1 - tag % 13;
}

/// A job that is no note's, for renders that the test makes itself.
RenderJob fakeJob(std::uint64_t id, std::uint64_t hash) {
  RenderJob job;
  job.number = id;
  job.key.words = static_cast<std::uint32_t>(RenderKey::kHeaderWords);
  job.key.data[1] = static_cast<std::int64_t>(id);
  job.key.data[3] = 48'000'000; // sample rate word, mHz
  job.key.hash = hash;
  job.request.note = 29;
  job.request.sampleRate = 48000.0;
  return job;
}
RenderJob fakeJob(std::uint64_t id) { return fakeJob(id, mix(id)); }

// ---- the render the test controls
// --------------------------------------------------------------

/// Options::render. Records every render, holds it while hold() is in force,
/// and then fills the samples its key asks for (or, with `real`, renders the
/// job with a ReferenceRenderer).
class RenderControl {
public:
  explicit RenderControl(std::size_t samples = 256) : frames(samples) {
    order_.reserve(100'000);
  }

  std::size_t frames;
  bool real = false;
  std::function<void(const RenderJob &)>
      inRender;                ///< pool thread, before the hold
  std::function<void()> atEnd; ///< pool thread, after the samples are written
  std::atomic<int> outcome{
      0}; ///< 0 made, 1 false, 2 throws, 3 throws bad_alloc

  /// From now on a render waits for allow() or open(), but never longer than
  /// `most`.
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

  std::function<bool(const RenderJob &, std::vector<float> &, RenderReport &)>
  function() {
    return [this](const RenderJob &job, std::vector<float> &out,
                  RenderReport &report) { return render(job, out, report); };
  }

  [[nodiscard]] int starts() const {
    const std::lock_guard lock(mutex_);
    return static_cast<int>(order_.size());
  }
  [[nodiscard]] int running() const {
    const std::lock_guard lock(mutex_);
    return running_;
  }
  [[nodiscard]] int mostRunning() const {
    const std::lock_guard lock(mutex_);
    return mostRunning_;
  }
  /// The tags of the renders in the order they began.
  [[nodiscard]] std::vector<std::uint64_t> order() const {
    const std::lock_guard lock(mutex_);
    return order_;
  }
  [[nodiscard]] bool began(const RenderKey &key) const {
    return countOf(key) > 0;
  }
  [[nodiscard]] int countOf(const RenderKey &key) const {
    const std::lock_guard lock(mutex_);
    return static_cast<int>(
        std::count(order_.begin(), order_.end(), tagOf(key)));
  }
  [[nodiscard]] Clock::time_point lastEnd() const {
    const std::lock_guard lock(mutex_);
    return lastEnd_;
  }

private:
  bool render(const RenderJob &job, std::vector<float> &out,
              RenderReport &report) {
    const std::uint64_t tag = tagOf(job.key);
    {
      const std::lock_guard lock(mutex_);
      if (order_.size() < order_.capacity())
        order_.push_back(tag);
      mostRunning_ = std::max(mostRunning_, ++running_);
    }
    struct Running {
      RenderControl &control;
      ~Running() {
        const std::lock_guard lock(control.mutex_);
        --control.running_;
        control.lastEnd_ = Clock::now();
      }
    } const running{*this};
    if (inRender)
      inRender(job);
    {
      std::unique_lock lock(mutex_);
      if (holding_) {
        released_.wait_for(lock, most_,
                           [this] { return !holding_ || permits_ > 0; });
        if (holding_ && permits_ > 0)
          --permits_;
      }
    }
    const int how = outcome.load();
    if (how == 2)
      throw std::runtime_error("injected");
    if (how == 3)
      throw std::bad_alloc();
    if (real) {
      const auto renderer = std::make_unique<ReferenceRenderer>();
      if (!renderer->render(job.effective, job.request, out, &report))
        return false;
    } else {
      out.resize(frames);
      for (std::size_t i = 0; i < frames; ++i)
        out[i] = sampleOf(tag, i);
      report.lengthSamples = static_cast<std::int64_t>(frames);
      report.soundingSamples =
          static_cast<std::int64_t>(soundingOf(tag, frames));
    }
    if (atEnd)
      atEnd();
    return how != 1;
  }

  mutable std::mutex mutex_;
  std::condition_variable released_;
  std::vector<std::uint64_t> order_;
  std::chrono::milliseconds most_{20s};
  Clock::time_point lastEnd_{};
  int running_ = 0, mostRunning_ = 0, permits_ = 0;
  bool holding_ = false;
};

/// Declared after the executors: releases every held render before anything is
/// destroyed.
struct Opener {
  RenderControl &control;
  ~Opener() { control.open(); }
};

// ---- an instance as the pool sees it, without an engine
// ----------------------------------------

/// A mailbox of one job (the newest wins, as in InstanceRenders), a handoff and
/// a cache. The test thread is its audio thread. It records what a pool may not
/// do.
class PoolClient final : public RenderClient {
public:
  explicit PoolClient(
      std::size_t finishedCapacity = RenderHandoff::kDefaultQueueCapacity)
      : handoff_(finishedCapacity) {}

  // The pool's side.
  CachedRender *renderNext() noexcept override {
    ++renderNextCalls;
    return nullptr;
  }
  bool takeJob(RenderJob &job) noexcept override {
    const std::lock_guard lock(mutex_);
    if (!served.load())
      ++touchedWhileOut;
    ++polled;
    if (onPoll)
      onPoll();
    if (!pending_)
      return false;
    if (outstanding_)
      ++takenWhileOutstanding;
    job = next_;
    pending_ = false;
    outstanding_ = true;
    ++taken;
    return true;
  }
  bool takeWarmJob(RenderJob &job) noexcept override {
    const std::lock_guard lock(mutex_);
    if (!served.load())
      ++touchedWhileOut;
    if (!warm_ || outstanding_)
      return false;
    job = *warm_;
    warm_.reset();
    outstanding_ = true;
    return true;
  }
  void jobDone(bool madeIt) noexcept override {
    const std::lock_guard lock(mutex_);
    if (!served.load())
      ++touchedWhileOut;
    if (!outstanding_)
      ++strayDone;
    outstanding_ = false;
    if (madeIt)
      ++made;
    else
      ++failed;
  }
  RenderHandoff &handoff() noexcept override {
    if (!served.load())
      ++touchedWhileOut;
    return handoff_;
  }
  RenderCache &cache() noexcept override {
    if (!served.load())
      ++touchedWhileOut;
    return cache_;
  }
  void useWorkFlag(std::atomic<bool> *flag) noexcept override {
    flag_.store(flag);
  }

  // The test's side. It raises the flag for the reasons of Amendment 6 (F2) and
  // no other: a stand-in that always raises would hide a lost wake.
  void raise() noexcept {
    if (auto *const flag = flag_.load())
      flag->store(true, std::memory_order_release);
  }
  void ask(const RenderJob &job) {
    {
      const std::lock_guard lock(mutex_);
      next_ = job;
      pending_ = true;
    }
    raise(); // after the data
  }
  void askWarm(const RenderJob &job) {
    {
      const std::lock_guard lock(mutex_);
      warm_ = job;
    }
    raise();
  }
  /// After stop(): the job taken gets no jobDone(), and none waits.
  void forget() {
    const std::lock_guard lock(mutex_);
    pending_ = outstanding_ = false;
  }
  std::size_t drain() {
    const bool handsBack = handoff_.retiredWaiting() > 0;
    const std::size_t took = handoff_.drain(cache_);
    if (took > 0 || handsBack)
      raise();
    return took;
  }
  CachedRender *find(const RenderKey &key) { return cache_.find(key); }
  bool has(const RenderKey &key) {
    drain();
    return find(key) != nullptr;
  }
  [[nodiscard]] std::size_t entries() const { return cache_.size(); }
  /// The entry of this key holds exactly what the fake render of the key
  /// writes.
  bool correct(const RenderKey &key, std::size_t frames) {
    const CachedRender *entry = find(key);
    if (entry == nullptr || entry->frames() != frames || entry->channels() != 1)
      return false;
    const std::uint64_t tag = tagOf(key);
    if (entry->soundingFrames() != soundingOf(tag, frames))
      return false;
    for (std::size_t i = 0; i < frames; ++i)
      if (!(entry->samples()[i] == sampleOf(tag, i)))
        return false;
    return true;
  }
  void emptyCache() {
    RetiredList retired;
    cache_.clear(retired);
    while (CachedRender *entry = retired.popFront())
      CachedRender::destroy(entry);
  }

  std::function<void()> onPoll; ///< set before start()
  std::atomic<bool> served{false};
  std::atomic<std::uint64_t> polled{0}, taken{0}, made{0}, failed{0};
  std::atomic<std::uint64_t> strayDone{0}, takenWhileOutstanding{0},
      touchedWhileOut{0}, renderNextCalls{0};

private:
  std::mutex mutex_;
  RenderJob next_;
  std::optional<RenderJob> warm_;
  bool pending_ = false, outstanding_ = false;
  std::atomic<std::atomic<bool> *> flag_{nullptr};
  RenderHandoff handoff_;
  RenderCache cache_;
};

bool startOn(PooledExecutor &executor, PoolClient &client) {
  client.served = true;
  return executor.start(client);
}
void stopOn(PooledExecutor &executor, PoolClient &client) {
  executor.stop(client);
  client.served = false;
}

/// A client with an executor of its own. The executor goes first and stops the
/// client.
struct Member {
  explicit Member(const std::shared_ptr<RenderPool> &pool,
                  std::size_t finishedCapacity = 64)
      : client(finishedCapacity), executor(pool) {}
  PoolClient client;
  PooledExecutor executor;
  bool start() { return startOn(executor, client); }
};

std::shared_ptr<RenderPool>
makePool(RenderControl *control, unsigned cores = 8,
         std::chrono::milliseconds keepRenderer = 30s,
         std::function<void()> beforeThread = {},
         std::function<void()> onPass = {}) {
  RenderPool::Options options;
  options.cores = cores;
  options.keepRenderer = keepRenderer;
  if (control != nullptr)
    options.render = control->function();
  options.beforeThread = std::move(beforeThread);
  options.onPass = std::move(onPass);
  return std::make_shared<RenderPool>(std::move(options));
}

// ---- engines on the pool
// -----------------------------------------------------------------------

/// Passes everything on to another executor and keeps the client, to look into
/// its cache between blocks, to count the jobs the worker took and every call
/// it makes. The whole of the client's side, takeWarmJob and useWorkFlag too:
/// else an engine behind it would not run as it does in the plugin.
class Probe final : public RenderExecutor {
public:
  explicit Probe(RenderExecutor &inner) noexcept : inner_(inner) {}
  bool start(RenderClient &client) noexcept override {
    forward_.real = &client;
    served = inner_.start(forward_);
    return served;
  }
  void stop(RenderClient &client) noexcept override {
    if (forward_.real == &client)
      inner_.stop(forward_);
  }
  [[nodiscard]] RenderCache &cache() { return forward_.real->cache(); }
  [[nodiscard]] int taken() const { return forward_.taken.load(); }
  /// Calls of any kind from the pool, handoff() included.
  [[nodiscard]] std::uint64_t calls() const { return forward_.calls.load(); }
  /// Read at each job taken: takenAt() is its value at the last one. Set while
  /// nothing is asked of the client.
  void clock(const std::atomic<std::uint64_t> &passes) {
    forward_.clock = &passes;
  }
  [[nodiscard]] std::uint64_t takenAt() const {
    return forward_.takenAt.load();
  }
  bool served = false;

private:
  struct Forward final : RenderClient {
    CachedRender *renderNext() noexcept override {
      ++calls;
      return real->renderNext();
    }
    bool takeJob(RenderJob &job) noexcept override {
      ++calls;
      const bool got = real->takeJob(job);
      if (got) {
        if (clock != nullptr)
          takenAt.store(clock->load());
        ++taken;
      }
      return got;
    }
    bool takeWarmJob(RenderJob &job) noexcept override {
      ++calls;
      return real->takeWarmJob(job);
    }
    void jobDone(bool made) noexcept override {
      ++calls;
      real->jobDone(made);
    }
    void useWorkFlag(std::atomic<bool> *flag) noexcept override {
      ++calls;
      real->useWorkFlag(flag);
    }
    RenderHandoff &handoff() noexcept override {
      ++calls;
      return real->handoff();
    }
    RenderCache &cache() noexcept override {
      ++calls;
      return real->cache();
    }
    RenderClient *real = nullptr;
    const std::atomic<std::uint64_t> *clock = nullptr;
    std::atomic<int> taken{0};
    std::atomic<std::uint64_t> calls{0}, takenAt{0};
  };
  Forward forward_;
  RenderExecutor &inner_;
};

/// One engine on the pool. Destroyed: the engine first, then what serves it.
struct Instance {
  explicit Instance(std::shared_ptr<RenderPool> pool,
                    double sampleRate = split::kSr, int maxBlock = 64)
      : pooled(std::move(pool)), probe(pooled),
        host(sampleRate, maxBlock, &probe) {}
  PooledExecutor pooled;
  Probe probe;
  EngineHost host;
};

/// A state: the default kick with its own length, and a tail level when given.
struct Patch {
  float length = 0.25f;
  std::optional<float> tailDb{};

  void apply(EngineHost &h) const {
    h.setInternal("voice.length", length);
    if (tailDb)
      h.set("tail.level", *tailDb);
  }
  [[nodiscard]] ParamValues values() const {
    ParamValues v = split::effectiveOf(split::State{});
    const auto &reg = ParamRegistry::instance();
    v.setAt(*reg.indexOf(std::string_view("voice.length")), length);
    if (tailDb)
      v.setAt(*reg.indexOf(std::string_view("tail.level")), *tailDb);
    return v;
  }
  [[nodiscard]] RenderKey key(int note = 29, double sr = split::kSr) const {
    return keyOf(values(), note, 127, sr);
  }
  [[nodiscard]] Product product(int note = 29, double sr = split::kSr) const {
    return km::test::cached::product(values(), note, 127, sr);
  }
  /// The job an engine would post for this note.
  [[nodiscard]] RenderJob job(int note = 29, double sr = split::kSr) const {
    RenderJob j;
    j.number = 1;
    j.key = key(note, sr);
    j.effective = values();
    j.request.note = note;
    j.request.velocity = 127;
    j.request.bpm = 150.0;
    j.request.sampleRate = sr;
    return j;
  }
};

bool toIdle(EngineHost &h) {
  for (int i = 0; i < 4000; ++i) {
    if (h.engine->isIdle())
      return true;
    h.block(512);
  }
  return h.engine->isIdle();
}

/// Empty blocks until the engine's cache holds `entries` renders, then until it
/// is idle.
bool arrive(Instance &i, std::size_t entries) {
  const bool there = waitUntil([&] {
    i.host.block(64);
    return i.probe.cache().size() >= entries;
  });
  return there && toIdle(i.host);
}

/// Empty blocks until the engine's cache holds this key (also when the cache is
/// full).
bool arriveKey(Instance &i, const RenderKey &key) {
  return waitUntil([&] {
    i.host.block(64);
    return i.probe.cache().find(key) != nullptr;
  });
}

std::vector<float> samplesOf(const CachedRender &entry) {
  return std::vector<float>(entry.samples(), entry.samples() + entry.frames());
}

/// Keys that are no note's, to fill a cache from the audio side between two
/// blocks.
RenderKey fillerKey(std::uint64_t n) {
  RenderKey key;
  key.words = static_cast<std::uint32_t>(RenderKey::kHeaderWords);
  key.data[0] = -1;
  key.data[1] = static_cast<std::int64_t>(n);
  key.data[3] = 48'000'000;
  key.hash = mix(n ^ 0xF111E5ull);
  return key;
}

/// Fillers of `frames` samples until the cache has no slot or no byte left for
/// one more.
void fill(RenderCache &cache, std::size_t frames, std::uint64_t &next) {
  while (cache.size() < RenderCache::kMaxEntries &&
         cache.bytesUsed() + CachedRender::bytesFor(frames, 1) <=
             cache.capBytes()) {
    CachedRender *entry = CachedRender::create(fillerKey(next++), frames, 1);
    REQUIRE(entry != nullptr);
    RetiredList retired;
    cache.insert(entry, retired);
    REQUIRE(retired.empty());
  }
}

// ---- the library of row 8
// ----------------------------------------------------------------------

/// Loads and unloads, never by itself: unloading a library whose threads still
/// run ends the process.
struct Module {
#if defined(_WIN32)
  HMODULE handle = nullptr;
  bool open(const char *path) {
    return (handle = LoadLibraryA(path)) != nullptr;
  }
  void *symbol(const char *name) const {
    return reinterpret_cast<void *>(GetProcAddress(handle, name));
  }
  bool close() { return FreeLibrary(handle) != 0; }
  static bool resident(const char *path) {
    return GetModuleHandleA(
               std::filesystem::path(path).filename().string().c_str()) !=
           nullptr;
  }
#else
  void *handle = nullptr;
  bool open(const char *path) {
    return (handle = dlopen(path, RTLD_NOW | RTLD_LOCAL)) != nullptr;
  }
  void *symbol(const char *name) const { return dlsym(handle, name); }
  bool close() { return dlclose(handle) == 0; }
  static bool resident(const char *path) {
    void *still = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
    if (still != nullptr)
      dlclose(still);
    return still != nullptr;
  }
#endif
};

/// Calls a function of the library on a thread of its own, so that thread_local
/// objects it made are gone.
int callOnOwnThread(void *function) {
  int result = -1;
  std::thread([&] { result = reinterpret_cast<int (*)()>(function)(); }).join();
  return result;
}

// ---- idle cost
// ---------------------------------------------------------------------------------

/// What one thread spends between its wakes, sampled at each wake by that
/// thread.
struct IdleWindow {
  double firstCpu = 0.0, lastCpu = 0.0;
  Clock::time_point firstWall{}, lastWall{};
  std::uint64_t calls = 0;
  void sample() {
    const auto now = Clock::now();
    lastCpu = km::bench::threadCpuMs();
    lastWall = now;
    if (calls++ == 0) {
      firstCpu = lastCpu;
      firstWall = now;
    }
  }
  [[nodiscard]] double wallMs() const {
    return std::chrono::duration<double, std::milli>(lastWall - firstWall)
        .count();
  }
  [[nodiscard]] double share() const {
    return wallMs() > 0.0 ? (lastCpu - firstCpu) / wallMs() : 1.0;
  }
  [[nodiscard]] double rate() const {
    return wallMs() > 0.0 ? static_cast<double>(calls - 1) / wallMs() : 0.0;
  }
  [[nodiscard]] double wakeUs() const {
    return calls > 1
               ? (lastCpu - firstCpu) * 1000.0 / static_cast<double>(calls - 1)
               : 0.0;
  }
};

struct IdlePool {
  std::uint64_t calls = 0;  ///< takeJob calls of one client in the window
  std::uint64_t fewest = 0; ///< the same for the client asked least often
  std::uint64_t polls = 0;  ///< Stats::polls in the window
  std::uint64_t otherCalls =
      0; ///< takeJob calls from another thread than the first one seen
  double processShare = 0.0;
  IdleWindow leader;
};

/// Where the leader's time is read: when it asks the first client, or at the
/// start of its pass. The same lock and the same sample in both.
enum class ReadAt { Client, Pass };

/// `instances` idle clients on a pool of four threads for two seconds.
IdlePool measureIdle(int instances, ReadAt readAt = ReadAt::Client) {
  IdlePool result;
  // Cheap on purpose: what the callback costs is counted against the pool. Only
  // the sampled client locks.
  std::mutex mutex;
  std::atomic<std::thread::id> leader{};
  std::atomic<bool> counting{false};
  std::atomic<std::uint64_t> otherCalls{0};
  const auto sample = [&] {
    const std::lock_guard lock(mutex);
    if (counting.load())
      result.leader.sample();
  };
  std::function<void()> onPass;
  if (readAt == ReadAt::Pass)
    onPass = [&] {
      if (counting.load(std::memory_order_acquire))
        sample();
    };
  auto pool = makePool(nullptr, 16, 30s, {}, std::move(onPass));
  std::vector<std::unique_ptr<Member>> members;
  for (int i = 0; i < instances; ++i) {
    members.push_back(std::make_unique<Member>(pool));
    const bool first = i == 0 && readAt == ReadAt::Client;
    members.back()->client.onPoll = [&, first] {
      if (!counting.load(std::memory_order_acquire))
        return;
      const auto me = std::this_thread::get_id();
      std::thread::id seen{};
      if (!leader.compare_exchange_strong(seen, me) && seen != me) {
        ++otherCalls;
      } else if (first) {
        sample();
      }
    };
    REQUIRE(members.back()->start());
  }
  std::this_thread::sleep_for(200ms);
  std::vector<std::uint64_t> before;
  for (const auto &m : members)
    before.push_back(m->client.polled.load());
  const std::uint64_t polls = pool->stats().polls;
  const double cpu = processCpuMs();
  const auto begin = Clock::now();
  counting = true;
  std::this_thread::sleep_for(2000ms);
  result.processShare = (processCpuMs() - cpu) / millisecondsSince(begin);
  {
    const std::lock_guard lock(mutex); // no sample is written after this
    counting = false;
  }
  result.otherCalls = otherCalls.load();
  result.polls = pool->stats().polls - polls;
  result.calls = members.front()->client.polled.load() - before.front();
  result.fewest = result.calls;
  for (std::size_t i = 0; i < members.size(); ++i)
    result.fewest =
        std::min(result.fewest, members[i]->client.polled.load() - before[i]);
  // Without clients nobody polls.
  for (auto &m : members)
    stopOn(m->executor, m->client);
  std::this_thread::sleep_for(50ms);
  const std::uint64_t stopped = pool->stats().polls;
  std::this_thread::sleep_for(300ms);
  CHECK(pool->stats().polls == stopped);
  return result;
}

/// A thread that only waits, as long as the pool's leader does and in the same
/// way (D-459), with the same readings.
IdleWindow measureControl() {
  IdleWindow window;
  std::atomic<bool> run{true};
  BareWait bareWait;
  std::thread thread([&] {
    while (run.load()) {
      window.sample();
      bareWait();
    }
  });
  std::this_thread::sleep_for(2000ms);
  run.store(false);
  thread.join();
  return window;
}

/// The pool with a sleeper beside it, in the same two seconds: what the machine
/// does meanwhile reaches both.
struct IdleBeside {
  IdlePool pool;
  IdleWindow sleeper;
  [[nodiscard]] double addedUs() const {
    return pool.leader.wakeUs() - sleeper.wakeUs();
  }
  [[nodiscard]] double addedPercent() const {
    return (pool.leader.share() - sleeper.share()) * 100.0;
  }
};
IdleBeside measureBeside(int instances, ReadAt readAt = ReadAt::Client) {
  IdleBeside result;
  auto sleeper = std::async(std::launch::async, measureControl);
  result.pool = measureIdle(instances, readAt);
  result.sleeper = sleeper.get();
  return result;
}

/// Wakes per ms of one attempt of row 12: twenty and a sleeper, each alone, and
/// the sleepers beside the two pools whose counts are compared.
struct IdleRates {
  double twenty, alone, besideOne, besideTwenty;
  /// As in P4-CCH-007: a sleeper that woke at another rate says nothing. The
  /// same goes for two windows in which the machine itself woke at different
  /// rates. A pool that differs from its sleeper is no excuse: the counts judge
  /// it.
  [[nodiscard]] bool comparable() const {
    return same(twenty, alone) && same(besideOne, besideTwenty);
  }

private:
  static bool same(double a, double b) {
    return a > 0.0 && b > 0.0 && std::abs(a - b) <= 0.1 * std::max(a, b);
  }
};

} // namespace

// ---- row 1: one render
// -------------------------------------------------------------------------

TEST_CASE("two instances requesting the same key cause one render",
          "[p4-cch-008][threads]") {
  const Patch patch{0.8f};
  const Product product = patch.product();
  const auto frames = static_cast<std::int64_t>(product.samples.size());
  const std::int64_t sounding = product.report.soundingSamples;
  REQUIRE(sounding > 512);
  REQUIRE(sounding < frames - 256);
  // The note after the hit: once while the hit still sounds, once after it
  // ended but inside the entry. soundingFrames decides which of the two the
  // engine takes (D-534).
  const std::array<std::int64_t, 2> gaps{sounding / 2,
                                         sounding + (frames - sounding) / 2};
  const auto timeline = [&](EngineHost &h, std::int64_t gap) {
    return h.render(gap + frames + 512,
                    {km::test::noteOn(0, 29), km::test::noteOn(gap, 29)},
                    km::test::Chunking::of(64));
  };

  std::array<std::vector<float>, 2> want;
  {
    InstanceRenderThread thread;
    EngineHost oracle(split::kSr, 64, &thread);
    patch.apply(oracle);
    REQUIRE(waitUntil([&] {
      oracle.engine->reset();
      oracle.block(64, {noteAt(0, 29)});
      return oracle.engine->cacheHits() > 0u;
    }));
    for (std::size_t k = 0; k < gaps.size(); ++k) {
      oracle.engine->reset();
      const auto hits = oracle.engine->cacheHits();
      want[k] = timeline(oracle, gaps[k]);
      REQUIRE(oracle.engine->cacheHits() == hits + 2);
    }
  }

  const int when = GENERATE(
      0, 1, 2); // 0: both at once, 1: the second during the render, 2: after it
  const bool ownRenderer = GENERATE(false, true);
  CAPTURE(when, ownRenderer);
  RenderControl control;
  control.real = true;
  auto pool = makePool(ownRenderer ? nullptr : &control, 8);
  auto a = std::make_unique<Instance>(pool),
       b = std::make_unique<Instance>(pool);
  const Opener opener{control};
  REQUIRE(a->probe.served);
  REQUIRE(b->probe.served);
  REQUIRE(pool->threads() == 2);
  patch.apply(a->host);
  patch.apply(b->host);

  if (when != 2)
    control.hold();
  a->host.block(64, {noteAt(0, 29)});
  REQUIRE(a->host.engine->jobsPosted() == 1u);
  if (when == 1)
    REQUIRE(waitUntil([&] { return pool->stats().renders >= 1u; }));
  if (when == 2)
    REQUIRE(arrive(*a, 1));
  b->host.block(64, {noteAt(0, 29)});
  REQUIRE(b->host.engine->jobsPosted() == 1u);
  if (when != 2) {
    REQUIRE(waitUntil(
        [&] { return a->probe.taken() >= 1 && b->probe.taken() >= 1; }));
    std::this_thread::sleep_for(20ms);
    CHECK(pool->stats().renders == 1u);
    control.open();
  }
  REQUIRE(arrive(*a, 1));
  REQUIRE(arrive(*b, 1));

  CHECK(pool->stats().renders == 1u);
  CHECK(pool->stats().shared == 1u);
  if (!ownRenderer)
    CHECK(control.starts() == 1);
  CachedRender *const ofA = a->probe.cache().find(patch.key());
  CachedRender *const ofB = b->probe.cache().find(patch.key());
  REQUIRE(ofA != nullptr);
  REQUIRE(ofB != nullptr);
  CHECK(ofA != ofB);                       // the entry is private
  CHECK(ofA->samples() == ofB->samples()); // the samples are one block
  CHECK(pool->stats().blocks == 1u);
  CHECK(ofB->frames() == product.samples.size());
  CHECK(ofB->soundingFrames() == static_cast<std::size_t>(sounding));
  CHECK(firstMismatch(samplesOf(*ofA), product.samples) == -1);
  CHECK(firstMismatch(samplesOf(*ofB), product.samples) == -1);
  for (Instance *instance : {a.get(), b.get()}) {
    for (std::size_t k = 0; k < gaps.size(); ++k) {
      REQUIRE(toIdle(instance->host));
      instance->host.engine->reset();
      const auto hits = instance->host.engine->cacheHits();
      const auto got = timeline(instance->host, gaps[k]);
      CHECK(instance->host.engine->cacheHits() == hits + 2);
      CHECK(firstMismatch(got, want[k]) == -1);
    }
  }

  // Control: another key is another render.
  REQUIRE(toIdle(b->host));
  b->host.block(64, {noteAt(0, 31)});
  REQUIRE(arrive(*b, 2));
  CHECK(pool->stats().renders == 2u);
  CHECK(firstMismatch(samplesOf(*b->probe.cache().find(patch.key(31))),
                      patch.product(31).samples) == -1);
}

// ---- row 2: formula and priority
// ---------------------------------------------------------------

TEST_CASE("the pool has a quarter of the cores and stays in the background",
          "[p4-cch-008][threads]") {
  struct Size {
    unsigned cores;
    int threads;
  };
  for (const Size s : {Size{0, 1}, Size{1, 1}, Size{3, 1}, Size{4, 1},
                       Size{7, 1}, Size{8, 2}, Size{16, 4}, Size{64, 16}}) {
    INFO(s.cores << " cores");
    CHECK(RenderPool::sizeFor(s.cores) == s.threads);
  }
  const RenderPool::Options defaults;
  CHECK(defaults.cores == std::thread::hardware_concurrency());
  CHECK_FALSE(static_cast<bool>(defaults.render));
  CHECK_FALSE(static_cast<bool>(defaults.beforeThread));

  RenderControl control;
  std::atomic<int> wrongPriority{0}, unflushed{0}, onCaller{0};
  const std::thread::id caller = std::this_thread::get_id();
  control.inRender = [&](const RenderJob &) {
    if (std::this_thread::get_id() == caller)
      ++onCaller;
    if (km::dsp::fpenv::kAvailable && !km::dsp::denormalsFlushed())
      ++unflushed;
#if defined(_WIN32)
    if (GetThreadPriority(GetCurrentThread()) != THREAD_PRIORITY_BELOW_NORMAL)
      ++wrongPriority;
#elif defined(__APPLE__)
    if (qos_class_self() != QOS_CLASS_UTILITY)
      ++wrongPriority;
#endif
  };
  auto pool = makePool(&control, 16);
  std::vector<std::unique_ptr<Member>> members;
  const Opener opener{control};
  control.hold();
  for (std::uint64_t i = 1; i <= 10; ++i) {
    members.push_back(std::make_unique<Member>(pool));
    REQUIRE(members.back()->start());
    members.back()->client.ask(fakeJob(i));
  }
  CHECK(pool->threads() == 4);
  REQUIRE(waitUntil([&] { return control.running() >= 4; }));
  std::this_thread::sleep_for(
      150ms); // time for a fifth thread, had there been one
  CHECK(control.running() == 4);
  CHECK(control.starts() == 4);
  control.open();
  for (std::uint64_t i = 1; i <= 10; ++i) {
    INFO("job " << i);
    PoolClient &client = members[i - 1]->client;
    REQUIRE(waitUntil([&] { return client.has(fakeJob(i).key); }));
    CHECK(client.correct(fakeJob(i).key, control.frames));
    CHECK(client.renderNextCalls.load() ==
          0u); // the pool takes jobs, it does not ask the client to render
  }
  CHECK(control.mostRunning() == 4);
  CHECK(pool->stats().renders == 10u);
  CHECK(wrongPriority.load() == 0);
  CHECK(unflushed.load() == 0);
  CHECK(onCaller.load() == 0);

  // Unless told otherwise the pool is sized for this machine.
  auto own = makePool(nullptr, defaults.cores);
  Member member(own);
  REQUIRE(member.start());
  CHECK(own->threads() ==
        std::max(1, static_cast<int>(std::thread::hardware_concurrency() / 4)));
}

// ---- row 3: collision
// --------------------------------------------------------------------------

TEST_CASE("equal hashes with other words are two renders",
          "[p4-cch-008][threads]") {
  constexpr std::uint64_t kHash = 0x123456789ABCDEF0ull;
  const bool together = GENERATE(true, false);
  CAPTURE(together);
  std::array<RenderJob, 4> jobs{fakeJob(1, kHash), fakeJob(2, kHash),
                                fakeJob(1, kHash), fakeJob(1, kHash)};
  jobs[2].key.data[jobs[2].key.words++] = 7; // the same words and one more
  jobs[3].key.data[RenderKey::kHeaderWords - 1] =
      1'000'001; // only the last word differs

  RenderControl control;
  auto pool = makePool(&control, 16);
  std::vector<std::unique_ptr<Member>> members;
  const Opener opener{control};
  for (std::size_t i = 0; i < 5; ++i) {
    members.push_back(std::make_unique<Member>(pool));
    REQUIRE(members.back()->start());
  }
  if (together)
    control.hold();
  for (std::size_t i = 0; i < jobs.size(); ++i) {
    members[i]->client.ask(jobs[i]);
    if (!together)
      REQUIRE(waitUntil([&] { return members[i]->client.has(jobs[i].key); }));
  }
  if (together) {
    // A pool that went by the hash would render one and let three wait.
    CHECK(waitUntil([&] { return control.running() == 4; }, 5s));
    control.open();
  }
  for (std::size_t i = 0; i < jobs.size(); ++i) {
    INFO("key " << i);
    PoolClient &client = members[i]->client;
    REQUIRE(waitUntil([&] { return client.has(jobs[i].key); }));
    CHECK(client.correct(jobs[i].key, control.frames));
    CHECK(client.entries() == 1u);
  }
  CHECK(control.starts() == 4);
  CHECK(pool->stats().renders == 4u);
  CHECK(pool->stats().blocks == 4u);
  // Control: the same words again are no new render.
  PoolClient &fifth = members[4]->client;
  fifth.ask(jobs[1]);
  REQUIRE(waitUntil([&] { return fifth.has(jobs[1].key); }));
  CHECK(fifth.correct(jobs[1].key, control.frames));
  CHECK(control.starts() == 4);
  CHECK(fifth.find(jobs[1].key)->samples() ==
        members[1]->client.find(jobs[1].key)->samples());
}

// ---- row 4: fairness
// ---------------------------------------------------------------------------

TEST_CASE("an instance whose knob never rests does not starve the others",
          "[p4-cch-008][threads]") {
  constexpr int kOthers = 19;
  constexpr std::uint64_t kKnob = 1'000'000;
  const std::uint32_t seed = GENERATE(1u, 2u, 3u);
  CAPTURE(seed);
  std::mt19937 rng(seed);

  RenderControl control;
  std::atomic<std::uint64_t> knobId{kKnob};
  PoolClient *knob = nullptr;
  // A knob that never rests: while one of its renders is made it already asks
  // for the next state. The pool does not wait for a render when an instance
  // leaves, so the callback may still run then: it reaches the knob only through
  // `turning`, which is empty before the members go.
  struct Turning {
    std::mutex mutex;
    PoolClient *knob = nullptr;
  } turning;
  control.inRender = [&](const RenderJob &job) {
    if (static_cast<std::uint64_t>(job.key.data[1]) < kKnob)
      return;
    const std::lock_guard lock(turning.mutex);
    if (turning.knob != nullptr)
      turning.knob->ask(fakeJob(++knobId));
  };
  auto pool = makePool(&control, 4);
  std::vector<std::unique_ptr<Member>> members;
  for (int i = 0; i <= kOthers; ++i)
    members.push_back(std::make_unique<Member>(pool));
  knob = &members[0]->client;
  turning.knob = knob;
  const Opener opener{control};
  struct Rest {
    Turning &turning;
    ~Rest() {
      const std::lock_guard lock(turning.mutex);
      turning.knob = nullptr;
    }
  } const rest{turning};
  // Registered in a random order, the knob somewhere in the middle.
  std::vector<std::size_t> order(kOthers);
  std::iota(order.begin(), order.end(), std::size_t{1});
  std::shuffle(order.begin(), order.end(), rng);
  order.insert(order.begin() + 3 + static_cast<std::ptrdiff_t>(rng() % 13),
               std::size_t{0});
  for (const std::size_t i : order)
    REQUIRE(members[i]->start());
  REQUIRE(pool->threads() == 1);

  const auto step =
      [&] { // lets one render end; the next one begins and is held
        const int begun = control.starts();
        control.allow();
        REQUIRE(waitUntil([&] { return control.starts() > begun; }));
        knob->drain();
        for (std::size_t i = 1; i <= kOthers; ++i)
          if (rng() % 3 == 0)
            members[i]->client.drain(); // some are slow to take theirs
      };
  control.hold();
  knob->ask(fakeJob(knobId.load()));
  REQUIRE(waitUntil([&] { return control.starts() == 1; }));
  std::shuffle(order.begin(), order.end(), rng);
  std::vector<std::uint64_t> waiting;
  for (const std::size_t i : order) {
    if (i == 0)
      continue;
    members[i]->client.ask(fakeJob(100 + i));
    waiting.push_back(tagOf(fakeJob(100 + i).key));
  }
  const auto unrendered = [&] {
    const auto begun = control.order();
    return std::count_if(
        waiting.begin(), waiting.end(), [&](std::uint64_t tag) {
          return std::find(begun.begin(), begun.end(), tag) == begun.end();
        });
  };
  for (int n = 0; n < 3 * kOthers && unrendered() > 0; ++n)
    step();
  REQUIRE(unrendered() == 0);
  {
    const auto begun = control.order();
    int knobs = 0, others = 0, twice = 0, over = 0;
    bool lastWasKnob = true; // the first render is the knob's
    for (std::size_t i = 1; i < begun.size() && others < kOthers; ++i) {
      const bool other =
          std::find(waiting.begin(), waiting.end(), begun[i]) != waiting.end();
      if (other) {
        ++others;
        if (knobs > others)
          ++over;
      } else {
        ++knobs;
        if (lastWasKnob)
          ++twice;
      }
      lastWasKnob = !other;
    }
    CHECK(others == kOthers);
    CHECK(twice == 0); // never two renders of the knob while another waits
    CHECK(over == 0);
  }

  // Latecomers, at random moments, while the knob goes on.
  int worst = 0;
  for (std::uint64_t round = 0; round < 40; ++round) {
    for (auto k = rng() % 4; k > 0; --k)
      step();
    const std::size_t who = 1 + rng() % kOthers;
    const RenderJob job = fakeJob(10'000 + round);
    const auto begun = static_cast<std::size_t>(control.starts());
    members[who]->client.ask(job);
    for (int n = 0; n < 8 && !control.began(job.key); ++n)
      step();
    REQUIRE(control.began(job.key));
    const auto after = control.order();
    int knobs = 0;
    for (std::size_t i = begun; i < after.size() && after[i] != tagOf(job.key);
         ++i)
      ++knobs;
    worst = knobs > worst ? knobs : worst;
  }
  CHECK(worst <= 1);
}

TEST_CASE("one instance has one render at a time, also with threads to spare",
          "[p4-cch-008][threads]") {
  RenderControl control;
  auto pool = makePool(&control, 16);
  Member a(pool), b(pool);
  const Opener opener{control};
  REQUIRE(a.start());
  REQUIRE(b.start());
  REQUIRE(pool->threads() == 4);
  control.hold();
  a.client.ask(fakeJob(41));
  REQUIRE(waitUntil([&] { return control.began(fakeJob(41).key); }));
  a.client.ask(fakeJob(42)); // three threads could take it
  const auto polled = b.client.polled.load();
  REQUIRE(waitUntil([&] { return b.client.polled.load() >= polled + 5; }));
  CHECK(a.client.taken.load() == 1u);
  CHECK(control.running() == 1);
  CHECK_FALSE(control.began(fakeJob(42).key));
  // Another instance does not wait for it.
  b.client.ask(fakeJob(43));
  CHECK(waitUntil([&] { return control.began(fakeJob(43).key); }));
  control.open();
  REQUIRE(waitUntil([&] { return a.client.has(fakeJob(42).key); }));
  CHECK(a.client.correct(fakeJob(41).key, control.frames));
  CHECK(a.client.correct(fakeJob(42).key, control.frames));
  CHECK(a.client.takenWhileOutstanding.load() == 0u);
}

TEST_CASE("nobody loses a turn when an instance leaves",
          "[p4-cch-008][threads]") {
  RenderControl control;
  auto pool = makePool(&control, 4);
  std::vector<std::unique_ptr<Member>> members;
  const Opener opener{control};
  for (int i = 0; i < 4; ++i) {
    members.push_back(std::make_unique<Member>(pool));
    REQUIRE(members.back()->start());
  }
  REQUIRE(pool->threads() == 1);
  control.hold();
  members[0]->client.ask(fakeJob(50));
  REQUIRE(waitUntil([&] { return control.starts() == 1; }));
  for (std::size_t i = 1; i < 4; ++i)
    members[i]->client.ask(fakeJob(50 + i));
  stopOn(members[0]->executor, members[0]->client); // it was served last
  control.open();
  REQUIRE(waitUntil([&] { return control.starts() == 4; }));
  const auto order = control.order();
  for (std::size_t i = 1; i < 4; ++i)
    CHECK(order[i] == tagOf(fakeJob(50 + i).key));
}

TEST_CASE("nobody loses a turn when an instance leaves: pre-warm",
          "[p4-cch-010][threads]") {
  const std::size_t last = GENERATE(0u, 2u); // served last when `leaver` goes
  const std::size_t leaver = last == 0 ? 0 : 3; // 3: the turn is at the end then
  CAPTURE(last, leaver);
  RenderControl control;
  auto pool = makePool(&control, 4);
  std::vector<std::unique_ptr<Member>> members;
  const Opener opener{control};
  for (int i = 0; i < 4; ++i) {
    members.push_back(std::make_unique<Member>(pool));
    REQUIRE(members.back()->start());
  }
  REQUIRE(pool->threads() == 1);
  control.hold();
  members[last]->client.askWarm(fakeJob(60 + last));
  REQUIRE(waitUntil([&] { return control.starts() == 1; }));
  std::vector<std::size_t> expected; // in turn after the one served last
  for (std::size_t i = 1; i < 4; ++i) {
    const std::size_t m = (last + i) % 4;
    if (m == leaver)
      continue;
    expected.push_back(m);
    members[m]->client.askWarm(fakeJob(70 + m));
  }
  if (last != leaver) {
    expected.push_back(last);
    members[last]->client.askWarm(fakeJob(70 + last));
  }
  stopOn(members[leaver]->executor, members[leaver]->client);
  control.open();
  const auto starts = static_cast<int>(expected.size()) + 1;
  REQUIRE(waitUntil([&] { return control.starts() == starts; }));
  const auto order = control.order();
  for (std::size_t i = 0; i < expected.size(); ++i)
    CHECK(order[i + 1] == tagOf(fakeJob(70 + expected[i]).key));
  CHECK(members[leaver]->client.touchedWhileOut.load() == 0u);
}

// ---- row 5: an instance may leave
// --------------------------------------------------------------

TEST_CASE("an instance may leave at any moment", "[p4-cch-008][threads]") {
  enum class State { Queued, Running, Waited, Undelivered, Restarted };
  constexpr int kRounds = 200;
  constexpr std::size_t kFrames =
      12'000; // 48 KB: LargeBlocks sees every block of samples and every buffer
  const unsigned cores = GENERATE(4u, 12u);
  const bool destroy =
      GENERATE(false, true); // stop(), or the executor's destructor
  CAPTURE(cores, destroy);
  const int threads = static_cast<int>(cores / 4);

  RenderControl control(kFrames);
  std::vector<std::unique_ptr<PoolClient>> graveyard;
  graveyard.reserve(2 * kRounds);
  std::vector<double> took;
  took.reserve(kRounds);
  auto pool = makePool(&control, cores);
  std::mt19937 rng(20'080'005u + cores + (destroy ? 1u : 0u));
  std::uint64_t id = 1;
  { // what is made once, on first use, is made before the count starts
    Member warm(pool);
    REQUIRE(warm.start());
    warm.client.ask(fakeJob(900'000));
    REQUIRE(waitUntil([&] { return warm.client.has(fakeJob(900'000).key); }));
  }
  REQUIRE(waitUntil([&] { return pool->stats().renderers == 0; }, 5s));
  const LargeBlocks blocks;
  const long before = LargeBlocks::live();

  for (int round = 0; round < kRounds; ++round) {
    const auto state = static_cast<State>(rng() % 5);
    CAPTURE(round, static_cast<int>(state));
    // A render of 100 ms or more: it ends by itself after 150 ms, so a stop()
    // that waits for it is slow and no more than that.
    control.hold(150ms);
    auto client =
        std::make_unique<PoolClient>(state == State::Undelivered ? 1 : 64);
    auto executor = std::make_unique<PooledExecutor>(pool);
    std::vector<std::unique_ptr<Member>>
        others; // destroyed before the control is opened again: fine
    const Opener opener{control};
    REQUIRE(startOn(*executor, *client));
    REQUIRE(pool->threads() == threads);
    const RenderJob job = fakeJob(id++);
    const auto companion = [&](const RenderJob &j) -> PoolClient & {
      others.push_back(std::make_unique<Member>(pool));
      REQUIRE(others.back()->start());
      others.back()->client.ask(j);
      return others.back()->client;
    };
    PoolClient *waitingFor = nullptr;
    switch (state) {
    case State::Queued:
      for (int i = 0; i < threads; ++i)
        companion(fakeJob(id++));
      REQUIRE(waitUntil([&] { return control.running() >= threads; }));
      client->ask(job);
      std::this_thread::sleep_for(std::chrono::milliseconds(rng() % 15));
      CHECK(client->taken.load() == 0u);
      break;
    case State::Running:
    case State::Restarted:
      client->ask(job);
      REQUIRE(waitUntil([&] { return control.began(job.key); }));
      break;
    case State::Waited:
      client->ask(job);
      REQUIRE(waitUntil([&] { return control.began(job.key); }));
      waitingFor = &companion(job);
      if (threads > 1)
        REQUIRE(waitUntil([&] { return waitingFor->taken.load() == 1u; }));
      std::this_thread::sleep_for(3ms);
      break;
    case State::Undelivered: {
      control.open();
      const RenderJob first = fakeJob(id++);
      client->ask(first);
      REQUIRE(waitUntil([&] { return client->made.load() == 1u; }));
      client->ask(job); // its render finds the queue full
      REQUIRE(waitUntil(
          [&] { return control.began(job.key) && control.running() == 0; }));
      std::this_thread::sleep_for(12ms);
      break;
    }
    }

    const auto begin = Clock::now();
    if (destroy)
      executor.reset();
    else
      executor->stop(*client);
    took.push_back(millisecondsSince(begin));
    client->served = false;
    client->forget();
    REQUIRE(took.back() < 100.0);
    CHECK(client->entries() == 0u);
    if (state == State::Running || state == State::Restarted ||
        state == State::Waited)
      REQUIRE(control.running() >= 1); // it returned while the render goes on

    if (state ==
        State::Restarted) { // prepare(): stop and start on the same object
      if (!executor)
        executor = std::make_unique<PooledExecutor>(pool);
      REQUIRE(startOn(*executor, *client));
      const bool asks = rng() % 2 == 0;
      const RenderJob next = fakeJob(id++);
      if (asks)
        client->ask(next);
      std::this_thread::sleep_for(std::chrono::milliseconds(rng() % 8));
      control.open();
      if (asks) {
        REQUIRE(waitUntil([&] { return client->has(next.key); }));
        CHECK(client->correct(next.key, kFrames));
      }
      REQUIRE(waitUntil([&] { return control.running() == 0; }));
      std::this_thread::sleep_for(12ms);
      client->drain();
      CHECK(client->find(job.key) ==
            nullptr); // nothing from before reaches the new registration
      CHECK(client->entries() == (asks ? 1u : 0u));
      stopOn(*executor, *client);
      client->forget();
    }
    // Half of them are destroyed at once, while the render still runs (ASan
    // sees a late touch); the others are kept and must stay untouched (every
    // build sees that).
    if (rng() % 2 == 0)
      client.reset();
    control.open();
    if (waitingFor != nullptr) {
      REQUIRE(waitUntil([&] { return waitingFor->has(job.key); }));
      CHECK(waitingFor->correct(job.key, kFrames));
      if (threads > 1)
        CHECK(control.countOf(job.key) == 1);
    }
    for (auto &other : others)
      CHECK(other->client.strayDone.load() == 0u);
    REQUIRE(waitUntil([&] { return control.running() == 0; }));
    if (client) {
      CHECK(client->strayDone.load() == 0u);
      CHECK(client->takenWhileOutstanding.load() == 0u);
      graveyard.push_back(std::move(client));
    }
  }

  CHECK(waitUntil([&] { return LargeBlocks::live() == before; },
                  5s)); // every block and buffer is gone
  // The workers free on their own time, and under a sanitizer the wait above
  // does not pace this: wait.
  CHECK(waitUntil([&] { return pool->stats().blocks == 0u; }, 5s));
  CHECK(pool->stats().clients == 0u);
  CHECK(waitUntil([&] { return pool->stats().renderers == 0; }, 5s));
  std::uint64_t touched = 0, stray = 0;
  std::size_t entries = 0;
  for (const auto &client : graveyard) {
    touched += client->touchedWhileOut.load();
    stray += client->strayDone.load();
    entries += client->entries();
  }
  CHECK(touched == 0u);
  CHECK(stray == 0u);
  CHECK(entries == 0u);
  std::sort(took.begin(), took.end());
  INFO("stop: median " << took[took.size() / 2] << " ms, longest "
                       << took.back() << " ms");
  if (plainBuild())
    CHECK(took.back() < 20.0);
}

TEST_CASE(
    "an instance may leave at any moment: release and destruction of an engine",
    "[p4-cch-008][threads]") {
  constexpr int kRounds =
      400; // 200 of release() with a new prepare(), 200 of destruction
  constexpr std::size_t kFrames = 12'000;
  const unsigned cores = GENERATE(4u, 12u);
  CAPTURE(cores);
  RenderControl control(kFrames);
  std::vector<double> released, destroyed;
  released.reserve(kRounds);
  destroyed.reserve(kRounds);
  auto pool = makePool(&control, cores);
  auto other = std::make_unique<Instance>(pool);
  auto leaver = std::make_unique<Instance>(pool);
  const Opener opener{control};
  REQUIRE(other->probe.served);
  REQUIRE(leaver->probe.served);
  std::mt19937 rng(20'080'015u + cores);

  for (int round = 0; round < kRounds; ++round) {
    const bool destroys = round % 2 == 1;
    const int note = 24 + static_cast<int>(rng() % 36);
    const Patch patch;
    const RenderKey key = patch.key(note);
    const bool shared =
        rng() % 2 == 0; // the other instance waits for the same key
    const bool finished =
        rng() % 4 ==
        0; // the render ends before the instance leaves, which takes no block
    const bool running =
        rng() % 2 == 0; // else it leaves at a random moment after the note
    CAPTURE(round, destroys, note, shared, finished, running);
    control.hold(150ms);
    if (finished)
      control.open();
    const int begun = control.starts();
    patch.apply(leaver->host);
    patch.apply(other->host);
    leaver->host.block(64, {noteAt(0, note)});
    if (finished) {
      REQUIRE(waitUntil(
          [&] { return control.starts() > begun && control.running() == 0; }));
      std::this_thread::sleep_for(std::chrono::milliseconds(rng() % 4));
    } else if (running) {
      REQUIRE(waitUntil([&] { return control.starts() > begun; }));
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(rng() % 15));
    }
    if (shared) {
      other->host.block(64, {noteAt(0, note)});
      std::this_thread::sleep_for(std::chrono::milliseconds(rng() % 12));
    }
    const bool underWay = running && !finished;
    const auto begin = Clock::now();
    if (destroys) {
      leaver.reset();
      destroyed.push_back(millisecondsSince(begin));
    } else {
      leaver->host.engine->release();
      released.push_back(millisecondsSince(begin));
    }
    REQUIRE(millisecondsSince(begin) < 100.0);
    if (underWay && !shared)
      REQUIRE(control.running() >= 1); // it did not wait for the render
    if (destroys) {
      leaver = std::make_unique<Instance>(pool);
    } else {
      REQUIRE(leaver->host.prepare(
          48000.0, 64)); // start() on the same object while the render runs
    }
    REQUIRE(leaver->probe.served);
    control.open();
    if (shared) {
      REQUIRE(arrive(*other, 1));
      const CachedRender *entry = other->probe.cache().find(key);
      REQUIRE(entry != nullptr);
      std::vector<float> wanted(kFrames);
      for (std::size_t i = 0; i < kFrames; ++i)
        wanted[i] = sampleOf(tagOf(key), i);
      CHECK(firstMismatch(samplesOf(*entry), wanted) == -1);
    }
    REQUIRE(waitUntil([&] { return control.running() == 0; }));
    for (int i = 0; i < 4; ++i) {
      std::this_thread::sleep_for(3ms);
      leaver->host.block(64);
    }
    REQUIRE(leaver->probe.cache().size() ==
            0u); // no render of the old registration arrives
    REQUIRE(other->host.prepare(48000.0, 64));
    REQUIRE(other->probe.served);
  }
  CHECK(pool->stats().clients == 2u);
  CHECK(waitUntil([&] { return pool->stats().blocks == 0u; }, 5s));
  std::sort(released.begin(), released.end());
  std::sort(destroyed.begin(), destroyed.end());
  INFO("longest release " << released.back() << " ms, longest destruction "
                          << destroyed.back() << " ms");
  if (plainBuild()) {
    CHECK(released.back() < 20.0);
    CHECK(destroyed.back() < 20.0);
  }
}

// ---- row 6: a failing render
// -------------------------------------------------------------------

TEST_CASE("a render that fails may be asked for again by all who waited",
          "[p4-cch-008][threads]") {
  const int how =
      GENERATE(1, 2, 3); // returns false, throws, runs out of memory
  CAPTURE(how);
  RenderControl control;
  auto pool = makePool(&control, 8);
  Member a(pool), b(pool), c(pool);
  const Opener opener{control};
  REQUIRE(a.start());
  REQUIRE(b.start());
  REQUIRE(c.start());
  const RenderJob job = fakeJob(61);
  control.outcome = how;
  control.hold();
  a.client.ask(job);
  REQUIRE(waitUntil([&] { return control.began(job.key); }));
  b.client.ask(job);
  REQUIRE(waitUntil([&] { return b.client.taken.load() == 1u; }));
  std::this_thread::sleep_for(10ms);
  control.open();
  REQUIRE(waitUntil([&] {
    return a.client.failed.load() == 1u && b.client.failed.load() == 1u;
  }));
  std::this_thread::sleep_for(20ms);
  a.client.drain();
  b.client.drain();
  CHECK(a.client.entries() == 0u);
  CHECK(b.client.entries() == 0u);
  CHECK(a.client.made.load() + b.client.made.load() == 0u);
  CHECK(control.starts() == 1); // nobody renders it again by itself
  CHECK(pool->stats().blocks == 0u);
  // The pool still serves, and the key may be asked for again.
  control.outcome = 0;
  c.client.ask(fakeJob(62));
  REQUIRE(waitUntil([&] { return c.client.has(fakeJob(62).key); }));
  a.client.ask(job);
  b.client.ask(job);
  REQUIRE(waitUntil(
      [&] { return a.client.has(job.key) && b.client.has(job.key); }));
  CHECK(a.client.correct(job.key, control.frames));
  CHECK(b.client.correct(job.key, control.frames));
  CHECK(control.countOf(job.key) == 2);
  CHECK(a.client.strayDone.load() + b.client.strayDone.load() == 0u);
}

TEST_CASE("a render that fails may be asked for again: no memory at each step "
          "after the render",
          "[p4-cch-008][threads]") {
  if (!plainBuild())
    SKIP("allocation failures cannot be injected under the sanitizers");
  RenderControl control;
  std::atomic<int> skip{-1};
  control.inRender = [](const RenderJob &) { km::test::failAllocation(0); };
  control.atEnd = [&] { // on the pool thread: the allocation after `skip` more
                        // ones fails, once
    const int n = skip.exchange(-1);
    km::test::failAllocation(n >= 0 ? 1u : 0u, n >= 0 ? n : 0);
  };
  auto pool = makePool(&control, 8);
  Member a(pool), b(pool);
  const Opener opener{control};
  // An armed failure that did not fire ends when its thread next asks a client
  // for a job, or renders: row 6 is about the steps from a render to its
  // delivery, not about memory that is missing later.
  const auto disarm = [] { km::test::failAllocation(0); };
  a.client.onPoll = disarm;
  b.client.onPoll = disarm;
  REQUIRE(a.start());
  REQUIRE(b.start());
  int roundsWithFailure = 0;
  for (int n = 0; n < 16; ++n) {
    CAPTURE(n);
    const RenderJob job = fakeJob(700 + static_cast<std::uint64_t>(n));
    const std::uint64_t doneA = a.client.made.load() + a.client.failed.load();
    const std::uint64_t doneB = b.client.made.load() + b.client.failed.load();
    const std::uint64_t failedBefore =
        a.client.failed.load() + b.client.failed.load();
    skip = n;
    control.hold();
    a.client.ask(job);
    REQUIRE(waitUntil([&] { return control.began(job.key); }));
    b.client.ask(job);
    REQUIRE(waitUntil([&] { return b.client.taken.load() > doneB; }));
    std::this_thread::sleep_for(5ms);
    control.open();
    // Everybody hears of the job: with the render, or that there is none.
    REQUIRE(waitUntil([&] {
      return a.client.made.load() + a.client.failed.load() > doneA &&
             b.client.made.load() + b.client.failed.load() > doneB;
    }));
    std::this_thread::sleep_for(20ms);
    for (Member *m : {&a, &b}) {
      m->client.drain();
      if (m->client.find(job.key) != nullptr)
        CHECK(m->client.correct(job.key, control.frames));
    }
    if (a.client.failed.load() + b.client.failed.load() > failedBefore ||
        a.client.find(job.key) == nullptr || b.client.find(job.key) == nullptr)
      ++roundsWithFailure;
    // No row is left behind: what is missing can be asked for again.
    if (a.client.find(job.key) == nullptr)
      a.client.ask(job);
    if (b.client.find(job.key) == nullptr)
      b.client.ask(job);
    REQUIRE(waitUntil(
        [&] { return a.client.has(job.key) && b.client.has(job.key); }));
    CHECK(a.client.correct(job.key, control.frames));
    CHECK(b.client.correct(job.key, control.frames));
    a.client.emptyCache();
    b.client.emptyCache();
    CHECK(waitUntil([&] { return pool->stats().blocks == 0u; }, 5s));
  }
  CHECK(roundsWithFailure >= 2); // the block of samples and an entry at least
}

// ---- row 7: lifetime
// ---------------------------------------------------------------------------

TEST_CASE("the pool ends with its last instance and starts again",
          "[p4-cch-008][threads]") {
  const int expected =
      std::max(1, static_cast<int>(std::thread::hardware_concurrency() / 4));
  const int baseline = settledThreads();
  {
    const PooledExecutor a, b, c; // never started
    CHECK(processThreads() == baseline);
  }
  CHECK(processThreads() == baseline);
  {
    std::array<PoolClient, 6> clients;
    std::array<PooledExecutor, 5> executors;
    REQUIRE(startOn(executors[0], clients[0]));
    CHECK(threadsBecome(baseline + expected));
    for (std::size_t i = 1; i < executors.size(); ++i)
      REQUIRE(startOn(executors[i], clients[i]));
    std::this_thread::sleep_for(30ms);
    CHECK(processThreads() == baseline + expected); // one pool for all
    CHECK(executors[0].start(clients[0]));          // served already
    CHECK_FALSE(executors[0].start(clients[5]));    // one client per executor
    {
      const auto pool = RenderPool::shared();
      CHECK(pool.get() == RenderPool::shared().get());
      CHECK(pool->threads() == expected);
      CHECK(pool->stats().clients == executors.size());
      CHECK_FALSE(pool->add(clients[0]));
      CHECK(pool->add(clients[5]));
      pool->remove(clients[5]);
      CHECK(pool->stats().clients == executors.size());
    }
    for (std::size_t i = 0; i < executors.size(); ++i)
      stopOn(executors[i], clients[i]);
    std::this_thread::sleep_for(30ms);
    CHECK(processThreads() ==
          baseline +
              expected); // an executor keeps the pool until it is destroyed
  }
  REQUIRE(threadsBecome(baseline));

  const RenderJob job = Patch{0.05f}.job();
  std::mt19937 rng(20'080'007u);
  std::atomic<int> notServed{0}, notRendered{0};
  struct Own { // the executor goes first and stops its client
    PoolClient client;
    PooledExecutor executor;
  };
  const auto round = [&](int number) {
    std::atomic<int> built{0};
    std::atomic<bool> go{false};
    const auto wait = [&go] {
      while (!go.load())
        std::this_thread::yield();
    };
    // Makes one to five executors, waits, and destroys them all at once.
    const auto churn = [&](std::uint32_t seed) {
      std::minstd_rand random(seed);
      std::vector<std::unique_ptr<Own>> owners;
      for (auto n = 1 + random() % 5; n > 0; --n) {
        owners.push_back(
            std::make_unique<Own>()); // default executor: RenderPool::shared()
        if (!startOn(owners.back()->executor, owners.back()->client))
          ++notServed;
        if (random() % 3 == 0)
          owners.back()->client.ask(
              job); // destroyed with a job waiting or running
      }
      ++built;
      wait();
    };
    const auto spin = std::chrono::microseconds(rng() % 300);
    std::thread x(churn, static_cast<std::uint32_t>(rng()));
    std::thread y(churn, static_cast<std::uint32_t>(rng()));
    std::thread z([&] {
      wait();
      const auto until =
          Clock::now() +
          spin; // before the last one is joined, while it is, or after
      while (Clock::now() < until)
        std::this_thread::yield();
      Own own;
      if (!startOn(own.executor, own.client)) {
        ++notServed;
        return;
      }
      if (number % 4 != 0)
        return;
      own.client.ask(job);
      if (!waitUntil([&] { return own.client.has(job.key); }, 10s))
        ++notRendered;
    });
    while (built.load() < 2)
      std::this_thread::yield();
    go.store(true);
    x.join();
    y.join();
    z.join();
  };
  round(0); // one first: what the library makes once
  REQUIRE(notServed.load() == 0);
  for (int i = 1; i < 20; ++i)
    round(i);
  REQUIRE(threadsBecome(baseline));
  const auto heap = heapInUse();
  for (int i = 0; i < 200; ++i) {
    round(i);
    REQUIRE(notServed.load() == 0);
    REQUIRE(notRendered.load() == 0);
  }
  CHECK(threadsBecome(baseline));
  if (heap)
    CHECK(*heapInUse() - *heap < 512 * 1024);
}

// ---- row 8: module unload
// ----------------------------------------------------------------------

TEST_CASE("the built plugin can be unloaded", "[p4-cch-008][threads]") {
  const char *const path = KM_POOL_MODULE_PATH;
  const int baseline = settledThreads();
  {
    // Control: with an engine that no pool serves the library loads and
    // unloads.
    Module module;
    REQUIRE(module.open(path));
    void *const touch = module.symbol("km_pool_module_touch");
    REQUIRE(touch != nullptr);
    REQUIRE(callOnOwnThread(touch) == 0);
    REQUIRE(threadsBecome(baseline));
    REQUIRE(module.close());
    REQUIRE_FALSE(Module::resident(path));
  }
  const auto begin = Clock::now();
  for (int round = 0; round < 20; ++round) {
    CAPTURE(round);
    Module module;
    REQUIRE(module.open(path));
    void *const run = module.symbol("km_pool_module_run");
    REQUIRE(run != nullptr);
    const int result = callOnOwnThread(run);
    const bool quiet = threadsBecome(baseline);
    REQUIRE(quiet); // no thread left inside: only then may the library go
    REQUIRE(module.close());
    REQUIRE_FALSE(Module::resident(path));
    INFO("1: no pool served the engines, 2: no hit, 3: a silent hit, 4: an "
         "exception");
    REQUIRE(result == 0);
  }
  if (plainBuild())
    CHECK(millisecondsSince(begin) < 10'000.0);
}

// ---- row 9: no thread
// --------------------------------------------------------------------------

TEST_CASE("without threads the plugin plays live", "[p4-cch-008][threads]") {
  const int how = GENERATE(0, 1);
  CAPTURE(how);
  const Patch patch;
  std::vector<km::test::Midi> notes;
  for (int i = 0; i < 6; ++i)
    notes.push_back(km::test::noteOn(i * 5000, i % 2 == 0 ? 29 : 31));
  std::vector<float> want;
  {
    EngineHost plain(split::kSr, 64);
    patch.apply(plain);
    want = plain.render(40'000, notes, km::test::Chunking::of(64));
    REQUIRE(km::test::largest(want) > 0.05f);
  }

  std::atomic<int> asked{0};
  auto pool = makePool(nullptr, 16, 30s, [&] {
    ++asked;
    if (how == 0)
      throw std::system_error(
          std::make_error_code(std::errc::resource_unavailable_try_again));
    throw std::bad_alloc();
  });
  {
    Instance instance(pool);
    CHECK(asked.load() >= 1);
    CHECK_FALSE(instance.probe.served);
    CHECK(pool->threads() == 0);
    PoolClient client;
    PooledExecutor executor(pool);
    CHECK_FALSE(startOn(executor, client));
    CHECK_FALSE(pool->add(client));
    CHECK(pool->stats().clients == 0u);
    patch.apply(instance.host);
    for (int repeat = 0; repeat < 2; ++repeat) {
      CHECK(firstMismatch(
                instance.host.render(40'000, notes, km::test::Chunking::of(64)),
                want) == -1);
      instance.host.engine->reset();
      std::this_thread::sleep_for(30ms);
    }
    CHECK(instance.host.engine->cacheHits() == 0u);
    CHECK(instance.host.engine->jobsPosted() == 0u);
  }

  // Some threads only: the pool runs with those.
  std::atomic<int> calls{0}, allowed{0};
  RenderControl control;
  auto partly = makePool(&control, 16, 30s, [&] {
    const int n = ++calls;
    if (n == 2 || n == 4)
      throw std::system_error(
          std::make_error_code(std::errc::resource_unavailable_try_again));
    ++allowed;
  });
  Member member(partly);
  const Opener opener{control};
  REQUIRE(member.start());
  CHECK(allowed.load() >= 1);
  CHECK(partly->threads() == allowed.load());
  member.client.ask(fakeJob(91));
  REQUIRE(waitUntil([&] { return member.client.has(fakeJob(91).key); }));
  CHECK(member.client.correct(fakeJob(91).key, control.frames));
}

// ---- row 10: memory
// ----------------------------------------------------------------------------

namespace {

constexpr int kShared = 12;

struct Holding {
  long large = 0;      ///< blocks of 40 KB and more
  long long bytes = 0; ///< heap, where it can be read
  std::uint64_t renders = 0;
};

/// `instances` engines play the same twelve kicks; what they hold afterwards,
/// the renderers freed.
Holding holdingOf(int instances, const Patch &patch,
                  const std::vector<Product> &products) {
  auto pool = makePool(nullptr, 8, 1ms);
  std::vector<std::unique_ptr<Instance>> all;
  for (int i = 0; i < instances; ++i) {
    all.push_back(std::make_unique<Instance>(pool));
    REQUIRE(all.back()->probe.served);
    patch.apply(all.back()->host);
    all.back()->host.block(64);
  }
  const auto heap = heapInUse();
  const LargeBlocks blocks;
  const long before = LargeBlocks::live();
  // For each kick half the instances, in a random order, ask at once and the
  // rest only when it is made: the late ones share it too, though no render is
  // under way any more.
  std::mt19937 rng(10'080'025u);
  std::vector<std::size_t> order(all.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  for (int n = 0; n < kShared; ++n) {
    std::shuffle(order.begin(), order.end(), rng);
    const std::size_t early = (order.size() + 1) / 2;
    for (const auto &[from, to] :
         {std::pair{std::size_t{0}, early}, std::pair{early, order.size()}}) {
      for (std::size_t k = from; k < to; ++k)
        all[order[k]]->host.block(64, {noteAt(0, 24 + n)});
      for (std::size_t k = from; k < to; ++k)
        REQUIRE(arrive(*all[order[k]], static_cast<std::size_t>(n) + 1));
    }
  }
  REQUIRE(waitUntil([&] { return pool->stats().renderers == 0; }));
  Holding held;
  held.large = LargeBlocks::live() - before;
  if (heap)
    held.bytes = *heapInUse() - *heap;
  held.renders = pool->stats().renders;
  CHECK(pool->stats().blocks == static_cast<std::size_t>(kShared));
  for (int n = 0; n < kShared; ++n) {
    CAPTURE(instances, n);
    const RenderKey key = patch.key(24 + n);
    const CachedRender *first = all.front()->probe.cache().find(key);
    REQUIRE(first != nullptr);
    CHECK(firstMismatch(samplesOf(*first),
                        products[static_cast<std::size_t>(n)].samples) == -1);
    for (auto &i : all) {
      const CachedRender *entry = i->probe.cache().find(key);
      REQUIRE(entry != nullptr);
      REQUIRE(entry->samples() == first->samples());
    }
  }
  const Product &p = products.front();
  const auto hits = all.back()->host.engine->cacheHits();
  auto out = all.back()->host.block(64, {noteAt(0, 24)});
  while (out.size() < p.samples.size() + 512) {
    const auto part = all.back()->host.block(64);
    out.insert(out.end(), part.begin(), part.end());
  }
  CHECK(all.back()->host.engine->cacheHits() == hits + 1);
  const auto want =
      km::test::cached::hitOracle(p, static_cast<float>(p.report.playbackGain),
                                  static_cast<std::int64_t>(out.size()));
  std::size_t different = 0;
  for (std::size_t i = 0; i < out.size(); ++i)
    if (!(out[i] == want[i]))
      ++different; // a NaN is different too
  CHECK(different == 0u);
  return held;
}

} // namespace

TEST_CASE("twenty instances share what they play", "[p4-cch-008][threads]") {
  const Patch patch{1.0f};
  std::vector<Product> products;
  std::size_t sampleBytes = 0;
  for (int n = 0; n < kShared; ++n) {
    products.push_back(patch.product(24 + n));
    sampleBytes += products.back().samples.size() * sizeof(float);
  }
  REQUIRE(sampleBytes >= static_cast<std::size_t>(kShared) * 100'000);
  const Holding one = holdingOf(1, patch, products);
  const Holding twenty = holdingOf(20, patch, products);
  CHECK(one.renders == static_cast<std::uint64_t>(kShared));
  CHECK(twenty.renders == static_cast<std::uint64_t>(kShared));
  if (!plainBuild())
    return;
  CHECK(one.large >= kShared);
  CHECK(twenty.large == one.large); // not one block of samples more
  if (heapInUse()) {
    // An instance's own entries (key and list link) are no samples: they come
    // on top.
    const auto entries = static_cast<long long>(
        19 * kShared * (CachedRender::bytesFor(0, 1) + 256));
    INFO("one " << one.bytes << ", twenty " << twenty.bytes << ", samples "
                << sampleBytes);
    CHECK(one.bytes >= static_cast<long long>(sampleBytes));
    CHECK(twenty.bytes - one.bytes <=
          static_cast<long long>(sampleBytes / 10) + entries);
  }
}

TEST_CASE("twenty instances share what they play: one instance at 192 kHz "
          "holds no renderer",
          "[p4-cch-008][threads]") {
  if (!heapInUse())
    SKIP("needs mallinfo2 of the GNU C library without a sanitizer");
  constexpr double kHigh = 192000.0;
  const Patch patch{2.37f}; // the longest kick that is cached
  static_cast<void>(patch.product(29, kHigh)); // tables that are made once
  std::uint64_t next = 0;
  // The renderer is made by one real render; the rest of the cache is filled
  // from the audio side.
  const auto fillUp = [&](EngineHost &h, Probe &probe) {
    patch.apply(h);
    h.block(64, {noteAt(0, 29)});
    REQUIRE(h.engine->jobsPosted() == 1u);
    REQUIRE(waitUntil([&] {
      h.block(512);
      return probe.cache().size() >= 1u;
    }));
    REQUIRE(toIdle(h));
    fill(probe.cache(), 100'000, next);
    REQUIRE(probe.cache().bytesUsed() >
            probe.cache().capBytes() - CachedRender::bytesFor(100'000, 1));
  };
  long long today = 0, pooled = 0;
  {
    const auto before = *heapInUse();
    InstanceRenderThread thread;
    Probe probe(thread);
    EngineHost h(kHigh, 512, &probe);
    REQUIRE(probe.served);
    fillUp(h, probe);
    today = *heapInUse() - before;
  }
  {
    const auto before = *heapInUse();
    auto pool = makePool(nullptr, 8, 1ms);
    Instance instance(pool, kHigh, 512);
    REQUIRE(instance.probe.served);
    fillUp(instance.host, instance.probe);
    REQUIRE(waitUntil([&] { return pool->stats().renderers == 0; }));
    pooled = *heapInUse() - before;
  }
  INFO("today " << today << " bytes, on the pool " << pooled << " bytes");
  CHECK(today > 30'000'000);
  CHECK(pooled + 15'000'000 <= today);
}

// ---- row 11: the scratch is given back
// ---------------------------------------------------------

TEST_CASE("an idle thread keeps no renderer", "[p4-cch-008][threads]") {
  CHECK(RenderPool::Options{}.keepRenderer == 30s);
  constexpr std::size_t kFrames = 5'000'000; // a buffer of 20 MB

  SECTION("400 ms injected: the leader and a sleeping thread") {
    RenderControl control(kFrames);
    auto pool = makePool(&control, 8, 400ms);
    Member a(pool), b(pool);
    const Opener opener{control};
    REQUIRE(a.start());
    REQUIRE(b.start());
    const LargeBlocks blocks;
    const long before = LargeBlocks::live();
    control.hold();
    a.client.ask(fakeJob(111));
    b.client.ask(fakeJob(112));
    REQUIRE(waitUntil(
        [&] { return control.running() == 2; })); // one buffer in each thread
    control.open();
    REQUIRE(waitUntil([&] {
      return a.client.has(fakeJob(111).key) && b.client.has(fakeJob(112).key);
    }));
    a.client.emptyCache();
    b.client.emptyCache();
    CHECK(pool->stats().blocks == 0u);
    const auto ended = control.lastEnd();
    std::this_thread::sleep_until(ended + 200ms);
    const int holding = pool->stats().renderers;
    const long live = LargeBlocks::live();
    if (Clock::now() <
        ended +
            390ms) { // else this thread overslept and the figures say nothing
      CHECK(holding == 2);
      if (plainBuild())
        CHECK(live >= before + 2);
    }
    std::this_thread::sleep_until(ended + 800ms);
    CHECK(pool->stats().renderers == 0);
    CHECK(LargeBlocks::live() == before);
    CHECK(pool->stats().clients == 2u);
  }
  SECTION("a thread that keeps getting jobs keeps it") {
    RenderControl control;
    auto pool = makePool(&control, 4, 400ms);
    Member a(pool);
    REQUIRE(a.start());
    for (std::uint64_t i = 0; i < 10; ++i) {
      a.client.ask(fakeJob(120 + i));
      REQUIRE(waitUntil([&] { return a.client.has(fakeJob(120 + i).key); }));
      std::this_thread::sleep_for(100ms);
      CHECK(pool->stats().renderers == 1);
    }
    CHECK(waitUntil([&] { return pool->stats().renderers == 0; }, 2s));
  }
  SECTION("at once when the last client leaves") {
    RenderControl control(kFrames);
    auto pool = makePool(&control, 8);
    Member a(pool);
    REQUIRE(a.start());
    const LargeBlocks blocks;
    const long before = LargeBlocks::live();
    a.client.ask(fakeJob(131));
    REQUIRE(waitUntil([&] { return a.client.has(fakeJob(131).key); }));
    CHECK(pool->stats().renderers == 1);
    stopOn(a.executor, a.client);
    CHECK(waitUntil(
        [&] {
          return pool->stats().renderers == 0 && LargeBlocks::live() == before;
        },
        500ms));
  }
  SECTION("the pool's own renderer is freed, not only counted") {
    auto pool = makePool(nullptr, 4, 400ms);
    Member a(pool);
    REQUIRE(a.start());
    const Patch longest{2.37f};
    static_cast<void>(
        longest.product(29, 192000.0)); // tables that are made once
    const RenderJob job = longest.job(29, 192000.0);
    const auto before = heapInUse();
    a.client.ask(job);
    REQUIRE(waitUntil([&] { return a.client.has(job.key); }));
    const auto ended = Clock::now();
    a.client.emptyCache();
    CHECK(pool->stats().renderers == 1);
    if (before)
      CHECK(*heapInUse() - *before > 10'000'000);
    std::this_thread::sleep_until(ended + 800ms);
    CHECK(pool->stats().renderers == 0);
    if (before)
      CHECK(*heapInUse() - *before < 1'000'000);
  }
}

// ---- row 12: idle cost
// -------------------------------------------------------------------------

using km::test::IdleCost;
using km::test::idleCost;
using km::test::kIdleShare;
using km::test::kMostPollsPerMs;

TEST_CASE("what an idle poll may cost, with and without a reference machine",
          "[p4-cch-008]") {
  const auto fits = [](double leader, double sleeper, bool reportOnly) {
    return idleCost(leader / 100.0, sleeper / 100.0, reportOnly).used() < 1.0;
  };
  // Percent of a core. The Windows runner on e3fb27e: 0.0513 over a sleeper of 0.0375.
  CHECK(fits(0.0513, 0.0375, true));
  CHECK_FALSE(fits(0.0513, 0.0375, false));
  CHECK(fits(0.0499, 0.0375, false));
  // The condition variable that D-420 replaced added 0.026 to 0.040 there.
  CHECK_FALSE(fits(0.0375 + 0.026, 0.0375, true));
  CHECK_FALSE(fits(0.010 + 0.026, 0.010, true));
  // Every one of twenty instances wakes, or the wait is a tenth.
  CHECK_FALSE(fits(20 * 0.0375, 0.0375, true));
  CHECK_FALSE(fits(10 * 0.0375, 0.0375, true));
  for (const bool reportOnly : {false, true}) { // a sleeper over the budget: as before
    CHECK(fits(0.148, 0.165, reportOnly));
    CHECK(fits(0.149, 0.100, reportOnly));
    CHECK_FALSE(fits(0.151, 0.100, reportOnly));
    CHECK_FALSE(fits(std::nan(""), 0.0375, reportOnly));
    CHECK_FALSE(fits(0.03, std::nan(""), reportOnly));
  }
}

TEST_CASE("which attempts of the idle case compare one instance with twenty",
          "[p4-cch-008]") {
  // Wakes per s: twenty, a sleeper alone, the sleepers beside one and twenty.
  CHECK(IdleRates{74, 74, 74, 75}.comparable());
  CHECK(IdleRates{99, 90, 99, 90}.comparable()); // just under 10 percent
  // The machine woke late in one of the two windows. Windows on 1dd3a84 counted
  // 132 passes against 149, macOS on 6bc1acc 149 against 173. The sleepers'
  // rates are assumed to be those of the pools: neither run had a sleeper there.
  CHECK_FALSE(IdleRates{74.4, 74.1, 66, 74.4}.comparable());
  CHECK_FALSE(IdleRates{82, 75.4, 71, 82}.comparable());
  CHECK_FALSE(IdleRates{75, 75, 75, 60}.comparable());
  // As before: the twenty or the sleeper alone woke at another rate.
  CHECK_FALSE(IdleRates{90, 75, 75, 75}.comparable());
  CHECK_FALSE(IdleRates{75, 90, 75, 75}.comparable());
  // Nobody woke, or no reading.
  CHECK_FALSE(IdleRates{0, 0, 0, 0}.comparable());
  CHECK_FALSE(IdleRates{75, 75, 75, 0}.comparable());
  CHECK_FALSE(IdleRates{75, 75, std::nan(""), 75}.comparable());
}

TEST_CASE("twenty idle instances cost one poll", "[p4-cch-008][perf]") {
  (void)km::bench::threadCpuMs(); // calibrates once (Windows) on this thread
  constexpr int kAttempts = 5;
  const bool reportOnly = km::bench::reportOnly(
      km::test::envValue("KM_BENCH_REPORT_ONLY").c_str());
  double judged = 1.0; // of its limit, the best attempt
  IdleCost cost;
  int attempts = 0, compared = 0;
  IdleBeside single, all; // for the counts
  const IdlePool &one = single.pool, &many = all.pool;
  IdlePool twenty; // for the cost: nobody beside it
  IdleWindow control;
  while (attempts < kAttempts && !(judged < 1.0)) {
    ++attempts;
    single = measureBeside(1);
    all = measureBeside(20);
    twenty = measureIdle(20);
    control = measureControl();
    const double scale =
        control.rate() > 0.0
            ? std::min(1.0, twenty.leader.rate() / control.rate())
            : 1.0;
    cost = idleCost(twenty.leader.share(), control.share() * scale, reportOnly);
    const IdleRates rates{twenty.leader.rate(), control.rate(),
                          single.sleeper.rate(), all.sleeper.rate()};
    const bool comparable = rates.comparable();
    const auto print = [&](const char *name, double rate) {
      std::cout << "KM_READING pool_idle_attempt_" << name << "_" << attempts
                << " " << rate * 1000.0 << " per s none" << std::endl;
    };
    print("one", one.leader.rate());
    print("beside_one", rates.besideOne);
    print("twenty", many.leader.rate());
    print("beside_twenty", rates.besideTwenty);
    print("twenty_alone", rates.twenty);
    print("sleeper_alone", rates.alone);
    compared += comparable ? 1 : 0;
    if (comparable && cost.used() < judged)
      judged = cost.used();
    if (!plainBuild())
      break;
  }
  std::cout << "KM_READING pool_idle_calls_1 " << one.calls << " calls min 40"
            << "\nKM_READING pool_idle_calls_20 " << many.calls
            << " calls min 40" << "\nKM_READING pool_idle_leader_1 "
            << one.leader.share() * 100.0 << " percent none"
            << "\nKM_READING pool_idle_leader " << twenty.leader.share() * 100.0
            << " percent " << (reportOnly ? "reported, on the reference machine max " : "max ")
            << kIdleShare * 100.0 << "\nKM_READING pool_idle_added " << cost.added * 100.0
            << " percent max " << cost.addedLimit * 100.0
            << "\nKM_READING pool_idle_sleeper " << control.share() * 100.0
            << " percent none" << "\nKM_READING pool_idle_wake_1 "
            << one.leader.wakeUs() << " us none"
            << "\nKM_READING pool_idle_wake " << twenty.leader.wakeUs()
            << " us none" << "\nKM_READING pool_idle_sleeper_wake "
            << control.wakeUs() << " us none" << "\nKM_READING pool_idle_rate "
            << twenty.leader.rate() * 1000.0 << " per s max "
            << kMostPollsPerMs * 1000.0 << "\nKM_READING pool_idle_sleeper_rate "
            << control.rate() * 1000.0 << " per s none"
            << "\nKM_READING pool_idle_compared " << compared
            << " attempts min 1" << "\nKM_READING pool_idle_process "
            << twenty.processShare * 100.0 << " percent none"
            << "\nKM_READING pool_idle_attempts " << attempts
            << " attempts max " << kAttempts << std::endl;
  if (plainBuild()) { // not judged: whether this scatters less is to be seen in CI
    for (int i = 1; i <= 3; ++i) {
      const IdleBeside a = measureBeside(1), b = measureBeside(20);
      std::cout << "KM_READING pool_idle_beside_1_" << i << " " << a.addedUs()
                << " us none" << "\nKM_READING pool_idle_beside_20_" << i << " "
                << b.addedUs() << " us none"
                << "\nKM_READING pool_idle_beside_percent_" << i << " "
                << b.addedPercent() << " percent none" << std::endl;
    }
    // The reading that Amendment 6 of the contract needs, taken on the pool as
    // it is: it has to agree with the one above before the pool is changed.
    for (int i = 1; i <= 3; ++i) {
      const IdleBeside a = measureBeside(1, ReadAt::Pass),
                       b = measureBeside(20, ReadAt::Pass);
      std::cout << "KM_READING pool_idle_pass_1_" << i << " " << a.addedUs()
                << " us none" << "\nKM_READING pool_idle_pass_20_" << i << " "
                << b.addedUs() << " us none"
                << "\nKM_READING pool_idle_pass_percent_" << i << " "
                << b.addedPercent() << " percent none" << std::endl;
    }
  }
  const auto alike = [](std::uint64_t a, std::uint64_t b) {
    const auto x = static_cast<double>(a), y = static_cast<double>(b);
    return std::abs(x - y) <= 0.1 * std::max(x, y);
  };
  for (const IdlePool *pool :
       std::initializer_list<const IdlePool *>{&one, &many, &twenty}) {
    REQUIRE(pool->calls >= 40u);
    CHECK(alike(pool->polls, pool->calls)); // one pass asks every client once
    CHECK(alike(pool->fewest, pool->calls));
    CHECK(pool->otherCalls == 0u); // one thread polls, the other three sleep
    CHECK(pool->leader.rate() <= kMostPollsPerMs);
  }
  CHECK(alike(one.calls, many.calls));
  CHECK(alike(one.polls, many.polls));
  if (plainBuild()) {
    CHECK(compared >= 1);
    CHECK(judged < 1.0);
    CHECK(twenty.processShare - twenty.leader.share() <
          0.01); // nobody else spins
  }
}

// T5 of Amendment 6: row 12 with engines. The stand-ins of the case above cost
// less than an engine does; this is the case that counts.
namespace {

/// The host's audio thread: a silent block for every engine each 10 ms, then
/// the pre-warm step that the preset loader takes after a block.
class SilentHost {
public:
  explicit SilentHost(std::vector<std::unique_ptr<Instance>> &instances)
      : instances_(instances), stored_(instances.size()),
        thread_([this] { run(); }) {}
  ~SilentHost() { stop(); }
  /// From here on the caller is the audio thread.
  void stop() {
    run_ = false;
    if (thread_.joinable())
      thread_.join();
  }
  SilentHost(const SilentHost &) = delete;
  SilentHost &operator=(const SilentHost &) = delete;
  [[nodiscard]] std::size_t fewestStored() const {
    std::size_t fewest = stored_.empty() ? 0 : stored_.front().load();
    for (const auto &n : stored_)
      fewest = std::min(fewest, n.load());
    return fewest;
  }
  /// What this thread has spent, as of its last round.
  [[nodiscard]] double cpuMs() const { return cpu_.load(); }
  [[nodiscard]] std::uint64_t rounds() const { return rounds_.load(); }

private:
  void run() {
    (void)km::bench::threadCpuMs();
    while (run_.load()) {
      for (std::size_t i = 0; i < instances_.size(); ++i) {
        EngineHost &h = instances_[i]->host;
        h.block(64);
        {
          const km::test::AudioThreadScope audio;
          (void)h.engine->prewarm(false);
        }
        stored_[i].store(instances_[i]->probe.cache().size());
      }
      cpu_.store(km::bench::threadCpuMs());
      ++rounds_;
      std::this_thread::sleep_for(10ms);
    }
  }

  std::vector<std::unique_ptr<Instance>> &instances_;
  std::vector<std::atomic<std::size_t>> stored_;
  std::atomic<double> cpu_{0.0};
  std::atomic<std::uint64_t> rounds_{0};
  std::atomic<bool> run_{true};
  std::thread thread_;
};

} // namespace

TEST_CASE("twenty idle engines cost one poll", "[p4-cch-008][perf]") {
  (void)km::bench::threadCpuMs();
  constexpr int kEngines = 20, kAttempts = 5;
  const bool reportOnly =
      km::bench::reportOnly(km::test::envValue("KM_BENCH_REPORT_ONLY").c_str());

  std::mutex mutex;
  std::atomic<bool> counting{false};
  std::atomic<std::thread::id> leader{};
  std::atomic<std::uint64_t> passes{0}, otherPasses{0};
  IdleWindow window;
  auto pool = makePool(nullptr, 16, 30s, {}, [&] {
    ++passes;
    if (!counting.load(std::memory_order_acquire))
      return;
    const auto me = std::this_thread::get_id();
    std::thread::id seen{};
    if (!leader.compare_exchange_strong(seen, me) && seen != me) {
      ++otherPasses;
      return;
    }
    const std::lock_guard lock(mutex);
    if (counting.load())
      window.sample();
  });
  std::vector<std::unique_ptr<Instance>> engines;
  for (int i = 0; i < kEngines; ++i) {
    engines.push_back(std::make_unique<Instance>(pool));
    REQUIRE(engines.back()->probe.served);
    engines.back()->probe.clock(passes);
    engines.back()->host.setInternal("voice.length", 0.25f);
  }
  REQUIRE(pool->threads() == 4);
  const auto calls = [&] {
    std::uint64_t sum = 0;
    for (const auto &i : engines)
      sum += i->probe.calls();
    return sum;
  };
  SilentHost host(engines);
  // The pre-warm of every engine is done.
  REQUIRE(waitUntil([&] { return host.fewestStored() >= 12u; }));
  // Past the punctual waits: 120 of them, about 1.3 s.
  const std::uint64_t done = passes.load();
  REQUIRE(waitUntil([&] { return passes.load() >= done + 160u; }));

  double judged = 1.0;
  IdleCost cost;
  int attempts = 0, compared = 0;
  std::uint64_t asked = 0, fewestPasses = 0, blocks = 0;
  double processShare = 0.0, hostShare = 0.0;
  IdleWindow leading, control;
  while (attempts < kAttempts && !(judged < 1.0)) {
    ++attempts;
    {
      const std::lock_guard lock(mutex);
      window = IdleWindow{};
      leader = std::thread::id{};
    }
    const std::uint64_t before = calls(), roundsBefore = host.rounds();
    const double hostCpu = host.cpuMs(), cpu = processCpuMs();
    const auto begin = Clock::now();
    counting = true;
    std::this_thread::sleep_for(2000ms);
    const double elapsed = millisecondsSince(begin);
    processShare = (processCpuMs() - cpu) / elapsed;
    hostShare = (host.cpuMs() - hostCpu) / elapsed;
    {
      const std::lock_guard lock(mutex);
      counting = false;
      leading = window;
    }
    asked += calls() - before;
    blocks = host.rounds() - roundsBefore;
    fewestPasses =
        attempts == 1 ? leading.calls : std::min(fewestPasses, leading.calls);
    control = measureControl();
    const double scale = control.rate() > 0.0
                             ? std::min(1.0, leading.rate() / control.rate())
                             : 1.0;
    cost = idleCost(leading.share(), control.share() * scale, reportOnly);
    const bool comparable = std::abs(leading.rate() - control.rate()) <=
                            0.1 * std::max(leading.rate(), control.rate());
    compared += comparable ? 1 : 0;
    if (comparable && cost.used() < judged)
      judged = cost.used();
    if (!plainBuild())
      break;
  }
  std::cout << "KM_READING pool_idle_engines_calls " << asked << " calls max 0"
            << "\nKM_READING pool_idle_engines_passes " << fewestPasses
            << " passes min 40" << "\nKM_READING pool_idle_engines_leader "
            << leading.share() * 100.0 << " percent "
            << (reportOnly ? "reported, on the reference machine max " : "max ")
            << kIdleShare * 100.0 << "\nKM_READING pool_idle_engines_added "
            << cost.added * 100.0 << " percent max " << cost.addedLimit * 100.0
            << "\nKM_READING pool_idle_engines_sleeper "
            << control.share() * 100.0 << " percent none"
            << "\nKM_READING pool_idle_engines_wake " << leading.wakeUs()
            << " us none" << "\nKM_READING pool_idle_engines_rate "
            << leading.rate() * 1000.0 << " per s max "
            << kMostPollsPerMs * 1000.0
            << "\nKM_READING pool_idle_engines_compared " << compared
            << " attempts min 1" << "\nKM_READING pool_idle_engines_process "
            << processShare * 100.0 << " percent none"
            << "\nKM_READING pool_idle_engines_host " << hostShare * 100.0
            << " percent none" << "\nKM_READING pool_idle_engines_attempts "
            << attempts << " attempts max " << kAttempts << std::endl;
  CHECK(asked == 0u);   // no call of any kind in the windows
  CHECK(blocks >= 40u); // the blocks went on
  CHECK(fewestPasses >= 40u);
  CHECK(otherPasses.load() == 0u); // one thread polls
  CHECK(leading.rate() <= kMostPollsPerMs);
  if (plainBuild()) {
    CHECK(compared >= 1);
    CHECK(judged < 1.0);
    CHECK(processShare - leading.share() - hostShare <
          0.01); // nobody else spins
  }
  // One note played after the windows, one that no pre-warm made, is taken in
  // the next pass.
  host.stop();
  Instance &first = *engines.front();
  const std::uint64_t posted = first.host.engine->jobsPosted();
  const int taken = first.probe.taken();
  first.host.block(64, {noteAt(0, 40)});
  const std::uint64_t stored = passes.load();
  REQUIRE(first.host.engine->jobsPosted() == posted + 1);
  REQUIRE(waitUntil([&] { return first.probe.taken() == taken + 1; }, 5s));
  CHECK(first.probe.takenAt() <= stored + 1);
}

// ---- row 13: the audio thread
// ------------------------------------------------------------------

TEST_CASE("hits, misses and evictions on the pool allocate and free nothing on "
          "the audio thread",
          "[p4-cch-008][threads]") {
  const Patch patch;
  auto pool = makePool(nullptr, 8);
  auto a = std::make_unique<Instance>(pool),
       b = std::make_unique<Instance>(pool);
  REQUIRE(a->probe.served);
  REQUIRE(b->probe.served);
  patch.apply(a->host);
  patch.apply(b->host);
  const long allocations = km::test::audioThreadAllocations();
  const long frees = km::test::audioThreadDeallocations();
  const auto warmBoth = [&](int note) {
    for (Instance *i : {a.get(), b.get()})
      i->host.block(64, {noteAt(0, note)});
    for (Instance *i : {a.get(), b.get()})
      REQUIRE(arriveKey(*i, patch.key(note)));
  };
  const auto hit = [&](Instance &i, int note) {
    const auto hits = i.host.engine->cacheHits();
    const auto out = i.host.block(64, {noteAt(0, note)});
    CHECK(i.host.engine->cacheHits() == hits + 1);
    CHECK(km::test::largest(out) < 0.99f);
  };
  for (int note = 24; note < 36; ++note)
    warmBoth(note);
  CHECK(pool->stats().renders == 12u);
  CHECK(pool->stats().blocks == 12u);
  for (int note = 24; note < 36; ++note) {
    hit(*a, note);
    hit(*b, note);
  }
  REQUIRE(toIdle(a->host)); // no entry stays pinned by a player
  REQUIRE(toIdle(b->host));
  // Every slot taken, the shared entries the least recently used: each arrival
  // now evicts one of them.
  std::uint64_t next = 0;
  fill(a->probe.cache(), 1, next);
  fill(b->probe.cache(), 1, next);
  for (int note = 36; note < 48; ++note)
    warmBoth(note);
  for (int note = 24; note < 36; ++note) {
    INFO("note " << note);
    CHECK(a->probe.cache().find(patch.key(note)) == nullptr);
    CHECK(b->probe.cache().find(patch.key(note)) == nullptr);
  }
  // The worker destroys what was evicted; the samples go when both instances
  // have let go.
  CHECK(waitUntil([&] { return pool->stats().blocks == 12u; }, 5s));
  int notes = 0;
  for (int block = 0; block < 1500; ++block) {
    const bool on = block % 3 == 0;
    const int note =
        24 + (block / 3) % 24; // misses and hits, faster than three players end
    for (Instance *i : {a.get(), b.get()}) {
      const auto out = i->host.block(
          64, on ? std::vector<km::engine::MidiEvent>{noteAt(0, note)}
                 : std::vector<km::engine::MidiEvent>{});
      REQUIRE(km::test::largest(out) < 0.99f);
    }
    if (on)
      ++notes;
    if (block % 50 == 0)
      std::this_thread::sleep_for(15ms);
  }
  CHECK(a->host.engine->cacheHits() >= 20u);
  CHECK(a->host.engine->cacheMisses() >= 20u);
  CHECK(notes == 500);
  CHECK(pool->stats().shared >= 20u);
  a.reset();
  CHECK(pool->stats().blocks >= 1u); // the other instance holds them
  b.reset();
  CHECK(waitUntil([&] { return pool->stats().blocks == 0u; }, 5s));
  // Under the sanitizers the counters are compiled out; the sequence above is
  // what RTSan and TSan judge.
  if (plainBuild()) {
    CHECK(km::test::audioThreadAllocations() - allocations == 0);
    CHECK(km::test::audioThreadDeallocations() - frees == 0);
  }
}

// ---- row 14: same sound
// ------------------------------------------------------------------------

namespace {

struct Played {
  std::vector<float> out;
  std::uint64_t hits = 0, misses = 0, posted = 0;
};

/// Misses, hits, an offline stretch and hits and misses after it. Between two
/// notes the engine is idle, so the time a background render takes does not
/// show in the output.
Played playThrough(EngineHost &h, Probe &probe,
                   const km::test::CorpusEntry &entry) {
  h.load(entry.preset);
  const auto length = static_cast<std::size_t>(std::min<std::int64_t>(
      km::test::kickLength(entry.effective) + 512, 72'000));
  Played played;
  const auto extend = [&](std::vector<float> out) {
    while (out.size() < length) {
      const auto part = h.block(std::min<std::size_t>(64, length - out.size()));
      out.insert(out.end(), part.begin(), part.end());
    }
    played.out.insert(played.out.end(), out.begin(), out.end());
    REQUIRE(toIdle(h));
  };
  const auto note = [&](int number, int velocity) {
    const std::size_t stored = probe.cache().size();
    const std::uint64_t posted = h.engine->jobsPosted();
    extend(h.block(64, {noteAt(0, number, velocity)}));
    if (h.engine->jobsPosted() == posted)
      return; // a hit, or a kick too long to store
    REQUIRE(waitUntil([&] {
      h.block(64);
      return probe.cache().size() > stored;
    }));
    REQUIRE(toIdle(h));
  };
  const auto offlineNote = [&](int number) {
    h.block(0, {noteAt(0, number)});
    if (h.engine->renderMissed())
      h.block(0, {noteAt(0, number)});
    extend({});
  };
  note(29, 127);
  note(29, 127);
  note(36, 100);
  note(36, 100);
  h.engine->setOffline(true);
  offlineNote(31); // rendered by this thread
  offlineNote(29); // stored by the worker before
  h.engine->setOffline(false);
  note(31, 127); // stored offline before
  note(33, 127);
  note(33, 127);
  // A stored note while a stored kick still sounds: the entry's soundingFrames
  // decides how it enters.
  for (const std::size_t gap : {length / 3, 3 * length / 4}) {
    std::vector<float> first = h.block(64, {noteAt(0, 29)});
    while (first.size() < gap) {
      const auto part = h.block(std::min<std::size_t>(64, gap - first.size()));
      first.insert(first.end(), part.begin(), part.end());
    }
    played.out.insert(played.out.end(), first.begin(), first.end());
    extend(h.block(64, {noteAt(0, 36, 100)}));
  }
  played.hits = h.engine->cacheHits();
  played.misses = h.engine->cacheMisses();
  played.posted = h.engine->jobsPosted();
  return played;
}

} // namespace

TEST_CASE("the pool plays what the instance thread played",
          "[p4-cch-008][threads]") {
  auto pool = makePool(nullptr, 8);
  std::size_t withHits = 0, states = 0;
  for (const auto &entry : km::test::corpus()) {
    INFO(entry.name);
    REQUIRE(entry.load.ok);
    InstanceRenderThread thread;
    Probe probe(thread);
    EngineHost today(split::kSr, 64, &probe);
    Instance pooled(pool);
    REQUIRE(probe.served);
    REQUIRE(pooled.probe.served);
    const Played want = playThrough(today, probe, entry);
    const Played got = playThrough(pooled.host, pooled.probe, entry);
    CHECK(firstMismatch(got.out, want.out) == -1);
    CHECK(got.hits == want.hits);
    CHECK(got.misses == want.misses);
    CHECK(got.posted == want.posted);
    ++states;
    if (got.hits >= 5u)
      ++withHits;
  }
  CHECK(states > 20u);
  CHECK(withHits >=
        15u); // else most of it was played live and said nothing about the pool
}

// ---- row 21: the last reference
// ----------------------------------------------------------------

TEST_CASE("samples may be found and freed at the same moment",
          "[p4-cch-008][threads]") {
  constexpr int kRounds = 100'000;
  constexpr std::size_t kFrames = 12'000; // 48 KB: counted by LargeBlocks
  const RenderKey key = fakeJob(21, 5).key;
  const RenderKey collides = fakeJob(22, 5).key; // the same hash
  const LargeBlocks blocks;
  const long before = LargeBlocks::live();
  {
    auto table = std::make_shared<SampleTable>();
    SharedSamples *block = SharedSamples::create(table, key, kFrames);
    REQUIRE(block != nullptr);
    CHECK(block->key() == key);
    CHECK(block->frames() == kFrames);
    CHECK(block->soundingFrames() == kFrames);
    CHECK(std::all_of(block->samples(), block->samples() + kFrames,
                      [](float v) { return v == 0.0f; }));
    block->setSoundingFrames(kFrames + 7);
    CHECK(block->soundingFrames() == kFrames);
    block->setSoundingFrames(17);
    CHECK(block->soundingFrames() == 17u);
    CHECK(table->holdListed(key) == nullptr); // not before share()
    table->share(*block);
    CHECK(table->listedBlocks() == 1u);
    CHECK(table->holdListed(collides) == nullptr);
    SharedSamples *found = table->holdListed(key);
    REQUIRE(found == block);
    block->release();
    CHECK(table->listedBlocks() == 1u); // the finder holds it
    found->retain();
    found->release();
    CHECK(table->holdListed(key) == found);
    found->release();
    found->release();
    CHECK(table->listedBlocks() == 0u);
    CHECK(table->holdListed(key) == nullptr);
    CHECK(LargeBlocks::live() == before);
  }
  {
    // A block keeps its table alive.
    auto table = std::make_shared<SampleTable>();
    std::weak_ptr<SampleTable> watch = table;
    SharedSamples *block =
        SharedSamples::create(std::move(table), key, kFrames);
    REQUIRE(block != nullptr);
    CHECK_FALSE(watch.expired());
    block->release();
    CHECK(watch.expired());
  }

  auto table = std::make_shared<SampleTable>();
  std::atomic<bool> done{false};
  std::atomic<long> found{0}, wrong{0}, refused{0};
  std::thread finder([&] {
    std::uint32_t n = 0;
    while (!done.load(std::memory_order_acquire)) {
      SharedSamples *seen = table->holdListed(key);
      if (seen == nullptr)
        continue;
      ++found;
      // What was written before share() is there, and stays while this
      // reference is held.
      const float value = seen->samples()[0];
      if (!(seen->key() == key) || seen->frames() != kFrames ||
          !(seen->samples()[kFrames - 1] == value))
        ++wrong;
      if (++n % 3 == 0) {
        seen->retain();
        std::this_thread::yield();
        seen->release();
        if (!(seen->samples()[0] == value))
          ++wrong;
      }
      seen->release();
      if (table->holdListed(collides) != nullptr)
        ++wrong;
    }
  });
  std::thread maker([&] {
    std::minstd_rand random(21);
    for (int i = 0; i < kRounds; ++i) {
      SharedSamples *block = SharedSamples::create(table, key, kFrames);
      if (block == nullptr) {
        ++refused;
        continue;
      }
      block->samples()[0] = static_cast<float>(i);
      block->samples()[kFrames - 1] = static_cast<float>(i);
      table->share(*block);
      for (auto spin = random() % 64; spin > 0; --spin)
        std::atomic_signal_fence(std::memory_order_seq_cst);
      if (i % 128 == 0)
        std::this_thread::yield();
      block->release();
    }
  });
  maker.join();
  done.store(true, std::memory_order_release);
  finder.join();
  CHECK(refused.load() == 0);
  CHECK(wrong.load() == 0);
  CHECK(found.load() > 100); // the two did meet
  CHECK(table->listedBlocks() == 0u);
  CHECK(LargeBlocks::live() == before);
}

// ---- row 25: a render that nobody takes
// --------------------------------------------------------

TEST_CASE("a render that nobody takes blocks nobody", "[p4-cch-008][threads]") {
  const bool leaves = GENERATE(false, true);
  CAPTURE(leaves);
  RenderControl control;
  auto pool = makePool(&control, 4);
  Member stuck(pool, 1); // room for one finished render, and no block takes it
  std::array<std::unique_ptr<Member>, 4> others;
  for (auto &other : others)
    other = std::make_unique<Member>(pool);
  std::mt19937 rng(20'080'025u);
  REQUIRE(others[0]->start());
  REQUIRE(stuck.start());
  for (std::size_t i = 1; i < others.size(); ++i)
    REQUIRE(others[i]->start());
  REQUIRE(pool->threads() == 1);
  const RenderJob first = fakeJob(251), second = fakeJob(252),
                  third = fakeJob(253);
  stuck.client.ask(first);
  REQUIRE(waitUntil([&] { return stuck.client.made.load() == 1u; }));
  stuck.client.ask(second);
  REQUIRE(waitUntil(
      [&] { return control.starts() == 2 && control.running() == 0; }));
  std::this_thread::sleep_for(30ms);
  stuck.client.ask(third);

  std::uint64_t id = 1000;
  const auto serveOthers = [&] {
    std::array<std::size_t, 4> order{0, 1, 2, 3};
    std::shuffle(order.begin(), order.end(), rng);
    std::array<RenderJob, 4> jobs;
    for (const std::size_t i : order) {
      jobs[i] = fakeJob(id++);
      others[i]->client.ask(jobs[i]);
    }
    for (const std::size_t i : order) {
      REQUIRE(
          waitUntil([&] { return others[i]->client.has(jobs[i].key); }, 10s));
      CHECK(others[i]->client.correct(jobs[i].key, control.frames));
    }
  };
  for (int round = 0; round < 8; ++round)
    serveOthers();
  CHECK(stuck.client.taken.load() ==
        2u); // one render waits for room: no further job of this client
  if (leaves) {
    const auto begin = Clock::now();
    stopOn(stuck.executor, stuck.client);
    const double took = millisecondsSince(begin);
    if (plainBuild())
      CHECK(took < 20.0);
    CHECK(stuck.client.entries() == 0u);
    serveOthers();
    // Nothing the pool held for it stays behind: with every client gone, no
    // block of samples is left.
    for (auto &other : others)
      stopOn(other->executor, other->client);
    CHECK(waitUntil([&] { return pool->stats().blocks == 0u; }, 5s));
  } else {
    REQUIRE(waitUntil([&] { return stuck.client.has(second.key); }));
    CHECK(stuck.client.correct(first.key, control.frames));
    CHECK(stuck.client.correct(second.key, control.frames));
    REQUIRE(waitUntil([&] { return stuck.client.has(third.key); }));
    CHECK(stuck.client.correct(third.key, control.frames));
    CHECK(control.countOf(second.key) == 1);
  }

  // The same with engines: one gets no more blocks with its render waiting.
  auto real = makePool(nullptr, 4);
  Instance silent(real), playing(real);
  REQUIRE(silent.probe.served);
  REQUIRE(playing.probe.served);
  const Patch patch;
  patch.apply(silent.host);
  patch.apply(playing.host);
  silent.host.block(64, {noteAt(0, 29)});
  REQUIRE(waitUntil([&] { return silent.probe.taken() == 1; }));
  silent.host.block(
      0, {noteAt(0, 31)}); // a second job that stays behind the first
  for (std::size_t n = 0; n < 5; ++n) {
    playing.host.block(64, {noteAt(0, 33 + static_cast<int>(n))});
    REQUIRE(arrive(playing, n + 1));
  }
}
