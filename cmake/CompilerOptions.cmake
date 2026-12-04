# Shared compiler settings for every KicksMachine target.
# Usage: target_link_libraries(<target> PRIVATE km::options)

add_library(km_options INTERFACE)
add_library(km::options ALIAS km_options)

target_compile_definitions(km_options INTERFACE KM_DSP_VERSION=${KM_DSP_VERSION})

if(MSVC)
    # Before Visual Studio 2022 (MSVC_VERSION 1930), /fp:precise allowed fused multiply-add
    # contraction (the separate /fp:contract switch and its "off" default came with 1930), which
    # would break the bit-exact scalar and SIMD paths (DECISIONS D-057, D-058).
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND MSVC_VERSION LESS 1930)
        message(FATAL_ERROR "MSVC ${MSVC_VERSION} is too old: Visual Studio 2022 (MSVC_VERSION 1930) or newer is required, because older versions contract a * b + c into FMA under /fp:precise (D-057)")
    endif()
    target_compile_options(km_options INTERFACE
        /W4 /permissive- /utf-8 /Zc:__cplusplus /bigobj
        # Precise float model: determinism across runs; no -ffast-math equivalent.
        /fp:precise)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        # clang-cl takes the MSVC switches but contracts by its own rules: switch it off explicitly.
        target_compile_options(km_options INTERFACE /clang:-ffp-contract=off)
    endif()
    target_compile_definitions(km_options INTERFACE NOMINMAX _USE_MATH_DEFINES)
else()
    target_compile_options(km_options INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion
        # No fused multiply-add contraction: identical float results across targets and
        # between scalar and SIMD paths (DECISIONS D-057). MSVC does not contract under /fp:precise.
        -fno-fast-math -ffp-contract=off)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64" AND NOT CMAKE_OSX_ARCHITECTURES)
        # SSE2 baseline only; AVX2 strictly behind runtime dispatch (BRIEF 6.3).
        target_compile_options(km_options INTERFACE -msse2)
    endif()
endif()

# P1-DSP-003 (D-026): std:: reference path for fastmath; km_tests_refmath sets it on its own.
# Never in a plugin build (configure fails).
include(FastMathGuard)
if(KM_FASTMATH_REFERENCE)
    target_compile_definitions(km_options INTERFACE KM_FASTMATH_REFERENCE=1)
endif()

if(KM_ALLOC_GUARD)
    target_compile_definitions(km_options INTERFACE KM_ALLOC_GUARD=1)
endif()

if(KM_SANITIZE STREQUAL "asan")
    target_compile_options(km_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    target_link_options(km_options INTERFACE -fsanitize=address,undefined)
elseif(KM_SANITIZE STREQUAL "tsan")
    target_compile_options(km_options INTERFACE -fsanitize=thread -fno-omit-frame-pointer)
    target_link_options(km_options INTERFACE -fsanitize=thread)
elseif(KM_SANITIZE STREQUAL "rtsan")
    target_compile_options(km_options INTERFACE -fsanitize=realtime)
    target_link_options(km_options INTERFACE -fsanitize=realtime)
    target_compile_definitions(km_options INTERFACE KM_RTSAN=1)
endif()
