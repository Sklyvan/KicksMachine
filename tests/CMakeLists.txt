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
    unit/test_aliasing_multi_shaper_grid.cpp
    unit/test_drawn_curve.cpp
    unit/alloc_counter.cpp
    unit/test_automation_lane.cpp
    unit/test_parametric_eq.cpp
    unit/test_numerics_p3.cpp
    unit/test_block_interface.cpp
    unit/test_small_signal_gain.cpp
    unit/test_adaa2_near.cpp
    unit/test_bench_gate.cpp
    unit/test_fp_determinism.cpp
    unit/test_denormals.cpp
    unit/test_dc_blocker.cpp
)
# bench/ for BenchGate.h, the km_bench exit policy (header only, no Google Benchmark).
target_include_directories(km_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/bench)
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
# Tests that compare times ([timing], D-128: the thread clock against wall time, denormal tails
# against a baseline) run alone: under ctest -j next to the sweeps the scheduler and shared cores
# skew their readings.
catch_discover_tests(km_tests
    TEST_SPEC "~[sweep]~[timing]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests
    TEST_SPEC "[timing]"
    PROPERTIES LABELS "fast" RUN_SERIAL TRUE
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests
    TEST_SPEC "[sweep]"
    PROPERTIES LABELS "aliasing"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests_refmath
    TEST_PREFIX "refmath: "
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
