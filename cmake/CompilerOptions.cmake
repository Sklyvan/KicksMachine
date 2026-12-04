# Shared compiler settings for every KicksMachine target.
# Usage: target_link_libraries(<target> PRIVATE km::options)

add_library(km_options INTERFACE)
add_library(km::options ALIAS km_options)

target_compile_definitions(km_options INTERFACE KM_DSP_VERSION=${KM_DSP_VERSION})

if(MSVC)
    target_compile_options(km_options INTERFACE
        /W4 /permissive- /utf-8 /Zc:__cplusplus /bigobj
        # Precise float model: determinism across runs; no -ffast-math equivalent.
        /fp:precise)
    target_compile_definitions(km_options INTERFACE NOMINMAX _USE_MATH_DEFINES)
else()
    target_compile_options(km_options INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion
        -fno-fast-math
        # No a * b + c contraction into FMA (arm64, or x86 with FMA enabled): every platform rounds
        # each product and sum separately, as MSVC /fp:precise does without /fp:contract (D-110).
        # The SSE2 x86-64 baseline has no FMA, so x86 output does not change.
        -ffp-contract=off)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64" AND NOT CMAKE_OSX_ARCHITECTURES)
        # SSE2 baseline only; AVX2 strictly behind runtime dispatch (BRIEF 6.3).
        target_compile_options(km_options INTERFACE -msse2)
    endif()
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
