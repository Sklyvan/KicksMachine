# Runs km_plugin_probe in both modes and checks what it printed against render_cli's schema (ctest
# plugin_probe; D-424).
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
km_run(COMMAND "${PYTHON}" "${CHECKER}" --schema "${OUT}/schema.json"
    --params "${OUT}/params.json" --state "${OUT}/state.json")
