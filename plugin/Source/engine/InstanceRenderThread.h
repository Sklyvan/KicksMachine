#pragma once
// One background render thread for one plugin instance (P4-CCH-007, D-413, D-420), the way it was before
// the shared pool of P4-CCH-008 (RenderPool.h), which the plugin uses. Tests run on this one. Each pass: free the retired entries, run one job, deliver its result (kept and
// retried on the next pass while the queue is full), and sleep kIdleWaitMs when there was nothing to
// do (longer when idle on Windows, see WaitPace). The audio thread never wakes it: it polls. Denormals
// are flushed for its lifetime and it runs at below-normal priority on Windows (never MMCSS).

#include "engine/IdleWait.h"
#include "engine/RenderExecutor.h"

#include <thread>

namespace km::engine {

class InstanceRenderThread final : public RenderExecutor {
public:
    static constexpr int kIdleWaitMs = IdleWait::kWaitMs;

    InstanceRenderThread() noexcept = default;
    ~InstanceRenderThread() override; ///< stops the client it still serves

    bool start(RenderClient& client) noexcept override; ///< false for a second client while one is served
    void stop(RenderClient& client) noexcept override;

private:
    void run(RenderClient& client) noexcept; ///< the worker

    RenderClient* client_ = nullptr; ///< the client served, message thread only
    std::thread thread_;
    IdleWait idle_;
};

} // namespace km::engine
