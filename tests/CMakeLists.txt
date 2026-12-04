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
    # Parameters, presets, macros, velocity, tempo and key tracking (P3 plugin-engineer)
    unit/test_param_registry.cpp
    unit/test_param_schema_freeze.cpp
    unit/test_preset_io.cpp
    unit/test_macros.cpp
    unit/test_velocity.cpp
    unit/test_tempo_relative.cpp
    unit/test_key_tracking.cpp
    unit/test_voice_lifecycle.cpp
    unit/test_voice_aliasing.cpp
    unit/test_block_interface.cpp
)
target_include_directories(km_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# Protected golden files (tests/golden/, D-009): read-only inputs of the snapshot tests.
target_compile_definitions(km_tests PRIVATE KM_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")
target_link_libraries(km_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain)
# What the fast-math selection test expects in this binary (set here, independent of FastMath.h).
target_compile_definitions(km_tests PRIVATE KM_TEST_EXPECT_REFERENCE_MATH=$<IF:$<BOOL:${KM_FASTMATH_REFERENCE}>,1,0>)

# P1-DSP-003 (D-026): the fast-math tests built a second time on the std:: reference path, so the
# bit-for-bit proof runs in the normal fast suite with no extra configuration.
add_executable(km_tests_refmath unit/test_fastmath.cpp)
target_include_directories(km_tests_refmath PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(km_tests_refmath PRIVATE km::dsp km::options Catch2::Catch2WithMain)
target_compile_definitions(km_tests_refmath PRIVATE KM_FASTMATH_REFERENCE=1 KM_TEST_EXPECT_REFERENCE_MATH=1)

# Every unit test is labelled "fast"; slow suites (golden, aliasing, equivalence, fuzz) get their own labels.
# Aliasing sweeps carry the Catch tag [sweep] and the ctest label "aliasing" (CI runs every label).
catch_discover_tests(km_tests
    TEST_SPEC "~[sweep]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests
    TEST_SPEC "[sweep]"
    PROPERTIES LABELS "aliasing"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests_refmath
    TEST_PREFIX "refmath: "
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
