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
#if defined(_WIN32)
    if (stopEvent_ != nullptr) CloseHandle(stopEvent_);
#endif
}

bool InstanceRenderThread::start(RenderClient& client) noexcept {
    if (client_ != nullptr) return client_ == &client;
    // No worker exists; creating the thread publishes what is set here.
    stop_.store(false, std::memory_order_relaxed);
#if defined(_WIN32)
    if (stopEvent_ == nullptr) stopEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr); // manual reset
    if (stopEvent_ == nullptr || !ResetEvent(stopEvent_)) return false;
#endif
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
    requestStop();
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
    // audio thread wrote is visible to the caller of stop(), and through stop_ to this thread. The next
    // audio callback can only come after stop() has returned, so after the join of this thread.
    CachedRender::destroy(held);
    handoff.releaseAll(client.cache());
}

bool InstanceRenderThread::stopRequested(bool idle) noexcept {
    if (idle) waitForStop();
    return stop_.load(std::memory_order_acquire);
}

#if defined(_WIN32)

void InstanceRenderThread::requestStop() noexcept {
    stop_.store(true, std::memory_order_release);
    (void)SetEvent(stopEvent_);
}

void InstanceRenderThread::waitForStop() noexcept {
    // The handle is valid while a worker runs, so this cannot fail; if it did, the loop must not spin.
    if (WaitForSingleObject(stopEvent_, kIdleWaitMs) == WAIT_FAILED) Sleep(kIdleWaitMs);
}

#else

void InstanceRenderThread::requestStop() noexcept {
    {
        const std::lock_guard lock(mutex_);
        stop_.store(true, std::memory_order_release);
    }
    wake_.notify_one();
}

void InstanceRenderThread::waitForStop() noexcept {
    std::unique_lock lock(mutex_);
    wake_.wait_for(lock, std::chrono::milliseconds(kIdleWaitMs),
                   [this] { return stop_.load(std::memory_order_relaxed); });
}

#endif

} // namespace km::engine
