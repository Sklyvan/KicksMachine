#pragma once
// Keeps audio callbacks and prepare(), release() and the destructor of an engine apart, whatever the
// host does (D-494, D-531). The audio thread never waits: a closed gate turns it away. The closing
// thread waits until the callback that is inside, if any, has left.
//
// One callback at a time: JUCE's VST3 wrapper calls reset() on the host's thread without a lock, so it
// can meet a block. The second caller is turned away and leaves the flag of the first alone.
//
// Each side writes its own flag and then reads the other's. With sequentially consistent accesses at
// least one of the two sees the other; with anything weaker both can miss each other.

#include "dsp/Realtime.h"

#include <atomic>
#include <chrono>
#include <thread>

namespace km::engine {

class CallbackGate {
public:
    /// Any thread, never waits. False when the gate is closed or another callback is inside: touch
    /// nothing. After true, and only then, leave() must follow.
    [[nodiscard]] bool enter() noexcept KM_REALTIME {
        if (inside_.exchange(true, std::memory_order_seq_cst)) return false;
        if (!closed_.load(std::memory_order_seq_cst)) return true;
        leave();
        return false;
    }
    void leave() noexcept KM_REALTIME { inside_.store(false, std::memory_order_release); }

    /// Closed for the lifetime of the object. One at a time, never on the audio thread.
    class Closed {
    public:
        explicit Closed(CallbackGate& gate) noexcept : gate_(gate) { gate_.close(); }
        ~Closed() { gate_.closed_.store(false, std::memory_order_release); }
        Closed(const Closed&) = delete;
        Closed& operator=(const Closed&) = delete;

    private:
        CallbackGate& gate_;
    };

private:
    void close() noexcept {
        closed_.store(true, std::memory_order_seq_cst);
        while (inside_.load(std::memory_order_seq_cst)) std::this_thread::sleep_for(std::chrono::microseconds(50));
    }

    std::atomic<bool> inside_{false}; ///< a callback is running, or is about to see that it may not
    std::atomic<bool> closed_{false};
    static_assert(std::atomic<bool>::is_always_lock_free);
};

} // namespace km::engine
