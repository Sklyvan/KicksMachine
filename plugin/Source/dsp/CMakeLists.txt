# km_dsp: pure C++20 DSP blocks. No JUCE dependency (BRIEF 6).
add_library(km_dsp STATIC
    Envelope.cpp
    Oscillator.cpp
    Oversampler.cpp
    # P3 SIMD layer and linear colour blocks (DECISIONS D-050 to D-056).
    Simd.cpp
    AllpassDisperser.cpp
    CombFilter.cpp
    Phaser.cpp
    ResonatorBank.cpp
    RingModulator.cpp
    # P3 reverbs (DECISIONS D-070 to D-077): FDN core and kernels, plate, type switch,
    # in-loop distortion, gated reverb.
    FdnSimd.cpp
    FdnReverb.cpp
    PlateReverb.cpp
    Reverb.cpp
    DistortedReverb.cpp
    GatedReverb.cpp
)
add_library(km::dsp ALIAS km_dsp)
target_include_directories(km_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(km_dsp PUBLIC km::xsimd PRIVATE km::options)

# SIMD dispatch (BRIEF 6.3, D-050): the baseline is SSE2 on x64 and NEON on arm64. AVX2 kernels
# live in one extra translation unit with AVX2 flags and are selected at runtime by cpuid.
# Universal macOS builds and non-x64 targets build the baseline only.
set(KM_SIMD_AVX2_DISPATCH OFF)
if(NOT CMAKE_OSX_ARCHITECTURES)
    if(MSVC)
        if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(x64|X64|AMD64)$")
            set(KM_SIMD_AVX2_DISPATCH ON)
        endif()
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
        set(KM_SIMD_AVX2_DISPATCH ON)
    endif()
endif()
if(KM_SIMD_AVX2_DISPATCH)
    target_sources(km_dsp PRIVATE SimdAvx2.cpp FdnAvx2.cpp)
    if(MSVC)
        set_source_files_properties(SimdAvx2.cpp FdnAvx2.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
    else()
        set_source_files_properties(SimdAvx2.cpp FdnAvx2.cpp PROPERTIES COMPILE_OPTIONS "-mavx2")
    endif()
    target_compile_definitions(km_dsp PRIVATE KM_SIMD_AVX2_DISPATCH=1)
endif()

# Guard (feature P3-DSP-023): AVX2 or a native-CPU target must never reach the baseline flags.
string(TOUPPER "${CMAKE_BUILD_TYPE}" _km_bt)
get_target_property(_km_opts km_options INTERFACE_COMPILE_OPTIONS)
foreach(_km_flags IN ITEMS "${CMAKE_CXX_FLAGS}" "${CMAKE_CXX_FLAGS_${_km_bt}}" "${_km_opts}")
    if(_km_flags MATCHES "(-mavx2|/arch:AVX2|-march=native|/arch:AVX512|-mavx512)")
        message(FATAL_ERROR "Baseline compile flags enable AVX2 or wider (${_km_flags}); AVX2 is runtime-dispatch only (BRIEF 6.3)")
    endif()
endforeach()
