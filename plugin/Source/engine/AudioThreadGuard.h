#pragma once
// Marks the running thread as an audio thread in KM_ALLOC_GUARD builds (P4-CI-001, D-477). An allocation or
// a free on a marked thread then prints a message and aborts, in every binary that replaces the allocation
// functions (tests/unit/alloc_counter.cpp: the test programs and km_plugin_probe). Without the option the
// macro is empty and nothing of this is built; CMake refuses the option in Release builds.

#if defined(KM_ALLOC_GUARD)

#include <cstdint>

namespace km::engine::allocguard {

/// True between the start and the end of an audio scope on this thread.
[[nodiscard]] bool onAudioThread() noexcept;
/// Scopes entered on this thread so far.
[[nodiscard]] std::uint64_t scopesEntered() noexcept;

class AudioScope {
public:
    AudioScope() noexcept;
    ~AudioScope();
    AudioScope(const AudioScope&) = delete;
    AudioScope& operator=(const AudioScope&) = delete;
};

} // namespace km::engine::allocguard

#define KM_AUDIO_SCOPE const ::km::engine::allocguard::AudioScope kmAudioScope
#else
#define KM_AUDIO_SCOPE static_assert(true)
#endif
