#include "engine/RenderCache.h"

// API stub (P4-CCH-002): the acceptance tests compile and fail against it. Implementation follows.

namespace km::engine {

CachedRender* CachedRender::create(const RenderKey&, std::size_t, int) noexcept { return nullptr; }
void CachedRender::destroy(CachedRender*) noexcept {}
std::size_t CachedRender::bytesFor(std::size_t, int) noexcept KM_REALTIME { return 0; }

void RetiredList::pushBack(CachedRender*) noexcept KM_REALTIME {}
CachedRender* RetiredList::popFront() noexcept KM_REALTIME { return nullptr; }

RenderCache::RenderCache(std::size_t capBytes) noexcept : capBytes_(capBytes) {}
RenderCache::~RenderCache() = default;
CachedRender* RenderCache::find(const RenderKey&) noexcept KM_REALTIME { return nullptr; }
RenderCache::InsertResult RenderCache::insert(CachedRender*, RetiredList&) noexcept KM_REALTIME { return InsertResult::NoRoom; }
void RenderCache::pin(CachedRender*) noexcept KM_REALTIME {}
void RenderCache::unpin(CachedRender*) noexcept KM_REALTIME {}
void RenderCache::clear(RetiredList&) noexcept KM_REALTIME {}

} // namespace km::engine
