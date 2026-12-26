#include "engine/InstanceRenderThread.h"

#include "dsp/Denormals.h"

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
    if (!idle_.open()) return false;
    try {
        thread_ = std::thread([this, &client] { run(client); });
    } catch (...) { // no thread or no memory: nothing has changed, a later start may succeed
        idle_.close();
        return false;
    }
    client_ = &client;
    return true;
}

void InstanceRenderThread::stop(RenderClient& client) noexcept {
    if (client_ != &client) return;
    idle_.requestStop();
    thread_.join();
    idle_.close();
    client_ = nullptr;
}

void InstanceRenderThread::run(RenderClient& client) noexcept {
#if defined(_WIN32)
    (void)SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    const dsp::ScopedNoDenormals noDenormals;
    RenderHandoff& handoff = client.handoff();
    CachedRender* held = nullptr; // a finished render, until the queue has room for it

    WaitPace pace;
    while (!idle_.stopRequested()) {
        bool busy = handoff.freeRetired() > 0;
        if (held == nullptr) held = client.renderNext();
        if (held != nullptr) {
            pace.work();
            busy = handoff.tryDeliver(held); // no room: wait, only the audio thread can make some
            if (busy) held = nullptr;
        }
        if (!busy) idle_.wait(pace.nextIsPunctual());
    }

    // Teardown touches what the audio thread owns (the cache, the retired list, its ends of the queues).
    // That is race-free: stop() is called only when no audio callback runs any more, so everything the
    // audio thread wrote is visible to the caller of stop(), and through idle_ to this thread. The next
    // audio callback can only come after stop() has returned, so after the join of this thread.
    CachedRender::destroy(held);
    handoff.releaseAll(client.cache());
}

} // namespace km::engine
