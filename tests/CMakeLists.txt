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
    unit/test_voice_aliasing_sweep.cpp
    unit/test_voice_realtime.cpp
    unit/test_voice_crossfade.cpp
    unit/test_voice_aliasing_stacked.cpp
    unit/test_render_key_coverage.cpp
    unit/test_registry_block_ranges.cpp
    unit/test_break_it.cpp
    unit/test_waveshapers.cpp
    unit/test_aliasing_p3.cpp
    unit/test_aliasing_kick_band.cpp
    unit/test_aliasing_multi_shaper_grid.cpp
    unit/test_worker_pool.cpp
    unit/test_drawn_curve.cpp
    unit/alloc_counter.cpp
    # No Windows error dialogs from the test processes (D-400).
    unit/no_error_dialogs.cpp
    unit/test_no_error_dialogs.cpp
    unit/test_automation_lane.cpp
    unit/test_parametric_eq.cpp
    unit/test_static_eq.cpp
    unit/test_numerics_p3.cpp
    # P3 SIMD layer and linear colour blocks (comb, ring mod, disperser, phaser, resonator bank).
    unit/test_simd.cpp
    unit/test_comb_filter.cpp
    unit/test_ring_modulator.cpp
    unit/test_allpass_disperser.cpp
    unit/test_phaser.cpp
    unit/test_resonator_bank.cpp
    unit/test_feedback_tails.cpp
    # P3 reverbs: FDN, plate, in-loop distortion, gated reverb (P3-DSP-014 to 017, 027).
    unit/test_fdn_reverb.cpp
    unit/test_plate_reverb.cpp
    unit/test_distorted_reverb.cpp
    unit/test_distorted_reverb_aliasing.cpp
    unit/test_gated_reverb.cpp
    unit/test_gated_reverb_aliasing.cpp
    unit/test_reverb_tails.cpp
    unit/test_reverb_break_it.cpp
    unit/test_reverb_automation.cpp
    unit/test_band_limit.cpp
    unit/test_block_interface.cpp
    unit/test_test_utils.cpp
    unit/test_small_signal_gain.cpp
    unit/test_adaa2_near.cpp
    unit/test_bench_gate.cpp
    unit/test_fp_determinism.cpp
    unit/test_denormals.cpp
    unit/test_dc_blocker.cpp
    unit/test_wavetable_osc.cpp
    unit/test_wavetable_osc_review.cpp
    # P1-DSP-020 true-peak limiter and loudness normaliser (D-252).
    unit/test_truepeak_loudness.cpp
    unit/test_zero_phase_subsonic.cpp
    unit/test_reference_dc_passes.cpp
    unit/test_windowed_dc.cpp
    unit/test_live_voice_dc_p4.cpp
    # Render and repitch, retrigger, reprocess passes (P3-DSP-020..022)
    unit/test_repitch.cpp
    unit/test_reprocess.cpp
    unit/test_voice_repitch_retrigger.cpp
    unit/test_voice_port.cpp
    # Layer graph (P1-ENG-003)
    unit/test_layer_graph.cpp
    unit/test_layer_graph_round1.cpp
    unit/test_layer_graph_round2.cpp
    unit/test_layer_graph_gaps.cpp
    # Follow-up tests asked for by earlier reviews (pin behaviour main already has)
    unit/test_review_followups.cpp
    # P1-ENG-005, 006 and 008: determinism, block-size independence and render invariants over the
    # shared preset corpus (docs/contracts/P1-ENG-005.md, D-258 to D-261).
    unit/test_determinism.cpp
    unit/test_render_cli.cpp
    unit/test_block_independence.cpp
    unit/test_render_invariants.cpp
    # P1-ENG-011: DSP version in the golden record and the cache key (docs/contracts/P1-ENG-011.md).
    unit/test_dsp_version.cpp
)
# bench/ for BenchGate.h, the km_bench exit policy (header only, no Google Benchmark).
target_include_directories(km_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/bench)
# Protected golden files (tests/golden/, D-009): read-only inputs of the snapshot tests.
target_compile_definitions(km_tests PRIVATE KM_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")
# P1-ENG-011: the version test reads the number out of the root CMakeLists.txt.
target_compile_definitions(km_tests PRIVATE KM_ROOT_CMAKELISTS="${PROJECT_SOURCE_DIR}/CMakeLists.txt")
# The shared engine corpus (D-259): the committed fixtures (a glob that re-runs CMake when a file is added
# or removed, its count compiled in so a wrong path cannot give an empty corpus), the plugin presets
# read at run time, and the render_cli binary the CLI and determinism tests start as a process.
file(GLOB _km_preset_fixtures CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets/*.json")
list(LENGTH _km_preset_fixtures _km_preset_fixture_count)
target_compile_definitions(km_tests PRIVATE
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets"
    KM_FIXTURE_COUNT=${_km_preset_fixture_count}
    KM_RENDER_CLI_PATH="$<TARGET_FILE:render_cli>")
add_dependencies(km_tests render_cli)
# std::thread in the resonator bank hand-off tests (D-176).
find_package(Threads REQUIRED)
target_link_libraries(km_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain Threads::Threads)
# What the fast-math selection test expects in this binary (set here, independent of FastMath.h).
target_compile_definitions(km_tests PRIVATE KM_TEST_EXPECT_REFERENCE_MATH=$<IF:$<BOOL:${KM_FASTMATH_REFERENCE}>,1,0>)

# P1-DSP-003 (D-026): the fast-math tests built a second time on the std:: reference path, so the
# bit-for-bit proof runs in the normal fast suite with no extra configuration.
add_executable(km_tests_refmath unit/test_fastmath.cpp unit/no_error_dialogs.cpp)
target_include_directories(km_tests_refmath PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(km_tests_refmath PRIVATE km::dsp km::options Catch2::Catch2WithMain)
target_compile_definitions(km_tests_refmath PRIVATE KM_FASTMATH_REFERENCE=1 KM_TEST_EXPECT_REFERENCE_MATH=1)

# llvm-mingw: link the C++ runtime statically into the test processes, so starting one without the
# toolchain on PATH cannot fail on a missing DLL, which Windows reports with a modal box before any
# code of ours runs (D-400).
if(MINGW)
    foreach(_km_exe IN ITEMS km_tests km_tests_refmath render_cli)
        target_link_options(${_km_exe} PRIVATE -static)
    endforeach()
endif()

# Every unit test is labelled "fast"; slow suites (golden, aliasing, equivalence, fuzz) get their own labels.
# Aliasing sweeps carry the Catch tag [sweep] and the ctest label "aliasing" (CI runs every label).
# Tests that compare times ([timing], D-128: the thread clock against wall time, denormal tails
# against a baseline) run alone: under ctest -j next to the sweeps the scheduler and shared cores
# skew their readings.
# Wall-clock comparisons carry the Catch tag [perf] and the ctest label "perf": they can be noisy on a
# loaded runner, so they stay out of "fast" and run on their own, serially (D-058).
# Long numerical grids carry the Catch tag [slow] and the ctest label "slow" (D-175): too slow for an
# unoptimised Debug build; every CI job without a label filter runs them.
catch_discover_tests(km_tests
    TEST_SPEC "~[sweep]~[timing]~[perf]~[slow]~[fuzz]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
# Tests that start threads carry the Catch tag [threads] (D-320). The TSan job runs `ctest -L threads`
# only, so a TSan build registers them a second time, prefixed, under that one label (Catch2's discovery
# script cannot set a list of labels: it splits it and drops SKIP_RETURN_CODE). Other builds do not
# register them twice; -DKM_REGISTER_THREADS_TESTS=ON does, to check the selection without TSan.
if(KM_SANITIZE STREQUAL "tsan" OR KM_REGISTER_THREADS_TESTS)
    catch_discover_tests(km_tests
        TEST_SPEC "[threads]~[sweep]~[timing]~[perf]~[slow]~[fuzz]"
        TEST_PREFIX "threads: "
        PROPERTIES LABELS "threads"
        DISCOVERY_MODE PRE_TEST)
endif()
catch_discover_tests(km_tests
    TEST_SPEC "[timing]"
    PROPERTIES LABELS "fast" RUN_SERIAL TRUE
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests
    TEST_SPEC "[slow]"
    PROPERTIES LABELS "slow"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests
    TEST_SPEC "[fuzz]"
    PROPERTIES LABELS "fuzz"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests
    TEST_SPEC "[sweep]"
    PROPERTIES LABELS "aliasing"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_tests
    TEST_SPEC "[perf]"
    PROPERTIES LABELS "perf" RUN_SERIAL TRUE
    DISCOVERY_MODE PRE_TEST)

# Compile-fail tests (P3-DSP-015, BRIEF 6.2): an ADAA shaper must not instantiate in the feedback
# template. Each form is built through ctest; the failing ones must stop at the FeedbackShaper
# static_assert (matched by message), and the control variant must build. The targets are
# EXCLUDE_FROM_ALL so the normal build never tries them. RESOURCE_LOCK keeps the nested builds
# from running at the same time in one build tree.
foreach(_km_form IN ITEMS adaa1 adaa2 shaper_stage control)
    set(_km_target km_compile_fail_${_km_form})
    add_executable(${_km_target} EXCLUDE_FROM_ALL compile_fail/feedback_shaper.cpp)
    target_compile_definitions(${_km_target} PRIVATE KM_FEEDBACK_VARIANT_${_km_form}=1)
    target_link_libraries(${_km_target} PRIVATE km::dsp km::options)
    add_test(NAME compile_fail.feedback_shaper.${_km_form}
             COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ${_km_target} --config $<CONFIG>)
    set_tests_properties(compile_fail.feedback_shaper.${_km_form} PROPERTIES LABELS "fast" RESOURCE_LOCK km_build_tree)
    if(NOT _km_form STREQUAL "control")
        set_tests_properties(compile_fail.feedback_shaper.${_km_form} PROPERTIES
            PASS_REGULAR_EXPRESSION "ADAA must not run inside a feedback loop")
    endif()
endforeach()
# P1-ENG-011: a translation unit that includes engine/RenderKey.h without KM_DSP_VERSION must stop at
# its #error (no silent fallback version); the control variant must build. km::options defines the
# macro, so the failing variant takes it away again (the -U or /U follows the definitions).
foreach(_km_form IN ITEMS missing control)
    set(_km_target km_compile_fail_dsp_version_${_km_form})
    add_executable(${_km_target} EXCLUDE_FROM_ALL compile_fail/dsp_version_define.cpp)
    target_link_libraries(${_km_target} PRIVATE km::engine km::options)
    add_test(NAME compile_fail.dsp_version.${_km_form}
             COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ${_km_target} --config $<CONFIG>)
    set_tests_properties(compile_fail.dsp_version.${_km_form} PROPERTIES LABELS "fast" RESOURCE_LOCK km_build_tree)
endforeach()
if(MSVC)
    target_compile_options(km_compile_fail_dsp_version_missing PRIVATE /UKM_DSP_VERSION)
else()
    target_compile_options(km_compile_fail_dsp_version_missing PRIVATE -UKM_DSP_VERSION)
endif()
set_tests_properties(compile_fail.dsp_version.missing PROPERTIES
    PASS_REGULAR_EXPRESSION "KM_DSP_VERSION is not defined")
# Review N1: km::engine alone carries the version, so a consumer that links only km::engine (the
# plugin target) builds a source that includes engine/RenderKey.h.
add_executable(km_compile_dsp_version_engine_only EXCLUDE_FROM_ALL compile_fail/dsp_version_define.cpp)
target_link_libraries(km_compile_dsp_version_engine_only PRIVATE km::engine)
add_test(NAME compile_fail.dsp_version.engine_only
         COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target km_compile_dsp_version_engine_only --config $<CONFIG>)
set_tests_properties(compile_fail.dsp_version.engine_only PROPERTIES LABELS "fast" RESOURCE_LOCK km_build_tree)
catch_discover_tests(km_tests_refmath
    TEST_PREFIX "refmath: "
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)

# ODR guard for the AVX2 dispatch units (D-050, D-058, D-028): an *Avx2 object must share no code
# and no data outside a named allowlist of MSVC runtime constants with a baseline object, and must
# have no dynamic initialiser. Needs llvm-nm (or GNU nm off MSVC); skipped without it.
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

# Self-tests of the guard (D-028): each scenario is one *Avx2.cpp built with the AVX2 flags of
# SimdAvx2.cpp plus one baseline file, as an object library that is never linked. The leak
# scenarios must fail with their own message; the clean one (which, with MSVC, shares only the
# allowlisted UCRT and STL constants) must pass.
if(KM_SIMD_AVX2_DISPATCH)
    set(_km_guard_expect_code "shares code definitions")
    set(_km_guard_expect_data "shares data definitions")
    set(_km_guard_expect_init "has a dynamic initialiser")
    set(_km_guard_expect_clean "AVX2 symbol check passed")
    foreach(_scenario IN ITEMS CodeLeak DataLeak InitLeak Clean)
        string(TOLOWER "${_scenario}" _lower)
        set(_lib km_avx2_guard_${_lower})
        add_library(${_lib} OBJECT avx2_guard/${_scenario}Avx2.cpp avx2_guard/${_scenario}Base.cpp)
        target_link_libraries(${_lib} PRIVATE km::options)
        set_source_files_properties(avx2_guard/${_scenario}Avx2.cpp PROPERTIES
            COMPILE_OPTIONS "${KM_AVX2_COMPILE_OPTIONS}")
        string(REGEX REPLACE "leak$" "" _kind "${_lower}")
        add_test(NAME avx2_symbol_isolation_selftest_${_kind}
            COMMAND ${CMAKE_COMMAND}
                "-DNM=${KM_NM}"
                "-DOBJECTS=$<JOIN:$<TARGET_OBJECTS:${_lib}>,|>"
                -P "${PROJECT_SOURCE_DIR}/cmake/CheckAvx2Symbols.cmake")
        set_tests_properties(avx2_symbol_isolation_selftest_${_kind} PROPERTIES
            LABELS "fast" SKIP_REGULAR_EXPRESSION "KM_SKIP"
            PASS_REGULAR_EXPRESSION "${_km_guard_expect_${_kind}}")
    endforeach()
endif()

# P1-ENG-005 (D-258): valgrind memcheck over render_cli, the memory-error evidence that is not MSan.
# Linux only, and only when valgrind is installed and no sanitizer is active (valgrind and ASan do not
# mix), so no label-less sanitizer ctest run meets these. Label "memcheck", not part of "fast": each run
# is under 60 s, the label under 5 minutes. memcheck.selftest proves valgrind sees an uninitialised read
# in this environment (WILL_FAIL: the probe branches on an uninitialised heap int).
if(NOT WIN32 AND NOT APPLE AND NOT KM_SANITIZE)
    find_program(KM_VALGRIND valgrind)
    if(KM_VALGRIND)
        add_executable(uninit_probe memcheck/uninit_probe.cpp)
        target_link_libraries(uninit_probe PRIVATE km::options)
        set(_km_vg ${KM_VALGRIND} -q --error-exitcode=99 --track-origins=yes --errors-for-leak-kinds=none)
        set(_km_fx "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets")
        foreach(_case IN ITEMS
                all_layers_default:reference heavy_drive_chain:reference normalise_boost:reference
                silent_layers_off:reference heavy_drive_chain:live)
            string(REPLACE ":" ";" _parts "${_case}")
            list(GET _parts 0 _fixture)
            list(GET _parts 1 _quality)
            set(_name memcheck.${_fixture}.${_quality})
            # Reference renders the kick's own length; the live qualities render --seconds (default 2 s).
            set(_len "")
            if(NOT _quality STREQUAL "reference")
                set(_len --seconds 0.5)
            endif()
            add_test(NAME ${_name}
                COMMAND ${_km_vg} $<TARGET_FILE:render_cli>
                    --preset "${_km_fx}/${_fixture}.json" --note F1 --quality ${_quality} ${_len}
                    --out "${CMAKE_CURRENT_BINARY_DIR}/${_name}.wav")
            set_tests_properties(${_name} PROPERTIES LABELS "memcheck" TIMEOUT 60)
        endforeach()
        add_test(NAME memcheck.selftest COMMAND ${_km_vg} $<TARGET_FILE:uninit_probe>)
        set_tests_properties(memcheck.selftest PROPERTIES LABELS "memcheck" TIMEOUT 60 WILL_FAIL TRUE)
    endif()
endif()
