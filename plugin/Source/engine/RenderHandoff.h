#pragma once
// Handoff of finished renders to the audio thread and of retired ones back (P4-CCH-007, contract
// docs/contracts/P4-CCH-007.md, D-420). One per plugin instance, with two SPSC queues:
//
//   finished: worker -> audio thread      deferred free: audio thread -> worker
//
// A CachedRender has exactly one owner at any time: the worker, the finished queue, the RenderCache,
// the retired list, or the deferred-free queue. The audio side never allocates, frees, locks, waits or
// wakes a thread. Worker functions are called by one thread at a time.

#include "dsp/Realtime.h"
#include "engine/RenderCache.h"
#include "engine/SpscQueue.h"

#include <cstddef>

namespace km::engine {

class RenderHandoff {
public:
    static constexpr std::size_t kDefaultQueueCapacity = 64;
    static constexpr std::size_t kMaxArrivalsPerDrain = 8;

    explicit RenderHandoff(std::size_t finishedCapacity = kDefaultQueueCapacity,
                           std::size_t freeCapacity = kDefaultQueueCapacity);
    /// Frees whatever is left in the queues and on the retired list. Neither side may be running.
    ~RenderHandoff();
    RenderHandoff(const RenderHandoff&) = delete;
    RenderHandoff& operator=(const RenderHandoff&) = delete;

    /// Audio thread, once per block before MIDI: inserts at most kMaxArrivalsPerDrain finished renders
    /// into `cache`, then hands retired entries to the deferred-free queue until it is full; the rest
    /// waits on the retired list for the next block. Returns the number of arrivals taken.
    std::size_t drain(RenderCache& cache) noexcept KM_REALTIME;
    /// Audio thread: takes every render that does not play out of `cache`; the next drain() hands them back.
    void retireStored(RenderCache& cache) noexcept KM_REALTIME;
    /// Audio thread: retired entries still waiting for room in the deferred-free queue.
    [[nodiscard]] std::size_t retiredWaiting() const noexcept KM_REALTIME { return retired_.size(); }

    /// Worker: hands over a finished render. False when the queue is full: the caller keeps the entry.
    bool tryDeliver(CachedRender* entry) noexcept;
    /// Worker: destroys everything in the deferred-free queue. Returns how many.
    std::size_t freeRetired() noexcept;

    /// Teardown, only while no audio callback runs and by the worker or after it ended: destroys what is
    /// in both queues, on the retired list and, through clear(), every unpinned entry of `cache`.
    void releaseAll(RenderCache& cache) noexcept;

private:
    void releaseQueues() noexcept; ///< destroys what the queues and the retired list hold

    SpscQueue<CachedRender*> finished_;
    SpscQueue<CachedRender*> toFree_;
    RetiredList retired_; ///< audio side
};

} // namespace km::engine
