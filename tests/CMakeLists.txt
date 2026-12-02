include(Catch)

add_executable(km_tests
    unit/test_fastmath.cpp
    unit/test_oscillator.cpp
    unit/test_envelope.cpp
    unit/test_shapers.cpp
    unit/test_kick_renderer.cpp
    unit/test_oversampler.cpp
    unit/test_adaa2.cpp
    unit/test_nonlinear_stage.cpp
    unit/test_aliasing.cpp
    # P3 SIMD layer and linear colour blocks (comb, ring mod, disperser, phaser, resonator bank).
    unit/test_simd.cpp
    unit/test_comb_filter.cpp
    unit/test_ring_modulator.cpp
    unit/test_allpass_disperser.cpp
    unit/test_phaser.cpp
    unit/test_resonator_bank.cpp
    unit/test_feedback_tails.cpp
)
target_include_directories(km_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(km_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain)

# Every unit test is labelled "fast"; slow suites (golden, aliasing, equivalence, fuzz) get their own labels.
# Aliasing sweeps carry the Catch tag [sweep] and the ctest label "aliasing" (CI runs every label).
# Wall-clock comparisons carry the Catch tag [perf] and the ctest label "perf": they can be noisy on a
# loaded runner, so they stay out of "fast" and run on their own, serially (D-058).
catch_discover_tests(km_tests
    TEST_SPEC "~[sweep]~[perf]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests
    TEST_SPEC "[sweep]"
    PROPERTIES LABELS "aliasing"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests
    TEST_SPEC "[perf]"
    PROPERTIES LABELS "perf" RUN_SERIAL TRUE
    DISCOVERY_MODE PRE_TEST)

# ODR guard for the AVX2 dispatch unit (D-050, D-058): the SimdAvx2 object must share no weak or
# COMDAT definition with any other object. Needs llvm-nm (or GNU nm off MSVC); skipped without it.
get_filename_component(_km_cxx_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
if(MSVC)
    find_program(KM_NM NAMES llvm-nm HINTS "${_km_cxx_dir}")
else()
    find_program(KM_NM NAMES llvm-nm nm HINTS "${_km_cxx_dir}")
endif()
if(NOT KM_NM)
    set(KM_NM "")
endif()
add_test(NAME avx2_symbol_isolation
    COMMAND ${CMAKE_COMMAND}
        "-DNM=${KM_NM}"
        "-DOBJECTS=$<JOIN:$<TARGET_OBJECTS:km_dsp>;$<TARGET_OBJECTS:km_engine>;$<TARGET_OBJECTS:km_tests>,|>"
        -P "${PROJECT_SOURCE_DIR}/cmake/CheckAvx2Symbols.cmake")
set_tests_properties(avx2_symbol_isolation PROPERTIES LABELS "fast" SKIP_REGULAR_EXPRESSION "KM_SKIP")
