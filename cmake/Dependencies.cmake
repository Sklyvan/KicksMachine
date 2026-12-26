# Third-party dependencies, each pinned by full commit hash (BRIEF 8, docs/LICENSES.md).
include(FetchContent)
set(FETCHCONTENT_QUIET ON)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON)

set(KM_JUCE_COMMIT      654bdbc7a9db0dae90849b44abe91f339e9f0768) # 9.0.6
set(KM_CATCH2_COMMIT    08092139210881f01a34e60c5f2fd6afa0ea4024) # v3.16.1
set(KM_BENCHMARK_COMMIT a6b4a9f00b36c19af9997d68a1cf6e0b5b3d032c) # v1.10.0
set(KM_XXHASH_COMMIT    c87183a77d67f7d37e3d2d1b7eaac5e7c695e4f0) # v0.8.4
set(KM_XSIMD_COMMIT     e88a72831858123924f7118f345dfe5d70d95991) # 14.3.0
set(KM_PYBIND11_COMMIT  97bf890db679505a14dfe547a5e77bb2bd05dc90) # v3.1.0

# xxHash: header-only use (XXH_INLINE_ALL), no build of its CLI.
FetchContent_Declare(xxhash
    GIT_REPOSITORY https://github.com/Cyan4973/xxHash.git
    GIT_TAG ${KM_XXHASH_COMMIT}
    GIT_SHALLOW FALSE
    SOURCE_SUBDIR do-not-build)
FetchContent_MakeAvailable(xxhash)
add_library(km_xxhash INTERFACE)
add_library(km::xxhash ALIAS km_xxhash)
target_include_directories(km_xxhash SYSTEM INTERFACE ${xxhash_SOURCE_DIR})
target_compile_definitions(km_xxhash INTERFACE XXH_INLINE_ALL)

# xsimd: header-only.
FetchContent_Declare(xsimd
    GIT_REPOSITORY https://github.com/xtensor-stack/xsimd.git
    GIT_TAG ${KM_XSIMD_COMMIT}
    GIT_SHALLOW FALSE
    SOURCE_SUBDIR do-not-build)
FetchContent_MakeAvailable(xsimd)
add_library(km_xsimd INTERFACE)
add_library(km::xsimd ALIAS km_xsimd)
target_include_directories(km_xsimd SYSTEM INTERFACE ${xsimd_SOURCE_DIR}/include)

if(KM_BUILD_TESTS)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG ${KM_CATCH2_COMMIT}
        GIT_SHALLOW FALSE)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()

if(KM_BUILD_BENCH)
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(benchmark
        GIT_REPOSITORY https://github.com/google/benchmark.git
        GIT_TAG ${KM_BENCHMARK_COMMIT}
        GIT_SHALLOW FALSE)
    FetchContent_MakeAvailable(benchmark)
endif()

if(KM_BUILD_PYTHON)
    FetchContent_Declare(pybind11
        GIT_REPOSITORY https://github.com/pybind/pybind11.git
        GIT_TAG ${KM_PYBIND11_COMMIT}
        GIT_SHALLOW FALSE)
    FetchContent_MakeAvailable(pybind11)
endif()

if(KM_BUILD_PLUGIN)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG ${KM_JUCE_COMMIT}
        GIT_SHALLOW FALSE)
    FetchContent_MakeAvailable(JUCE)
    include(JuceWithoutNetwork)
    km_juce_without_network()
    km_juce_without_webkit()
    include(JuceWithHostPoints)
    km_juce_with_host_points()
endif()
