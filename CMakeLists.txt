cmake_minimum_required(VERSION 3.25)

project(KicksMachine
    VERSION 0.1.0
    DESCRIPTION "Hard dance kick synthesizer"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
message(STATUS "KicksMachine: CMAKE_CXX_STANDARD=${CMAKE_CXX_STANDARD} (required, no extensions)")
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Bump when DSP output changes for identical parameters (part of the cache key and golden files).
set(KM_DSP_VERSION 10)

option(KM_BUILD_PLUGIN "Build the JUCE plugin (VST3 + Standalone)" ON)
option(KM_BUILD_TESTS "Build Catch2 tests" ON)
option(KM_BUILD_BENCH "Build Google Benchmark suite" OFF)
option(KM_BUILD_PYTHON "Build the pybind11 reference renderer module" OFF)
option(KM_ALLOC_GUARD "Abort on allocations and frees on the audio thread (not in Release builds)" OFF)
option(KM_FASTMATH_REFERENCE "Forward fastmath tanh/exp2/log2 to std:: (tests and comparisons only)" OFF)
set(KM_SANITIZE "" CACHE STRING "Sanitizer: '', asan, tsan, rtsan")

# Files that sets saved with old releases are tested with (P5-PAR-005). Another folder is only for trying new
# files before the evaluator adds them; CI never sets it.
set(KM_FROZEN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden" CACHE PATH "Folder with state/ and host_params_v2.json")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)
include(Dependencies)

add_subdirectory(plugin/Source/dsp)
add_subdirectory(plugin/Source/engine)
include(EmbedPresets) # km::presets (P5-PRE-001)
add_subdirectory(render_cli)

if(KM_BUILD_PLUGIN)
    add_subdirectory(plugin)
endif()

if(KM_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(KM_BUILD_BENCH)
    add_subdirectory(bench)
endif()

if(KM_BUILD_PYTHON)
    add_subdirectory(tools/kicklab/native)
endif()
