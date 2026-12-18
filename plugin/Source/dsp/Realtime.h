#pragma once
// KM_REALTIME marks a function that runs on the audio thread (BRIEF 9b; skill
// realtime-safety-checklist). Place it after noexcept:
//     void process(float* data, std::size_t n) noexcept KM_REALTIME;
//
// In the RTSan build (KM_SANITIZE=rtsan defines KM_RTSAN, cmake/CompilerOptions.cmake) it expands
// to [[clang::nonblocking]]: RealtimeSanitizer then aborts on any allocation, lock or blocking
// system call made while such a function runs (transitively), and clang's function-effect analysis
// (-Wfunction-effects) warns at compile time about calls it cannot prove non-blocking. In every
// other build it expands to nothing.

#if defined(__clang__) && defined(KM_RTSAN) && defined(__has_cpp_attribute)
#if __has_cpp_attribute(clang::nonblocking)
#define KM_REALTIME [[clang::nonblocking]]
#endif
#endif

#ifndef KM_REALTIME
#define KM_REALTIME
#endif

// KM_NOINLINE keeps a rarely taken path out of a hot loop (it marks the function, before its
// return type).
#if defined(_MSC_VER) && !defined(__clang__)
#define KM_NOINLINE __declspec(noinline)
#else
#define KM_NOINLINE __attribute__((noinline))
#endif
