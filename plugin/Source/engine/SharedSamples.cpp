#include "engine/SharedSamples.h"

#include <memory>
#include <new>
#include <utility>

namespace km::engine {

static_assert(sizeof(SharedSamples) % alignof(float) == 0); // samples() starts right behind the header
static_assert(alignof(SharedSamples) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__);

SharedSamples::SharedSamples(std::shared_ptr<SampleTable> table, const RenderKey& key, std::size_t frames) noexcept
    : table_(std::move(table)), frames_(frames), soundingFrames_(frames), key_(key) {}

SharedSamples* SharedSamples::create(std::shared_ptr<SampleTable> table, const RenderKey& key,
                                     std::size_t frames) noexcept {
    if (table == nullptr || frames > (static_cast<std::size_t>(-1) - sizeof(SharedSamples)) / sizeof(float))
        return nullptr;
    void* memory = ::operator new(sizeof(SharedSamples) + frames * sizeof(float), std::nothrow);
    if (memory == nullptr) return nullptr;
    auto* block = ::new (memory) SharedSamples(std::move(table), key, frames);
    std::uninitialized_fill_n(block->samples(), frames, 0.0f);
    return block;
}

void SharedSamples::retain() noexcept { references_.fetch_add(1, std::memory_order_relaxed); }

void SharedSamples::release() noexcept {
    // Release: what this holder read or wrote is over. Acquire: the last one sees that of all others.
    if (references_.fetch_sub(1, std::memory_order_acq_rel) != 1) return;
    // holdListed() may still see the block, but takes no reference from 0, and it reads under the table's lock.
    const std::shared_ptr<SampleTable> table = std::move(table_);
    table->remove(*this);
    this->~SharedSamples();
    ::operator delete(static_cast<void*>(this));
}

void SampleTable::share(SharedSamples& block) noexcept {
    const std::lock_guard lock(mutex_);
    if (block.listed_) return;
    block.listed_ = true;
    block.next_ = first_;
    if (first_ != nullptr) first_->previous_ = &block;
    first_ = &block;
    ++size_;
}

SharedSamples* SampleTable::holdListed(const RenderKey& key) noexcept {
    const std::lock_guard lock(mutex_);
    for (SharedSamples* block = first_; block != nullptr; block = block->next_) {
        if (block->key_.hash != key.hash || !(block->key_ == key)) continue;
        std::uint32_t held = block->references_.load(std::memory_order_relaxed);
        while (held != 0) // 0: its last holder is on the way to remove()
            if (block->references_.compare_exchange_weak(held, held + 1, std::memory_order_acquire,
                                                         std::memory_order_relaxed))
                return block;
    }
    return nullptr;
}

std::size_t SampleTable::listedBlocks() noexcept {
    const std::lock_guard lock(mutex_);
    return size_;
}

void SampleTable::remove(SharedSamples& block) noexcept {
    const std::lock_guard lock(mutex_);
    if (!block.listed_) return;
    (block.previous_ != nullptr ? block.previous_->next_ : first_) = block.next_;
    if (block.next_ != nullptr) block.next_->previous_ = block.previous_;
    --size_;
}

} // namespace km::engine
