#pragma once
// Lock-free, wait-free single-producer single-consumer triple buffer. The producer (message or
// loader thread) fills writeBuffer() and publish()es it; the consumer (audio thread) calls acquire()
// once per block and reads readBuffer(). Three preallocated slots: no allocation, no locks, no
// deferred frees; the reader always sees a complete snapshot and the newest one published.
// Used to hand loaded presets and parameter snapshots to the audio thread (P3-PRE-001).

#include "dsp/Realtime.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace km::engine {

template <typename T>
class TripleBuffer {
public:
    /// Producer side: the slot to fill. Stable until publish().
    T& writeBuffer() noexcept KM_REALTIME { return slots_[write_]; }

    /// Producer side: make the filled slot the newest snapshot.
    void publish() noexcept KM_REALTIME {
        const auto prev = middle_.exchange(static_cast<std::uint8_t>(write_ | kDirty), std::memory_order_acq_rel);
        write_ = prev & kIndexMask;
    }

    /// Consumer side: true when a newer snapshot was taken into readBuffer().
    bool acquire() noexcept KM_REALTIME {
        if (!(middle_.load(std::memory_order_relaxed) & kDirty)) return false;
        const auto prev = middle_.exchange(read_, std::memory_order_acq_rel);
        read_ = prev & kIndexMask;
        return true;
    }

    /// Consumer side: true when a snapshot is waiting (does not take it).
    [[nodiscard]] bool hasNew() const noexcept KM_REALTIME { return (middle_.load(std::memory_order_acquire) & kDirty) != 0; }

    /// Consumer side: the current snapshot.
    [[nodiscard]] const T& readBuffer() const noexcept KM_REALTIME { return slots_[read_]; }

private:
    static constexpr std::uint8_t kDirty = 0x4;
    static constexpr std::uint8_t kIndexMask = 0x3;

    std::array<T, 3> slots_{};
    std::uint8_t write_ = 0;              // producer-owned
    std::uint8_t read_ = 1;               // consumer-owned
    std::atomic<std::uint8_t> middle_{2}; // shared: index | dirty flag
    static_assert(std::atomic<std::uint8_t>::is_always_lock_free);
};

} // namespace km::engine
