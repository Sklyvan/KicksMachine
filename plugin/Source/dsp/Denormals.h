#pragma once
// Scoped flush-to-zero / denormals-are-zero guard (BRIEF 6.3, P1-DSP-002, D-154).
// Held at the top of every block process() call, in KickRenderer::process and on every render
// thread. Nesting is cheap: when the flush bits are already set the guard only reads the control
// register, and it writes on exit only when the register differs from the state it found.
//
// Control register per target (fpenv below):
//   x86 / x86-64 (SSE): MXCSR, FTZ (bit 15) and DAZ (bit 6).
//   arm64: FPCR, FZ (bit 24), which flushes subnormal inputs and outputs (FTZ and DAZ in one).
//          GCC and clang use mrs / msr inline assembly; MSVC uses _ReadStatusReg / _WriteStatusReg,
//          because MSVC on ARM64 has no inline assembly.
//   Anything else: no control, the guard is a no-op and fpenv::kAvailable is false.

#include <cstdint>
#include <type_traits>

#if defined(__SSE__) || defined(_M_X64) || defined(_M_AMD64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
#include <xmmintrin.h>
#define KM_HAS_SSE_CSR 1
#else
#define KM_HAS_SSE_CSR 0
#endif

#if !KM_HAS_SSE_CSR && (defined(__aarch64__) || defined(_M_ARM64))
#define KM_HAS_ARM64_FPCR 1
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
// FPCR (S3_3_C4_C4_0) in the _ReadStatusReg / _WriteStatusReg encoding: the SDK's
// ARM64_SYSREG(3, 3, 4, 4, 0) is 0x5A20. A private name, so winnt.h or arm64intr.h defining
// ARM64_SYSREG / ARM64_FPCR before or after this header cannot collide with it (MSVC C4005).
#define KM_ARM64_FPCR 0x5A20
#endif
#else
#define KM_HAS_ARM64_FPCR 0
#endif

namespace km::dsp {

/// Raw access to the thread's floating-point control register (tests and the guard).
namespace fpenv {

#if KM_HAS_SSE_CSR
using Word = unsigned int;
inline constexpr bool kAvailable = true;
inline constexpr Word kFlushBits = 0x8040u; // FTZ (bit 15) | DAZ (bit 6)
inline Word read() noexcept { return _mm_getcsr(); }
inline void write(Word w) noexcept { _mm_setcsr(w); }
#elif KM_HAS_ARM64_FPCR
using Word = std::uint64_t;
inline constexpr bool kAvailable = true;
inline constexpr Word kFlushBits = Word{1} << 24; // FZ
#if defined(_MSC_VER) && !defined(__clang__)
inline Word read() noexcept { return static_cast<Word>(_ReadStatusReg(KM_ARM64_FPCR)); }
inline void write(Word w) noexcept { _WriteStatusReg(KM_ARM64_FPCR, static_cast<__int64>(w)); }
#else
inline Word read() noexcept {
    Word w = 0;
    asm volatile("mrs %0, fpcr" : "=r"(w));
    return w;
}
inline void write(Word w) noexcept { asm volatile("msr fpcr, %0" : : "r"(w)); }
#endif
#else
using Word = std::uint32_t;
inline constexpr bool kAvailable = false;
inline constexpr Word kFlushBits = 0;
inline Word read() noexcept { return 0; }
inline void write(Word) noexcept {}
#endif

} // namespace fpenv

/// Sets FTZ/DAZ (x86) or FZ (arm64) for its scope and restores the exact previous register word
/// on exit, sticky x86 exception flags included.
class ScopedNoDenormals {
public:
    ScopedNoDenormals() noexcept : previous_(fpenv::read()) {
        if ((previous_ & fpenv::kFlushBits) != fpenv::kFlushBits) fpenv::write(previous_ | fpenv::kFlushBits);
    }

    ~ScopedNoDenormals() noexcept {
        if (fpenv::read() != previous_) fpenv::write(previous_);
    }

    ScopedNoDenormals(const ScopedNoDenormals&) = delete;
    ScopedNoDenormals& operator=(const ScopedNoDenormals&) = delete;

private:
    fpenv::Word previous_;
};

/// True when the flush bits are all set on this thread (MXCSR FTZ and DAZ, or FPCR FZ). On a
/// target without a control register it returns true. For debug assertions of the "caller holds
/// ScopedNoDenormals" precondition.
inline bool denormalsFlushed() noexcept {
    if constexpr (fpenv::kAvailable) return (fpenv::read() & fpenv::kFlushBits) == fpenv::kFlushBits;
    else return true;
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
