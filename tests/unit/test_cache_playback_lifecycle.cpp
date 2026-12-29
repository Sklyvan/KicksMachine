// P4-CCH-003 and P4-CCH-004: who owns the renders and when
// (docs/contracts/P4-CCH-003.md).
//
// Every case states which path played (cacheHits, cacheMisses, jobsPosted) next
// to the sound, so nothing passes because everything plays live. The cache is
// reached through the client the executor double holds: between blocks the test
// thread is the audio thread.
//
// Created equals destroyed: in plain builds the allocation hooks count the live
// blocks of 40 KB and more (every entry of these kicks, the voices, the
// renderer's buffers) before the first engine and after the last; in the ASan
// job LeakSanitizer judges every block; under TSan it is not judged.
//
// KickVoice, KickEngine and ReferenceRenderer live on the heap (the Windows
// stack is 1 MB) and are made outside every AudioThreadScope. Cases with a real
// worker carry [threads]. Catch2 macros run on the main thread only.

#include "CacheHost.h"

#include "engine/CallbackGate.h"
#include "engine/InstanceRenderThread.h"
#include "engine/ParamIds.h"

#include <catch2/catch_test_macros.hpp>

#if defined(__linux__)
#include <malloc.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if defined(__SANITIZE_THREAD__)
#define KM_CCH_TSAN 1
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define KM_CCH_TSAN 1
#endif
#endif

namespace {

namespace split = km::test::split;
using km::engine::CachedRender;
using km::engine::InstanceRenderThread;
using km::engine::ParamRegistry;
using km::engine::RenderCache;
using km::engine::RenderClient;
using km::engine::RenderExecutor;
using km::engine::RenderKey;
using km::engine::RetiredList;
using km::test::EngineHost;
using km::test::noteAt;
using km::test::cached::keyOf;
using km::test::cached::ManualExecutor;
using km::test::cached::Product;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr float kShort =
    0.25f; ///< voice.length of most kicks here: renders take milliseconds
constexpr std::size_t kShortFrames = 12000; ///< kShort at 48 kHz
constexpr std::size_t kTail = 512; ///< compared behind the end of an entry

#if defined(KM_CCH_TSAN)
constexpr int kGateRounds = 20;
#else
constexpr int kGateRounds = 100;
#endif

// ---- states and their oracles
// ------------------------------------------------------------------

/// The default patch with its own length and tail level: what the host is told
/// and what it means.
struct Patch {
  float length = kShort;
  float tailDb = 0.0f;
  bool setTail = false;

  void apply(EngineHost &h) const {
    h.setInternal("voice.length", length);
    if (setTail)
      h.set("tail.level", tailDb);
  }
  [[nodiscard]] km::engine::ParamValues values() const {
    km::engine::ParamValues v = split::effectiveOf(split::State{});
    const auto &reg = ParamRegistry::instance();
    v.setAt(*reg.indexOf(std::string_view("voice.length")), length);
    if (setTail)
      v.setAt(*reg.indexOf(std::string_view("tail.level")), tailDb);
    return v;
  }
};

Product productOf(const Patch &patch, int note = 29, double sr = split::kSr) {
  return km::test::cached::product(patch.values(), note, 127, sr);
}
RenderKey keyFor(const Patch &patch, int note = 29) {
  return keyOf(patch.values(), note);
}

/// A lone hit at velocity 127 and master 0 dB at 48 kHz, after checking what
/// the contract asserts first: the gain is exactly 1 and the stage on the sum
/// leaves the entry as it is.
std::vector<float> loneHit(const Product &p) {
  REQUIRE(p.report.playbackGain == 1.0);
  const auto total = static_cast<std::int64_t>(p.samples.size() + kTail);
  auto expected = km::test::cached::hitOracle(p, 1.0f, total);
  km::dsp::TruePeakLimiter stage;
  stage.setCeilingDb(-0.1);
  stage.prepare(split::kSr, 512);
  std::vector<float> sum(static_cast<std::size_t>(total), 0.0f);
  std::copy(p.samples.begin(), p.samples.end(), sum.begin() + split::kEntry);
  stage.processVerificationOnly(sum.data(), sum.size());
  REQUIRE(split::compare(sum, 0, expected, 0, total).samples == 0);
  REQUIRE(km::test::largest(expected) > 0.05f);
  return expected;
}

/// True when both have the same length and every sample is the same (a NaN
/// never is).
bool sameAudio(const std::vector<float> &a, const std::vector<float> &b) {
  return a.size() == b.size() &&
         split::compare(a, 0, b, 0, static_cast<std::int64_t>(a.size()))
                 .samples == 0;
}

/// Finite and under `bound` in every sample; a NaN fails.
bool boundedBy(const std::vector<float> &x, float bound) {
  return std::all_of(x.begin(), x.end(),
                     [bound](float v) { return std::abs(v) <= bound; });
}
bool allZero(const std::vector<float> &x) {
  return std::all_of(x.begin(), x.end(), [](float v) { return v == 0.0f; });
}

// ---- host steps
// --------------------------------------------------------------------------------

/// Blocks until the engine is idle. False when it never is (no kick here is
/// that long).
bool toIdle(EngineHost &h) {
  for (int i = 0; i < 4000; ++i) {
    if (h.engine->isIdle())
      return true;
    h.block(512);
  }
  return h.engine->isIdle();
}

/// Appends blocks to `out` until it has `total` samples.
void extend(EngineHost &h, std::vector<float> &out, std::size_t total,
            std::size_t blockSize = 64) {
  while (out.size() < total) {
    const auto part = h.block(std::min(blockSize, total - out.size()));
    out.insert(out.end(), part.begin(), part.end());
  }
}

struct Counters {
  std::uint64_t hits, misses, posted;
};
Counters counters(const EngineHost &h) {
  return {h.engine->cacheHits(), h.engine->cacheMisses(),
          h.engine->jobsPosted()};
}

/// A note that must miss: live, and `posts` jobs posted for it.
std::vector<float> playMiss(EngineHost &h, int note, std::uint64_t posts = 1,
                            std::size_t blockSize = 64) {
  const Counters before = counters(h);
  auto out = h.block(blockSize, {noteAt(0, note)});
  REQUIRE(h.engine->cacheHits() == before.hits);
  REQUIRE(h.engine->cacheMisses() == before.misses + 1);
  REQUIRE(h.engine->jobsPosted() == before.posted + posts);
  return out;
}

/// A note that must hit, in the first of `total` samples.
std::vector<float> playHit(EngineHost &h, int note, std::size_t total = 64,
                           std::size_t blockSize = 64) {
  const Counters before = counters(h);
  auto out = h.block(blockSize, {noteAt(0, note)});
  REQUIRE(h.engine->cacheHits() == before.hits + 1);
  REQUIRE(h.engine->cacheMisses() == before.misses);
  REQUIRE(h.engine->jobsPosted() == before.posted);
  extend(h, out, total, blockSize);
  return out;
}

/// Makes `note` of the current state cached: miss, render, deliver, drain; the
/// engine ends up idle and the job is over for the worker.
void warm(EngineHost &h, ManualExecutor &exec, int note) {
  playMiss(h, note);
  REQUIRE(exec.serve());
  h.block(64);
  REQUIRE(toIdle(h));
  REQUIRE_FALSE(exec.render());
}

/// The entry stored for this key. find() refreshes its recency.
CachedRender *entryOf(const ManualExecutor &exec, const RenderKey &key) {
  REQUIRE(exec.client != nullptr);
  CachedRender *entry = exec.client->cache().find(key);
  REQUIRE(entry != nullptr);
  return entry;
}

// ---- pressure on the cache
// ---------------------------------------------------------------------

/// Keys that are no note's.
RenderKey fillerKey(std::uint64_t n) {
  RenderKey key;
  key.words = static_cast<std::uint32_t>(RenderKey::kHeaderWords);
  key.data[0] = -1;
  key.data[1] = static_cast<std::int64_t>(n);
  key.data[3] = 48'000'000;
  key.hash = 0x9E3779B97F4A7C15ull * (n + 1);
  return key;
}

/// Inserts more small entries than the cache has slots, then one entry as large
/// as the whole cache, so everything unpinned must leave. Frees what is retired
/// and overwrites the memory it leaves (blocks of `poisonFrames`) with NaN, so
/// a player that still reads a freed entry is heard. Returns true when
/// `watched` was retired.
class Pressure {
public:
  ~Pressure() {
    for (CachedRender *e : poison_)
      CachedRender::destroy(e);
  }
  bool apply(RenderCache &cache, const CachedRender *watched,
             std::size_t poisonFrames = kShortFrames) {
    RetiredList retired;
    for (std::size_t i = 0; i < RenderCache::kMaxEntries + 44; ++i) {
      CachedRender *e = CachedRender::create(fillerKey(next_++), 1, 1);
      REQUIRE(e != nullptr);
      cache.insert(e, retired);
    }
    const std::size_t header = CachedRender::bytesFor(0, 1);
    CachedRender *big = CachedRender::create(
        fillerKey(next_++), (cache.capBytes() - header) / sizeof(float), 1);
    REQUIRE(big != nullptr);
    cache.insert(big, retired);
    bool hit = false;
    std::size_t freed = 0;
    while (CachedRender *e = retired.popFront()) {
      if (e == watched)
        hit = true;
      if (e->frames() == poisonFrames)
        ++freed;
      CachedRender::destroy(e);
    }
    for (std::size_t i = 0; i < freed; ++i) {
      CachedRender *e =
          CachedRender::create(fillerKey(next_++), poisonFrames, 1);
      REQUIRE(e != nullptr);
      std::fill_n(e->samples(), poisonFrames, std::nanf(""));
      poison_.push_back(e);
    }
    return hit;
  }

private:
  std::uint64_t next_ = 0;
  std::vector<CachedRender *> poison_;
};

// ---- executor doubles
// --------------------------------------------------------------------------

/// ManualExecutor, looking at the client as stop() receives it: runs
/// `duringStop` first (a callback that overlaps the message thread), then
/// counts the entries still pinned (contract: every player has ended).
class StopProbe final : public RenderExecutor {
public:
  bool start(RenderClient &c) noexcept override { return inner.start(c); }
  void stop(RenderClient &c) noexcept override {
    if (inner.client == &c) {
      ++stopsSeen;
      if (duringStop)
        duringStop();
      RetiredList retired;
      c.cache().clear(retired);
      leftPinned += c.cache().size();
      while (CachedRender *e = retired.popFront())
        CachedRender::destroy(e);
    }
    inner.stop(c);
  }

  ManualExecutor inner;
  std::function<void()> duringStop;
  std::size_t leftPinned = 0;
  int stopsSeen = 0;
};

/// The real render thread, with its calls into the client watched.
class WatchedThread final : public RenderExecutor {
public:
  bool start(RenderClient &c) noexcept override {
    client_.real = &c;
    return thread_.start(client_);
  }
  void stop(RenderClient &c) noexcept override {
    if (client_.real == &c)
      thread_.stop(client_);
  }
  /// The engine's own client (for the cache, between blocks).
  [[nodiscard]] RenderClient *client() const noexcept { return client_.real; }
  /// True when one call of renderNext() has been running for 2 ms: it renders.
  [[nodiscard]] bool midJob() const noexcept {
    const std::int64_t since = client_.enteredNs.load();
    return since != 0 && now() - since > 2'000'000;
  }
  [[nodiscard]] bool insideRender() const noexcept {
    return client_.enteredNs.load() != 0;
  }
  [[nodiscard]] std::uint64_t calls() const noexcept {
    return client_.calls.load();
  }

private:
  static std::int64_t now() noexcept {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               Clock::now().time_since_epoch())
        .count();
  }
  struct Client final : RenderClient {
    CachedRender *renderNext() noexcept override {
      calls.fetch_add(1);
      enteredNs.store(now());
      CachedRender *result = real->renderNext();
      enteredNs.store(0);
      return result;
    }
    bool takeWarmJob(km::engine::RenderJob &job) noexcept override {
      return real->takeWarmJob(job);
    }
    void useWorkFlag(std::atomic<bool> *flag) noexcept override {
      real->useWorkFlag(flag);
    }
    km::engine::RenderHandoff &handoff() noexcept override {
      return real->handoff();
    }
    RenderCache &cache() noexcept override { return real->cache(); }
    RenderClient *real = nullptr;
    std::atomic<std::int64_t> enteredNs{0};
    std::atomic<std::uint64_t> calls{0};
  };
  Client client_;
  InstanceRenderThread thread_; ///< after the client: destroyed first, joins
                                ///< while the client lives
};

// ---- a real worker
// -----------------------------------------------------------------------------

/// Retriggers `note` until a note-on hits, each time from idle; returns `total`
/// samples of that hit, or nothing after a minute. No Catch2 macros: it also
/// runs on other threads.
std::vector<float> awaitHit(EngineHost &h, int note, std::size_t total) {
  const auto deadline = Clock::now() + 60s;
  while (Clock::now() < deadline) {
    if (!toIdle(h))
      break;
    const std::uint64_t hits = h.engine->cacheHits();
    auto out = h.block(64, {noteAt(0, note)});
    if (h.engine->cacheHits() == hits + 1) {
      extend(h, out, total);
      return out;
    }
    std::this_thread::sleep_for(2ms);
  }
  return {};
}

template <class Predicate> bool waitUntil(Predicate done) {
  const auto deadline = Clock::now() + 60s;
  while (!done()) {
    if (Clock::now() > deadline)
      return false;
    std::this_thread::sleep_for(100us);
  }
  return true;
}

/// Counts the live blocks of 40 KB and more while it lives.
struct LargeBlocks {
  LargeBlocks() { km::test::trackLargeBlocks(40'000); }
  ~LargeBlocks() { km::test::trackLargeBlocks(0); }
  LargeBlocks(const LargeBlocks &) = delete;
  LargeBlocks &operator=(const LargeBlocks &) = delete;
  [[nodiscard]] static long live() { return km::test::liveLargeBlocks(); }
};

/// Everything made once and then kept (tables, the registry, the oracle's
/// renderer), made before a count starts, so a case run alone counts the same as
/// one run after others.
void makeLazyStatics() {
  static_cast<void>(productOf(Patch{}));
  InstanceRenderThread thread;
  EngineHost h(48000.0, 64, &thread);
  h.block(64, {noteAt(0, 29)});
}

} // namespace

// ---- row 10: eviction while playing
// ------------------------------------------------------------

TEST_CASE("a playing entry outlives its eviction", "[p4-cch-003][engine]") {
  const Patch patch;
  const auto expected = loneHit(productOf(patch));
  ManualExecutor exec;
  EngineHost h(48000.0, 64, &exec);
  REQUIRE(h.prepared);
  patch.apply(h);
  warm(h, exec, 29);
  Pressure pressure;

  auto out = playHit(h, 29);
  CachedRender *entry = entryOf(exec, keyFor(patch));
  REQUIRE(entry->pins() == 1u);
  for (const std::size_t at :
       {std::size_t{64}, std::size_t{4096}, expected.size() - 1024}) {
    extend(h, out, at);
    REQUIRE_FALSE(pressure.apply(exec.client->cache(), entry));
    REQUIRE(entry->pins() == 1u);
  }
  extend(h, out, expected.size());
  CHECK(sameAudio(out, expected));
  REQUIRE(toIdle(h));
  REQUIRE(entry->pins() == 0u); // the player has ended
  CHECK(pressure.apply(exec.client->cache(),
                       entry)); // and only now the entry can go
  playMiss(h, 29);
}

TEST_CASE(
    "a playing entry outlives its eviction: also while its player fades out",
    "[p4-cch-003][engine]") {
  const Patch patch;
  ManualExecutor plainExec, exec;
  EngineHost plain(48000.0, 64, &plainExec), h(48000.0, 64, &exec);
  patch.apply(plain);
  patch.apply(h);
  warm(plain, plainExec, 29);
  warm(h, exec, 29);
  Pressure pressure;

  auto want = playHit(plain, 29, 1024);
  auto got = playHit(h, 29, 1024);
  CachedRender *entry = entryOf(exec, keyFor(patch));

  // The second note misses; the fade of the cached player starts 36 samples in
  // and lasts 144.
  auto part = playMiss(plain, 36);
  want.insert(want.end(), part.begin(), part.end());
  part = playMiss(h, 36);
  got.insert(got.end(), part.begin(), part.end());
  REQUIRE(entry->pins() == 1u);
  REQUIRE_FALSE(pressure.apply(exec.client->cache(), entry));
  REQUIRE(entry->pins() == 1u);

  extend(plain, want, 1024 + 512);
  extend(h, got, 1024 + 512);
  CHECK(sameAudio(got, want));
  CHECK(entry->pins() == 0u); // faded out and dropped
  CHECK(pressure.apply(exec.client->cache(), entry));
}

TEST_CASE("a playing entry outlives its eviction: a taken or ended player "
          "leaves no pin",
          "[p4-cch-003][engine]") {
  const Patch patch;
  ManualExecutor exec;
  EngineHost h(48000.0, 128, &exec);
  patch.apply(h);
  const std::array<int, 5> notes{29, 31, 33, 36, 38};
  for (const int note : notes)
    warm(h, exec, note);
  std::array<CachedRender *, 5> entries{};
  for (std::size_t i = 0; i < notes.size(); ++i)
    entries[i] = entryOf(exec, keyFor(patch, notes[i]));

  const auto hits = h.engine->cacheHits();
  // Five entries and then one entry six times, faster than three players can
  // end.
  auto out = h.block(128, {noteAt(0, 29), noteAt(16, 31), noteAt(32, 33),
                           noteAt(48, 36), noteAt(64, 38)});
  REQUIRE(h.engine->cacheHits() == hits + 5);
  CHECK(boundedBy(out, 0.99f));
  CHECK(entries[4]->pins() == 1u);
  out = h.block(128, {noteAt(0, 29), noteAt(16, 29), noteAt(32, 29),
                      noteAt(48, 29), noteAt(64, 29), noteAt(80, 29)});
  REQUIRE(h.engine->cacheHits() == hits + 11);
  CHECK(boundedBy(out, 0.99f));
  CHECK(entries[0]->pins() >= 1u);
  REQUIRE(toIdle(h));
  for (const CachedRender *e : entries)
    CHECK(e->pins() == 0u);
}

// ---- row 11: rate change, reset
// ----------------------------------------------------------------

TEST_CASE("no entry survives a rate change",
          "[p4-cch-003][p4-cch-004][engine]") {
  const Patch patch;
  StopProbe probe;
  ManualExecutor &exec = probe.inner;
  EngineHost h(48000.0, 64, &probe);
  patch.apply(h);
  warm(h, exec, 29);
  playHit(h, 29, 256); // still playing when the rate changes

  REQUIRE(h.prepare(44100.0, 64));
  CHECK(probe.stopsSeen == 1);
  CHECK(probe.leftPinned == 0u);
  REQUIRE(exec.client != nullptr);
  CHECK(exec.client->cache().size() == 0u);
  {
    EngineHost fresh(44100.0, 64);
    patch.apply(fresh);
    auto want = fresh.block(64, {noteAt(0, 29)});
    extend(fresh, want, 12000);
    auto got = playMiss(h, 29);
    extend(h, got, 12000);
    CHECK(km::test::largest(want) > 0.05f);
    CHECK(sameAudio(got, want));
  }

  // The job just posted was for 44.1 kHz: it must not survive, and neither does
  // the 48 kHz entry.
  REQUIRE(h.prepare(48000.0, 64));
  CHECK_FALSE(exec.render());
  playMiss(h, 29);

  // A render under way (held by the worker) when the rate changes.
  REQUIRE(exec.render());
  REQUIRE(h.prepare(44100.0, 64));
  CHECK(exec.held == nullptr);
  CHECK_FALSE(exec.render());
  h.block(64);
  CHECK(exec.client->cache().size() == 0u);

  // A render delivered but not yet taken when the rate changes.
  playMiss(h, 29);
  REQUIRE(exec.serve());
  REQUIRE(h.prepare(48000.0, 64));
  h.block(64);
  CHECK(exec.client->cache().size() == 0u);
  playMiss(h, 29);
  CHECK(probe.leftPinned == 0u);
}

TEST_CASE("no entry survives a rate change: reset() inside a hit leaves no pin",
          "[p4-cch-003][engine]") {
  const Patch patch;
  const auto expected = loneHit(productOf(patch));
  ManualExecutor exec;
  EngineHost h(48000.0, 64, &exec);
  patch.apply(h);
  warm(h, exec, 29);

  const auto part = playHit(h, 29, 1024);
  REQUIRE(km::test::largest(part) > 0.05f);
  CachedRender *entry = entryOf(exec, keyFor(patch));
  REQUIRE(entry->pins() == 1u);
  h.engine->reset();
  CHECK(entry->pins() == 0u);
  CHECK(allZero(h.block(512)));
  // reset() is not a rate change: the entry stays and the next note plays it
  // from its start.
  CHECK(sameAudio(playHit(h, 29, expected.size()), expected));
  REQUIRE(toIdle(h));
  CHECK(entry->pins() == 0u);
}

TEST_CASE("no entry survives a rate change: a refused rate inside a hit stops "
          "the worker",
          "[p4-cch-003][engine]") {
  const Patch patch;
  const auto round = [&patch](bool check) {
    StopProbe probe;
    ManualExecutor &exec = probe.inner;
    EngineHost h(48000.0, 64, &probe);
    patch.apply(h);
    warm(h, exec, 29);
    playHit(h, 29, 256);
    playMiss(h, 36);
    REQUIRE(exec.render()); // a render under way as well

    CHECK_FALSE(h.prepare(8000.0, 64));
    CHECK(exec.client == nullptr); // no worker
    CHECK(exec.held == nullptr);
    CHECK(probe.leftPinned == 0u);
    const Counters before = counters(h);
    CHECK(allZero(h.block(512, {noteAt(0, 29)})));
    CHECK(h.engine->cacheHits() == before.hits);
    CHECK(h.engine->jobsPosted() == before.posted);

    REQUIRE(h.prepare(48000.0, 64));
    REQUIRE(exec.client != nullptr);
    playMiss(h, 29);
    if (check)
      CHECK(exec.render());
  };
  makeLazyStatics();
  round(false); // and whatever the engine under this double makes once
  const LargeBlocks blocks;
  const long before = LargeBlocks::live();
  round(true);
  CHECK(LargeBlocks::live() == before);
}

// ---- row 12: failed job
// ------------------------------------------------------------------------

TEST_CASE("a job without an entry does not block its state",
          "[p4-cch-003][engine]") {
  if (!km::test::allocCounterActive())
    SKIP("no allocation hooks under the sanitizers: nothing can be made to "
         "fail");
  const Patch patch;

  SECTION("the allocation of the entry fails") {
    const auto expected = loneHit(productOf(patch, 36));
    ManualExecutor exec;
    EngineHost h(48000.0, 64, &exec);
    patch.apply(h);
    warm(h, exec,
         29); // the renderer now needs nothing new for a kick of this length
    playMiss(h, 36);
    km::test::failAllocation(CachedRender::bytesFor(kShortFrames, 1));
    const bool made = exec.render();
    const bool failed = km::test::allocationFailed();
    km::test::failAllocation(0);
    REQUIRE(failed);
    REQUIRE_FALSE(made);
    h.engine->reset();
    playMiss(h, 36); // misses again and posts again
    REQUIRE(exec.serve());
    h.engine->reset();
    CHECK(sameAudio(playHit(h, 36, expected.size()), expected));
  }

  SECTION(
      "an allocation inside the reference renderer fails on a longer kick") {
    const Patch longer{8.0f, 0.0f, false};
    const auto expected = loneHit(productOf(longer, 36));
    ManualExecutor exec;
    EngineHost h(48000.0, 512, &exec);
    patch.apply(h);
    warm(h, exec, 29);
    longer.apply(h);
    playMiss(h, 36);
    km::test::failAllocation(1'000'000); // the renderer's buffers grow for 8 s
    const bool made = exec.render();
    const bool failed = km::test::allocationFailed();
    km::test::failAllocation(0);
    REQUIRE(failed);
    REQUIRE_FALSE(made);
    h.engine->reset();
    playMiss(h, 36);
    REQUIRE(exec.serve());
    h.engine->reset();
    CHECK(sameAudio(playHit(h, 36, expected.size(), 512), expected));
  }

  SECTION("the renderer is half prepared when it fails") {
    const auto first = loneHit(productOf(patch, 29));
    const auto second = loneHit(productOf(patch, 36));
    int fired = 0;
    // Different depths into the preparation of a new renderer. A renderer
    // prepared before the first job (message thread) has nothing left to fail
    // here; then the job simply succeeds.
    for (const int skip : {0, 2, 6}) {
      INFO("large allocations passed before the failing one: " << skip);
      ManualExecutor exec;
      EngineHost h(48000.0, 64, &exec);
      patch.apply(h);
      playMiss(h, 29);
      km::test::failAllocation(100'000, skip);
      const bool made = exec.render();
      const bool failed = km::test::allocationFailed();
      km::test::failAllocation(0);
      if (failed) {
        ++fired;
        REQUIRE_FALSE(made);
        h.engine->reset();
        playMiss(h, 29);
        REQUIRE(exec.serve());
      } else {
        REQUIRE(made);
        exec.deliver();
      }
      h.engine->reset();
      CHECK(sameAudio(playHit(h, 29, first.size()), first));
      h.engine->reset();
      playMiss(h, 36);
      REQUIRE(exec.serve());
      h.engine->reset();
      CHECK(sameAudio(playHit(h, 36, second.size()), second));
    }
    if (fired == 0)
      WARN("the renderer was prepared before its first job: no half prepared "
           "case");
  }
}

// ---- row 13: real time
// -------------------------------------------------------------------------

TEST_CASE("hits, misses and evictions allocate and free nothing",
          "[p4-cch-003][engine][threads]") {
  const Patch patch;
  WatchedThread worker;
  EngineHost h(48000.0, 64, &worker);
  patch.apply(h);

  const long allocations = km::test::audioThreadAllocations();
  const long frees = km::test::audioThreadDeallocations();
  int blocks = 0, notes = 0;
  const auto block = [&](std::optional<int> note) {
    ++blocks;
    if (!note)
      return h.block(64);
    ++notes;
    return h.block(64, {noteAt(0, *note)});
  };

  block(24);
  REQUIRE(h.engine->jobsPosted() == 1u);
  REQUIRE(worker.client() != nullptr);
  // Nearly full in bytes and slots, so later arrivals evict (between blocks
  // this is the audio thread).
  constexpr std::size_t kFillers = 255, kFillerFrames = 30000;
  for (std::size_t i = 0; i < kFillers; ++i) {
    RetiredList retired;
    CachedRender *e = CachedRender::create(fillerKey(i), kFillerFrames, 1);
    REQUIRE(e != nullptr);
    worker.client()->cache().insert(e, retired);
    while (CachedRender *r = retired.popFront())
      CachedRender::destroy(r);
  }

  constexpr int kNotes = 20;
  bool allArrived = true;
  for (int n = 0; n < kNotes && allArrived; ++n) {
    const auto hits = h.engine->cacheHits();
    block(24 + n);
    const auto deadline = Clock::now() + 60s;
    for (int i = 1; h.engine->cacheHits() == hits; ++i) {
      std::this_thread::sleep_for(1ms); // outside the audio scope
      const bool bounded = boundedBy(
          block(i % 4 == 0 ? std::optional<int>(24 + n) : std::nullopt), 0.99f);
      if (!bounded || Clock::now() > deadline) {
        allArrived = false;
        break;
      }
    }
  }
  REQUIRE(allArrived);
  // Hits and, for the notes above the last one, misses, faster than three
  // players can end.
  while (blocks < 2000) {
    const bool on = blocks % 3 == 0;
    const int note = 24 + (blocks / 3) % (kNotes + 4);
    REQUIRE(
        boundedBy(block(on ? std::optional<int>(note) : std::nullopt), 0.99f));
  }

  const long allocated = km::test::audioThreadAllocations() - allocations;
  const long freed = km::test::audioThreadDeallocations() - frees;
  CHECK(h.engine->cacheHits() + h.engine->cacheMisses() ==
        static_cast<std::uint64_t>(notes));
  CHECK(h.engine->cacheHits() >= static_cast<std::uint64_t>(kNotes));
  CHECK(h.engine->cacheMisses() >= static_cast<std::uint64_t>(kNotes));
  CHECK(h.engine->jobsPosted() >= static_cast<std::uint64_t>(kNotes));
  std::size_t evicted = 0;
  for (std::size_t i = 0; i < kFillers; ++i)
    if (worker.client()->cache().find(fillerKey(i)) == nullptr)
      ++evicted;
  CHECK(evicted >= static_cast<std::size_t>(kNotes - 1));
  if (!km::test::allocCounterActive())
    SKIP("allocation counting is compiled out under the sanitizers");
  CHECK(allocated == 0);
  CHECK(freed == 0);
}

// ---- row 14: threads
// ---------------------------------------------------------------------------

TEST_CASE("worker, publishers and audio thread together",
          "[p4-cch-003][engine][threads]") {
  const Patch patch;
  const auto round = [&patch] {
    InstanceRenderThread thread;
    EngineHost h(48000.0, 64, &thread);
    patch.apply(h);
    h.block(64, {noteAt(0, 29)});
    REQUIRE(h.engine->jobsPosted() == 1u);

    std::atomic<bool> done{false};
    const auto publisher = [&](unsigned seed) {
      std::minstd_rand random(seed);
      auto snapshot = h.snapshot;
      const auto length =
          *ParamRegistry::instance().indexOf(std::string_view("voice.length"));
      while (!done.load()) {
        snapshot.values.setAt(length, random() % 2 == 0 ? kShort : 0.26f);
        h.engine->publish(snapshot);
        std::this_thread::sleep_for(
            std::chrono::milliseconds(1 + random() % 8));
      }
    };
    std::thread first(publisher, 1u), second(publisher, 2u);

    std::uint64_t notes = 1;
    bool bounded = true;
    const auto start = Clock::now();
    for (std::uint64_t i = 0; bounded; ++i) {
      const auto elapsed = Clock::now() - start;
      if (elapsed > 30s || (elapsed > 1s && h.engine->cacheHits() > 0))
        break;
      const bool on = i % 2 == 0;
      if (on)
        ++notes;
      const auto out = on ? h.block(64, {noteAt(0, 29)}) : h.block(64);
      bounded = boundedBy(out, 0.99f);
      std::this_thread::sleep_for(200us);
    }
    done.store(true);
    first.join();
    second.join();

    CHECK(bounded);
    CHECK(h.engine->cacheHits() > 0u);
    CHECK(h.engine->cacheMisses() > 0u);
    CHECK(h.engine->cacheHits() + h.engine->cacheMisses() == notes);
    CHECK(h.engine->jobsPosted() > 0u);
  }; // the engine's destructor stops the worker

  makeLazyStatics();
  const LargeBlocks blocks;
  const long before = LargeBlocks::live();
  round();
  CHECK(LargeBlocks::live() == before);
}

// ---- row 17: prepare, release and reset during callbacks
// ---------------------------------------

TEST_CASE("prepare, release and reset during callbacks: a callback that "
          "overlaps stop() is silent",
          "[p4-cch-003][engine]") {
  const Patch patch;
  StopProbe probe;
  ManualExecutor &exec = probe.inner;
  EngineHost h(48000.0, 64, &probe);
  patch.apply(h);
  warm(h, exec, 29);
  playHit(h, 29, 256);

  int ran = 0;
  bool silent = true;
  std::uint64_t moved = 0;
  probe.duringStop = [&] {
    ++ran;
    const Counters before = counters(h);
    silent = allZero(h.block(512, {noteAt(0, 29)})) && silent;
    h.engine->reset(); // must do nothing: the closer resets
    const Counters after = counters(h);
    moved += (after.hits - before.hits) + (after.misses - before.misses) +
             (after.posted - before.posted);
  };

  h.engine->release();
  CHECK(ran == 1);
  CHECK(exec.client == nullptr);
  CHECK(allZero(
      h.block(512, {noteAt(0, 29)}))); // released: silence until prepare()

  REQUIRE(h.prepare(48000.0, 64));
  warm(h, exec, 29); // the gate is open again and the worker is served
  playHit(h, 29, 256);
  REQUIRE(h.prepare(44100.0, 64)); // prepare() releases first
  CHECK(ran == 2);
  CHECK(silent);
  CHECK(moved == 0u);
  CHECK(probe.leftPinned == 0u);
  probe.duringStop = nullptr;
  playMiss(h, 29);
}

TEST_CASE("prepare, release and reset during callbacks",
          "[p4-cch-003][engine][threads]") {
  const Patch patch;
  const auto expected = loneHit(productOf(patch));
  const auto round = [&](int rounds) {
    InstanceRenderThread thread;
    EngineHost h(48000.0, 64, &thread);
    patch.apply(h);
    h.block(64, {noteAt(0, 29)});
    REQUIRE(h.engine->jobsPosted() == 1u);

    std::atomic<bool> done{false}, failed{false};
    std::atomic<std::uint64_t> blocks{0}, posted{h.engine->jobsPosted()};
    std::thread audio([&] {
      try {
        for (std::uint64_t i = 0; !done.load(); ++i) {
          if (i % 97 == 96)
            h.engine->reset();
          if (i % 31 == 30 && !h.engine->isIdle())
            h.engine->reset(); // what the plugin does while it is bypassed
          const int note = 29 + static_cast<int>((i / 4) % 5);
          const auto out =
              i % 4 == 0 ? h.block(64, {noteAt(0, note)}) : h.block(64);
          if (!boundedBy(out, 0.99f))
            failed.store(true);
          posted.store(h.engine->jobsPosted());
          blocks.store(i + 1);
          if (i % 8 == 7)
            std::this_thread::sleep_for(100us);
        }
      } catch (
          ...) { // a sample not written, not finite, or written past the block
        failed.store(true);
      }
    });

    std::minstd_rand random(17);
    bool progressed = true, accepted = true;
    for (int r = 0; r < rounds && progressed && !failed.load(); ++r) {
      const std::uint64_t seenBlocks = blocks.load(), seenPosts = posted.load();
      progressed = waitUntil([&] {
        return failed.load() ||
               (blocks.load() > seenBlocks + 8 && posted.load() > seenPosts);
      });
      std::this_thread::sleep_for(
          std::chrono::microseconds(random() % 12000)); // the worker mid-job
      if (r % 3 == 2) {
        h.engine->release();
        std::this_thread::sleep_for(200us);
      }
      accepted =
          h.engine->prepare(r % 3 == 0 ? 44100.0 : 48000.0, 64) && accepted;
    }
    done.store(true);
    audio.join();
    REQUIRE_FALSE(failed.load());
    REQUIRE(progressed);
    REQUIRE(accepted);

    // After all that the worker still serves: a note hits and plays the
    // reference render.
    REQUIRE(h.engine->prepare(48000.0, 64));
    const auto out = awaitHit(h, 29, expected.size());
    CHECK(sameAudio(out, expected));
  };

  makeLazyStatics();
  const LargeBlocks blocks;
  const long before = LargeBlocks::live();
  round(kGateRounds);
  CHECK(LargeBlocks::live() == before);
}

// ---- row 18: one finished render in flight
// -----------------------------------------------------

TEST_CASE("one finished render in flight", "[p4-cch-003][engine]") {
  const Patch patch;
  ManualExecutor exec;
  EngineHost h(48000.0, 64, &exec);
  patch.apply(h);

  playMiss(h, 29);
  REQUIRE(exec.render()); // the worker holds the render of 29
  playMiss(h, 29, 0);     // the same key is still pending: no second post
  playMiss(h, 36);        // another one waits in the mailbox
  exec.deliver();         // and no callback comes
  for (int i = 0; i < 3; ++i)
    REQUIRE_FALSE(exec.render());

  h.block(64); // takes the render
  REQUIRE(exec.render());
  CHECK(exec.held->key() == keyFor(patch, 36));
  exec.deliver();
  h.block(64);
  CHECK_FALSE(exec.render()); // no job is done twice
  playHit(h, 29);
  playHit(h, 36);
}

// ---- row 23: refused or dropped
// ----------------------------------------------------------------

TEST_CASE("a render the cache refused or dropped is asked for again",
          "[p4-cch-003][engine]") {
  const Patch patch;
  ManualExecutor exec;
  EngineHost h(48000.0, 64, &exec);
  patch.apply(h);
  playMiss(h, 29);

  SECTION("every slot is pinned, so the arrival finds no room") {
    std::vector<CachedRender *> pinned;
    RetiredList retired;
    for (std::size_t i = 0; i < RenderCache::kMaxEntries; ++i) {
      CachedRender *e = CachedRender::create(fillerKey(i), 1, 1);
      REQUIRE(e != nullptr);
      REQUIRE(exec.client->cache().insert(e, retired) ==
              RenderCache::InsertResult::Stored);
      exec.client->cache().pin(e);
      pinned.push_back(e);
    }
    REQUIRE(exec.serve());
    h.block(64);
    REQUIRE(exec.client->cache().find(keyFor(patch)) == nullptr);
    CHECK_FALSE(exec.render()); // the worker sees that its render was taken
    playMiss(h, 29);
    for (CachedRender *e : pinned)
      exec.client->cache().unpin(e);
  }

  SECTION("the arrival is evicted before any note plays it") {
    REQUIRE(exec.serve());
    h.block(64);
    const CachedRender *entry = entryOf(exec, keyFor(patch));
    Pressure pressure;
    REQUIRE(pressure.apply(exec.client->cache(), entry));
    REQUIRE(exec.client->cache().find(keyFor(patch)) == nullptr);
    CHECK_FALSE(exec.render());
    playMiss(h, 29);
  }

  REQUIRE(exec.serve()); // the posted job is there and ends in a hit
  h.block(64);
  playHit(h, 29);
}

// ---- row 24: too long to cache
// -----------------------------------------------------------------

TEST_CASE("a kick too long to cache plays live and posts nothing",
          "[p4-cch-003][engine]") {
  // 1.75 MiB of samples and header (Amendment 4) is 2.39 s at 192 kHz: 2.35 s fits, 2.42 s does
  // not.
  constexpr std::size_t kLimit = std::size_t{7} * 256 * 1024;
  const Patch fits{2.35f, 0.0f, false}, tooLong{2.42f, 0.0f, false};
  REQUIRE(CachedRender::bytesFor(451200, 1) <= kLimit);
  REQUIRE(CachedRender::bytesFor(464640, 1) > kLimit);

  ManualExecutor exec;
  EngineHost h(192000.0, 512, &exec);
  REQUIRE(h.prepared);
  fits.apply(h);
  warm(h, exec,
       29); // the control: the long kick that fits is rendered and hits
  playHit(h, 29, 512, 512);
  h.engine->reset();

  EngineHost plain(192000.0, 512);
  tooLong.apply(plain);
  tooLong.apply(h);
  for (int repeat = 0; repeat < 2; ++repeat) {
    auto want = plain.block(512, {noteAt(0, 29)});
    extend(plain, want, 8192, 512);
    auto got = playMiss(h, 29, 0, 512);
    extend(h, got, 8192, 512);
    CHECK(km::test::largest(want) > 0.01f);
    CHECK(sameAudio(got, want));
    CHECK_FALSE(exec.render());
    plain.engine->reset();
    h.engine->reset();
  }
}

// ---- row 26: memory at the highest rate
// ------------------------------------------------------------------

// The heap is counted for the whole process, so this case holds only in a process of its own, as ctest
// runs it: earlier cases leave blocks behind that the C library reuses or returns meanwhile.
TEST_CASE("memory at the highest rate", "[p4-cch-003][engine]") {
#if defined(__linux__) && defined(__GLIBC__)
  if (!km::test::allocCounterActive())
    SKIP("a sanitizer owns the heap: the C library's figures say nothing");
  const auto heap = [] {
    const auto info = ::mallinfo2();
    return info.uordblks + info.hblkhd;
  };
  (void)ParamRegistry::instance(); // shared by all engines, not part of one
  constexpr std::size_t kMegabyte = 1000 * 1000;
  constexpr std::size_t kEntryLimit = std::size_t{7} * 256 * 1024;
  // The longest kick that is cached (no other parameter changes what a voice or a renderer holds).
  const Patch patch{2.37f, 0.0f, false};
  REQUIRE(CachedRender::bytesFor(455040, 1) <= kEntryLimit);
  REQUIRE(CachedRender::bytesFor(455040 + 1920, 1) > kEntryLimit);

  ManualExecutor exec;
  const std::size_t before = heap();
  EngineHost h(192000.0, 512, &exec);
  REQUIRE(h.prepared);
  const std::size_t prepared = heap() - before;
  patch.apply(h);

  // More of the longest kicks than the cache holds, so it is full, one more finished render that waits
  // in the queue, and an evicted one that the worker has not freed yet: the most one engine holds.
  // The longest ones alone leave part of the cache empty, so short ones fill it before the last few.
  constexpr int kKicks = 80;
  std::size_t most = 0;
  for (int i = 0; i < kKicks; ++i) {
    if (i == 14)
      Patch{0.5f, 0.0f, false}.apply(h);
    if (i == kKicks - 6)
      patch.apply(h);
    if (exec.client != nullptr)
      exec.client->handoff().freeRetired(); // the worker's pass begins, then the block evicts
    playMiss(h, 30 + i);
    REQUIRE(exec.render(false));
    exec.deliver();
    most = std::max(most, heap() - before);
    h.engine->reset();
  }
  h.block(64);
  REQUIRE(exec.client != nullptr);
  REQUIRE(exec.client->cache().size() < static_cast<std::size_t>(kKicks)); // it was full
  playHit(h, 30 + kKicks - 1);
  most = std::max(most, heap() - before);
  UNSCOPED_INFO("largest heap of one engine: " << most << " bytes");
  CHECK(most > 40 * kMegabyte); // the measurement sees the cache, the voice and the renderer
  // The budget of 64 MB is for the plugin instance: its editor, once drawn, and the rest of the processor
  // take 4.4 MB of it (measured with the plugin, D-539).
  CHECK(most < 64 * kMegabyte - 45 * kMegabyte / 10);

  h.engine->release(); // back to what a prepared engine takes: no entry, renderer or output buffer
  const std::size_t left = heap() - before;
  UNSCOPED_INFO("prepared " << prepared << " bytes, after release() " << left);
  CHECK(left < prepared + kMegabyte);
#else
  SKIP("needs mallinfo2 of the GNU C library");
#endif
}

// The same process rule as above.
TEST_CASE("a renderer holds no more after shorter kicks than after the longest alone", "[p4-cch-003][engine]") {
#if defined(__linux__) && defined(__GLIBC__)
  if (!km::test::allocCounterActive())
    SKIP("a sanitizer owns the heap: the C library's figures say nothing");
  const auto heap = [] {
    const auto info = ::mallinfo2();
    return info.uordblks + info.hblkhd;
  };
  const auto held = [&](const std::vector<float> &lengths) {
    std::vector<float> out;
    out.reserve(500000);
    const std::size_t before = heap();
    km::engine::ReferenceRenderer renderer;
    for (const float length : lengths) {
      km::engine::RenderRequest rq;
      rq.note = 29;
      rq.velocity = 127;
      rq.sampleRate = 192000.0;
      REQUIRE(renderer.render(Patch{length, 0.0f, false}.values(), rq, out));
    }
    return heap() - before;
  };
  (void)held({0.2f}); // the shared tables of the first voice
  const std::size_t want = held({2.37f});
  CHECK(want > 10 * 1000 * 1000); // it is seen
  for (const auto &lengths : std::vector<std::vector<float>>{{0.5f, 2.37f}, {1.6f, 2.37f}, {2.1f, 2.37f}}) {
    INFO("after " << lengths[0] << " s");
    CHECK(held(lengths) < want + 64 * 1024);
  }
#else
  SKIP("needs mallinfo2 of the GNU C library");
#endif
}

// ---- row 25: where the voice went idle
// ---------------------------------------------------------

TEST_CASE("the entry knows where the voice went idle", "[p4-cch-003][engine]") {
  SECTION("the reference render reports it, for every preset and note") {
    const auto renderer = std::make_unique<km::engine::ReferenceRenderer>();
    const auto live = std::make_unique<km::engine::KickVoice>();
    live->prepare(split::kSr, 512, km::dsp::RenderQuality::Live);
    const auto reference = std::make_unique<km::engine::KickVoice>();
    reference->prepare(split::kSr, 512, km::dsp::RenderQuality::Reference);
    const std::int64_t tolerance =
        32 + std::abs(reference->reportedLatencySamples() -
                      live->reportedLatencySamples());

    std::vector<std::pair<std::string, km::engine::ParamValues>> states{
        {"default", split::effectiveOf(split::State{})}};
    for (const auto &e : km::test::corpus())
      states.emplace_back(e.name, e.effective);
    REQUIRE(states.size() > 20u);
    for (const char *needed :
         {"silent_layers_off", "raw_01", "heavy_drive_chain"}) {
      INFO(needed);
      REQUIRE(km::test::findEntry(needed) != nullptr);
    }

    std::vector<float> out, other;
    for (const auto &[name, values] : states) {
      for (const int note : {29, 36}) {
        INFO(name << ", note " << note);
        km::engine::RenderRequest request;
        request.note = note;
        request.bpm = 150.0;
        km::engine::RenderReport report;
        REQUIRE(renderer->render(values, request, out, &report));

        std::int64_t end = 0;
        {
          const km::dsp::ScopedNoDenormals noDenormals;
          std::array<float, 32> grid{};
          live->reset();
          live->setParams(values);
          live->setTempo(150.0);
          live->noteOnSlot(0, note, 127);
          while (live->slotActive(0) && end <= report.lengthSamples + 4096) {
            live->processSlot(0, grid.data(), grid.size(), false);
            end += 32;
          }
        }
        CHECK(report.soundingSamples <= report.lengthSamples);
        CHECK(std::abs(report.soundingSamples -
                       std::min(end, report.lengthSamples)) <= tolerance);
        const auto from = static_cast<std::size_t>(std::clamp<std::int64_t>(
            report.soundingSamples, 0, report.lengthSamples));
        std::size_t loud = 0;
        for (std::size_t i = from; i < out.size(); ++i)
          if (!(std::abs(out[i]) < 1e-5f))
            ++loud;
        CHECK(loud == 0u);

        if (note != 29)
          continue;
        km::engine::RenderOptions options;
        for (const std::size_t block : {std::size_t{33}, std::size_t{4096}}) {
          options.blockSize = block;
          km::engine::RenderReport again;
          REQUIRE(renderer->render(values, request, other, &again, options));
          CHECK(again.soundingSamples == report.soundingSamples);
        }
      }
    }
  }

  SECTION("the worker writes it into the entry before delivering it, and "
          "playing does not change it") {
    // A kick that decays long before its end, a silent one (the voice is idle
    // at once) and three that sound to their last sample.
    for (const char *name : {"default", "silent_layers_off", "raw_01",
                             "heavy_drive_chain", "zaag_01"}) {
      INFO(name);
      const split::State state{name, 0.0f, 3.0f};
      const auto effective = split::effectiveOf(state);
      const Product p = km::test::cached::product(effective);
      const auto sounding = static_cast<std::size_t>(p.report.soundingSamples);
      ManualExecutor exec;
      EngineHost h(48000.0, 512, &exec);
      split::setUp(h, state);
      playMiss(h, 29);
      REQUIRE(exec.render());
      CHECK(exec.held->frames() == p.samples.size());
      CHECK(exec.held->soundingFrames() == sounding);
      if (state.preset == "default")
        CHECK(exec.held->soundingFrames() < exec.held->frames() / 2);
      if (state.preset == "silent_layers_off")
        CHECK(exec.held->soundingFrames() <= 64u);
      if (state.preset == "raw_01" || state.preset == "heavy_drive_chain")
        CHECK(exec.held->soundingFrames() == exec.held->frames());
      exec.deliver();
      h.block(64);
      const CachedRender *entry = entryOf(exec, keyOf(effective));
      CHECK(entry->soundingFrames() == sounding);
      h.engine->reset();
      const auto out = playHit(h, 29, p.samples.size() + kTail, 512);
      CHECK(boundedBy(out, 0.99f));
      CHECK(allZero(out) == (state.preset == "silent_layers_off"));
      CHECK(entry->soundingFrames() == sounding);
    }
  }
}

// ---- two instances
// -----------------------------------------------------------------------------

TEST_CASE("two instances: each hits only its own renders",
          "[p4-cch-003][engine][threads]") {
  const Patch first{kShort, 0.0f, true}, second{kShort, -9.0f, true};
  const auto wantFirst = loneHit(productOf(first));
  const auto wantSecond = loneHit(productOf(second));
  REQUIRE_FALSE(sameAudio(wantFirst, wantSecond));

  SECTION("different states, both audio threads and both workers at once") {
    InstanceRenderThread threadA, threadB;
    EngineHost a(48000.0, 64, &threadA), b(48000.0, 64, &threadB);
    first.apply(a);
    second.apply(b);
    a.block(64, {noteAt(0, 29)});
    b.block(64, {noteAt(0, 29)});
    REQUIRE(a.engine->jobsPosted() == 1u);
    REQUIRE(b.engine->jobsPosted() == 1u);
    std::vector<float> gotA, gotB;
    const auto run = [](EngineHost &h, std::vector<float> &got,
                        std::size_t total) {
      try {
        for (int i = 0; i < 10; ++i) {
          got = awaitHit(h, 29, total);
          if (got.empty())
            return;
        }
      } catch (...) {
        got.clear();
      }
    };
    std::thread otherThread([&] { run(b, gotB, wantSecond.size()); });
    run(a, gotA, wantFirst.size());
    otherThread.join();
    CHECK(sameAudio(gotA, wantFirst));
    CHECK(sameAudio(gotB, wantSecond));
    CHECK(a.engine->cacheHits() == 10u);
    CHECK(b.engine->cacheHits() == 10u);
    CHECK(a.engine->jobsPosted() == 1u);
    CHECK(b.engine->jobsPosted() == 1u);
  }

  SECTION("the same state: the second renders for itself, and stopping it "
          "leaves the first alone") {
    InstanceRenderThread threadA, threadB;
    EngineHost a(48000.0, 64, &threadA);
    first.apply(a);
    a.block(64, {noteAt(0, 29)});
    REQUIRE(a.engine->jobsPosted() == 1u);
    CHECK(sameAudio(awaitHit(a, 29, wantFirst.size()), wantFirst));
    {
      EngineHost b(48000.0, 64, &threadB);
      first.apply(b);
      REQUIRE(toIdle(b));
      playMiss(b, 29); // nothing of the first instance is visible here
      CHECK(sameAudio(awaitHit(b, 29, wantFirst.size()), wantFirst));
      CHECK(sameAudio(awaitHit(a, 29, wantFirst.size()), wantFirst));
    }
    second.apply(a);
    REQUIRE(toIdle(a));
    playMiss(a, 29);
    CHECK(sameAudio(awaitHit(a, 29, wantSecond.size()), wantSecond));
  }
}

TEST_CASE(
    "two instances: an executor given to two engines serves the first only",
    "[p4-cch-003][engine][threads]") {
  const Patch patch;
  const auto expected = loneHit(productOf(patch));
  InstanceRenderThread thread;
  EngineHost a(48000.0, 64, &thread);
  patch.apply(a);
  a.block(64, {noteAt(0, 29)});
  REQUIRE(a.engine->jobsPosted() == 1u);

  const auto livePlaysOnly = [&patch](EngineHost &h) {
    REQUIRE(h.prepared);
    patch.apply(h);
    EngineHost plain(48000.0, 64);
    patch.apply(plain);
    std::vector<km::test::Midi> notes;
    for (int i = 0; i < 4; ++i)
      notes.push_back(km::test::noteOn(i * 3000, 29));
    const auto want = plain.render(12000, notes, km::test::Chunking::of(64));
    CHECK(km::test::largest(want) > 0.05f);
    for (int repeat = 0; repeat < 3; ++repeat) {
      CHECK(
          sameAudio(h.render(12000, notes, km::test::Chunking::of(64)), want));
      h.engine->reset();
      plain.engine->reset();
      std::this_thread::sleep_for(
          30ms); // time enough for a render, had one been asked for
    }
    CHECK(h.engine->cacheHits() == 0u);
    CHECK(h.engine->cacheMisses() == 0u);
    CHECK(h.engine->jobsPosted() == 0u);
  };
  {
    EngineHost b(48000.0, 64, &thread);
    livePlaysOnly(b);
    b.engine->release(); // must not stop the first engine's worker
    CHECK(sameAudio(awaitHit(a, 29, expected.size()), expected));
  }
  const Patch other{0.26f, 0.0f, false};
  REQUIRE(toIdle(a));
  other.apply(a);
  playMiss(a, 29);
  CHECK_FALSE(awaitHit(a, 29, 64).empty());

  ManualExecutor refusing;
  refusing.refuse = true;
  EngineHost c(48000.0, 64, &refusing);
  livePlaysOnly(c);
}

TEST_CASE("notes on one sample give every pin back",
          "[p4-cch-003][engine]") {
  const Patch patch;
  ManualExecutor exec;
  EngineHost h(48000.0, 512, &exec);
  REQUIRE(h.prepared);
  patch.apply(h);
  warm(h, exec, 29);
  const CachedRender *entry = entryOf(exec, keyFor(patch));
  REQUIRE(entry->pins() == 0u);
  for (int i = 0; i < 4; ++i) { // blocks without a sample: each note replaces one never heard
    h.block(0, {noteAt(0, 29)});
    CHECK(entry->pins() == 1u);
  }
  h.block(64);
  CHECK(entry->pins() == 1u);
  REQUIRE(toIdle(h));
  CHECK(entry->pins() == 0u);
}

// ---- D-531: the gate by itself
// ------------------------------------------------------------------

TEST_CASE("closing the gate waits for the callback that is inside",
          "[p4-cch-003][engine][threads]") {
  km::engine::CallbackGate gate;
  REQUIRE(gate.enter());
  std::atomic<bool> closing{false}, closed{false}, open{false};
  std::thread host([&] {
    closing.store(true);
    const km::engine::CallbackGate::Closed hold(gate);
    closed.store(true);
    while (!open.load())
      std::this_thread::sleep_for(100us);
  });
  while (!closing.load())
    std::this_thread::sleep_for(100us);
  std::this_thread::sleep_for(20ms);
  const bool closedEarly = closed.load(); // judged after the join: a REQUIRE must not leave the thread
  gate.leave();
  const bool closedInTheEnd = waitUntil([&] { return closed.load(); });
  const bool turnedAway = !gate.enter(); // and it does not count as inside
  open.store(true);
  host.join();
  CHECK_FALSE(closedEarly);
  CHECK(closedInTheEnd);
  CHECK(turnedAway);
  CHECK(gate.enter());
  gate.leave();
}

TEST_CASE("a second caller does not open the gate for the one inside",
          "[p4-cch-003][engine][threads]") {
  // JUCE's VST3 wrapper calls reset() on the host's thread, without a lock.
  km::engine::CallbackGate gate;
  REQUIRE(gate.enter()); // the block
  const bool both = gate.enter(); // a reset() during it
  if (both)
    gate.leave();
  std::atomic<bool> closing{false}, closed{false};
  std::thread host([&] {
    closing.store(true);
    const km::engine::CallbackGate::Closed hold(gate);
    closed.store(true);
  });
  while (!closing.load())
    std::this_thread::sleep_for(100us);
  std::this_thread::sleep_for(20ms);
  const bool closedEarly = closed.load();
  gate.leave();
  host.join();
  CHECK_FALSE(both);
  CHECK_FALSE(closedEarly);
  CHECK(gate.enter());
  gate.leave();
}

TEST_CASE("reset() from another thread during blocks: silent within two blocks, no render freed in use",
          "[p4-cch-003][engine][threads]") {
  const Patch patch;
  const auto expected = loneHit(productOf(patch));
  const auto round = [&](int rounds) {
    InstanceRenderThread thread;
    EngineHost h(48000.0, 64, &thread);
    patch.apply(h);
    awaitHit(h, 29, 64);

    std::atomic<bool> done{false}, failed{false}, play{true}, idle{true};
    std::atomic<std::uint64_t> blocks{0}, sounding{0};
    std::thread audio([&] {
      try {
        for (std::uint64_t i = 0; !done.load(); ++i) {
          const bool on = play.load();
          const bool note = on && i % 3 == 0;
          const auto starts = [&] { return h.engine->cacheHits() + h.engine->cacheMisses(); };
          const std::uint64_t before = starts();
          const auto out = note ? h.block(64, {noteAt(0, 29)}) : h.block(64);
          // A block that a reset() turned away starts no note, and then it has to be silent.
          if (note && starts() == before && !allZero(out))
            failed.store(true);
          if (!boundedBy(out, 0.99f))
            failed.store(true);
          idle.store(h.engine->isIdle());
          if (on && !h.engine->isIdle())
            sounding.fetch_add(1);
          blocks.fetch_add(1);
          if (i % 16 == 15)
            std::this_thread::sleep_for(50us);
        }
      } catch (...) {
        failed.store(true);
      }
    });
    std::minstd_rand random(23);
    bool progressed = true, silenced = true, accepted = true;
    for (int r = 0; r < rounds && progressed && silenced && !failed.load(); ++r) {
      const std::uint64_t heard = sounding.load();
      progressed = waitUntil([&] { return failed.load() || sounding.load() > heard + 4; });
      for (int k = 0; k < 20; ++k) // while notes start
        h.engine->reset();
      play.store(false);
      std::uint64_t at = blocks.load();
      progressed = waitUntil([&] { return blocks.load() >= at + 2; }) && progressed;
      std::this_thread::sleep_for(std::chrono::microseconds(random() % 60));
      h.engine->reset();
      at = blocks.load();
      progressed = waitUntil([&] { return blocks.load() >= at + 3; }) && progressed;
      silenced = idle.load();
      if (r % 4 == 3) { // what a host does next: the render that played is freed here
        play.store(true);
        at = blocks.load();
        progressed = waitUntil([&] { return blocks.load() >= at + 3; }) && progressed;
        h.engine->reset();
        h.engine->release();
        accepted = h.engine->prepare(48000.0, 64) && accepted;
      }
      play.store(true);
    }
    done.store(true);
    audio.join();
    REQUIRE_FALSE(failed.load());
    REQUIRE(progressed);
    REQUIRE(accepted);
    CHECK(silenced);
    const auto out = awaitHit(h, 29, expected.size());
    CHECK(sameAudio(out, expected));
  };
  makeLazyStatics();
  const LargeBlocks large;
  const long before = LargeBlocks::live();
  round(kGateRounds);
  CHECK(LargeBlocks::live() == before);
}

// ---- D-535: the rate of the engine is the rate its key names
// -----------------------------------------------------------------

TEST_CASE("a render at a fractional rate is the render its key names",
          "[p4-cch-003][engine]") {
  constexpr double kFractional = 48000.00049; // the key counts in mHz: 48000
  REQUIRE(km::engine::quantiseSampleRate(kFractional) == split::kSr);
  const Patch patch;
  const Product want = productOf(patch);
  ManualExecutor exec;
  EngineHost h(kFractional, 512, &exec);
  REQUIRE(h.prepared);
  patch.apply(h);
  playMiss(h, 29);
  REQUIRE(exec.render());
  CHECK(exec.held->key() == keyFor(patch));
  CHECK(exec.held->sampleRate() == split::kSr);
  CHECK(sameAudio({exec.held->samples(), exec.held->samples() + exec.held->frames()}, want.samples));
}

// ---- P4-CCH-004: a new state while the worker renders the old one
// -----------------------------------------------------------------

TEST_CASE("a job posted during a render changes neither render",
          "[p4-cch-004][engine][threads]") {
  const Patch longState{8.0f, 0.0f, false}, shortState;
  WatchedThread worker;
  EngineHost h(48000.0, 64, &worker);
  REQUIRE(h.prepared);

  // The long render takes tens of milliseconds; when it still ends before the next job is posted,
  // another uncached pair of notes is tried.
  int note = 31;
  bool overlapped = false;
  for (; note < 41; ++note) {
    longState.apply(h);
    playMiss(h, note);
    REQUIRE(waitUntil([&] { return worker.midJob(); }));
    shortState.apply(h);
    playMiss(h, note);
    overlapped = worker.insideRender();
    if (overlapped)
      break;
  }
  REQUIRE(overlapped);

  const auto checkEntry = [&](const Patch &patch) {
    const CachedRender *entry = nullptr;
    REQUIRE(waitUntil([&] {
      h.block(64);
      entry = worker.client()->cache().find(keyFor(patch, note));
      return entry != nullptr;
    }));
    const Product want = productOf(patch, note);
    REQUIRE(entry->frames() == want.samples.size());
    CHECK(sameAudio({entry->samples(), entry->samples() + entry->frames()},
                    want.samples));
  };
  checkEntry(shortState); // first: a render of the long state must not be found here
  checkEntry(longState);
}

// ---- shutdown
// ----------------------------------------------------------------------------------

TEST_CASE(
    "shutdown during a render: release and destruction leave nothing behind",
    "[p4-cch-003][engine][threads]") {
  const Patch cachedState, longState{8.0f, 0.0f, false};
  const auto expected = loneHit(productOf(cachedState));

  // A hit is playing while the worker renders an 8 s kick.
  const auto busy = [&](EngineHost &h, const WatchedThread &worker) {
    cachedState.apply(h);
    h.block(64, {noteAt(0, 29)});
    REQUIRE(h.engine->jobsPosted() >= 1u);
    REQUIRE(sameAudio(awaitHit(h, 29, expected.size()), expected));
    REQUIRE(toIdle(h));
    // The render takes tens of milliseconds; on a loaded machine it can still end
    // before the hit starts, then another uncached kick is asked for.
    bool overlapped = false;
    for (int note = 31; note < 41 && !overlapped; ++note) {
      longState.apply(h);
      playMiss(h, note);
      REQUIRE(waitUntil([&] { return worker.midJob(); }));
      cachedState.apply(h);
      playHit(h, 29, 64);
      overlapped = worker.insideRender();
    }
    REQUIRE(overlapped);
  };
  const auto quiet = [](const WatchedThread &worker) {
    const auto calls = worker.calls();
    CHECK_FALSE(worker.insideRender());
    std::this_thread::sleep_for(40ms);
    CHECK(worker.calls() == calls); // the worker is gone
  };
  const auto round = [&] {
    {
      WatchedThread worker;
      EngineHost h(48000.0, 64, &worker);
      busy(h, worker);
      h.engine->release();
      quiet(worker);
      CHECK(allZero(h.block(512, {noteAt(0, 29)})));
      REQUIRE(h.prepare(48000.0, 64));
      playMiss(h, 29); // the entries were freed
      CHECK(sameAudio(awaitHit(h, 29, expected.size()), expected));
    }
    WatchedThread worker;
    {
      EngineHost h(48000.0, 64, &worker);
      busy(h, worker);
    } // destroyed mid-job with a hit playing
    quiet(worker);
  };

  makeLazyStatics();
  const LargeBlocks blocks;
  const long before = LargeBlocks::live();
  round();
  CHECK(LargeBlocks::live() == before);
}

// ---- what the review asked for on top
// ----------------------------------------------------------

TEST_CASE("a stored render over the safety ceiling is clamped on every path",
          "[p4-cch-003][engine]") {
  // No renderer makes such an entry: the clamp to 16 (D-454) is what keeps it off the output if one ever
  // does. The oracle is the same entry clamped beforehand.
  const Patch patch;
  const auto stream = [&](float master, bool clampedBefore) {
    ManualExecutor exec;
    EngineHost h(48000.0, 64, &exec);
    patch.apply(h);
    h.set("master.gain", master);
    playMiss(h, 29);
    REQUIRE(exec.render());
    float *x = exec.held->samples();
    for (std::size_t i = 0; i < exec.held->frames(); ++i) {
      x[i] *= i % 700 < 90 ? 4e16f : 30.0f;
      if (clampedBefore)
        x[i] = std::clamp(x[i], -16.0f, 16.0f);
    }
    exec.deliver();
    h.block(64);
    h.engine->reset();
    // Alone, then faster than three players can end: a taken player's last samples count too.
    auto out = playHit(h, 29, 4096);
    for (int i = 0; i < 6; ++i) {
      const auto part = playHit(h, 29, 64);
      out.insert(out.end(), part.begin(), part.end());
    }
    extend(h, out, out.size() + 2048);
    return out;
  };
  for (const float master : {-6.0f, 0.0f, 12.0f}) {
    INFO("master " << master);
    const auto want = stream(master, true);
    REQUIRE(km::test::largest(want) > 0.1f);
    if (master <= 0.0f) // above 0 dB the gain comes before the clamp, so the two differ on purpose
      CHECK(sameAudio(stream(master, false), want));
    else
      CHECK(boundedBy(stream(master, false), 0.99f));
  }
}

TEST_CASE("a callback that meets prepare() in mid-kick is silent and the next note is right",
          "[p4-cch-003][engine]") {
  const Patch patch;
  const auto expected = loneHit(productOf(patch));
  EngineHost fresh(48000.0, 64);
  patch.apply(fresh);
  auto live = fresh.block(64, {noteAt(0, 36)});
  extend(fresh, live, expected.size());

  StopProbe probe;
  EngineHost h(48000.0, 64, &probe);
  patch.apply(h);
  for (const bool cached : {false, true}) {
    INFO("the kick that prepare() meets is " << (cached ? "cached" : "live"));
    if (cached) {
      playHit(h, 29, 1024); // stored in the first round
    } else {
      auto out = playMiss(h, 29);
      extend(h, out, 1024);
    }
    REQUIRE_FALSE(h.engine->isIdle());
    bool silent = false;
    probe.duringStop = [&] { silent = allZero(h.block(64, {noteAt(0, 29)})); };
    REQUIRE(h.prepare(48000.0, 64));
    probe.duringStop = nullptr;
    CHECK(silent);
    CHECK(h.engine->isIdle());
    CHECK(allZero(h.block(512))); // nothing resumes

    auto out = playMiss(h, 36);
    extend(h, out, live.size());
    CHECK(sameAudio(out, live));
    REQUIRE(toIdle(h));
    warm(h, probe.inner, 29);
    CHECK(sameAudio(playHit(h, 29, expected.size()), expected));
    REQUIRE(toIdle(h));
  }
  CHECK(probe.leftPinned == 0u);
}

TEST_CASE("a burst of changes with a note on each: the newest is rendered first and none starves",
          "[p4-cch-004][engine]") {
  constexpr int kStates = 12;
  const auto state = [](int i) { return Patch{kShort, -0.5f * static_cast<float>(i), true}; };
  ManualExecutor exec;
  EngineHost h(48000.0, 64, &exec);
  // The worker finishes one job per burst. The state asked for last is served, so each burst stores the
  // last one that is still missing.
  for (int burst = 0; burst < kStates; ++burst) {
    const Counters before = counters(h);
    for (int i = 0; i < kStates; ++i) {
      state(i).apply(h);
      h.block(64, {noteAt(0, 29)});
    }
    CHECK(h.engine->cacheHits() - before.hits == static_cast<std::uint64_t>(burst));
    REQUIRE(exec.render());
    CHECK(exec.held->key() == keyFor(state(kStates - 1 - burst)));
    exec.deliver();
    h.block(64);
  }
  for (int i = 0; i < kStates; ++i) {
    REQUIRE(toIdle(h));
    const Patch patch = state(i);
    patch.apply(h);
    const auto expected = loneHit(productOf(patch));
    CHECK(sameAudio(playHit(h, 29, expected.size()), expected));
  }
}

TEST_CASE("an entry three players play stays while the cache is full",
          "[p4-cch-003][engine]") {
  const Patch patch;
  ManualExecutor plainExec, exec;
  EngineHost plain(48000.0, 64, &plainExec), h(48000.0, 64, &exec);
  patch.apply(plain);
  patch.apply(h);
  warm(plain, plainExec, 29);
  warm(h, exec, 29);
  Pressure pressure;
  auto want = playHit(plain, 29);
  auto got = playHit(h, 29);
  for (int i = 0; i < 2; ++i) { // 64 samples apart: each fade takes 144
    auto part = playHit(plain, 29);
    want.insert(want.end(), part.begin(), part.end());
    part = playHit(h, 29);
    got.insert(got.end(), part.begin(), part.end());
  }
  CachedRender *entry = entryOf(exec, keyFor(patch));
  REQUIRE(entry->pins() == 3u);
  while (entry->pins() > 0u) {
    REQUIRE_FALSE(pressure.apply(exec.client->cache(), entry));
    REQUIRE(got.size() < 2 * kShortFrames);
    extend(plain, want, want.size() + 64);
    extend(h, got, got.size() + 64);
  }
  CHECK(sameAudio(got, want));
  CHECK(pressure.apply(exec.client->cache(), entry));
}

TEST_CASE("shutdown with a finished render that nobody took",
          "[p4-cch-003][engine]") {
  const Patch patch;
  makeLazyStatics();
  const LargeBlocks blocks;
  const long before = LargeBlocks::live();
  for (const bool delivered : {false, true})
    for (const bool destroy : {false, true}) {
      INFO("delivered " << delivered << ", destroy " << destroy);
      ManualExecutor exec;
      auto h = std::make_unique<EngineHost>(48000.0, 64, &exec);
      patch.apply(*h);
      playMiss(*h, 29);
      REQUIRE(exec.render());
      if (delivered)
        exec.deliver(); // it waits in the queue
      if (!destroy) {
        REQUIRE(h->prepare(48000.0, 64));
        h->block(64);
        CHECK(exec.client->cache().size() == 0u); // it does not reach the new cache
        playMiss(*h, 29);
      }
      h.reset();
      CHECK(exec.client == nullptr);
      CHECK(exec.held == nullptr);
    }
  CHECK(LargeBlocks::live() == before);
}
