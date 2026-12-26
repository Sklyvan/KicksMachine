# km_dsp: pure C++20 DSP blocks. No JUCE dependency (BRIEF 6).
add_library(km_dsp STATIC
    Envelope.cpp
    Oscillator.cpp
    Oversampler.cpp
    Repitch.cpp
    Wavetable.cpp
    WavetableOscillator.cpp
    DrawnCurve.cpp
    AutomationLane.cpp
    ParametricEq.cpp
    StaticEq.cpp # P1-DSP-009 RBJ static EQ (D-245)
    # P3 SIMD layer and linear colour blocks (DECISIONS D-050 to D-056).
    Simd.cpp
    AllpassDisperser.cpp
    CombFilter.cpp
    Phaser.cpp
    ResonatorBank.cpp
    RingModulator.cpp
    # P3 reference formant shifter (P3-DSP-012, D-501).
    FormantShifter.cpp
    # P3 live formant approximation (P3-DSP-013, D-504; STUB until implemented).
    LiveFormant.cpp
    # P3 reverbs (DECISIONS D-070 to D-077): FDN core and kernels, plate, type switch,
    # in-loop distortion, gated reverb.
    FdnSimd.cpp
    FdnReverb.cpp
    PlateReverb.cpp
    Reverb.cpp
    DistortedReverb.cpp
    GatedReverb.cpp
    # P1-DSP-020 (D-252): true-peak limiter and loudness meter and normaliser (STUB until implemented).
    TruePeak.cpp
    Loudness.cpp
    StereoWidth.cpp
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
set(KM_AVX2_COMPILE_OPTIONS "")
if(KM_SIMD_AVX2_DISPATCH)
    target_sources(km_dsp PRIVATE SimdAvx2.cpp FdnAvx2.cpp TruePeakAvx2.cpp StereoWidthAvx2.cpp)
    if(MSVC)
        set(KM_AVX2_COMPILE_OPTIONS "/arch:AVX2")
    else()
        # -fno-exceptions: the kernels never throw, and without it clang emits a COMDAT
        # __clang_call_terminate built with AVX2 flags, shared with every other object (D-058).
        set(KM_AVX2_COMPILE_OPTIONS "-mavx2;-fno-exceptions")
    endif()
    set_source_files_properties(SimdAvx2.cpp FdnAvx2.cpp TruePeakAvx2.cpp StereoWidthAvx2.cpp PROPERTIES COMPILE_OPTIONS "${KM_AVX2_COMPILE_OPTIONS}")
    target_compile_definitions(km_dsp PRIVATE KM_SIMD_AVX2_DISPATCH=1)
endif()
set(KM_SIMD_AVX2_DISPATCH ${KM_SIMD_AVX2_DISPATCH} PARENT_SCOPE)
# The same options compile the guard self-test fixtures in tests/avx2_guard (D-028).
set(KM_AVX2_COMPILE_OPTIONS "${KM_AVX2_COMPILE_OPTIONS}" PARENT_SCOPE)

# Guard (feature P3-DSP-023): AVX, AVX2, AVX-512, FMA or a native-CPU target must never reach the
# baseline flags. Checks the global flags, every configuration's flags (single- and multi-config
# generators) and km_options. -march values that imply AVX: x86-64-v3/v4 and Intel/AMD cores
# from Sandy Bridge and Bulldozer on (D-050, D-058).
set(_km_avx_regex "(-mavx|/arch:AVX|-march=native|-mcpu=native|-mfma|-march=x86-64-v[34]|-march=(sandybridge|ivybridge|haswell|broadwell|skylake|skylake-avx512|cascadelake|cooperlake|cannonlake|icelake|icelake-client|icelake-server|tigerlake|rocketlake|alderlake|raptorlake|meteorlake|arrowlake|lunarlake|sapphirerapids|emeraldrapids|graniterapids|sierraforest|grandridge|clearwaterforest|gracemont|knl|knm|bdver[1-4]|znver[0-9]+|btver2))")
set(_km_configs ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
list(REMOVE_DUPLICATES _km_configs)
set(_km_flag_sets "${CMAKE_CXX_FLAGS}")
foreach(_km_cfg IN LISTS _km_configs)
    string(TOUPPER "${_km_cfg}" _km_bt)
    list(APPEND _km_flag_sets "${CMAKE_CXX_FLAGS_${_km_bt}}")
endforeach()
get_target_property(_km_opts km_options INTERFACE_COMPILE_OPTIONS)
if(_km_opts)
    list(JOIN _km_opts " " _km_opts)
    list(APPEND _km_flag_sets "${_km_opts}")
endif()
foreach(_km_flags IN LISTS _km_flag_sets)
    if(_km_flags MATCHES "${_km_avx_regex}")
        message(FATAL_ERROR "Baseline compile flags enable AVX or wider (${_km_flags}); AVX2 is runtime-dispatch only (BRIEF 6.3)")
    endif()
endforeach()
