#pragma once
// One background render thread for one plugin instance (P4-CCH-007, D-413, D-420), until the shared
// pool of P4-CCH-008. Each pass: free the retired entries, run one job, deliver its result (kept and
// retried on the next pass while the queue is full), and sleep kIdleWaitMs when there was nothing to
// do (longer when idle on Windows, see WaitPace). The audio thread never wakes it: it polls. Denormals
// are flushed for its lifetime and it runs at below-normal priority on Windows (never MMCSS).

#include "engine/RenderExecutor.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

namespace km::engine {

/// Which waits of the worker have to end on time (D-420): all while a finished render waits for room, and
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

class InstanceRenderThread final : public RenderExecutor {
public:
    static constexpr int kIdleWaitMs = 10;

    InstanceRenderThread() noexcept = default;
    ~InstanceRenderThread() override; ///< stops the client it still serves

    bool start(RenderClient& client) noexcept override; ///< false for a second client while one is served
    void stop(RenderClient& client) noexcept override;

private:
    void run(RenderClient& client) noexcept; ///< the worker
    /// Worker: waits kIdleWaitMs, or until requestStop(). On Windows a wait that is not punctual ends at a
    /// tick of the system clock, up to 25.6 ms from now.
    void waitForStop(bool punctual) noexcept;
    void requestStop() noexcept;

    RenderClient* client_ = nullptr; ///< the client served, message thread only
    std::thread thread_;
    std::atomic<bool> stop_{false};
    // What ends the idle wait early. Polling is all an idle worker does, so the wait has to be cheap: on
    // Windows kernel objects and on Linux a futex instead of the condition variable of the C++ library. And it has to end in
    // time: macOS may end the waits of a background process 100 ms late, but not a kqueue timer that is
    // marked critical. Windows ends a timeout at a tick of its 15.6 ms clock, but not a high resolution
    // timer: that one serves the punctual waits.
#if defined(_WIN32)
    void* stopEvent_ = nullptr; ///< made by the first start(), kept until the destructor
    void* waitTimer_ = nullptr; ///< the same; nullptr before Windows 10 1803: the timeout of the wait serves
#elif defined(__linux__)
    std::atomic<std::uint32_t> stopWord_{0}; ///< stop_ in the size a futex needs
#else
#if defined(__APPLE__)
    int queue_ = -1; ///< kqueue, open while a worker runs; -1: the condition variable does the waiting
#endif
    std::mutex mutex_; ///< never taken on the audio thread
    std::condition_variable wake_;
#endif
};

} // namespace km::engine
