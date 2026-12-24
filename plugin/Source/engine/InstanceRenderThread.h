#pragma once
// One background render thread for one plugin instance (P4-CCH-007, D-413, D-420), until the shared
// pool of P4-CCH-008. Each pass: free the retired entries, run one job, deliver its result (kept and
// retried on the next pass while the queue is full), and sleep up to kIdleWaitMs when there was nothing
// to do. The audio thread never wakes it: it polls. Denormals are flushed for its lifetime and it runs
// at below-normal priority on Windows (never MMCSS).

#include "engine/RenderExecutor.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace km::engine {

class InstanceRenderThread final : public RenderExecutor {
public:
    static constexpr int kIdleWaitMs = 10;

    InstanceRenderThread() noexcept = default;
    ~InstanceRenderThread() override; ///< stops the client it still serves

    bool start(RenderClient& client) noexcept override; ///< false for a second client while one is served
    void stop(RenderClient& client) noexcept override;

private:
    void run(RenderClient& client) noexcept; ///< the worker
    bool stopRequested(bool idle) noexcept;  ///< worker: when idle, waits up to kIdleWaitMs for the request
    void waitForStop() noexcept;             ///< worker: ends early when requestStop() is called
    void requestStop() noexcept;

    RenderClient* client_ = nullptr; ///< the client served, message thread only
    std::thread thread_;
    std::atomic<bool> stop_{false};
    // What ends the idle wait early. Polling is all an idle worker does, so the wait has to be cheap: on
    // Windows one kernel call, as a bare Sleep, instead of the condition variable of the C++ library. And
    // it has to end in time: macOS may end the waits of a background process up to 100 ms late, but not a
    // kqueue timer that is marked critical.
#if defined(_WIN32)
    void* stopEvent_ = nullptr; ///< made by the first start(), kept until the destructor
#else
#if defined(__APPLE__)
    int queue_ = -1; ///< kqueue, open while a worker runs; -1: the condition variable does the waiting
#endif
    std::mutex mutex_; ///< never taken on the audio thread
    std::condition_variable wake_;
#endif
};

} // namespace km::engine
