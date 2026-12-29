include(Catch)

add_executable(km_tests
    unit/test_theme_contrast.cpp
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
    unit/test_engine_wiring.cpp
    unit/test_bias_gap.cpp
    unit/test_split_chain_bandlimit.cpp
    unit/test_numerics_p3.cpp
    # P3 SIMD layer and linear colour blocks (comb, ring mod, disperser, phaser, resonator bank).
    unit/test_simd.cpp
    unit/test_comb_filter.cpp
    unit/test_ring_modulator.cpp
    unit/test_allpass_disperser.cpp
    unit/test_phaser.cpp
    unit/test_resonator_bank.cpp
    unit/test_feedback_tails.cpp
    # P3 formant shifter (P3-DSP-012).
    unit/test_formant_shifter.cpp
    # P3 live formant approximation (P3-DSP-013).
    unit/test_live_formant.cpp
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
    # Guard of the cases that are split into parts (D-662)
    unit/test_case_parts.cpp
    # P4-ENG-001 live renderer (docs/contracts/P4-ENG-001.md)
    unit/test_live_renderer.cpp
    # Needs the P4-ENG-001 interfaces (listed in its header): km_tests does not build without them.
    unit/test_live_renderer_api.cpp
    unit/test_live_renderer_probes.cpp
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
    # P3-DSP-026 aliasing gate and bus band-limit, P3-ENG-AA01 live policy and latency (D-310..D-313)
    unit/test_aliasing_gate_blocks.cpp
    unit/test_voice_aliasing_rich_layers.cpp
    unit/test_bus_bandlimit.cpp
    unit/test_live_drive_policy.cpp
    unit/test_live_group_sweep.cpp
    unit/test_live_reported_latency.cpp
    unit/test_sample_rate_invariance.cpp
    # P1-ENG-005, 006 and 008: determinism, block-size independence and render invariants over the
    # shared preset corpus (docs/contracts/P1-ENG-005.md, D-258 to D-261).
    unit/test_determinism.cpp
    unit/test_render_cli.cpp
    unit/test_block_independence.cpp
    unit/test_render_invariants.cpp
    # P1-ENG-009, P1-HAR-001 and P1-PRE-001: render_cli WAV and batch, the golden harness, the preset
    # schema sync (docs/contracts/P1-ENG-009.md, P1-HAR-001.md, P1-PRE-001.md; D-281 to D-287).
    unit/test_render_cli_wav.cpp
    unit/test_render_cli_batch.cpp
    unit/test_render_cli_stereo.cpp # docs/contracts/stereo-width.md row 14
    unit/test_golden_harness.cpp
    unit/test_preset_schema_sync.cpp
    # P1-ENG-011: DSP version in the golden record and the cache key (docs/contracts/P1-ENG-011.md).
    unit/test_dsp_version.cpp
    # Evaluator acceptance over the real preset files (P3-PRE-001, P3-PAR-003).
    unit/test_preset_corpus_contract.cpp
    # Render cache (docs/contracts/P4-CCH-001.md, P4-CCH-002.md, P4-CCH-007.md).
    unit/test_cache_key.cpp
    unit/test_render_cache.cpp
    unit/test_render_handoff.cpp
    # P1-DSP-008: the punch and tail pitch envelope forms measured on the reference render (D-510 to D-512).
    unit/test_pitch_envelope_forms.cpp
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
    KM_RENDER_CLI_PATH="$<TARGET_FILE:render_cli>"
    # P1-PRE-001: the schema file the sync test reads and the folder the plugin's saved presets go to,
    # where the ctest preset_canonical_valid runs the validator over them.
    KM_PRESET_SCHEMA_PATH="${PROJECT_SOURCE_DIR}/tools/config/preset.schema.json"
    KM_PRESET_CANONICAL_DIR="${CMAKE_BINARY_DIR}/preset_canonical")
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
# P1-PRE-001: the case that writes savePreset output into the build tree is a fixture setup of the
# preset_canonical_valid test below, so it runs once and before the validator reads the folder. Its tag
# [.canonical] hides it from the exclusion-only spec above (Catch2 runs a hidden case only when a spec names
# it), so the fast spec keeps excluding exactly the five slow tags (P1-ENG-006).
catch_discover_tests(km_tests
    TEST_SPEC "[canonical]"
    PROPERTIES LABELS "fast" FIXTURES_SETUP preset_canonical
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
    # Thread tests too long for "fast" (label "slow" elsewhere) that the TSan job must still run in full:
    # the 10 million item runs of P4-CCH-007 through queues of one and two slots (D-493).
    catch_discover_tests(km_tests
        TEST_SPEC "[threads-long]"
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

# First sound (P5-PLG-001, P5-PAR-001, P5-PLG-002): the engine facade tests live in their own binary,
# so km_tests keeps building while the facade is written. It is part of the default build, with no
# option to switch it on: until engine/KickEngine.h and engine/HostParams.h exist the build fails here.
add_executable(km_facade_tests
    unit/test_kick_engine.cpp
    unit/test_engine_latency.cpp
    unit/test_host_params.cpp
    unit/test_host_points.cpp
    unit/test_running_output.cpp
    unit/test_engine_midi.cpp
    unit/test_engine_break_it.cpp
    unit/test_preset_catalog.cpp
    unit/test_preset_load_atomic.cpp
    unit/test_offline.cpp
    unit/test_engine_macros.cpp
    unit/test_plugin_state.cpp
    unit/test_preset_loader_p5.cpp
    unit/test_state_golden.cpp
    unit/alloc_counter.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_facade_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(km_facade_tests PRIVATE
    KM_FROZEN_DIR="${KM_FROZEN_DIR}"
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets")
target_link_libraries(km_facade_tests PRIVATE km::engine km::dsp km::presets km::options Catch2::Catch2WithMain
    Threads::Threads)
if(MINGW)
    target_link_options(km_facade_tests PRIVATE -static)
endif()
catch_discover_tests(km_facade_tests
    TEST_SPEC "~[slow]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
if(KM_SANITIZE STREQUAL "tsan" OR KM_REGISTER_THREADS_TESTS)
    catch_discover_tests(km_facade_tests
        TEST_SPEC "[threads]~[slow]"
        TEST_PREFIX "threads: "
        PROPERTIES LABELS "threads"
        DISCOVERY_MODE PRE_TEST)
endif()

# P5-PAR-006 (macro mappings that add, four knobs for Init, a home note). Their own binary: until MacroMode,
# kPresetFormatAdding and PresetCatalog::plainInit() exist the build fails here and not in the binaries above.
add_executable(km_macro_add_tests
    unit/test_macro_add_rule.cpp
    unit/test_macro_add_format.cpp
    unit/test_macro_add_init.cpp
    unit/test_macro_add_state.cpp
    unit/test_macro_add_rt.cpp
    unit/test_home_note.cpp
    unit/alloc_counter.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_macro_add_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(km_macro_add_tests PRIVATE
    KM_COUNT_MALLOC=1 # the C allocator is counted too (glibc)
    KM_FROZEN_DIR="${KM_FROZEN_DIR}"
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets"
    KM_BEFORE_ADDING_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/state_before_adding"
    KM_RENDER_CLI_PATH="$<TARGET_FILE:render_cli>")
add_dependencies(km_macro_add_tests render_cli)
target_link_libraries(km_macro_add_tests PRIVATE km::engine km::dsp km::presets km::options Catch2::Catch2WithMain
    Threads::Threads)
if(MINGW)
    target_link_options(km_macro_add_tests PRIVATE -static)
endif()
catch_discover_tests(km_macro_add_tests
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)

# The host simulator of bench/ (docs/contracts/P4-PRF-001.md): header only, no Google Benchmark. Its timer
# case compares the thread clock with wall time, so it runs alone (D-128).
add_executable(km_host_sim_tests
    unit/test_host_simulator.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_host_sim_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/bench)
target_link_libraries(km_host_sim_tests PRIVATE km::engine km::dsp km::presets km::options Catch2::Catch2WithMain
    Threads::Threads)
if(MINGW)
    target_link_options(km_host_sim_tests PRIVATE -static)
endif()
catch_discover_tests(km_host_sim_tests
    TEST_SPEC "~[timing]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_host_sim_tests
    TEST_SPEC "[timing]"
    PROPERTIES LABELS "fast" RUN_SERIAL TRUE
    DISCOVERY_MODE PRE_TEST)

# The next release, with more parameters (P5-PAR-005 row 3, D-555). ParamRegistry.cpp is compiled again with
# the additions; the linker then has no use for the one in km_engine.
add_executable(km_next_schema_tests
    unit/test_next_schema.cpp
    ${PROJECT_SOURCE_DIR}/plugin/Source/engine/ParamRegistry.cpp
    unit/no_error_dialogs.cpp)
target_compile_definitions(km_next_schema_tests PRIVATE KM_NEXT_SCHEMA_PARAMS KM_FROZEN_DIR="${KM_FROZEN_DIR}")
target_link_libraries(km_next_schema_tests PRIVATE km::engine km::dsp km::presets km::options Catch2::Catch2WithMain)
if(MINGW)
    target_link_options(km_next_schema_tests PRIVATE -static)
endif()
catch_discover_tests(km_next_schema_tests
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)

# Cached playback (docs/contracts/P4-CCH-003.md, D-470, D-530 to D-535): its own binary, so the others
# keep building while it is written. [threads] cases also run in the TSan job, long grids carry [slow].
add_executable(km_cache_playback_tests
    unit/test_cache_playback.cpp
    unit/test_cache_playback_lifecycle.cpp
    unit/alloc_counter.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_cache_playback_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(km_cache_playback_tests PRIVATE
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets")
target_link_libraries(km_cache_playback_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain Threads::Threads)
if(MINGW)
    target_link_options(km_cache_playback_tests PRIVATE -static)
endif()
catch_discover_tests(km_cache_playback_tests
    TEST_SPEC "~[slow]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_cache_playback_tests
    TEST_SPEC "[slow]"
    PROPERTIES LABELS "slow"
    DISCOVERY_MODE PRE_TEST)
if(KM_SANITIZE STREQUAL "tsan" OR KM_REGISTER_THREADS_TESTS)
    catch_discover_tests(km_cache_playback_tests
        TEST_SPEC "[threads]~[slow]"
        TEST_PREFIX "threads: "
        PROPERTIES LABELS "threads"
        DISCOVERY_MODE PRE_TEST)
endif()

# One render pool for all instances (docs/contracts/P4-CCH-008.md, D-602 to D-604): its own binary, and a
# shared library with the engine and the pool in it that a test loads and unloads, as a host does with the
# plugin. The idle cost carries [perf] and runs alone. A hang is a failure after TIMEOUT.
add_library(km_pool_module MODULE pool_module/PoolModule.cpp)
target_link_libraries(km_pool_module PRIVATE km::engine km::dsp km::options)
add_executable(km_render_pool_tests
    unit/test_render_pool.cpp
    unit/alloc_counter.cpp
    unit/no_error_dialogs.cpp)
add_dependencies(km_render_pool_tests km_pool_module)
target_include_directories(km_render_pool_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/bench)
target_compile_definitions(km_render_pool_tests PRIVATE
    KM_COUNT_MALLOC=1 # the C allocator is counted too (glibc)
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets"
    KM_POOL_MODULE_PATH="$<TARGET_FILE:km_pool_module>")
target_link_libraries(km_render_pool_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain
    Threads::Threads ${CMAKE_DL_LIBS})
if(MINGW)
    target_link_options(km_pool_module PRIVATE -static)
    target_link_options(km_render_pool_tests PRIVATE -static)
endif()
catch_discover_tests(km_render_pool_tests
    TEST_SPEC "~[slow]~[perf]"
    PROPERTIES LABELS "fast" TIMEOUT 600
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_render_pool_tests
    TEST_SPEC "[perf]"
    PROPERTIES LABELS "perf" RUN_SERIAL TRUE TIMEOUT 300
    DISCOVERY_MODE PRE_TEST)
if(KM_SANITIZE STREQUAL "tsan" OR KM_REGISTER_THREADS_TESTS)
    catch_discover_tests(km_render_pool_tests
        TEST_SPEC "[threads]~[slow]~[perf]"
        TEST_PREFIX "threads: "
        PROPERTIES LABELS "threads"
        DISCOVERY_MODE PRE_TEST)
endif()

# Pre-warm (docs/contracts/P4-CCH-008.md, step 2, P4-CCH-010): a KickEngine through a PresetLoader and a
# RenderPool, as the plugin wires them. Its own binary. The times of prepare() carry [perf] and run alone.
add_executable(km_prewarm_tests
    unit/test_prewarm.cpp
    unit/alloc_counter.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_prewarm_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(km_prewarm_tests PRIVATE
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets")
target_link_libraries(km_prewarm_tests PRIVATE km::engine km::dsp km::presets km::options Catch2::Catch2WithMain
    Threads::Threads)
if(MINGW)
    target_link_options(km_prewarm_tests PRIVATE -static)
endif()
catch_discover_tests(km_prewarm_tests
    TEST_SPEC "~[slow]~[perf]"
    PROPERTIES LABELS "fast" TIMEOUT 600
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_prewarm_tests
    TEST_SPEC "[perf]"
    PROPERTIES LABELS "perf" RUN_SERIAL TRUE TIMEOUT 300
    DISCOVERY_MODE PRE_TEST)
if(KM_SANITIZE STREQUAL "tsan" OR KM_REGISTER_THREADS_TESTS)
    catch_discover_tests(km_prewarm_tests
        TEST_SPEC "[threads]~[slow]~[perf]"
        TEST_PREFIX "threads: "
        PROPERTIES LABELS "threads" TIMEOUT 900
        DISCOVERY_MODE PRE_TEST)
endif()

# Stereo width (docs/contracts/stereo-width.md): its own binary while it is written.
add_executable(km_width_tests
    unit/test_stereo_width.cpp
    unit/test_stereo_engine.cpp
    unit/alloc_counter.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_width_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(km_width_tests PRIVATE
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets")
target_link_libraries(km_width_tests PRIVATE km::engine km::dsp km::presets km::options Catch2::Catch2WithMain Threads::Threads)
if(MINGW)
    target_link_options(km_width_tests PRIVATE -static)
endif()
catch_discover_tests(km_width_tests
    TEST_SPEC "~[slow]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_width_tests
    TEST_SPEC "[slow]"
    PROPERTIES LABELS "slow"
    DISCOVERY_MODE PRE_TEST)

# Real-time safety (docs/contracts/P4-CI-001.md, D-477): the host simulator under RTSan and under the
# allocation guard.
add_executable(km_rt_tests
    unit/test_rt_host.cpp
    unit/alloc_counter.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_rt_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(km_rt_tests PRIVATE
    KM_COUNT_MALLOC=1 # the C allocator is counted too (glibc)
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets")
target_link_libraries(km_rt_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain Threads::Threads)
if(MINGW)
    target_link_options(km_rt_tests PRIVATE -static)
endif()
catch_discover_tests(km_rt_tests
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)

if(KM_SANITIZE STREQUAL "tsan" OR KM_REGISTER_THREADS_TESTS)
    catch_discover_tests(km_rt_tests
        TEST_SPEC "[threads]"
        TEST_PREFIX "threads: "
        PROPERTIES LABELS "threads"
        DISCOVERY_MODE PRE_TEST)
endif()

# Planted violations: proof in every run that RTSan and the guard see what they are there for.
add_executable(rt_probe rtsafety/rt_probe.cpp unit/alloc_counter.cpp unit/no_error_dialogs.cpp)
target_include_directories(rt_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(rt_probe PRIVATE KM_COUNT_MALLOC=1)
target_link_libraries(rt_probe PRIVATE km::engine km::dsp km::options Threads::Threads)
if(MINGW)
    target_link_options(rt_probe PRIVATE -static)
endif()
function(km_rt_probe_test name message)
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} "-DPROBE=$<TARGET_FILE:rt_probe>" "-DARGS=${ARGN}"
        "-DMESSAGE=${message}" -P "${CMAKE_CURRENT_SOURCE_DIR}/rtsafety/RunRtProbe.cmake")
    set_tests_properties(${name} PROPERTIES LABELS "fast" TIMEOUT 60 ENVIRONMENT "RTSAN_OPTIONS=halt_on_error=1")
endfunction()
if(KM_SANITIZE STREQUAL "rtsan")
    foreach(_km_mode IN ITEMS malloc new vector-growth mutex fwrite sleep)
        km_rt_probe_test(rtsan.selftest.${_km_mode} "RealtimeSanitizer: unsafe-library-call" ${_km_mode} inside)
        km_rt_probe_test(rtsan.selftest.outside.${_km_mode} "" ${_km_mode} before)
    endforeach()
    km_rt_probe_test(rtsan.selftest.clean "" clean inside)
    # The engine library of this build carries the mark: RTSan would be blind without it.
    km_rt_probe_test(rtsan.selftest.engine "RealtimeSanitizer: unsafe-library-call" engine inside)
elseif(KM_ALLOC_GUARD AND NOT KM_SANITIZE)
    set(_km_modes new vector-growth delete)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux") # the C allocator is guarded on glibc only
        list(APPEND _km_modes malloc free)
        km_rt_probe_test(allocguard.negative.engine "audio-thread allocation" engine inside)
    endif()
    foreach(_km_mode IN LISTS _km_modes)
        set(_km_message "audio-thread allocation")
        if(_km_mode MATCHES "free|delete")
            set(_km_message "audio-thread free")
        endif()
        km_rt_probe_test(allocguard.negative.${_km_mode} "${_km_message}" ${_km_mode} inside)
        foreach(_km_where IN ITEMS before after thread)
            km_rt_probe_test(allocguard.outside.${_km_mode}.${_km_where} "" ${_km_mode} ${_km_where})
        endforeach()
    endforeach()
    km_rt_probe_test(allocguard.clean "" clean inside)
endif()

# The limiter split (docs/contracts/limiter-per-note.md, D-452): its own binary, so km_tests and
# km_facade_tests keep building while the split is written. The dense grids carry [slow].
add_executable(km_limiter_split_tests
    unit/test_limiter_split.cpp
    unit/test_engine_limiter_split.cpp
    unit/alloc_counter.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_limiter_split_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(km_limiter_split_tests PRIVATE
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets")
target_link_libraries(km_limiter_split_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain Threads::Threads)
if(MINGW)
    target_link_options(km_limiter_split_tests PRIVATE -static)
endif()
catch_discover_tests(km_limiter_split_tests
    TEST_SPEC "~[slow]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_limiter_split_tests
    TEST_SPEC "[slow]"
    PROPERTIES LABELS "slow"
    DISCOVERY_MODE PRE_TEST)

# Note-on cost (docs/contracts/note-on-cost.md, D-574): its own binary.
add_executable(km_note_on_cost_tests
    unit/test_render_key_memo.cpp
    unit/test_graph_rest_skip.cpp
    unit/test_note_on_cost_engine.cpp
    unit/test_note_on_cost_voice.cpp
    unit/test_rest_blocks.cpp
    unit/alloc_counter.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_note_on_cost_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(km_note_on_cost_tests PRIVATE
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets")
target_link_libraries(km_note_on_cost_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain Threads::Threads)
if(MINGW)
    target_link_options(km_note_on_cost_tests PRIVATE -static)
endif()
catch_discover_tests(km_note_on_cost_tests
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)

# Live against reference (P4-ENG-002, D-479): its own binary, registered twice, under "fast" and, with a
# name prefix, under "equivalence".
add_executable(km_equivalence_tests
    unit/test_equivalence_metric.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_equivalence_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(km_equivalence_tests PRIVATE
    KM_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets"
    KM_PRESET_DRAFT_DIR="${PROJECT_SOURCE_DIR}/docs/drafts/presets"
    KM_CALIBRATION_FILE="${CMAKE_BINARY_DIR}/equivalence_calibration.json")
target_link_libraries(km_equivalence_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain Threads::Threads)
if(MINGW)
    target_link_options(km_equivalence_tests PRIVATE -static)
endif()
catch_discover_tests(km_equivalence_tests
    TEST_SPEC "~[slow]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_equivalence_tests
    TEST_SPEC "[p4-eng-002]"
    TEST_PREFIX "equivalence: "
    PROPERTIES LABELS "equivalence"
    DISCOVERY_MODE PRE_TEST)

# Level lanes (docs/contracts/P4-ENG-003-level-lanes.md, D-563): its own binary, so the sanitizers can run it
# without building the rest. Long grids carry [slow].
add_executable(km_level_lanes_tests
    unit/test_level_lanes.cpp
    unit/alloc_counter.cpp
    unit/no_error_dialogs.cpp)
target_include_directories(km_level_lanes_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(km_level_lanes_tests PRIVATE
    KM_PRESET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/presets"
    KM_PLUGIN_PRESET_DIR="${PROJECT_SOURCE_DIR}/plugin/presets")
target_link_libraries(km_level_lanes_tests PRIVATE km::engine km::dsp km::options Catch2::Catch2WithMain Threads::Threads)
if(MINGW)
    target_link_options(km_level_lanes_tests PRIVATE -static)
endif()
catch_discover_tests(km_level_lanes_tests
    TEST_SPEC "~[slow]"
    PROPERTIES LABELS "fast"
    DISCOVERY_MODE PRE_TEST)
catch_discover_tests(km_level_lanes_tests
    TEST_SPEC "[slow]"
    PROPERTIES LABELS "slow"
    DISCOVERY_MODE PRE_TEST)

# Tests with a property of their own. A TIMEOUT property overrides ctest --timeout. PRE_TEST discovery
# registers the tests only when ctest runs, so the property is set in a script ctest includes after the
# discovery scripts above (keep this below every catch_discover_tests call).
# Render-key coverage renders once per parameter: 587 s in Linux Debug against a 600 s limit
# (docs/BLOCKERS.md, to be split).
set(_km_slow_case "every parameter that changes the render changes the key, and a parameter outside the key changes neither")
# Tests that judge a clock and do not carry [timing] or [perf], which run alone already: other tests at the
# same time would change what they measure (D-611). By name, because a tag for them would take the
# [threads] ones out of the TSan job. ctest ignores a name it does not know, so
# tests/scripts/test_serial_tests.py checks that each one exists and that none is missing.
set(_km_serial_cases
    "a very deep --out, --param-schema or --preset path ends with a message, never a crash"
    "a batch with a very deep out or preset path ends with a message, never a crash"
    "hostile search queries are harmless and fast"
    "sweep worker pool: every job runs exactly once, concurrently, into its own slot"
    "stop is clean at any moment"
    "the worker flushes denormals and delivers a result within 25 ms"
    "stop() ends the idle wait at once"
    "load waits for the running block to end"
    "a load waits for a block whose host values are being read"
    "a reset() on a third thread loses a note at most: none mixes two presets"
    "a note never mixes two presets while another thread loads them"
    "offline: a load that arrives while a note's render is made"
    "offline: a load waits for a block that renders for seconds"
    "worker, publishers and audio thread together"
    "a restore with the audio engine stopped is taken at once"
    "a megabyte of keys is read in time"
    "a change from inside a change is refused whole"
    "an instance may leave at any moment"
    "an instance may leave at any moment: release and destruction of an engine"
    "the pool ends with its last instance and starts again"
    "the built plugin can be unloaded"
    "an idle thread keeps no renderer"
    "a render that nobody takes blocks nobody")
set(_km_test_properties "set_tests_properties([==[${_km_slow_case}]==] PROPERTIES TIMEOUT 1200)\n")
foreach(_km_case IN LISTS _km_serial_cases)
    string(APPEND _km_test_properties "set_tests_properties([==[${_km_case}]==] PROPERTIES RUN_SERIAL TRUE)\n")
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/km_test_timeouts.cmake" "${_km_test_properties}")
set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${CMAKE_CURRENT_BINARY_DIR}/km_test_timeouts.cmake")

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

# P1-PRE-001 (D-287): the Python half of the preset checks, run by ctest so the three-OS CI exercises them.
# A missing interpreter is a failing test (the command is not found), never a skip. preset_agreement
# needs pytest and jsonschema (tools/requirements-build.txt must carry them for CI) and the render_cli binary.
# NAMES_PER_DIR: the first directory on PATH wins (the venv or the CI interpreter), not the first name; without it
# python3 matched the Windows Store stub in WindowsApps before the venv's python.exe.
find_program(KM_PYTHON NAMES python3 python NAMES_PER_DIR)
if(NOT KM_PYTHON)
    set(KM_PYTHON python)
endif()
add_test(NAME preset_agreement
    COMMAND ${KM_PYTHON} -m pytest -q "${PROJECT_SOURCE_DIR}/tests/scripts/test_preset_agreement.py"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
set_tests_properties(preset_agreement PROPERTIES
    LABELS "fast" TIMEOUT 300
    ENVIRONMENT "KM_RENDER_CLI_PATH=$<TARGET_FILE:render_cli>")
add_test(NAME preset_canonical_valid
    COMMAND ${KM_PYTHON} "${PROJECT_SOURCE_DIR}/scripts/validate_presets.py" "${CMAKE_BINARY_DIR}/preset_canonical"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
set_tests_properties(preset_canonical_valid PROPERTIES
    LABELS "fast" TIMEOUT 120 FIXTURES_REQUIRED preset_canonical)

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
