include(Catch)

add_executable(km_tests
    unit/test_fastmath.cpp
    unit/test_fastmath_block.cpp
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
    # Render and repitch, retrigger, reprocess passes (P3-DSP-020..022)
    unit/test_repitch.cpp
    unit/test_reprocess.cpp
    unit/test_voice_repitch_retrigger.cpp
)
target_include_directories(km_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# Protected golden files (tests/golden/, D-009): read-only inputs of the snapshot tests.
target_compile_definitions(km_tests PRIVATE KM_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")
target_link_libraries(km_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain)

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
