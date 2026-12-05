#pragma once
// TripleBuffer: wait-free hand-off of the latest value from one producer thread to one consumer
// thread (BRIEF 9b: no locks on the audio thread). DECISIONS D-176. Used by: ResonatorBank
// (designs solved off the audio thread).
//
// Three slots: the producer owns one (back), the consumer owns one (front), the third (middle)
// sits in an atomic word with a "fresh" bit. publish() swaps back and middle; fetch() swaps
// middle and front when the fresh bit is set. Neither side ever waits for the other, and a value
// is never read while it is being written. Exactly one producer and one consumer thread.

#include <atomic>
#include <type_traits>

namespace km::dsp {

// A lock-based atomic would put a lock on the audio thread.
static_assert(std::atomic<unsigned>::is_always_lock_free, "TripleBuffer needs a lock-free atomic<unsigned>");

template <class T>
class TripleBuffer {
    // Slots are plain data copied by assignment on the producer side: no allocation, no
    // destructor work and no hidden ownership crossing threads.
    static_assert(std::is_trivially_copyable_v<T>, "TripleBuffer holds plain data only");

public:
    /// Producer: the slot to write the next value into.
    T& back() noexcept { return slots_[back_]; }
    /// Producer: makes back() the latest value and takes a free slot as the new back().
    void publish() noexcept { back_ = state_.exchange(back_ | kFresh, std::memory_order_acq_rel) & kIndex; }

    /// Consumer: true when a value newer than front() was published; front() is then that value.
    bool fetch() noexcept {
        if ((state_.load(std::memory_order_acquire) & kFresh) == 0u) return false;
        front_ = state_.exchange(front_, std::memory_order_acq_rel) & kIndex;
        return true;
    }
    /// Consumer: the latest fetched value (value-initialised before the first publish).
    const T& front() const noexcept { return slots_[front_]; }

private:
    static constexpr unsigned kIndex = 3u;
    static constexpr unsigned kFresh = 4u;
    T slots_[3]{};
    std::atomic<unsigned> state_{1u}; // middle slot index | kFresh
    unsigned back_ = 0u;               // producer only
    unsigned front_ = 2u;              // consumer only
};

} // namespace km::dsp
