// P4-CCH-002 acceptance tests (docs/contracts/P4-CCH-002.md,
// engine/RenderCache.h): render cache storage, least recently used out first
// under a byte cap. Rows 1 to 8 of the contract, plus one case per guarantee of
// the header. Keys are real RenderKeys of synthetic states, every random draw
// seeded.
//
// The test owns a reference LRU (Model) and accounts for every entry it hands
// over: each one must come back on a RetiredList exactly once or stay in the
// cache, whose destructor frees it (LeakSanitizer checks that in CI).
#include "AllocCounter.h"
#include "dsp/Realtime.h"
#include "engine/RenderCache.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <utility>
#include <vector>

using namespace km::engine;
using Result = RenderCache::InsertResult;

namespace {

constexpr std::size_t kMiB = std::size_t{1} << 20;
constexpr std::size_t kSizeMax = std::numeric_limits<std::size_t>::max();

using KeyPtr = std::unique_ptr<RenderKey>; // 8280 bytes: keys live on the heap

/// A distinct real key per id (the drawn-curve word carries the id).
KeyPtr makeKey(std::uint64_t id, double sampleRate = 48000.0) {
    RenderContext ctx;
    ctx.sampleRate = sampleRate;
    ctx.curvesHash = id + 1;
    auto key = std::make_unique<RenderKey>();
    makeRenderKey(ParamValues{}, ctx, *key);
    return key;
}

/// The bytes of an entry as the contract defines them, independent of
/// bytesFor().
constexpr std::size_t entryBytes(std::size_t frames, int channels) {
    return sizeof(CachedRender) + frames * static_cast<std::size_t>(channels) * sizeof(float);
}

/// Uniform in [low, high]. std::uniform_int_distribution is implementation-defined: from one seed libc++ and
/// libstdc++ draw different scripts, and a coverage count that one meets the other can miss (D-457). The
/// engine's own output is fixed by the standard. The modulo bias is below 1e-12 for the ranges used here.
template <class T> class UniformInt {
public:
    UniformInt(T low, T high) : low_(low), span_(static_cast<std::uint64_t>(high - low) + 1) {}
    T operator()(std::mt19937_64& rng) const { return low_ + static_cast<T>(rng() % span_); }

private:
    T low_;
    std::uint64_t span_;
};

/// Entries as ints, so a sequence of retirements reads in a failure message.
using Serials = std::vector<int>;

/// The reference LRU of the contract.
struct Model {
    struct Item {
        int serial;
        int key;
        std::size_t bytes;
        int pins = 0;
    };
    std::size_t cap;
    std::vector<Item> lru{}; ///< front: least recently used
    std::size_t byBytes = 0,
                bySlots = 0; ///< evictions forced by the byte cap or by the slot limit

    [[nodiscard]] std::size_t used() const {
        std::size_t n = 0;
        for (const auto& i : lru)
            n += i.bytes;
        return n;
    }
    [[nodiscard]] std::ptrdiff_t at(int key) const {
        for (std::size_t i = 0; i < lru.size(); ++i)
            if (lru[i].key == key)
                return static_cast<std::ptrdiff_t>(i);
        return -1;
    }
    void touch(std::ptrdiff_t i) { std::rotate(lru.begin() + i, lru.begin() + i + 1, lru.end()); }

    Result insert(const Item& item, Serials& retired) {
        if (item.bytes > cap) {
            retired.push_back(item.serial);
            return Result::TooLarge;
        }
        if (const auto i = at(item.key); i >= 0) {
            touch(i);
            retired.push_back(item.serial);
            return Result::Duplicate;
        }
        std::size_t freeBytes = cap - used(), freeSlots = RenderCache::kMaxEntries - lru.size();
        std::vector<std::size_t> victims;
        for (std::size_t i = 0; i < lru.size() && (freeBytes < item.bytes || freeSlots == 0); ++i) {
            if (lru[i].pins > 0)
                continue;
            (freeBytes < item.bytes ? byBytes : bySlots) += 1;
            victims.push_back(i);
            freeBytes += lru[i].bytes;
            ++freeSlots;
        }
        if (freeBytes < item.bytes || freeSlots == 0) {
            retired.push_back(item.serial);
            return Result::NoRoom;
        }
        for (const std::size_t v : victims)
            retired.push_back(lru[v].serial);
        for (auto v = victims.rbegin(); v != victims.rend(); ++v)
            lru.erase(lru.begin() + static_cast<std::ptrdiff_t>(*v));
        lru.push_back(item);
        return Result::Stored;
    }
    void clear(Serials& retired) {
        std::vector<Item> kept;
        for (const auto& i : lru) {
            if (i.pins > 0)
                kept.push_back(i);
            else
                retired.push_back(i.serial);
        }
        lru = kept;
    }
};

/// A cache under test next to the model: every operation goes to both and they
/// must agree.
struct Rig {
    struct Handed {
        int serial;
        int key;
        std::size_t frames;
        int channels;
    };

    std::unique_ptr<RenderCache> cache;
    Model model;
    RetiredList retired;
    std::map<const CachedRender*, Handed> held; ///< entries handed to the cache and not yet returned
    std::map<int, CachedRender*> bySerial;
    std::map<int, KeyPtr> keys;
    Serials history; ///< every retirement, in order
    std::array<int, 4> outcomes{}; ///< inserts so far by the result the model expects
    int nextSerial = 0;

    explicit Rig(std::size_t cap) : cache(std::make_unique<RenderCache>(cap)), model{cap} {}

    const RenderKey& key(int id) {
        auto& k = keys[id];
        if (!k)
            k = makeKey(static_cast<std::uint64_t>(id));
        return *k;
    }

    CachedRender* make(int keyId, std::size_t frames, int channels) {
        CachedRender* e = CachedRender::create(key(keyId), frames, channels);
        REQUIRE(e != nullptr);
        return e;
    }

    /// Frees what is on the retired list and returns the serials in list order.
    /// Each entry must be one the cache was given and has not returned before,
    /// with its header intact.
    Serials drain() {
        Serials out;
        for (int guard = 0; guard < 5000; ++guard) {
            const std::size_t before = retired.size();
            CachedRender* e = retired.popFront();
            if (e == nullptr)
                break;
            REQUIRE(retired.size() + 1 == before);
            const auto it = held.find(e);
            REQUIRE(it != held.end());
            CHECK(e->frames() == it->second.frames);
            CHECK(e->channels() == it->second.channels);
            CHECK(e->pins() == 0);
            CHECK(e->key() == key(it->second.key));
            out.push_back(it->second.serial);
            bySerial.erase(it->second.serial);
            held.erase(it);
            CachedRender::destroy(e);
        }
        REQUIRE(retired.empty());
        REQUIRE(retired.size() == 0);
        history.insert(history.end(), out.begin(), out.end());
        return out;
    }

    void checkTotals() {
        CHECK(cache->size() == model.lru.size());
        CHECK(cache->bytesUsed() == model.used());
        CHECK(cache->bytesUsed() <= cache->capBytes());
        CHECK(held.size() == model.lru.size());
    }

    /// Inserts a new entry; returns its serial.
    int insert(int keyId, std::size_t frames = 0, int channels = 1) {
        CachedRender* e = make(keyId, frames, channels);
        const int serial = nextSerial++;
        held[e] = Handed{serial, keyId, frames, channels};
        bySerial[serial] = e;
        Serials expected;
        const Result want = model.insert({serial, keyId, entryBytes(frames, channels)}, expected);
        ++outcomes[static_cast<std::size_t>(want)];
        const Result got = cache->insert(e, retired);
        INFO("insert serial " << serial << " key " << keyId);
        CHECK(static_cast<int>(got) == static_cast<int>(want));
        CHECK(drain() == expected);
        checkTotals();
        return serial;
    }

    CachedRender* find(int keyId) {
        const auto i = model.at(keyId);
        CachedRender* got = cache->find(key(keyId));
        INFO("find key " << keyId);
        if (i < 0) {
            CHECK(got == nullptr);
        } else {
            CHECK(got == bySerial.at(model.lru[static_cast<std::size_t>(i)].serial));
            model.touch(i);
        }
        return got;
    }

    /// The stored entry of a key without asking the cache (no recency change).
    CachedRender* entry(int keyId) {
        const auto i = model.at(keyId);
        REQUIRE(i >= 0);
        return bySerial.at(model.lru[static_cast<std::size_t>(i)].serial);
    }
    void pin(int keyId) {
        cache->pin(entry(keyId));
        ++model.lru[static_cast<std::size_t>(model.at(keyId))].pins;
    }
    void unpin(int keyId) {
        cache->unpin(entry(keyId));
        --model.lru[static_cast<std::size_t>(model.at(keyId))].pins;
    }
    /// Clears both and returns what left: the unpinned entries, least recently
    /// used first, so this also reads out the cache's recency order.
    Serials clear() {
        Serials expected;
        model.clear(expected);
        cache->clear(retired);
        const Serials got = drain();
        CHECK(got == expected);
        checkTotals();
        return got;
    }
};

void fillPattern(CachedRender& e, float seed) {
    const std::size_t n = e.frames() * static_cast<std::size_t>(e.channels());
    for (std::size_t i = 0; i < n; ++i)
        e.samples()[i] = seed + static_cast<float>(i);
}
bool hasPattern(const CachedRender& e, float seed) {
    const std::size_t n = e.frames() * static_cast<std::size_t>(e.channels());
    for (std::size_t i = 0; i < n; ++i)
        if (e.samples()[i] != seed + static_cast<float>(i))
            return false;
    return true;
}

/// One step of a seeded script (rows 2 and 8).
struct Step {
    enum class Op : std::uint8_t { Insert, Find } op;
    int key;
    std::size_t frames;
    int channels;
};

/// Inserts, find hits, find misses and duplicate inserts. The first 60 percent
/// are small entries, mostly inserted (the 256 slot limit binds), the rest mixes
/// large ones (the byte cap binds). The model decides which keys are present, so the
/// script does not depend on the cache under test.
std::vector<Step> makeScript(std::uint64_t seed, std::size_t steps, std::size_t cap) {
    std::mt19937_64 rng(seed);
    UniformInt<int> percent(0, 99);
    UniformInt<std::size_t> small(0, 64), large(8000, 100000);
    Model model{cap};
    std::vector<Step> script;
    std::map<int, std::pair<std::size_t, int>> shape; // key id -> frames, channels
    int nextKey = 0;
    auto present = [&] {
        UniformInt<std::size_t> pick(0, model.lru.size() - 1);
        return model.lru[pick(rng)].key;
    };
    for (std::size_t s = 0; s < steps; ++s) {
        const int roll = percent(rng);
        const bool bigPhase = s >= steps * 6 / 10;
        const int inserts = bigPhase ? 55 : 72;
        Serials ignored;
        if (roll < inserts || model.lru.empty()) { // insert: a new key, or one seen
                                                   // before and evicted since
            int key = nextKey;
            if (nextKey > 8 && percent(rng) < 10) {
                UniformInt<int> old(0, nextKey - 1);
                key = old(rng);
            }
            if (key == nextKey) {
                ++nextKey;
                const bool big = bigPhase && percent(rng) < 45;
                shape[key] = {big ? large(rng) : small(rng), percent(rng) < 30 ? 2 : 1};
            }
            const auto [frames, channels] = shape[key];
            script.push_back({Step::Op::Insert, key, frames, channels});
            model.insert({static_cast<int>(s), key, entryBytes(frames, channels)}, ignored);
        } else if (roll < inserts + 7) { // duplicate insert of a stored key
            const int key = present();
            const auto [frames, channels] = shape[key];
            script.push_back({Step::Op::Insert, key, frames, channels});
            model.insert({static_cast<int>(s), key, entryBytes(frames, channels)}, ignored);
        } else if (roll < 92) { // find hit
            const int key = present();
            script.push_back({Step::Op::Find, key, 0, 1});
            model.touch(model.at(key));
        } else { // find miss: an evicted key when there is one, else a key never
                 // inserted
            UniformInt<int> any(0, std::max(0, nextKey - 1));
            int key = any(rng);
            if (model.at(key) >= 0)
                key = nextKey + 1000000;
            script.push_back({Step::Op::Find, key, 0, 1});
        }
    }
    return script;
}

} // namespace

// ---------------------------------------- the entry

TEST_CASE("an entry is one block of header and zeroed samples, with its rate "
          "from the key",
          "[p4-cch-002][cache]") {
    static_assert(alignof(CachedRender) == 16);
    CHECK(CachedRender::bytesFor(0, 1) == sizeof(CachedRender));
    CHECK(CachedRender::bytesFor(0, 2) == sizeof(CachedRender));
    CHECK(CachedRender::bytesFor(1, 1) == sizeof(CachedRender) + 4);
    CHECK(CachedRender::bytesFor(96000, 2) == sizeof(CachedRender) + 768000);
    CHECK(CachedRender::bytesFor(400001, 1) == entryBytes(400001, 1));

    const std::array<std::pair<std::size_t, int>, 5> shapes{{{0, 1}, {1, 1}, {3, 2}, {1023, 1}, {96000, 2}}};
    const std::array<double, 5> rates{44100.0, 48000.0, 96000.0, 192000.0, 44100.5};
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        const auto [frames, channels] = shapes[i];
        INFO(frames << " frames, " << channels << " channels at " << rates[i]);
        const KeyPtr key = makeKey(i, rates[i]);
        const std::size_t samples = frames * static_cast<std::size_t>(channels);
        // Dirty the heap first, so zeroed samples are the entry's own work.
        for (int pass = 0; pass < 2; ++pass) {
            std::vector<unsigned char> dirt(entryBytes(frames, channels), 0xFF);
            REQUIRE(dirt.back() == 0xFF);
        }
        km::test::setHeapFill(0xFF);
        long blocks = 0, frees = 0;
        CachedRender* e = nullptr;
        {
            km::test::AudioThreadScope counted;
            const long before = km::test::audioThreadAllocations();
            e = CachedRender::create(*key, frames, channels);
            blocks = km::test::audioThreadAllocations() - before;
        }
        km::test::clearHeapFill();
        REQUIRE(e != nullptr);
        CHECK(e->frames() == frames);
        CHECK(e->channels() == channels);
        CHECK(e->sampleRate() == static_cast<double>(key->data[3]) / 1000.0);
        CHECK(e->sampleRate() == rates[i]);
        CHECK(e->pins() == 0);
        CHECK(e->bytes() == entryBytes(frames, channels));
        CHECK(e->bytes() == CachedRender::bytesFor(frames, channels));
        CHECK(reinterpret_cast<std::uintptr_t>(e) % 16 == 0);
        CHECK(reinterpret_cast<std::uintptr_t>(e->samples()) % 16 == 0);
        const auto* begin = reinterpret_cast<const unsigned char*>(e);
        const auto* data = reinterpret_cast<const unsigned char*>(e->samples());
        CHECK(data + samples * sizeof(float) == begin + e->bytes()); // samples end at the end of the block
        CHECK(static_cast<const CachedRender*>(e)->samples() == e->samples());
        CHECK(std::all_of(e->samples(), e->samples() + samples, [](float x) { return x == 0.0f; }));
        fillPattern(*e, 0.5f); // the whole buffer is writable (ASan in CI) and
                               // leaves the header alone
        CHECK(hasPattern(*e, 0.5f));
        CHECK(e->frames() == frames);
        // The entry keeps its own copy of the key.
        const KeyPtr original = std::make_unique<RenderKey>(*key);
        key->data[2] += 1;
        CHECK(e->key() == *original);
        CHECK(e->key().words == original->words);
        {
            km::test::AudioThreadScope counted;
            const long before = km::test::audioThreadDeallocations();
            CachedRender::destroy(e);
            CachedRender::destroy(nullptr); // a no-op
            frees = km::test::audioThreadDeallocations() - before;
        }
        if (km::test::allocCounterActive()) {
            CHECK(blocks == 1);
            CHECK(frees == 1);
        }
    }
}

TEST_CASE("an invalid channel count or an impossible size makes no entry", "[p4-cch-002][cache]") {
    const KeyPtr key = makeKey(1);
    CachedRender* control = CachedRender::create(*key, 4, 1);
    REQUIRE(control != nullptr);
    CachedRender::destroy(control);

    for (const int channels : {0, 3, 4, -1, -2, INT_MIN, INT_MAX}) {
        INFO("channels " << channels);
        CHECK(CachedRender::bytesFor(16, channels) == 0);
        CHECK(CachedRender::bytesFor(0, channels) == 0);
        CachedRender* e = CachedRender::create(*key, 16, channels);
        CHECK(e == nullptr);
        CachedRender::destroy(e);
    }
    const std::size_t header = sizeof(CachedRender);
    const std::size_t largestMono = (kSizeMax - header) / 4;
    const std::array<std::pair<std::size_t, int>, 6> overflow{{{kSizeMax, 1},
                                                               {kSizeMax, 2},
                                                               {kSizeMax / 4 + 1, 1}, // x 4 wraps to 0
                                                               {kSizeMax / 8 + 1, 2}, // x 8 wraps to 0
                                                               {largestMono + 1, 1},  // the header wraps it
                                                               {largestMono / 2 + 1, 2}}};
    for (const auto& [frames, channels] : overflow) {
        INFO(frames << " frames, " << channels << " channels");
        // REQUIRE: a create() that trusted a wrapped size would write past a tiny block.
        REQUIRE(CachedRender::bytesFor(frames, channels) == 0);
        CachedRender* e = CachedRender::create(*key, frames, channels);
        CHECK(e == nullptr);
        CachedRender::destroy(e);
    }
    CHECK(CachedRender::bytesFor(largestMono, 1) == header + largestMono * 4);
    // A size that fits std::size_t but that no allocator gives: nullptr, no
    // throw. Sanitizer allocators abort on such a request instead, so only where
    // the plain allocator runs.
    if (km::test::allocCounterActive()) {
        for (const std::size_t frames : {largestMono, std::size_t{1} << 60}) {
            INFO(frames << " frames");
            CachedRender* e = CachedRender::create(*key, frames, 1);
            CHECK(e == nullptr);
            CachedRender::destroy(e);
        }
    }
}

TEST_CASE("the retired list is first in, first out", "[p4-cch-002][cache]") {
    std::array<CachedRender*, 3> e{};
    for (std::size_t i = 0; i < e.size(); ++i) {
        e[i] = CachedRender::create(*makeKey(i), i, 1);
        REQUIRE(e[i] != nullptr);
    }
    RetiredList list, other;
    CHECK(list.empty());
    CHECK(list.size() == 0);
    CHECK(list.front() == nullptr);
    CHECK(list.popFront() == nullptr);
    list.pushBack(e[0]);
    REQUIRE(list.size() == 1);
    REQUIRE(list.popFront() == e[0]);
    CHECK(list.empty());
    CHECK(list.front() == nullptr);
    for (auto* x : e)
        list.pushBack(x);
    CHECK(list.size() == 3);
    CHECK_FALSE(list.empty());
    CHECK(list.front() == e[0]);
    REQUIRE(list.popFront() == e[0]);
    list.pushBack(e[0]); // a popped entry goes on again, behind the others
    REQUIRE(list.popFront() == e[1]);
    other.pushBack(e[1]); // or onto another list, with no tail of the first one attached
    CHECK(other.size() == 1);
    REQUIRE(other.popFront() == e[1]);
    CHECK(other.popFront() == nullptr);
    REQUIRE(list.popFront() == e[2]);
    REQUIRE(list.popFront() == e[0]);
    CHECK(list.popFront() == nullptr);
    CHECK(list.size() == 0);
    for (auto* x : e)
        CachedRender::destroy(x);
}

// ---------------------------------------- row 1

TEST_CASE("100 two-second stereo kicks stay under 32 MB and leave oldest first", "[p4-cch-002][cache]") {
    constexpr std::size_t kCap = 33554432;
    static_assert(RenderCache::kDefaultCapBytes == kCap);
    static_assert(RenderCache::kMaxEntries == 256);
    auto cache = std::make_unique<RenderCache>();
    CHECK(cache->capBytes() == kCap);
    CHECK(cache->size() == 0);
    CHECK(cache->bytesUsed() == 0);

    const std::size_t each = entryBytes(96000, 2);
    const std::size_t fit = kCap / each;
    CHECK(fit == 43);
    std::vector<KeyPtr> keys;
    std::map<const CachedRender*, int> held;
    RetiredList retired;
    std::vector<int> left;
    for (int i = 0; i < 100; ++i) {
        INFO("insert " << i);
        keys.push_back(makeKey(static_cast<std::uint64_t>(i)));
        CachedRender* e = CachedRender::create(*keys.back(), 96000, 2);
        REQUIRE(e != nullptr);
        REQUIRE(e->bytes() == each);
        held[e] = i;
        REQUIRE(cache->insert(e, retired) == Result::Stored);
        CHECK(cache->bytesUsed() <= kCap);
        const std::size_t stored = std::min<std::size_t>(static_cast<std::size_t>(i) + 1, fit);
        CHECK(cache->size() == stored);
        CHECK(cache->bytesUsed() == stored * each);
        CHECK(retired.size() == (static_cast<std::size_t>(i) >= fit ? 1u : 0u));
        for (int guard = 0; guard < 101; ++guard) {
            CachedRender* gone = retired.popFront();
            if (gone == nullptr)
                break;
            const auto it = held.find(gone);
            REQUIRE(it != held.end()); // handed back exactly once
            left.push_back(it->second);
            held.erase(it);
            CachedRender::destroy(gone);
        }
    }
    // Every entry is accounted for: evicted oldest first, or still in the cache.
    const int evicted = 100 - static_cast<int>(fit);
    REQUIRE(left.size() == static_cast<std::size_t>(evicted));
    for (int i = 0; i < evicted; ++i)
        CHECK(left[static_cast<std::size_t>(i)] == i);
    CHECK(held.size() == fit);
    for (int i = 0; i < 100; ++i) {
        INFO("key " << i);
        CachedRender* found = cache->find(*keys[static_cast<std::size_t>(i)]);
        if (i < evicted) {
            CHECK(found == nullptr);
        } else {
            REQUIRE(found != nullptr);
            REQUIRE(held.count(found) == 1);
            CHECK(held[found] == i);
        }
    }
    // The survivors are freed by the cache's destructor.
}

// ---------------------------------------- row 2

TEST_CASE("recency follows find, against a model", "[p4-cch-002][cache]") {
    constexpr std::size_t kCap = 3 * kMiB;
    constexpr std::uint64_t kSeed = 0x2B17;
    INFO("seed " << kSeed);
    const auto script = makeScript(kSeed, 1000, kCap);
    Rig rig(kCap);
    for (std::size_t s = 0; s < script.size(); ++s) {
        INFO("step " << s);
        const Step& step = script[s];
        if (step.op == Step::Op::Insert)
            rig.insert(step.key, step.frames, step.channels);
        else
            rig.find(step.key);
        rig.checkTotals();
    }
    // The script met both limits.
    CHECK(rig.model.bySlots > 10);
    CHECK(rig.model.byBytes > 100);
    CHECK(rig.history.size() > 200);
    rig.clear(); // what is left, in recency order
}

// ---------------------------------------- row 3

TEST_CASE("bytesUsed is the sum of the entry sizes, exactly", "[p4-cch-002][cache]") {
    constexpr std::uint64_t kSeed = 0x5123;
    INFO("seed " << kSeed);
    std::mt19937_64 rng(kSeed);
    UniformInt<int> percent(0, 99), channels(1, 2);
    UniformInt<std::size_t> frames(0, 400000);
    Rig rig(RenderCache::kDefaultCapBytes);
    int nextKey = 0, clears = 0;
    for (int s = 0; s < 1000; ++s) {
        INFO("step " << s);
        const int roll = percent(rng);
        if (roll < 75 || rig.model.lru.empty()) {
            const std::size_t f = (roll % 9 == 0) ? 0 : frames(rng);
            const int c = channels(rng);
            const int key = nextKey++;
            const int serial = rig.insert(key, f, c);
            REQUIRE(rig.bySerial.count(serial) == 1);
            CachedRender& e = *rig.bySerial[serial];
            const std::size_t n = f * static_cast<std::size_t>(c);
            CHECK(e.bytes() == CachedRender::bytesFor(f, c));
            CHECK(e.bytes() == entryBytes(f, c));
            CHECK(reinterpret_cast<const unsigned char*>(e.samples() + n) ==
                  reinterpret_cast<const unsigned char*>(&e) + e.bytes());
            std::memset(e.samples(), 0x11, n * sizeof(float));
        } else if (roll < 96) {
            UniformInt<std::size_t> pick(0, rig.model.lru.size() - 1);
            rig.find(rig.model.lru[pick(rng)].key);
        } else {
            rig.clear();
            ++clears;
            CHECK(rig.cache->bytesUsed() == 0);
            CHECK(rig.cache->size() == 0);
        }
        std::size_t sum = 0;
        for (const auto& [entry, info] : rig.held)
            sum += entry->bytes();
        CHECK(rig.cache->bytesUsed() == sum);
    }
    CHECK(clears > 3);
    CHECK(rig.model.byBytes > 50);
    rig.clear();
    CHECK(rig.cache->bytesUsed() == 0);
    CHECK(rig.cache->size() == 0);
}

// ---------------------------------------- row 4

TEST_CASE("equal hashes never return the wrong entry", "[p4-cch-002][cache]") {
    auto cache = std::make_unique<RenderCache>();
    RetiredList retired;
    const KeyPtr a = makeKey(1), b = makeKey(2);
    REQUIRE(a->hash != b->hash);
    b->hash = a->hash;
    REQUIRE_FALSE(*a == *b);

    CachedRender* ea = CachedRender::create(*a, 8, 1);
    REQUIRE(ea != nullptr);
    REQUIRE(cache->insert(ea, retired) == Result::Stored);
    CHECK(cache->find(*b) == nullptr);
    CachedRender* eb = CachedRender::create(*b, 8, 1);
    REQUIRE(eb != nullptr);
    REQUIRE(cache->insert(eb, retired) == Result::Stored); // not a duplicate
    CHECK(retired.empty());
    CHECK(cache->size() == 2);
    CHECK(cache->find(*a) == ea);
    CHECK(cache->find(*b) == eb);
    CHECK(cache->find(*a) == ea);

    // Near misses that share the hash: the last word, one word fewer, another
    // hash.
    auto near = std::make_unique<RenderKey>(*a);
    near->data[near->words - 1] += 1;
    CHECK(cache->find(*near) == nullptr);
    *near = *a;
    near->words -= 1;
    CHECK(cache->find(*near) == nullptr);
    *near = *a;
    near->hash ^= 1u;
    CHECK(cache->find(*near) == nullptr);

    // 64 entries under one hash, each found by its own key only.
    std::vector<KeyPtr> keys;
    std::vector<CachedRender*> entries;
    for (std::uint64_t i = 0; i < 65; ++i) {
        keys.push_back(makeKey(100 + i));
        keys.back()->hash = a->hash;
    }
    for (std::size_t i = 0; i < 64; ++i) {
        INFO("entry " << i);
        entries.push_back(CachedRender::create(*keys[i], i, 1));
        REQUIRE(entries.back() != nullptr);
        REQUIRE(cache->insert(entries.back(), retired) == Result::Stored);
    }
    CHECK(retired.empty());
    CHECK(cache->size() == 66);
    for (std::size_t i = 64; i-- > 0;) {
        INFO("entry " << i);
        CHECK(cache->find(*keys[i]) == entries[i]);
    }
    CHECK(cache->find(*keys[64]) == nullptr);
    CHECK(cache->find(*a) == ea);
}

TEST_CASE("a key with no words matches only itself", "[p4-cch-002][cache]") {
    // RenderKey{} has hash 0 and no words: what an unused slot of the index could
    // look like.
    const auto empty = std::make_unique<RenderKey>();
    REQUIRE(empty->words == 0);
    auto cache = std::make_unique<RenderCache>();
    RetiredList retired;
    CHECK(cache->find(*empty) == nullptr);

    const KeyPtr real = makeKey(7);
    CachedRender* other = CachedRender::create(*real, 4, 1);
    REQUIRE(other != nullptr);
    REQUIRE(cache->insert(other, retired) == Result::Stored);
    CHECK(cache->find(*empty) == nullptr);
    auto zeroHash = std::make_unique<RenderKey>(*real);
    zeroHash->hash = 0;
    CHECK(cache->find(*zeroHash) == nullptr);

    CachedRender* e = CachedRender::create(*empty, 4, 1);
    REQUIRE(e != nullptr);
    CHECK(e->sampleRate() == 0.0); // the rate is the key's, and this key has none
    REQUIRE(cache->insert(e, retired) == Result::Stored);
    CHECK(cache->find(*empty) == e);
    CHECK(cache->find(*real) == other);
    cache->clear(retired);
    CHECK(cache->find(*empty) == nullptr);
    CHECK(retired.size() == 2);
    while (CachedRender* gone = retired.popFront())
        CachedRender::destroy(gone);
}

// ---------------------------------------- row 5

TEST_CASE("entries at the edges of the cap", "[p4-cch-002][cache]") {
    const std::size_t unit = entryBytes(1000, 1);

    SECTION("larger than the cap alone: handed back, the cache is unchanged") {
        Rig rig(3 * unit);
        const int s0 = rig.insert(0, 1000), s1 = rig.insert(1, 1000), s2 = rig.insert(2, 1000);
        rig.find(0); // recency now 1, 2, 0
        const std::size_t before = rig.cache->bytesUsed();
        const int big = rig.insert(3, 3 * 1000 + 2 * sizeof(CachedRender) / sizeof(float) + 1);
        CHECK(rig.history == Serials{big});
        CHECK(rig.cache->size() == 3);
        CHECK(rig.cache->bytesUsed() == before);
        CHECK(rig.cache->find(rig.key(3)) == nullptr);
        CHECK(rig.clear() == Serials{s1, s2, s0});
    }
    SECTION("one byte over the cap is too large, exactly the cap is stored") {
        const KeyPtr k = makeKey(1);
        for (const std::size_t cap : {entryBytes(100, 1) - 1, entryBytes(100, 1)}) {
            INFO("cap " << cap);
            auto cache = std::make_unique<RenderCache>(cap);
            CHECK(cache->capBytes() == cap);
            RetiredList retired;
            CachedRender* e = CachedRender::create(*k, 100, 1);
            REQUIRE(e != nullptr);
            const bool fits = cap == entryBytes(100, 1);
            CHECK(static_cast<int>(cache->insert(e, retired)) ==
                  static_cast<int>(fits ? Result::Stored : Result::TooLarge));
            CHECK(cache->size() == (fits ? 1u : 0u));
            CHECK(cache->bytesUsed() == (fits ? cap : 0u));
            CHECK(retired.front() == (fits ? nullptr : e));
            while (CachedRender* gone = retired.popFront())
                CachedRender::destroy(gone);
        }
    }
    SECTION("an entry that fills the cap exactly evicts everything else, least "
            "recently used first") {
        const std::size_t cap = entryBytes(20000, 1);
        Rig rig(cap);
        for (int k = 0; k < 5; ++k)
            rig.insert(k, 100);
        rig.find(1);
        rig.find(0); // recency now 2, 3, 4, 1, 0
        const int exact = rig.insert(5, 20000);
        CHECK(rig.history == Serials{2, 3, 4, 1, 0});
        CHECK(rig.cache->size() == 1);
        CHECK(rig.cache->bytesUsed() == cap);
        CHECK(rig.clear() == Serials{exact});
    }
    SECTION("retirements are appended behind what the list already holds") {
        auto cache = std::make_unique<RenderCache>(4 * unit);
        RetiredList retired;
        std::array<CachedRender*, 7> e{};
        for (std::size_t i = 0; i < e.size(); ++i) {
            // The last one is a little over three units: it needs all four stored ones gone.
            const std::size_t frames = i == 6 ? (3 * unit - sizeof(CachedRender)) / sizeof(float) + 1 : 1000;
            e[i] = CachedRender::create(*makeKey(i), frames, 1);
            REQUIRE(e[i] != nullptr);
        }
        for (std::size_t i = 0; i < 6; ++i)
            REQUIRE(cache->insert(e[i], retired) == Result::Stored);
        REQUIRE(retired.size() == 2);                            // 0 and 1
        REQUIRE(cache->insert(e[6], retired) == Result::Stored); // evicts 2, 3, 4, 5
        REQUIRE(retired.size() == 6);
        for (std::size_t i = 0; i < 6; ++i)
            CHECK(retired.popFront() == e[i]);
        cache->clear(retired);
        CHECK(retired.popFront() == e[6]);
        CHECK(retired.empty());
        for (auto* x : e)
            CachedRender::destroy(x);
    }
    SECTION("cap 0 and a cap below one header reject everything") {
        for (const std::size_t cap : {std::size_t{0}, std::size_t{1}, sizeof(CachedRender) - 1}) {
            INFO("cap " << cap);
            Rig rig(cap);
            const int a = rig.insert(0, 0), b = rig.insert(1, 1000, 2);
            CHECK(rig.history == Serials{a, b});
            CHECK(rig.cache->size() == 0);
            CHECK(rig.cache->bytesUsed() == 0);
            CHECK(rig.find(0) == nullptr);
        }
    }
    SECTION("a 0-frame entry counts its header") {
        Rig rig(RenderCache::kDefaultCapBytes);
        rig.insert(0, 0, 1);
        CHECK(rig.cache->bytesUsed() == sizeof(CachedRender));
        rig.insert(1, 0, 2);
        CHECK(rig.cache->bytesUsed() == 2 * sizeof(CachedRender));
    }
    SECTION("the 257th small entry evicts the oldest although its bytes would fit") {
        for (const bool touched : {false, true}) {
            INFO("oldest found before " << touched);
            Rig rig(RenderCache::kDefaultCapBytes);
            for (int k = 0; k < 256; ++k)
                rig.insert(k);
            REQUIRE(rig.cache->size() == 256);
            REQUIRE(rig.history.empty());
            REQUIRE(rig.cache->capBytes() - rig.cache->bytesUsed() > entryBytes(0, 1));
            if (touched)
                rig.find(0);
            rig.insert(256);
            CHECK(rig.history == Serials{touched ? 1 : 0});
            CHECK(rig.cache->size() == 256);
            CHECK((rig.cache->find(rig.key(touched ? 1 : 0)) == nullptr));
            rig.find(touched ? 0 : 1);
            rig.find(256);
        }
    }
    SECTION("a duplicate keeps the stored entry, refreshes it and evicts nothing") {
        Rig rig(3 * unit);
        const int s0 = rig.insert(0, 1000), s1 = rig.insert(1, 1000), s2 = rig.insert(2, 1000);
        CachedRender* stored = rig.entry(0);
        const int twin = rig.insert(0, 1000); // the cache is full
        CHECK(rig.history == Serials{twin});
        CHECK(rig.find(0) == stored);
        const int twin2 = rig.insert(1, 1000); // refreshed by the insert alone: recency 2, 0, 1
        CHECK(rig.history == Serials{twin, twin2});
        CHECK(rig.clear() == Serials{s2, s0, s1});
    }
    SECTION("a duplicate in a cache with every slot taken evicts nothing") {
        Rig rig(RenderCache::kDefaultCapBytes);
        for (int k = 0; k < 256; ++k)
            rig.insert(k);
        const int twin = rig.insert(0);
        CHECK(rig.history == Serials{twin});
        CHECK(rig.cache->size() == 256);
        rig.insert(256); // 0 was refreshed, so 1 is the oldest
        CHECK(rig.history == Serials{twin, 1});
    }
}

TEST_CASE("an insert too large for the cap does not refresh the stored entry of its key", "[p4-cch-002][cache]") {
    // TooLarge leaves the cache unchanged, its recency order included.
    const std::size_t unit = entryBytes(1000, 1);
    const std::size_t tooMany = 3 * unit / sizeof(float); // the samples alone fill the cap
    Rig rig(3 * unit);
    const int s0 = rig.insert(0, 1000), s1 = rig.insert(1, 1000), s2 = rig.insert(2, 1000);
    REQUIRE(entryBytes(tooMany, 1) > rig.cache->capBytes());
    const int big = rig.insert(0, tooMany);
    CHECK(rig.outcomes[static_cast<std::size_t>(Result::TooLarge)] == 1);
    CHECK(rig.history == Serials{big});
    SECTION("the next eviction still takes it first") {
        rig.insert(3, 1000);
        CHECK(rig.history == Serials{big, s0});
    }
    SECTION("clear still hands it back first") {
        CHECK(rig.clear() == Serials{s0, s1, s2});
    }
}

// ---------------------------------------- row 6

TEST_CASE("an entry in use is never retired", "[p4-cch-002][cache]") {
    const std::size_t unit = entryBytes(256, 1);

    SECTION("three pinned entries in a full cache: 50 inserts evict around them "
            "in LRU order") {
        Rig rig(8 * unit);
        for (int k = 0; k < 8; ++k)
            rig.insert(k, 256);
        const std::array<int, 3> pinned{0, 3, 7}; // the oldest, one in the middle, the newest
        std::array<CachedRender*, 3> ptr{};
        for (std::size_t i = 0; i < 3; ++i) {
            ptr[i] = rig.entry(pinned[i]);
            fillPattern(*ptr[i], static_cast<float>(pinned[i]));
            rig.pin(pinned[i]);
            CHECK(ptr[i]->pins() == 1);
        }
        for (int k = 8; k < 58; ++k)
            rig.insert(k, 256);
        CHECK(rig.history.size() == 50);
        for (std::size_t i = 0; i < 3; ++i) {
            INFO("pinned " << pinned[i]);
            CHECK(rig.find(pinned[i]) == ptr[i]);
            CHECK(hasPattern(*ptr[i], static_cast<float>(pinned[i])));
            CHECK(ptr[i]->pins() == 1);
        }
        // clear() keeps what is pinned.
        CHECK(rig.clear().size() == 5);
        CHECK(rig.cache->size() == 3);
        CHECK(rig.cache->bytesUsed() == 3 * unit);
        for (std::size_t i = 0; i < 3; ++i)
            CHECK(rig.find(pinned[i]) == ptr[i]);
        for (const int k : pinned)
            rig.unpin(k);
        CHECK(rig.clear().size() == 3);
        CHECK(rig.cache->size() == 0);
    }
    SECTION("with only pinned entries left, an insert that does not fit is "
            "rejected") {
        Rig rig(3 * unit);
        for (int k = 0; k < 3; ++k) {
            rig.insert(k, 256);
            rig.pin(k);
        }
        const int rejected = rig.insert(3, 256);
        CHECK(rig.history == Serials{rejected});
        CHECK(rig.cache->size() == 3);
        CHECK(rig.cache->find(rig.key(3)) == nullptr);
        const int tooLarge = rig.insert(4, 3 * unit / sizeof(float)); // larger than the cap: not a question of pins
        CHECK(rig.history == Serials{rejected, tooLarge});
        const int twin = rig.insert(1, 256); // a duplicate of a pinned key is still a duplicate
        CHECK(rig.history == Serials{rejected, tooLarge, twin});
        CHECK(rig.clear().empty());
        CHECK(rig.cache->size() == 3);
    }
    SECTION("an insert that would still not fit after every unpinned entry "
            "evicts none of them") {
        Rig rig(4 * unit);
        for (int k = 0; k < 4; ++k)
            rig.insert(k, 256);
        rig.pin(1);
        rig.pin(3);
        // A little over two units, within the cap: evicting 0 and 2 frees two,
        // the pinned ones hold the rest.
        const std::size_t frames = (2 * unit - sizeof(CachedRender)) / sizeof(float) + 1;
        REQUIRE(entryBytes(frames, 1) > 2 * unit);
        REQUIRE(entryBytes(frames, 1) <= 4 * unit);
        const int rejected = rig.insert(4, frames);
        CHECK(rig.history == Serials{rejected});
        CHECK(rig.cache->size() == 4);
        CHECK(rig.cache->bytesUsed() == 4 * unit);
        rig.unpin(1);
        rig.unpin(3);
        CHECK(rig.clear() == Serials{0, 1, 2, 3}); // same survivors, same recency
    }
    SECTION("every slot pinned: no room, whatever the bytes") {
        Rig rig(RenderCache::kDefaultCapBytes);
        for (int k = 0; k < 256; ++k) {
            rig.insert(k);
            rig.pin(k);
        }
        const int rejected = rig.insert(256);
        CHECK(rig.history == Serials{rejected});
        CHECK(rig.cache->size() == 256);
        rig.unpin(100);
        rig.insert(257); // the only unpinned one makes way
        CHECK(rig.history == Serials{rejected, 100});
    }
    SECTION("a double pin needs two unpins") {
        Rig rig(2 * unit);
        rig.insert(0, 256);
        CachedRender* e = rig.entry(0);
        rig.pin(0);
        rig.pin(0);
        CHECK(e->pins() == 2);
        rig.unpin(0);
        CHECK(e->pins() == 1);
        for (int k = 1; k < 6; ++k)
            rig.insert(k, 256);
        CHECK(rig.find(0) == e);
        rig.unpin(0);
        CHECK(e->pins() == 0);
        for (int k = 6; k < 8; ++k)
            rig.insert(k, 256);
        CHECK(rig.find(0) == nullptr);
    }
    SECTION("a duplicate insert leaves a pinned entry where and as it was") {
        Rig rig(2 * unit);
        rig.insert(0, 256);
        rig.insert(1, 256);
        CachedRender* playing = rig.entry(0);
        fillPattern(*playing, 3.0f);
        rig.pin(0);
        CachedRender* twin = rig.make(0, 256, 1);
        fillPattern(*twin, 9.0f);
        CHECK(static_cast<int>(rig.cache->insert(twin, rig.retired)) == static_cast<int>(Result::Duplicate));
        CHECK(rig.retired.size() == 1);
        REQUIRE(rig.retired.popFront() == twin); // the new one comes back, not the stored one
        CHECK(twin->pins() == 0);
        CachedRender::destroy(twin);
        rig.model.touch(rig.model.at(0));
        CHECK(rig.find(0) == playing);
        CHECK(playing->pins() == 1);
        CHECK(hasPattern(*playing, 3.0f));
        rig.unpin(0);
    }
}

TEST_CASE("inserting an entry that is already stored changes nothing", "[p4-cch-002][cache]") {
    // Retiring it would let the worker free a render the cache still points to.
    auto cache = std::make_unique<RenderCache>(2 * entryBytes(64, 1));
    RetiredList retired;
    const KeyPtr key = makeKey(1);
    CachedRender* e = CachedRender::create(*key, 64, 1);
    REQUIRE(e != nullptr);
    REQUIRE(cache->insert(e, retired) == Result::Stored);
    CHECK(cache->insert(e, retired) == Result::Duplicate);
    const bool kept = retired.empty();
    CHECK(kept);
    if (!kept) retired.popFront(); // stored as well: the destructor frees it
    CHECK(cache->size() == 1);
    CHECK(cache->bytesUsed() == entryBytes(64, 1));
    CHECK(cache->find(*key) == e);
}

TEST_CASE("an older entry inserted again stays, in a full cache and among pins too", "[p4-cch-002][cache]") {
    const std::size_t unit = entryBytes(64, 1);
    for (const bool othersPinned : {false, true})
        for (const int again : {0, 1, 2}) { // the oldest, the middle one, the newest
            INFO("entry " << again << ", others pinned " << othersPinned);
            Rig rig(3 * unit);
            for (int k = 0; k < 3; ++k)
                rig.insert(k, 64);
            for (int k = 0; k < 3; ++k)
                if (othersPinned && k != again)
                    rig.pin(k);
            CachedRender* e = rig.entry(again);
            CHECK(static_cast<int>(rig.cache->insert(e, rig.retired)) == static_cast<int>(Result::Duplicate));
            REQUIRE(rig.retired.empty()); // retiring it would free a render the cache still holds
            rig.checkTotals();
            CHECK(rig.find(again) == e); // the find settles the recency, whether the insert refreshed or not
            for (int k = 0; k < 3; ++k)
                if (othersPinned && k != again)
                    rig.unpin(k);
            CHECK(rig.clear().size() == 3);
        }
}

TEST_CASE("a duplicate refreshes a pinned entry like any other", "[p4-cch-002][cache]") {
    // The pin only protects it now; the recency it got shows once it is unpinned.
    Rig rig(3 * entryBytes(256, 1));
    const int s0 = rig.insert(0, 256), s1 = rig.insert(1, 256), s2 = rig.insert(2, 256);
    rig.pin(0);
    const int twin = rig.insert(0, 256);
    rig.unpin(0);
    CHECK(rig.history == Serials{twin});
    CHECK(rig.clear() == Serials{s1, s2, s0});
}

TEST_CASE("a duplicate of another size changes neither the entries nor the bytes", "[p4-cch-002][cache]") {
    const std::size_t unit = entryBytes(1000, 1);
    for (const std::size_t cap : {3 * unit, 10 * unit}) // full, and with room to spare
        for (const std::size_t frames : {std::size_t{0}, std::size_t{10}, std::size_t{2000}}) {
            INFO("cap " << cap << ", duplicate of " << frames << " frames");
            Rig rig(cap);
            for (int k = 0; k < 3; ++k)
                rig.insert(k, 1000);
            const int twin = rig.insert(0, frames);
            CHECK(rig.outcomes[static_cast<std::size_t>(Result::Duplicate)] == 1);
            CHECK(rig.history == Serials{twin});
            CHECK(rig.cache->size() == 3);
            CHECK(rig.cache->bytesUsed() == 3 * unit);
            CHECK(rig.entry(0)->frames() == 1000);
            CHECK(rig.clear().size() == 3);
            CHECK(rig.cache->bytesUsed() == 0);
        }
}

TEST_CASE("seeded pins, duplicates and double inserts agree with the model", "[p4-cch-002][cache]") {
    constexpr std::uint64_t kSeed = 0xD0B1E;
    constexpr std::size_t kMaxPinned = 5;
    INFO("seed " << kSeed);
    const std::size_t cap = 8 * entryBytes(64, 1);
    Rig rig(cap);
    std::mt19937_64 rng(kSeed);
    UniformInt<int> percent(0, 99), channels(1, 2);
    // Small entries, and a few of up to a little over the cap: they meet the pins, or the cap alone.
    UniformInt<std::size_t> small(0, 128), wide(0, cap / sizeof(float));
    auto keysWhere = [&](int low, int high) { // stored keys with low <= pins <= high
        std::vector<int> out;
        for (const auto& i : rig.model.lru)
            if (i.pins >= low && i.pins <= high)
                out.push_back(i.key);
        return out;
    };
    auto oneOf = [&](const std::vector<int>& v) {
        return v[UniformInt<std::size_t>(0, v.size() - 1)(rng)];
    };
    int nextKey = 0, doubles = 0, pinnedDuplicates = 0, clears = 0;
    for (int s = 0; s < 8000; ++s) {
        INFO("step " << s);
        const auto stored = keysWhere(0, INT_MAX), pinned = keysWhere(1, INT_MAX), loose = keysWhere(0, 0);
        const int roll = percent(rng);
        if (roll < 30 || stored.empty()) {
            const std::size_t frames = percent(rng) < 15 ? wide(rng) : small(rng);
            rig.insert(nextKey++, frames, channels(rng));
        } else if (roll < 45) { // a duplicate, of any size
            const int key = oneOf(stored);
            pinnedDuplicates += rig.entry(key)->pins() > 0 ? 1 : 0;
            const std::size_t frames = percent(rng) < 25 ? wide(rng) : small(rng);
            rig.insert(key, frames, channels(rng));
        } else if (roll < 55) { // the stored entry itself (never a pinned one: precondition)
            if (!loose.empty()) {
                const int key = oneOf(loose);
                CachedRender* e = rig.entry(key);
                CHECK(static_cast<int>(rig.cache->insert(e, rig.retired)) == static_cast<int>(Result::Duplicate));
                REQUIRE(rig.retired.empty());
                CHECK(rig.find(key) == e); // settles the recency
                ++doubles;
            }
        } else if (roll < 65) {
            rig.find(oneOf(stored));
        } else if (roll < 80) {
            const int key = oneOf(stored);
            if (pinned.size() < kMaxPinned || rig.entry(key)->pins() > 0)
                rig.pin(key);
        } else if (roll < 97) {
            if (!pinned.empty())
                rig.unpin(oneOf(pinned));
        } else {
            rig.clear();
            ++clears;
        }
        rig.checkTotals();
    }
    // Every outcome of insert, and the situations this case is here for, happened.
    for (const int n : rig.outcomes)
        CHECK(n > 40);
    CHECK(doubles > 200);
    CHECK(pinnedDuplicates > 100);
    CHECK(clears > 40);
    for (const int k : keysWhere(1, INT_MAX))
        while (rig.entry(k)->pins() > 0)
            rig.unpin(k);
    rig.clear();
    CHECK(rig.cache->size() == 0);
}

TEST_CASE("the destructor frees what remains, pinned entries too", "[p4-cch-002][cache]") {
    auto cache = std::make_unique<RenderCache>(5 * entryBytes(64, 1));
    RetiredList retired;
    std::vector<CachedRender*> entries;
    for (std::uint64_t i = 0; i < 8; ++i) {
        CachedRender* e = CachedRender::create(*makeKey(i), 64, 1);
        REQUIRE(e != nullptr);
        entries.push_back(e);
        REQUIRE(cache->insert(e, retired) == Result::Stored);
    }
    REQUIRE(cache->size() == 5);
    REQUIRE(retired.size() == 3); // the caller's to free, not the destructor's
    cache->pin(entries[4]);
    cache->pin(entries[7]);
    cache->pin(entries[7]);
    long freed = 0;
    {
        km::test::AudioThreadScope counted;
        const long before = km::test::audioThreadDeallocations();
        cache.reset();
        freed = km::test::audioThreadDeallocations() - before;
    }
    for (std::size_t i = 0; i < 3; ++i) {
        CachedRender* gone = retired.popFront();
        REQUIRE(gone == entries[i]);
        CHECK(gone->frames() == 64);
        CachedRender::destroy(gone);
    }
    CHECK(retired.empty());
    if (!km::test::allocCounterActive())
        SKIP("allocation counter compiled out (LeakSanitizer covers this)");
    CHECK(freed == 6); // five entries and the cache itself
}

// ---------------------------------------- row 7

TEST_CASE("the owner thread neither allocates nor frees", "[p4-cch-002][cache][realtime]") {
    constexpr std::size_t kEntries = 700, kKeys = 500, kOps = 10000, kMaxPins = 48;
    constexpr std::uint64_t kSeed = 0x7EA1;
    INFO("seed " << kSeed);
    std::mt19937_64 rng(kSeed);
    UniformInt<int> percent(0, 99);
    UniformInt<std::size_t> anyKey(0, kKeys - 1), small(0, 64);

    std::vector<KeyPtr> keys;
    for (std::size_t i = 0; i < kKeys; ++i)
        keys.push_back(makeKey(i));
    // Free entries, made before the scope; what the cache retires goes back here
    // and is used again.
    std::array<CachedRender*, kEntries> pool{};
    std::size_t pooled = 0;
    auto cache = std::make_unique<RenderCache>(300 * entryBytes(32, 1));
    for (std::size_t i = 0; i < kEntries; ++i) {
        const std::size_t frames = i % 16 == 0 ? 8192 : small(rng);
        CachedRender* e = CachedRender::create(*keys[i % kKeys], frames, 1 + static_cast<int>(i % 2));
        REQUIRE(e != nullptr);
        pool[pooled++] = e;
    }

    struct Op {
        std::uint8_t kind;
        std::size_t key, pick;
    };
    std::vector<Op> ops(kOps);
    for (std::size_t i = 0; i < kOps; ++i) {
        const int roll = percent(rng);
        std::uint8_t kind = roll < 40 ? 0 : roll < 70 ? 1 : roll < 82 ? 2 : 3; // insert, find, pin, unpin
        if (i % 997 == 996)
            kind = 4; // clear
        ops[i] = {kind, anyKey(rng), static_cast<std::size_t>(rng() >> 1)};
    }

    std::array<CachedRender*, kMaxPins> pins{};
    std::size_t pinned = 0;
    std::array<std::size_t, 4> results{};
    std::size_t hits = 0, misses = 0, retiredCount = 0, wrong = 0, clears = 0;
    RetiredList retired;
    long allocations = 0, deallocations = 0;
    {
        km::test::AudioThreadScope audio;
        const long allocBefore = km::test::audioThreadAllocations();
        const long freeBefore = km::test::audioThreadDeallocations();
        auto run = [&]() noexcept KM_REALTIME {
            auto takeBack = [&]() noexcept KM_REALTIME {
                for (std::size_t n = 0; n <= kEntries; ++n) {
                    CachedRender* e = retired.popFront();
                    if (e == nullptr)
                        return;
                    ++retiredCount;
                    if (pooled < kEntries)
                        pool[pooled++] = e;
                    else
                        ++wrong;
                }
                ++wrong; // a list longer than every entry there is
            };
            for (const Op& op : ops) {
                if (op.kind == 0) {
                    if (pooled == 0)
                        continue;
                    const std::size_t i = op.pick % pooled;
                    CachedRender* e = pool[i];
                    pool[i] = pool[--pooled];
                    const auto r = static_cast<std::size_t>(cache->insert(e, retired));
                    if (r < results.size())
                        ++results[r];
                    takeBack();
                } else if (op.kind == 1 || op.kind == 2) {
                    CachedRender* e = cache->find(*keys[op.key]);
                    if (e == nullptr) {
                        ++misses;
                        continue;
                    }
                    ++hits;
                    if (!(e->key() == *keys[op.key]))
                        ++wrong;
                    if (op.kind == 2 && pinned < kMaxPins) {
                        cache->pin(e);
                        pins[pinned++] = e;
                    }
                } else if (op.kind == 3) {
                    if (pinned == 0)
                        continue;
                    const std::size_t i = op.pick % pinned;
                    cache->unpin(pins[i]);
                    pins[i] = pins[--pinned];
                } else {
                    cache->clear(retired);
                    ++clears;
                    takeBack();
                }
                if (cache->bytesUsed() > cache->capBytes() || cache->size() > RenderCache::kMaxEntries)
                    ++wrong;
            }
            while (pinned > 0)
                cache->unpin(pins[--pinned]);
        };
        run();
        allocations = km::test::audioThreadAllocations() - allocBefore;
        deallocations = km::test::audioThreadDeallocations() - freeBefore;
    }
    // The run did real work and lost nothing.
    CHECK(wrong == 0);
    CHECK(results[static_cast<std::size_t>(Result::Stored)] > 500);
    CHECK(results[static_cast<std::size_t>(Result::Duplicate)] > 50);
    CHECK(hits > 500);
    CHECK(misses > 100);
    CHECK(retiredCount > 500);
    CHECK(clears >= 10);
    CHECK(pooled + cache->size() == kEntries);
    CHECK(std::set<CachedRender*>(pool.begin(), pool.begin() + static_cast<std::ptrdiff_t>(pooled)).size() == pooled);
    for (std::size_t i = 0; i < pooled; ++i)
        CachedRender::destroy(pool[i]);

    if (!km::test::allocCounterActive())
        SKIP("allocation counter compiled out in this build (RTSan checks the "
             "lambda)");
    CHECK(allocations == 0);
    CHECK(deallocations == 0);
    // Control: an entry freed (and one made) on a marked thread is seen.
    const KeyPtr key = makeKey(1);
    CachedRender* e = CachedRender::create(*key, 16, 1);
    REQUIRE(e != nullptr);
    CachedRender* made = nullptr;
    {
        km::test::AudioThreadScope audio;
        const long allocBefore = km::test::audioThreadAllocations();
        const long freeBefore = km::test::audioThreadDeallocations();
        CachedRender::destroy(e);
        made = CachedRender::create(*key, 16, 1);
        allocations = km::test::audioThreadAllocations() - allocBefore;
        deallocations = km::test::audioThreadDeallocations() - freeBefore;
    }
    CachedRender::destroy(made);
    CHECK(deallocations != 0);
    CHECK(allocations != 0);
}

// ---------------------------------------- row 8

TEST_CASE("results do not depend on addresses", "[p4-cch-002][cache]") {
    constexpr std::size_t kCap = 3 * kMiB;
    constexpr std::uint64_t kSeed = 0x2B17;
    INFO("seed " << kSeed);
    const auto script = makeScript(kSeed, 1000, kCap);

    struct Trace {
        std::vector<int> retired;   ///< the step that made each retired entry, in retire order
        std::vector<int> found;     ///< per find: the step that made the entry, -1 on a miss
        std::vector<int> survivors; ///< what clear() hands back, in order
    };
    auto run = [&](std::uint8_t fill, bool madeAhead) {
        Trace t;
        std::vector<KeyPtr> keys;
        std::vector<std::unique_ptr<unsigned char[]>> clutter;
        std::vector<CachedRender*> ahead(script.size(), nullptr);
        std::map<const CachedRender*, int> madeAt;
        km::test::setHeapFill(fill);
        auto make = [&](std::size_t s) {
            const Step& step = script[s];
            const KeyPtr key = makeKey(static_cast<std::uint64_t>(step.key));
            return CachedRender::create(*key, step.frames, step.channels);
        };
        if (madeAhead) {
            // Another allocation order (last step first) with other blocks in
            // between.
            std::mt19937_64 rng(fill);
            for (std::size_t s = script.size(); s-- > 0;) {
                if (script[s].op != Step::Op::Insert)
                    continue;
                clutter.push_back(std::make_unique<unsigned char[]>(1 + rng() % 20000));
                ahead[s] = make(s);
            }
            for (std::size_t i = 0; i < clutter.size(); i += 2)
                clutter[i].reset();
        }
        auto cache = std::make_unique<RenderCache>(kCap);
        RetiredList retired;
        auto collect = [&](std::vector<int>& into) {
            for (std::size_t guard = 0; guard <= script.size(); ++guard) {
                CachedRender* e = retired.popFront();
                if (e == nullptr)
                    break;
                const auto it = madeAt.find(e);
                REQUIRE(it != madeAt.end());
                into.push_back(it->second);
                madeAt.erase(it);
                CachedRender::destroy(e);
            }
        };
        for (std::size_t s = 0; s < script.size(); ++s) {
            const Step& step = script[s];
            if (step.op == Step::Op::Insert) {
                CachedRender* e = madeAhead ? ahead[s] : make(s);
                REQUIRE(e != nullptr);
                madeAt[e] = static_cast<int>(s);
                cache->insert(e, retired);
                collect(t.retired);
            } else {
                const KeyPtr key = makeKey(static_cast<std::uint64_t>(step.key));
                const auto it = madeAt.find(cache->find(*key));
                t.found.push_back(it == madeAt.end() ? -1 : it->second);
            }
        }
        cache->clear(retired);
        collect(t.survivors);
        km::test::clearHeapFill();
        return t;
    };

    const Trace a = run(0x00, false);
    const Trace b = run(0xA5, true);
    const Trace c = run(0xFF, true);
    REQUIRE(a.retired.size() > 200);
    REQUIRE(a.survivors.size() > 10);
    CHECK(std::count(a.found.begin(), a.found.end(), -1) > 20);
    CHECK(static_cast<std::size_t>(std::count(a.found.begin(), a.found.end(), -1)) < a.found.size() / 2);
    for (const Trace* other : {&b, &c}) {
        CHECK(other->retired == a.retired);
        CHECK(other->found == a.found);
        CHECK(other->survivors == a.survivors);
    }
}
