// Replaces the global operator new/delete of the test binary to count allocations made on threads
// marked as audio threads (tests/AllocCounter.h). Behaviour is otherwise plain malloc/free, and
// _aligned_malloc / aligned_alloc for the std::align_val_t overloads.
// Compiled out under every sanitizer that intercepts allocation itself: AddressSanitizer and
// ThreadSanitizer define operator new/delete in their runtimes (duplicate symbols at link time),
// and RealtimeSanitizer (KM_RTSAN, cmake/CompilerOptions.cmake) intercepts new/malloc so the
// replacement never sees a call (it counted 0 in CI). Memory and hardware ASan likewise.
#include "AllocCounter.h"

#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__) || defined(__SANITIZE_HWADDRESS__) || \
    defined(KM_RTSAN)
#define KM_TEST_NO_ALLOC_COUNTER 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || __has_feature(memory_sanitizer) || \
    __has_feature(hwaddress_sanitizer) || __has_feature(realtime_sanitizer)
#define KM_TEST_NO_ALLOC_COUNTER 1
#endif
#endif

#if defined(KM_TEST_NO_ALLOC_COUNTER)

namespace km::test {
bool allocCounterActive() noexcept { return false; }
long audioThreadAllocations() noexcept { return 0; }
void setAudioThread(bool) noexcept {}
} // namespace km::test

#else

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <new>
#if defined(_WIN32)
#include <malloc.h>
#endif

namespace {
thread_local bool tAudio = false;
std::atomic<long> gAudioAllocs{0};

void* countedAlloc(std::size_t n) {
    if (tAudio) gAudioAllocs.fetch_add(1, std::memory_order_relaxed);
    return std::malloc(n == 0 ? 1 : n);
}

void* countedAlignedAlloc(std::size_t n, std::align_val_t al) {
    if (tAudio) gAudioAllocs.fetch_add(1, std::memory_order_relaxed);
    const auto a = static_cast<std::size_t>(al);
    if (n == 0) n = 1;
#if defined(_WIN32)
    return _aligned_malloc(n, a);
#else
    return std::aligned_alloc(a, (n + a - 1) / a * a); // size must be a multiple of the alignment
#endif
}

void alignedFree(void* p) noexcept {
#if defined(_WIN32)
    _aligned_free(p);
#else
    std::free(p);
#endif
}
} // namespace

namespace km::test {
bool allocCounterActive() noexcept { return true; }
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

// Over-aligned allocations (alignas > __STDCPP_DEFAULT_NEW_ALIGNMENT__).
void* operator new(std::size_t n, std::align_val_t al) {
    if (void* p = countedAlignedAlloc(n, al)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n, std::align_val_t al) {
    if (void* p = countedAlignedAlloc(n, al)) return p;
    throw std::bad_alloc();
}
void* operator new(std::size_t n, std::align_val_t al, const std::nothrow_t&) noexcept { return countedAlignedAlloc(n, al); }
void* operator new[](std::size_t n, std::align_val_t al, const std::nothrow_t&) noexcept { return countedAlignedAlloc(n, al); }
void operator delete(void* p, std::align_val_t) noexcept { alignedFree(p); }
void operator delete[](void* p, std::align_val_t) noexcept { alignedFree(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { alignedFree(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { alignedFree(p); }
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept { alignedFree(p); }
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept { alignedFree(p); }

#endif
