# Runs km_plugin_probe in all its modes and checks what it printed against render_cli's schema and the
# preset files (ctest plugin_probe; D-424). No mode needs a display: the editor is never put on a screen.
file(MAKE_DIRECTORY "${OUT}")
function(km_run)
    cmake_parse_arguments(RUN "" "STDOUT" "COMMAND" ${ARGN})
    if(RUN_STDOUT)
        execute_process(COMMAND ${RUN_COMMAND} OUTPUT_FILE "${RUN_STDOUT}" RESULT_VARIABLE code)
    else()
        execute_process(COMMAND ${RUN_COMMAND} RESULT_VARIABLE code)
    endif()
    if(NOT code EQUAL 0)
        message(FATAL_ERROR "exit ${code}: ${RUN_COMMAND}")
    endif()
endfunction()
km_run(COMMAND "${RENDER_CLI}" --param-schema "${OUT}/schema.json")
km_run(COMMAND "${PROBE}" --params STDOUT "${OUT}/params.json")
km_run(COMMAND "${PROBE}" --state-roundtrip STDOUT "${OUT}/state.json")
km_run(COMMAND "${PROBE}" --presets STDOUT "${OUT}/presets.json")
km_run(COMMAND "${PROBE}" --cache STDOUT "${OUT}/cache.json")
km_run(COMMAND "${PROBE}" --latency STDOUT "${OUT}/latency.json")
km_run(COMMAND "${PROBE}" --offline STDOUT "${OUT}/offline.json") # judges itself
km_run(COMMAND "${PROBE}" --rt-midi STDOUT "${OUT}/rt-midi.json") # judges itself
km_run(COMMAND "${PROBE}" --rt-midi --plant alloc STDOUT "${OUT}/rt-midi-plant.json") # and that its counter works
km_run(COMMAND "${PROBE}" --editor STDOUT "${OUT}/editor.json")
km_run(COMMAND "${PYTHON}" "${CHECKER}" --schema "${OUT}/schema.json"
    --params "${OUT}/params.json" --host-params "${HOST_PARAMS}" --state "${OUT}/state.json"
    --presets "${OUT}/presets.json" --preset-dir "${PRESET_DIR}" --retired-dir "${RETIRED_DIR}" --editor "${OUT}/editor.json"
    --cache "${OUT}/cache.json" --latency "${OUT}/latency.json")
