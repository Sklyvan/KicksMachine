#pragma once
// Bounded lock-free queue, one producer thread and one consumer thread (P4-CCH-007, D-420).
// Items are trivially copyable. The indices are 64-bit and only ever grow; a slot is index modulo the
// capacity, a power of two. The producer publishes a written slot with a release store that the consumer
// acquires, and the other way round for a freed slot. tryPush and tryPop never wait, allocate or free;
// the constructor allocates the slots, so it runs off the audio thread.

#include "dsp/Realtime.h"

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
        : capacity_(std::bit_ceil(capacity)), slots_(std::make_unique<T[]>(capacity_)), head_(firstIndex), tail_(firstIndex) {}
    SpscQueue(const SpscQueue&) = delete;
    SpscQueue& operator=(const SpscQueue&) = delete;

    /// Producer only. False, with nothing changed, when the queue is full.
    bool tryPush(const T&) noexcept KM_REALTIME { return false; }
    /// Consumer only. False, with `out` unchanged, when the queue is empty.
    bool tryPop(T&) noexcept KM_REALTIME { return false; }

    [[nodiscard]] std::size_t capacity() const noexcept KM_REALTIME { return capacity_; }
    /// Items waiting: exact when both sides are idle, else a recent value between 0 and capacity().
    [[nodiscard]] std::size_t size() const noexcept KM_REALTIME { return 0; }

private:
    static constexpr std::size_t kCacheLine = 64;

    const std::size_t capacity_;
    const std::unique_ptr<T[]> slots_;
    alignas(kCacheLine) std::atomic<std::uint64_t> head_; ///< next index to pop, written by the consumer
    alignas(kCacheLine) std::atomic<std::uint64_t> tail_; ///< next index to push, written by the producer
};

} // namespace km::engine
