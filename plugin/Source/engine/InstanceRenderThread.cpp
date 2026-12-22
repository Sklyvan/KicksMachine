#include "engine/InstanceRenderThread.h"

// API stub (P4-CCH-007): the acceptance tests compile and fail against it. Implementation follows.

namespace km::engine {

InstanceRenderThread::~InstanceRenderThread() = default;
bool InstanceRenderThread::start(RenderClient&) noexcept { return false; }
void InstanceRenderThread::stop(RenderClient&) noexcept {}

} // namespace km::engine
