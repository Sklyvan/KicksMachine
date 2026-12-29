#pragma once
// Who runs background renders (P4-CCH-007, D-413, D-420). InstanceRenderThread, one thread per
// instance, implements it today; the pool shared by all instances (P4-CCH-008) will implement it later.
// Nothing here may be called from the audio thread.

#include "engine/RenderCache.h"
#include "engine/RenderHandoff.h"
#include "engine/RenderJob.h"

#include <atomic>

namespace km::engine {

/// One plugin instance as its background worker sees it.
class RenderClient {
public:
    virtual ~RenderClient() = default;
    /// Worker thread: does one job and returns its finished render (made with CachedRender::create, the
    /// worker takes ownership), or nullptr when there was nothing to do. Called with denormals flushed.
    /// Not called again while an earlier result still waits for room in the finished queue.
    virtual CachedRender* renderNext() noexcept = 0;
    /// The same in two steps, for a pool that brings its own renderer (P4-CCH-008). A worker: copies the next
    /// job, false when there is none. Every job taken is followed by jobDone() before the next is asked for,
    /// unless the client is stopped. A client that a pool shall serve has to override it: with this default
    /// it is started, and never gets a render.
    virtual bool takeJob(RenderJob& /*job*/) noexcept { return false; }
    /// The render of the job taken last is about to be delivered through handoff(), or could not be made.
    virtual void jobDone(bool /*made*/) noexcept {}
    /// A job nobody plays yet (P4-CCH-010), asked for only when no client has a job of takeJob(). The same
    /// rules: jobDone() follows.
    virtual bool takeWarmJob(RenderJob& /*job*/) noexcept { return false; }
    /// The pool calls it when it starts to serve the client, and with nullptr when it ends, while no audio
    /// callback runs. True: the audio side raises `flag` (one release store, after the data) whenever it has
    /// left something for the worker, and is not visited otherwise. False: visited in every pass.
    virtual bool useWorkFlag(std::atomic<bool>* /*flag*/) noexcept { return false; }
    virtual RenderHandoff& handoff() noexcept = 0;
    virtual RenderCache& cache() noexcept = 0; ///< touched by the worker only during stop()
};

/// start and stop are called from the message thread (prepareToPlay, releaseResources, destructor),
/// never while audio callbacks run.
class RenderExecutor {
public:
    virtual ~RenderExecutor() = default;
    /// Starts serving `client`. True when it is served (also when it already was); false when it cannot
    /// be: the plugin then plays live renders only.
    virtual bool start(RenderClient& client) noexcept = 0;
    /// Returns when no worker touches `client` any more and everything the worker, the queues, the
    /// retired list and the cache (unpinned entries) held is destroyed. No-op when not started.
    virtual void stop(RenderClient& client) noexcept = 0;
};

} // namespace km::engine
