#pragma once
// How a render thread waits between two polls (D-420, D-459): InstanceRenderThread and the leader of
// RenderPool. The audio thread wakes nobody, so polling is all an idle thread does, and the wait has to be
// cheap: on Windows kernel objects and on Linux a futex instead of the condition variable of the C++
// library. And it has to end in time: macOS may end the waits of a background process 100 ms late, but not a
// kqueue timer that is marked critical. Windows ends a timeout at a tick of its 15.6 ms clock, but not a high
// resolution timer: that one serves the punctual waits.

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace km::engine {

/// Which waits have to end on time (D-420): all while a finished render waits for room, and
/// those of about a second after a render. Only Windows makes a difference: a punctual wait there
/// probably keeps the system clock fast (D-459), which an idle plugin must not do for hours. Counts waits,
/// so it reads no clock.
class WaitPace {
public:
    static constexpr int kPunctualWaits = 120; ///< 1.2 to 1.3 s: requests a second apart find it still on

    void work() noexcept { left_ = kPunctualWaits; } ///< a render was made, or is waiting for room
    bool nextIsPunctual() noexcept { return left_ > 0 && left_-- > 0; }

private:
    int left_ = 0;
};

class IdleWait {
public:
    static constexpr int kWaitMs = 10;

    IdleWait() noexcept = default;
    ~IdleWait(); ///< nobody waits any more
    IdleWait(const IdleWait&) = delete;
    IdleWait& operator=(const IdleWait&) = delete;

    /// Before the thread that waits is made; also again after close(). False: no kernel object left.
    bool open() noexcept;
    /// Ends the wait under way and all later ones.
    void requestStop() noexcept;
    [[nodiscard]] bool stopRequested() const noexcept { return stop_.load(std::memory_order_acquire); }
    /// Waits kWaitMs, or until requestStop(). One thread at a time. On Windows a wait that is not punctual
    /// ends at a tick of the system clock, up to 25.6 ms from now.
    void wait(bool punctual) noexcept;
    /// After the thread has ended.
    void close() noexcept;

private:
    std::atomic<bool> stop_{false};
#if defined(_WIN32)
    void* stopEvent_ = nullptr; ///< made by the first open(), kept until the destructor
    void* waitTimer_ = nullptr; ///< the same; nullptr before Windows 10 1803: the timeout of the wait serves
#elif defined(__linux__)
    std::atomic<std::uint32_t> stopWord_{0}; ///< stop_ in the size a futex needs
#else
#if defined(__APPLE__)
    int queue_ = -1; ///< kqueue; -1: the condition variable does the waiting
#endif
    std::mutex mutex_; ///< never taken on the audio thread
    std::condition_variable wake_;
#endif
};

} // namespace km::engine
