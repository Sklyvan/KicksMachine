#include "engine/RenderHandoff.h"

#include <cassert>

namespace km::engine {

namespace {
std::size_t destroyAll(SpscQueue<CachedRender*>& queue) noexcept {
    std::size_t count = 0;
    for (CachedRender* entry = nullptr; queue.tryPop(entry); ++count) CachedRender::destroy(entry);
    return count;
}
} // namespace

RenderHandoff::RenderHandoff(std::size_t finishedCapacity, std::size_t freeCapacity)
    : finished_(finishedCapacity), toFree_(freeCapacity) {}

RenderHandoff::~RenderHandoff() { releaseQueues(); }

std::size_t RenderHandoff::drain(RenderCache& cache) noexcept KM_REALTIME {
    std::size_t arrivals = 0;
    for (CachedRender* entry = nullptr; arrivals < kMaxArrivalsPerDrain && finished_.tryPop(entry); ++arrivals)
        cache.insert(entry, retired_);
    if (retired_.empty()) return arrivals;
    // Room first, then pop: the worker may destroy an entry the moment it is pushed, so it must be off
    // the list by then. Only this thread fills the queue, so every push below finds its slot.
    for (std::size_t room = toFree_.capacity() - toFree_.size(); room > 0 && !retired_.empty(); --room) {
        [[maybe_unused]] const bool pushed = toFree_.tryPush(retired_.popFront());
        assert(pushed);
    }
    return arrivals;
}

void RenderHandoff::retireStored(RenderCache& cache) noexcept KM_REALTIME { cache.clear(retired_); }

bool RenderHandoff::tryDeliver(CachedRender* entry) noexcept {
    assert(entry != nullptr);
    return finished_.tryPush(entry);
}

std::size_t RenderHandoff::freeRetired() noexcept { return destroyAll(toFree_); }

void RenderHandoff::releaseAll(RenderCache& cache) noexcept {
    cache.clear(retired_);
    releaseQueues();
}

void RenderHandoff::releaseQueues() noexcept {
    while (CachedRender* entry = retired_.popFront()) CachedRender::destroy(entry);
    destroyAll(toFree_);
    destroyAll(finished_);
}

} // namespace km::engine
