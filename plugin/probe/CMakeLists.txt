# km_plugin_probe (D-424): constructs the plugin's processor without an editor and prints JSON for
# scripts/check_plugin_probe.py. It links the plugin's shared code, so it checks the objects the VST3 is
# made of, and takes that target's own definitions and include directories (JUCE keeps them private).
# A plain executable: juce_add_console_app would redefine JUCE_STANDALONE_APPLICATION.
# alloc_counter.cpp counts the allocations of the thread that plays while the editor opens and closes.
add_executable(km_plugin_probe ProbeMain.cpp ${PROJECT_SOURCE_DIR}/tests/unit/alloc_counter.cpp)
target_include_directories(km_plugin_probe PRIVATE
    $<TARGET_PROPERTY:KicksMachine,INCLUDE_DIRECTORIES>
    ${PROJECT_SOURCE_DIR}/tests)
target_compile_definitions(km_plugin_probe PRIVATE KM_FROZEN_DIR="${KM_FROZEN_DIR}" KM_COUNT_MALLOC=1)
target_link_libraries(km_plugin_probe PRIVATE KicksMachine km::engine km::presets)

# The checks run with every ctest of a plugin build, next to pluginval.
if(KM_BUILD_TESTS)
    find_program(KM_PYTHON NAMES python3 python NAMES_PER_DIR)
    if(NOT KM_PYTHON)
        set(KM_PYTHON python)
    endif()
    add_test(NAME plugin_probe
        COMMAND ${CMAKE_COMMAND}
            "-DPROBE=$<TARGET_FILE:km_plugin_probe>"
            "-DRENDER_CLI=$<TARGET_FILE:render_cli>"
            "-DPYTHON=${KM_PYTHON}"
            "-DCHECKER=${PROJECT_SOURCE_DIR}/scripts/check_plugin_probe.py"
            "-DHOST_PARAMS=${KM_FROZEN_DIR}/host_params_v2.json"
            "-DPRESET_DIR=${PROJECT_SOURCE_DIR}/plugin/presets"
            "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/out"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/RunProbe.cmake")
    set_tests_properties(plugin_probe PROPERTIES LABELS "fast" TIMEOUT 300)

    # The real-time rules in the real processor (P5-PLG-009, D-478): clean with MIDI, dead when they are broken.
    if(KM_SANITIZE STREQUAL "rtsan")
        foreach(_km_plant IN ITEMS "" alloc lock log)
            set(_km_name plugin_rt_midi)
            set(_km_args "--rt-midi")
            set(_km_message "")
            if(_km_plant)
                set(_km_name plugin_rt_midi.plant.${_km_plant})
                set(_km_args "--rt-midi --plant ${_km_plant}")
                set(_km_message "RealtimeSanitizer: unsafe-library-call")
            endif()
            add_test(NAME ${_km_name}
                COMMAND ${CMAKE_COMMAND} "-DPROBE=$<TARGET_FILE:km_plugin_probe>" "-DARGS=${_km_args}"
                    "-DMESSAGE=${_km_message}" -P "${PROJECT_SOURCE_DIR}/tests/rtsafety/RunRtProbe.cmake")
            set_tests_properties(${_km_name} PROPERTIES LABELS "fast" TIMEOUT 600
                ENVIRONMENT "RTSAN_OPTIONS=halt_on_error=1")
        endforeach()
    endif()

    # No binary of the build reaches the network (P5-PRV-001, D-523). MSVC: dumpbin or a failure.
    include(ListingTool)
    km_listing_tool(_km_listing_tool)
    add_test(NAME no_network_binaries
        COMMAND "${KM_PYTHON}" "${PROJECT_SOURCE_DIR}/scripts/check_no_network.py"
            --binary "$<TARGET_FILE:KicksMachine_VST3>" "$<TARGET_FILE:KicksMachine_Standalone>"
                     "$<TARGET_FILE:km_plugin_probe>"
            ${_km_listing_tool})
    set_tests_properties(no_network_binaries PROPERTIES LABELS "fast" TIMEOUT 120)
endif()
