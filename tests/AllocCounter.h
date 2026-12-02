#pragma once
// Counts heap allocations made on threads marked as "audio" (tests only). The test binary replaces
// the global operator new/delete in tests/unit/alloc_counter.cpp; allocations on a thread inside an
// AudioThreadScope are counted. Use it to prove a block allocates nothing on the audio path.
// Never call Catch2 macros inside the scope: they allocate.
// Under ASan, TSan and RTSan the replacement is compiled out (they intercept operator new/delete):
// allocCounterActive() is then false, nothing is counted, and allocation checks must SKIP.

namespace km::test {

/// False when the replacement is compiled out (ASan, TSan, RTSan builds): allocation checks cannot run.
bool allocCounterActive() noexcept;

/// Allocations counted so far on threads inside an AudioThreadScope (all threads, cumulative).
long audioThreadAllocations() noexcept;

void setAudioThread(bool on) noexcept;

class AudioThreadScope {
public:
    AudioThreadScope() noexcept { setAudioThread(true); }
    ~AudioThreadScope() { setAudioThread(false); }
    AudioThreadScope(const AudioThreadScope&) = delete;
    AudioThreadScope& operator=(const AudioThreadScope&) = delete;
};

} // namespace km::test
