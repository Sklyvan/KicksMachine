# Shared compiler settings for every KicksMachine target.
# Usage: target_link_libraries(<target> PRIVATE km::options)

# D-152: floating-point determinism (BRIEF 6.3). Flags that let the compiler reorder, fuse or
# approximate float maths change DSP output bits, so configure fails when the user-supplied
# global flags carry one. Checked before anything else; also runs in script mode for
# tests/scripts/test_fp_flags_guard.py:
#   cmake "-DCMAKE_CXX_FLAGS=-ffast-math" -P cmake/CompilerOptions.cmake
set(_km_fp_forbidden
    "^-ffast-math$"
    "^-Ofast$"
    "^-ffp-contract=fast"            # also -ffp-contract=fast-honor-pragmas
    "^-funsafe-math-optimizations$"
    "^-fassociative-math$"
    "^-freciprocal-math$"
    "^[-/]fp:fast$")                 # MSVC and clang-cl spelling
set(_km_fp_vars CMAKE_C_FLAGS CMAKE_CXX_FLAGS)
set(_km_fp_configs DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
if(CMAKE_BUILD_TYPE)
    string(TOUPPER "${CMAKE_BUILD_TYPE}" _km_fp_bt)
    list(APPEND _km_fp_configs ${_km_fp_bt})
endif()
foreach(_km_fp_cfg IN LISTS CMAKE_CONFIGURATION_TYPES)
    string(TOUPPER "${_km_fp_cfg}" _km_fp_cfg)
    list(APPEND _km_fp_configs ${_km_fp_cfg})
endforeach()
list(REMOVE_DUPLICATES _km_fp_configs)
foreach(_km_fp_cfg IN LISTS _km_fp_configs)
    list(APPEND _km_fp_vars CMAKE_C_FLAGS_${_km_fp_cfg} CMAKE_CXX_FLAGS_${_km_fp_cfg})
endforeach()
foreach(_km_fp_var IN LISTS _km_fp_vars)
    separate_arguments(_km_fp_tokens NATIVE_COMMAND "${${_km_fp_var}}")
    foreach(_km_fp_tok IN LISTS _km_fp_tokens)
        foreach(_km_fp_re IN LISTS _km_fp_forbidden)
            if(_km_fp_tok MATCHES "${_km_fp_re}")
                message(FATAL_ERROR
                    "${_km_fp_var} contains '${_km_fp_tok}'. KicksMachine needs IEEE float semantics "
                    "with no contraction (D-152, BRIEF 6.3): fast-math, -Ofast, -ffp-contract=fast and "
                    "/fp:fast change DSP output bits. Remove the flag and configure again.")
            endif()
        endforeach()
    endforeach()
endforeach()
if(CMAKE_SCRIPT_MODE_FILE)
    return()
endif()

add_library(km_options INTERFACE)
add_library(km::options ALIAS km_options)

target_compile_definitions(km_options INTERFACE KM_DSP_VERSION=${KM_DSP_VERSION})

if(MSVC)
    # Before Visual Studio 2022 (MSVC_VERSION 1930), /fp:precise allowed fused multiply-add
    # contraction (the separate /fp:contract switch and its "off" default came with 1930), which
    # would break the bit-exact scalar and SIMD paths (DECISIONS D-057, D-058, D-152).
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND MSVC_VERSION LESS 1930)
        message(FATAL_ERROR "MSVC ${MSVC_VERSION} is too old: Visual Studio 2022 (MSVC_VERSION 1930) or newer is required, because older versions contract a * b + c into FMA under /fp:precise (D-057, D-152)")
    endif()
    target_compile_options(km_options INTERFACE
        /W4 /permissive- /utf-8 /Zc:__cplusplus /bigobj
        # Precise float model: determinism across runs; no -ffast-math equivalent.
        # MSVC does not contract a * b + c into FMA under /fp:precise (only with /fp:contract).
        /fp:precise)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        # D-152: clang-cl maps /fp:precise to its own contracting model (-ffp-contract=on), so it
        # needs the GCC and clang flag through /clang: to compute the same bits.
        target_compile_options(km_options INTERFACE /clang:-ffp-contract=off)
    endif()
    target_compile_definitions(km_options INTERFACE NOMINMAX _USE_MATH_DEFINES)
else()
    target_compile_options(km_options INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion
        -fno-fast-math)
    # D-152: no floating-point contraction for every target configured after this point
    # (our libraries, tests, benchmarks, render_cli, the plugin and fetched dependencies).
    # GCC and clang fuse a * b + c into one FMA by default where the target has FMA (arm64,
    # x86-64 with -mfma), which gives different bits from x86-64 SSE2 and from the xsimd
    # block forms. With it off every target computes the same bits; x86-64 SSE2 output is
    # unchanged (it has no FMA). Use explicit xsimd::fma where fusing is wanted.
    add_compile_options(-ffp-contract=off)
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

# P4-CI-001 (D-477): in these builds an allocation on the audio thread aborts. Never in a build people get.
if(KM_ALLOC_GUARD)
    if(NOT CMAKE_CONFIGURATION_TYPES AND CMAKE_BUILD_TYPE MATCHES "^(Release|MinSizeRel)$")
        message(FATAL_ERROR "KM_ALLOC_GUARD is for Debug and RelWithDebInfo builds, not ${CMAKE_BUILD_TYPE} (D-477).")
    endif()
    set(KM_ALLOC_GUARD_DEFINITION "$<$<CONFIG:Debug,RelWithDebInfo>:KM_ALLOC_GUARD=1>")
    target_compile_definitions(km_options INTERFACE ${KM_ALLOC_GUARD_DEFINITION})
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
