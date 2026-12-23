#include "engine/InstanceRenderThread.h"

#include "dsp/Denormals.h"

#include <chrono>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace km::engine {

InstanceRenderThread::~InstanceRenderThread() {
    if (client_ != nullptr) stop(*client_);
}

bool InstanceRenderThread::start(RenderClient& client) noexcept {
    if (client_ != nullptr) return client_ == &client;
    stop_ = false; // no worker exists; creating the thread publishes it
    try {
        thread_ = std::thread([this, &client] { run(client); });
    } catch (...) { // no thread or no memory: nothing has changed, a later start may succeed
        return false;
    }
    client_ = &client;
    return true;
}

void InstanceRenderThread::stop(RenderClient& client) noexcept {
    if (client_ != &client) return;
    {
        const std::lock_guard lock(mutex_);
        stop_ = true;
    }
    wake_.notify_one();
    thread_.join();
    client_ = nullptr;
}

void InstanceRenderThread::run(RenderClient& client) noexcept {
#if defined(_WIN32)
    (void)SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    const dsp::ScopedNoDenormals noDenormals;
    RenderHandoff& handoff = client.handoff();
    CachedRender* held = nullptr; // a finished render, until the queue has room for it

    for (bool busy = true; !stopRequested(!busy);) {
        busy = handoff.freeRetired() > 0;
        if (held == nullptr) held = client.renderNext();
        if (held != nullptr) {
            busy = handoff.tryDeliver(held); // no room: wait, only the audio thread can make some
            if (busy) held = nullptr;
        }
    }

    // Teardown touches what the audio thread owns (the cache, the retired list, its ends of the queues).
    // That is race-free: stop() is called only when no audio callback runs any more, so everything the
    // audio thread wrote is visible to the caller of stop(), and through mutex_ to this thread. The next
    // audio callback can only come after stop() has returned, so after the join of this thread.
    CachedRender::destroy(held);
    handoff.releaseAll(client.cache());
}

bool InstanceRenderThread::stopRequested(bool idle) noexcept {
    std::unique_lock lock(mutex_);
    if (idle) wake_.wait_for(lock, std::chrono::milliseconds(kIdleWaitMs), [this] { return stop_; });
    return stop_;
}

} // namespace km::engine
