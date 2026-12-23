#pragma once
// Counts heap allocations made on threads marked as "audio" (tests only). The test binary replaces
// the global operator new/delete in tests/unit/alloc_counter.cpp; allocations on a thread inside an
// AudioThreadScope are counted. Use it to prove a block allocates nothing on the audio path.
// Never call Catch2 macros inside the scope: they allocate.
// Under ASan, TSan and RTSan the replacement is compiled out (they intercept operator new/delete):
// allocCounterActive() is then false, nothing is counted, and allocation checks must SKIP.

#include <cstddef>
#include <cstdint>

namespace km::test {

/// False when the replacement is compiled out (ASan, TSan, RTSan builds): allocation checks cannot run.
bool allocCounterActive() noexcept;

/// Allocations counted so far on threads inside an AudioThreadScope (all threads, cumulative).
long audioThreadAllocations() noexcept;

/// Non-null frees counted so far on threads inside an AudioThreadScope (all threads, cumulative),
/// through every replaced operator delete form (P4-CCH-002). 0 when the replacement is compiled out.
long audioThreadDeallocations() noexcept;

void setAudioThread(bool on) noexcept;

/// Poison hook (P1-ENG-005, D-258): every block the replaced operator new returns, from any thread,
/// is filled with `byte` before the caller sees it (plain, array and aligned forms), so a read of
/// uninitialised heap memory shows as 0xFF (NaN floats) or 0x5A instead of whatever malloc held.
/// clearHeapFill() turns it off. heapFillActive() is false when the replacement is compiled out
/// (ASan, TSan, RTSan): the calls then do nothing and a test must WARN that its heap leg is off.
void setHeapFill(std::uint8_t byte) noexcept;
void clearHeapFill() noexcept;
bool heapFillActive() noexcept;

/// Fault injection (P4-CCH-003 row 12): on the calling thread, `skip` further blocks of at least
/// `atLeastBytes` bytes pass and the one after them fails, once. The throwing operator new forms throw
/// std::bad_alloc, the nothrow forms return nullptr. 0 bytes disarms. Does nothing when compiled out.
void failAllocation(std::size_t atLeastBytes, int skip = 0) noexcept;
/// True when the failure armed by this thread's last failAllocation(n > 0) has happened.
bool allocationFailed() noexcept;

/// Live large blocks (P4-CCH-003, created equals destroyed): from trackLargeBlocks(n) on, every block of
/// at least n bytes from any thread is remembered until it is freed; liveLargeBlocks() counts them.
/// 0 bytes stops and forgets. Always 0 when compiled out (LeakSanitizer judges there), -1 when more
/// blocks were alive than the table holds.
void trackLargeBlocks(std::size_t atLeastBytes) noexcept;
long liveLargeBlocks() noexcept;

class AudioThreadScope {
public:
    AudioThreadScope() noexcept { setAudioThread(true); }
    ~AudioThreadScope() { setAudioThread(false); }
    AudioThreadScope(const AudioThreadScope&) = delete;
    AudioThreadScope& operator=(const AudioThreadScope&) = delete;
};

} // namespace km::test
