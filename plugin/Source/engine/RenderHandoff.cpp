#include "engine/RenderHandoff.h"

// API stub (P4-CCH-007): the acceptance tests compile and fail against it. Implementation follows.

namespace km::engine {

RenderHandoff::RenderHandoff(std::size_t finishedCapacity, std::size_t freeCapacity)
    : finished_(finishedCapacity), toFree_(freeCapacity) {}
RenderHandoff::~RenderHandoff() = default;
std::size_t RenderHandoff::drain(RenderCache&) noexcept KM_REALTIME { return 0; }
bool RenderHandoff::tryDeliver(CachedRender*) noexcept { return false; }
std::size_t RenderHandoff::freeRetired() noexcept { return 0; }
void RenderHandoff::releaseAll(RenderCache&) noexcept {}

} // namespace km::engine
