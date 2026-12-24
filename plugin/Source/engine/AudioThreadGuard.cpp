#include "engine/AudioThreadGuard.h"

#if defined(KM_ALLOC_GUARD)

namespace km::engine::allocguard {

namespace {
thread_local int tDepth = 0;
thread_local std::uint64_t tEntered = 0;
} // namespace

bool onAudioThread() noexcept { return tDepth > 0; }
std::uint64_t scopesEntered() noexcept { return tEntered; }

AudioScope::AudioScope() noexcept {
    ++tDepth;
    ++tEntered;
}
AudioScope::~AudioScope() { --tDepth; }

} // namespace km::engine::allocguard

#endif
