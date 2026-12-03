#pragma once
// Scoped flush-to-zero / denormals-are-zero guard (BRIEF 6.3).
// Put one at the top of every process call and on every render thread.

#include <cstdint>

#if defined(__SSE__) || defined(_M_X64) || defined(_M_AMD64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
#include <xmmintrin.h>
#define KM_HAS_SSE_CSR 1
#else
#define KM_HAS_SSE_CSR 0
#endif

namespace km::dsp {

class ScopedNoDenormals {
public:
    ScopedNoDenormals() noexcept {
#if KM_HAS_SSE_CSR
        const unsigned int csr = _mm_getcsr();
        previous_ = csr;
        _mm_setcsr(csr | 0x8040u); // FTZ (bit 15) | DAZ (bit 6)
#elif defined(__aarch64__) || defined(_M_ARM64)
        std::uint64_t fpcr = 0;
        asm volatile("mrs %0, fpcr" : "=r"(fpcr));
        previous_ = fpcr;
        asm volatile("msr fpcr, %0" : : "r"(fpcr | (1ull << 24))); // FZ
#endif
    }

    ~ScopedNoDenormals() noexcept {
#if KM_HAS_SSE_CSR
        _mm_setcsr(static_cast<unsigned int>(previous_));
#elif defined(__aarch64__) || defined(_M_ARM64)
        asm volatile("msr fpcr, %0" : : "r"(previous_));
#endif
    }

    ScopedNoDenormals(const ScopedNoDenormals&) = delete;
    ScopedNoDenormals& operator=(const ScopedNoDenormals&) = delete;

private:
    std::uint64_t previous_ = 0;
};

/// True when FTZ and DAZ are both set on this thread (x86 MXCSR). Elsewhere it returns true: the
/// check is x86 only. For debug assertions of the "caller holds ScopedNoDenormals" precondition.
inline bool denormalsFlushed() noexcept {
#if KM_HAS_SSE_CSR
    return (_mm_getcsr() & 0x8040u) == 0x8040u;
#else
    return true;
#endif
}

/// Tiny offset for feedback lines that must not decay into denormals.
inline constexpr float kAntiDenormal = 1.0e-20f;

} // namespace km::dsp
