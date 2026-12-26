#include "engine/RenderCache.h"

#include "engine/SharedSamples.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
#include <memory>
#include <new>

namespace km::engine {

// ---------------------------------------- CachedRender

namespace {
constexpr std::size_t kSampleRateWord = 3; ///< RenderKey::data: sample rate in mHz (RenderKey.h)
static_assert(kSampleRateWord < RenderKey::kHeaderWords);

double sampleRateOf(const RenderKey& key) noexcept {
    return static_cast<double>(key.data[kSampleRateWord]) / 1000.0;
}

/// operator== of RenderKey as one memcmp: the key is 4.6 KB and find() runs at every note-on.
bool sameKey(const RenderKey& a, const RenderKey& b) noexcept KM_REALTIME {
    return a.hash == b.hash && a.words == b.words &&
           std::memcmp(a.data.data(), b.data.data(), std::size_t{a.words} * sizeof(a.data[0])) == 0;
}
} // namespace

// samples() starts right behind the header, and plain operator new aligns the block.
static_assert(sizeof(CachedRender) % alignof(float) == 0);
static_assert(alignof(CachedRender) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__);

std::size_t CachedRender::bytesFor(std::size_t frames, int channels) noexcept KM_REALTIME {
    if (channels != 1 && channels != 2) return 0;
    const std::size_t frameBytes = static_cast<std::size_t>(channels) * sizeof(float);
    if (frames > (std::numeric_limits<std::size_t>::max() - sizeof(CachedRender)) / frameBytes) return 0;
    return sizeof(CachedRender) + frames * frameBytes;
}

CachedRender* CachedRender::create(const RenderKey& key, std::size_t frames, int channels) noexcept {
    const std::size_t bytes = bytesFor(frames, channels);
    if (bytes == 0) return nullptr;
    void* block = ::operator new(bytes, std::nothrow);
    if (block == nullptr) return nullptr;
    auto* samples = reinterpret_cast<float*>(static_cast<std::byte*>(block) + sizeof(CachedRender));
    std::uninitialized_fill_n(samples, frames * static_cast<std::size_t>(channels), 0.0f);
    return ::new (block) CachedRender(key, frames, channels, bytes, sampleRateOf(key), nullptr, samples);
}

CachedRender* CachedRender::create(SharedSamples& samples) noexcept {
    void* block = ::operator new(sizeof(CachedRender), std::nothrow);
    if (block == nullptr) return nullptr;
    samples.retain();
    const RenderKey& key = samples.key();
    const std::size_t frames = samples.frames();
    auto* entry = ::new (block)
        CachedRender(key, frames, 1, bytesFor(frames, 1), sampleRateOf(key), &samples, samples.samples());
    entry->soundingFrames_ = samples.soundingFrames();
    return entry;
}

void CachedRender::destroy(CachedRender* entry) noexcept {
    if (entry == nullptr) return;
    SharedSamples* const shared = entry->shared_;
    entry->~CachedRender();
    ::operator delete(static_cast<void*>(entry));
    if (shared != nullptr) shared->release();
}

// ---------------------------------------- RetiredList

void RetiredList::pushBack(CachedRender* entry) noexcept KM_REALTIME {
    assert(entry != nullptr && entry->next_ == nullptr && entry != tail_);
    if (tail_ == nullptr)
        head_ = entry;
    else
        tail_->next_ = entry;
    tail_ = entry;
    ++size_;
}

CachedRender* RetiredList::popFront() noexcept KM_REALTIME {
    CachedRender* entry = head_;
    if (entry == nullptr) return nullptr;
    head_ = entry->next_;
    if (head_ == nullptr) tail_ = nullptr;
    entry->next_ = nullptr;
    --size_;
    return entry;
}

// ---------------------------------------- RenderCache

RenderCache::RenderCache(std::size_t capBytes) noexcept : capBytes_(capBytes) {}

RenderCache::~RenderCache() {
    for (std::size_t i = 0; i < size_; ++i) CachedRender::destroy(slots_[i].entry);
}

CachedRender* RenderCache::find(const RenderKey& key) noexcept KM_REALTIME {
    for (std::size_t i = 0; i < size_; ++i) {
        if (slots_[i].hash != key.hash || !sameKey(slots_[i].entry->key(), key)) continue;
        const Slot hit = slots_[i]; // becomes the most recent: the slots behind it move up
        std::copy(slots_.data() + i + 1, slots_.data() + size_, slots_.data() + i);
        slots_[size_ - 1] = hit;
        return hit.entry;
    }
    return nullptr;
}

/// Retires the unpinned entries of slots 0 to end - 1, in order, and closes the gaps.
void RenderCache::retireUnpinned(std::size_t end, RetiredList& retired) noexcept KM_REALTIME {
    std::size_t kept = 0;
    for (std::size_t i = 0; i < end; ++i) {
        CachedRender* entry = slots_[i].entry;
        if (entry->pins_ > 0) {
            slots_[kept++] = slots_[i];
        } else {
            bytesUsed_ -= entry->bytes_;
            retired.pushBack(entry);
        }
    }
    std::copy(slots_.data() + end, slots_.data() + size_, slots_.data() + kept);
    size_ -= end - kept;
}

RenderCache::InsertResult RenderCache::insert(CachedRender* entry, RetiredList& retired) noexcept KM_REALTIME {
    assert(entry != nullptr && entry->pins_ == 0 && entry->next_ == nullptr);
    if (entry->bytes_ > capBytes_) {
        retired.pushBack(entry);
        return InsertResult::TooLarge;
    }
    if (const CachedRender* stored = find(entry->key_); stored != nullptr) {
        if (stored != entry) retired.pushBack(entry); // already ours: retiring it would free a stored render
        return InsertResult::Duplicate;
    }
    // Decide first, evict after: `end` is how far from the least recently used end the unpinned
    // entries must go. Only the headers of those slots are read.
    std::size_t freeBytes = capBytes_ - bytesUsed_, freeSlots = kMaxEntries - size_, end = 0;
    for (; freeBytes < entry->bytes_ || freeSlots == 0; ++end) {
        if (end == size_) {
            retired.pushBack(entry);
            return InsertResult::NoRoom;
        }
        const CachedRender& candidate = *slots_[end].entry;
        if (candidate.pins_ > 0) continue;
        freeBytes += candidate.bytes_;
        ++freeSlots;
    }
    if (end > 0) retireUnpinned(end, retired);
    slots_[size_++] = Slot{entry->key_.hash, entry};
    bytesUsed_ += entry->bytes_;
    return InsertResult::Stored;
}

void RenderCache::pin(CachedRender* entry) noexcept KM_REALTIME {
    assert(entry != nullptr && entry->pins_ < std::numeric_limits<std::uint32_t>::max());
    ++entry->pins_;
}

void RenderCache::unpin(CachedRender* entry) noexcept KM_REALTIME {
    assert(entry != nullptr && entry->pins_ > 0);
    --entry->pins_;
}

void RenderCache::clear(RetiredList& retired) noexcept KM_REALTIME { retireUnpinned(size_, retired); }

} // namespace km::engine
