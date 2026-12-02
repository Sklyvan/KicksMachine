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
    unit/test_waveshapers.cpp
    unit/test_aliasing_p3.cpp
    unit/test_aliasing_kick_band.cpp
    unit/test_drawn_curve.cpp
    unit/alloc_counter.cpp
    unit/test_automation_lane.cpp
    unit/test_parametric_eq.cpp
    unit/test_numerics_p3.cpp
)
target_include_directories(km_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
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
