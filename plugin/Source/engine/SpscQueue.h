#pragma once
// Bounded lock-free queue, one producer thread and one consumer thread (P4-CCH-007, D-420).
// Items are trivially copyable. The indices are 64-bit and only ever grow; a slot is index modulo the
// capacity, a power of two. The producer publishes a written slot with a release store that the consumer
// acquires, and the other way round for a freed slot. tryPush and tryPop never wait, allocate or free;
// the constructor allocates the slots, so it runs off the audio thread.

#include "dsp/Realtime.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace km::engine {

template <class T>
    requires std::is_trivially_copyable_v<T>
class SpscQueue {
public:
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

    /// `capacity` is rounded up to a power of two, at least 1. `firstIndex` is where both indices
    /// start (tests of the wrap; leave it at 0).
    explicit SpscQueue(std::size_t capacity, std::uint64_t firstIndex = 0)
        : capacity_(std::bit_ceil(capacity)), slots_(std::make_unique<T[]>(capacity_)), consumer_(firstIndex),
          producer_(firstIndex) {}
    SpscQueue(const SpscQueue&) = delete;
    SpscQueue& operator=(const SpscQueue&) = delete;

    /// Producer only. False, with nothing changed, when the queue is full.
    bool tryPush(const T& item) noexcept KM_REALTIME {
        const std::uint64_t tail = producer_.index.load(std::memory_order_relaxed);
        if (tail - producer_.otherSeen == capacity_) {
            producer_.otherSeen = consumer_.index.load(std::memory_order_acquire);
            if (tail - producer_.otherSeen == capacity_) return false;
        }
        slots_[slot(tail)] = item;
        producer_.index.store(tail + 1, std::memory_order_release);
        return true;
    }
    /// Consumer only. False, with `out` unchanged, when the queue is empty.
    bool tryPop(T& out) noexcept KM_REALTIME {
        const std::uint64_t head = consumer_.index.load(std::memory_order_relaxed);
        if (head == consumer_.otherSeen) {
            consumer_.otherSeen = producer_.index.load(std::memory_order_acquire);
            if (head == consumer_.otherSeen) return false;
        }
        out = slots_[slot(head)];
        consumer_.index.store(head + 1, std::memory_order_release);
        return true;
    }

    [[nodiscard]] std::size_t capacity() const noexcept KM_REALTIME { return capacity_; }
    /// Items waiting: exact when both sides are idle, else a recent value between 0 and capacity().
    /// The producer never reads too few (its own index is exact, the other one only grows), so
    /// capacity() - size() pushes from it are sure to succeed.
    [[nodiscard]] std::size_t size() const noexcept KM_REALTIME {
        // Head first: the tail read after it is never behind it, so the difference cannot be negative.
        // It can exceed the capacity when both sides move on between the two loads.
        const std::uint64_t head = consumer_.index.load(std::memory_order_acquire);
        const std::uint64_t tail = producer_.index.load(std::memory_order_acquire);
        return static_cast<std::size_t>(std::min<std::uint64_t>(tail - head, capacity_));
    }

private:
    static constexpr std::size_t kCacheLine = 64;

    /// What one side writes, on cache lines of its own. Padding on both ends instead of alignas: no
    /// over-aligned type spreads to the owners (MSVC C4324). Differences of indices are taken modulo
    /// 2^64, so a wrap is harmless.
    struct Side {
        explicit Side(std::uint64_t first) noexcept : index(first), otherSeen(first) {}
        std::byte before[kCacheLine];
        std::atomic<std::uint64_t> index; ///< next slot to pop (consumer) or to push (producer)
        std::uint64_t otherSeen;          ///< last value read from the other side's index, private to this side
        std::byte after[kCacheLine];
    };

    [[nodiscard]] std::size_t slot(std::uint64_t index) const noexcept KM_REALTIME {
        return static_cast<std::size_t>(index & (capacity_ - 1));
    }

    const std::size_t capacity_;
    const std::unique_ptr<T[]> slots_;
    Side consumer_;
    Side producer_;
};

} // namespace km::engine
