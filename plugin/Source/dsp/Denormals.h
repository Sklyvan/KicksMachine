#pragma once
// Scoped flush-to-zero / denormals-are-zero guard (BRIEF 6.3).
// Put one at the top of every process call and on every render thread.

#include <cstdint>
#include <type_traits>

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

/// Dead-zone threshold for flushTiny (DECISIONS D-078): -300 dBFS, far below any audible level.
inline constexpr float kTinyThreshold = 1.0e-15f;

/// Dead-zone flush (D-078): exactly 0 when |x| < kTinyThreshold, x otherwise. For recursions whose
/// gain is above 0.5 (diffusion allpasses, DC blockers), where the add-subtract flush of D-051
/// rounds back to the same grid value and leaves a -500 dB limit cycle instead of silence; and in
/// front of loop shapers whose polynomials would square tiny values into subnormals. Works on
/// float and on xsimd batches (abs and select found by ADL), the same result on every path.
template <class T>
inline T flushTiny(T x) noexcept {
    if constexpr (std::is_same_v<T, float>) {
        return (x < kTinyThreshold && x > -kTinyThreshold) ? T(0.0f) : x;
    } else {
        return select(abs(x) < T(kTinyThreshold), T(0.0f), x);
    }
}

} // namespace km::dsp
