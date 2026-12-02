// Replaces the global operator new/delete of the test binary to count allocations made on threads
// marked as audio threads (tests/AllocCounter.h). Behaviour is otherwise plain malloc/free.
#include "AllocCounter.h"

#include <atomic>
#include <cstdlib>
#include <new>

namespace {
thread_local bool tAudio = false;
std::atomic<long> gAudioAllocs{0};

void* countedAlloc(std::size_t n) {
    if (tAudio) gAudioAllocs.fetch_add(1, std::memory_order_relaxed);
    return std::malloc(n == 0 ? 1 : n);
}
} // namespace

namespace km::test {
long audioThreadAllocations() noexcept { return gAudioAllocs.load(); }
void setAudioThread(bool on) noexcept { tAudio = on; }
} // namespace km::test

void* operator new(std::size_t n) {
    if (void* p = countedAlloc(n)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) {
    if (void* p = countedAlloc(n)) return p;
    throw std::bad_alloc();
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { return countedAlloc(n); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { return countedAlloc(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }
