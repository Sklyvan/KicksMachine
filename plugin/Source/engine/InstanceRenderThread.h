#pragma once
// One background render thread for one plugin instance (P4-CCH-007, D-413, D-420), until the shared
// pool of P4-CCH-008. Each pass: free the retired entries, run one job, deliver its result (kept and
// retried on the next pass while the queue is full), and sleep up to kIdleWaitMs when there was nothing
// to do. The audio thread never wakes it: it polls. Denormals are flushed for its lifetime and it runs
// at below-normal priority on Windows (never MMCSS).

#include "engine/RenderExecutor.h"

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

    RenderClient* client_ = nullptr; ///< the client served, message thread only
    std::thread thread_;
    std::mutex mutex_; ///< guards stop_; never taken on the audio thread
    std::condition_variable wake_;
    bool stop_ = false;
};

} // namespace km::engine
