// Replaces the global operator new/delete of the test binary to count allocations made on threads
// marked as audio threads (tests/AllocCounter.h). Behaviour is otherwise plain malloc/free, and
// _aligned_malloc / aligned_alloc for the std::align_val_t overloads.
// With KM_ALLOC_GUARD an allocation or a free inside KickEngine::processBlock() aborts as well (P4-CI-001).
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
long audioThreadDeallocations() noexcept { return 0; }
void setAudioThread(bool) noexcept {}
void setHeapFill(std::uint8_t) noexcept {}
void clearHeapFill() noexcept {}
bool heapFillActive() noexcept { return false; }
void failAllocation(std::size_t, int) noexcept {}
bool allocationFailed() noexcept { return false; }
void trackLargeBlocks(std::size_t) noexcept {}
long liveLargeBlocks() noexcept { return 0; }
} // namespace km::test

#else

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#if defined(_WIN32)
#include <malloc.h>
#endif
#if defined(KM_ALLOC_GUARD)
#include "engine/AudioThreadGuard.h"
#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif
#endif

// The C allocator is replaced too where glibc lets it: in guard builds, and in the programs built with
// KM_COUNT_MALLOC, which count it. Not in all: valgrind could no longer follow the heap of km_tests.
#if defined(__GLIBC__) && (defined(KM_ALLOC_GUARD) || defined(KM_COUNT_MALLOC))
#define KM_OWN_C_ALLOCATOR 1
#include <cerrno>
extern "C" {
void* __libc_malloc(std::size_t);
void* __libc_calloc(std::size_t, std::size_t);
void* __libc_realloc(void*, std::size_t);
void* __libc_memalign(std::size_t, std::size_t);
void __libc_free(void*);
}
#endif

namespace {
// What operator new and delete below are made of: never the replaced functions, which would count twice.
#if defined(KM_OWN_C_ALLOCATOR)
void* rawMalloc(std::size_t n) noexcept { return __libc_malloc(n); }
void* rawAligned(std::size_t a, std::size_t n) noexcept { return __libc_memalign(a, n); }
void rawFree(void* p) noexcept { __libc_free(p); }
#else
void* rawMalloc(std::size_t n) noexcept { return std::malloc(n); }
#if !defined(_WIN32)
void* rawAligned(std::size_t a, std::size_t n) noexcept { return std::aligned_alloc(a, n); }
#endif
void rawFree(void* p) noexcept { std::free(p); }
#endif

#if defined(KM_ALLOC_GUARD)
/// The abort mode (P4-CI-001, D-477): inside KickEngine::processBlock() nothing may allocate or free.
template <std::size_t N> void guard(const char (&message)[N]) noexcept {
    if (!km::engine::allocguard::onAudioThread()) return;
#if defined(_WIN32)
    (void)_write(2, message, static_cast<unsigned>(N - 1));
#else
    [[maybe_unused]] const auto written = ::write(2, message, N - 1);
#endif
    std::abort();
}
void guardAlloc() noexcept { guard("audio-thread allocation\n"); }
void guardFree() noexcept { guard("audio-thread free\n"); }
#else
void guardAlloc() noexcept {}
void guardFree() noexcept {}
#endif

thread_local bool tAudio = false;
std::atomic<long> gAudioAllocs{0};
std::atomic<long> gAudioFrees{0};
std::atomic<int> gHeapFill{-1}; // -1 off, else the byte every new block is filled with (setHeapFill)

void* poison(void* p, std::size_t n) noexcept {
    const int fill = gHeapFill.load(std::memory_order_relaxed);
    if (p && fill >= 0) std::memset(p, fill, n == 0 ? 1 : n);
    return p;
}

// Fault injection (failAllocation), per thread.
thread_local std::size_t tFailAtLeast = 0; // 0: not armed
thread_local int tFailSkip = 0;
thread_local bool tFailed = false;

bool refused(std::size_t n) noexcept {
    if (tFailAtLeast == 0 || n < tFailAtLeast) return false;
    if (tFailSkip > 0) {
        --tFailSkip;
        return false;
    }
    tFailAtLeast = 0;
    tFailed = true;
    return true;
}

// Live large blocks (trackLargeBlocks): a fixed table, so tracking never allocates.
constexpr std::size_t kTracked = 4096;
std::atomic<std::size_t> gTrackAtLeast{0}; // 0: off
std::atomic<std::size_t> gTrackedEnd{0};   // slots ever used; 0 keeps the free path at one load
std::atomic<bool> gTrackOverflow{false};
std::atomic<void*> gTracked[kTracked];

void* track(void* p, std::size_t n) noexcept {
    const std::size_t atLeast = gTrackAtLeast.load();
    if (p == nullptr || atLeast == 0 || n < atLeast) return p;
    for (std::size_t i = 0; i < kTracked; ++i) {
        void* expected = nullptr;
        if (!gTracked[i].compare_exchange_strong(expected, p)) continue;
        for (std::size_t end = gTrackedEnd.load(); end < i + 1 && !gTrackedEnd.compare_exchange_weak(end, i + 1);) {}
        return p;
    }
    gTrackOverflow.store(true);
    return p;
}

void untrack(const void* p) noexcept {
    const std::size_t end = gTrackedEnd.load();
    if (p == nullptr) return;
    for (std::size_t i = 0; i < end; ++i) {
        if (gTracked[i].load() != p) continue;
        gTracked[i].store(nullptr);
        return;
    }
}

void onAllocation() noexcept {
    guardAlloc();
    if (tAudio) gAudioAllocs.fetch_add(1, std::memory_order_relaxed);
}
void onFree(const void* p) noexcept {
    if (p == nullptr) return;
    guardFree();
    if (tAudio) gAudioFrees.fetch_add(1, std::memory_order_relaxed);
}

void* countedAlloc(std::size_t n) {
    onAllocation();
    if (refused(n)) return nullptr;
    return track(poison(rawMalloc(n == 0 ? 1 : n), n), n);
}

void* countedAlignedAlloc(std::size_t n, std::align_val_t al) {
    onAllocation();
    const auto a = static_cast<std::size_t>(al);
    if (n == 0) n = 1;
    if (n > static_cast<std::size_t>(-1) - a) return nullptr; // the round up below would wrap to a tiny block
    if (refused(n)) return nullptr;
#if defined(_WIN32)
    return track(poison(_aligned_malloc(n, a), n), n);
#else
    return track(poison(rawAligned(a, (n + a - 1) / a * a), n), n); // size must be a multiple of the alignment
#endif
}

void countedFree(void* p) noexcept {
    onFree(p);
    untrack(p); // before the free: the address may be handed out again at once
    rawFree(p);
}

void alignedFree(void* p) noexcept {
    onFree(p);
    untrack(p);
#if defined(_WIN32)
    _aligned_free(p);
#else
    rawFree(p);
#endif
}
} // namespace

namespace km::test {
bool allocCounterActive() noexcept { return true; }
long audioThreadAllocations() noexcept { return gAudioAllocs.load(); }
long audioThreadDeallocations() noexcept { return gAudioFrees.load(); }
void setAudioThread(bool on) noexcept { tAudio = on; }
void setHeapFill(std::uint8_t byte) noexcept { gHeapFill.store(byte, std::memory_order_relaxed); }
void clearHeapFill() noexcept { gHeapFill.store(-1, std::memory_order_relaxed); }
bool heapFillActive() noexcept { return true; }
void failAllocation(std::size_t atLeastBytes, int skip) noexcept {
    tFailAtLeast = atLeastBytes;
    tFailSkip = skip;
    if (atLeastBytes > 0) tFailed = false;
}
bool allocationFailed() noexcept { return tFailed; }
void trackLargeBlocks(std::size_t atLeastBytes) noexcept {
    gTrackAtLeast.store(atLeastBytes);
    if (atLeastBytes > 0) return;
    for (auto& slot : gTracked) slot.store(nullptr);
    gTrackedEnd.store(0);
    gTrackOverflow.store(false);
}
long liveLargeBlocks() noexcept {
    if (gTrackOverflow.load()) return -1;
    long live = 0;
    for (std::size_t i = 0; i < gTrackedEnd.load(); ++i)
        if (gTracked[i].load() != nullptr) ++live;
    return live;
}
} // namespace km::test

#if defined(KM_OWN_C_ALLOCATOR)
extern "C" {
void* malloc(std::size_t n) noexcept {
    onAllocation();
    return __libc_malloc(n);
}
void* calloc(std::size_t count, std::size_t n) noexcept {
    onAllocation();
    return __libc_calloc(count, n);
}
void* realloc(void* p, std::size_t n) noexcept { // one allocation, whatever it does with the old block
    onAllocation();
    return __libc_realloc(p, n);
}
void* memalign(std::size_t a, std::size_t n) noexcept {
    onAllocation();
    return __libc_memalign(a, n);
}
void* aligned_alloc(std::size_t a, std::size_t n) noexcept {
    onAllocation();
    return __libc_memalign(a, n);
}
int posix_memalign(void** out, std::size_t a, std::size_t n) noexcept {
    onAllocation();
    if (a % sizeof(void*) != 0 || a == 0 || (a & (a - 1)) != 0) return EINVAL;
    void* p = __libc_memalign(a, n);
    if (p == nullptr) return ENOMEM;
    *out = p;
    return 0;
}
void free(void* p) noexcept {
    onFree(p);
    __libc_free(p);
}
}
#endif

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
void operator delete(void* p) noexcept { countedFree(p); }
void operator delete[](void* p) noexcept { countedFree(p); }
void operator delete(void* p, std::size_t) noexcept { countedFree(p); }
void operator delete[](void* p, std::size_t) noexcept { countedFree(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { countedFree(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { countedFree(p); }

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
