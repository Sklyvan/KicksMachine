# km_plugin_probe (D-424): constructs the plugin's processor without an editor and prints JSON for
# scripts/check_plugin_probe.py. It links the plugin's shared code, so it checks the objects the VST3 is
# made of, and takes that target's own definitions and include directories (JUCE keeps them private).
# A plain executable: juce_add_console_app would redefine JUCE_STANDALONE_APPLICATION.
# alloc_counter.cpp counts the allocations of the thread that plays while the editor opens and closes.
add_executable(km_plugin_probe ProbeMain.cpp ${PROJECT_SOURCE_DIR}/tests/unit/alloc_counter.cpp)
target_include_directories(km_plugin_probe PRIVATE
    $<TARGET_PROPERTY:KicksMachine,INCLUDE_DIRECTORIES>
    ${PROJECT_SOURCE_DIR}/tests)
target_compile_definitions(km_plugin_probe PRIVATE KM_FROZEN_DIR="${KM_FROZEN_DIR}" KM_COUNT_MALLOC=1
    KM_RETIRED_PRESET_DIR="${PROJECT_SOURCE_DIR}/tests/fixtures/retired")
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
            "-DRETIRED_DIR=${PROJECT_SOURCE_DIR}/tests/fixtures/retired"
            "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/out"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/RunProbe.cmake")
    # RUN_SERIAL: it judges how long a restore takes (D-611).
    set_tests_properties(plugin_probe PROPERTIES LABELS "fast" TIMEOUT 300 RUN_SERIAL TRUE)

    # From nothing to the first note (P5-PRF-001, D-627). RUN_SERIAL: it judges times.
    add_test(NAME plugin_startup
        COMMAND "${KM_PYTHON}" "${PROJECT_SOURCE_DIR}/scripts/check_plugin_startup.py"
            --probe "$<TARGET_FILE:km_plugin_probe>" --out "${CMAKE_CURRENT_BINARY_DIR}/startup")
    set_tests_properties(plugin_startup PROPERTIES LABELS "fast" TIMEOUT 300 RUN_SERIAL TRUE)

    # No window, no message loop (P5-PLG-006, D-628), and dead when the host brings one into the block.
    # RealtimeSanitizer would stop a plant before the probe sees it, so an rtsan build has only the clean run.
    add_test(NAME plugin_no_editor COMMAND km_plugin_probe --no-editor)
    set_tests_properties(plugin_no_editor PROPERTIES LABELS "fast" TIMEOUT 300)
    if(NOT KM_SANITIZE STREQUAL "rtsan")
        foreach(_km_plant IN ITEMS window message wait)
            set(_km_message "makes window resources")
            if(_km_plant STREQUAL "message")
                set(_km_message "starts the message thread")
            elseif(_km_plant STREQUAL "wait")
                set(_km_message "waits for the message thread")
            endif()
            add_test(NAME plugin_no_editor.plant.${_km_plant}
                COMMAND ${CMAKE_COMMAND} "-DPROBE=$<TARGET_FILE:km_plugin_probe>"
                    "-DARGS=--no-editor --plant ${_km_plant}" "-DMESSAGE=${_km_message}"
                    -P "${PROJECT_SOURCE_DIR}/tests/rtsafety/RunRtProbe.cmake")
            set_tests_properties(plugin_no_editor.plant.${_km_plant} PROPERTIES LABELS "fast" TIMEOUT 300)
        endforeach()
    endif()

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

    # Automation with the window open, which JUCE's VST3 wrapper hands to the listeners on the audio thread
    # (P5-PAR-004 row 11, D-581). The host counts by replacing glibc functions, hence Linux only.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND KM_SANITIZE MATCHES "^(rtsan)?$")
        find_package(Threads REQUIRED)
        set(_km_vst3 "${juce_SOURCE_DIR}/modules/juce_audio_processors_headless/format_types/VST3_SDK")
        add_executable(km_automation_host AutomationHost.cpp
            "${_km_vst3}/pluginterfaces/base/coreiids.cpp"
            "${_km_vst3}/pluginterfaces/base/funknown.cpp"
            "${_km_vst3}/public.sdk/source/vst/vstinitiids.cpp")
        target_include_directories(km_automation_host SYSTEM PRIVATE "${_km_vst3}")
        target_compile_definitions(km_automation_host PRIVATE $<IF:$<CONFIG:Debug>,DEVELOPMENT=1,RELEASE=1>)
        target_link_libraries(km_automation_host PRIVATE ${CMAKE_DL_LIBS} Threads::Threads)
        set_target_properties(km_automation_host PROPERTIES ENABLE_EXPORTS ON) # the plugin takes malloc from here
        # The same plugin with listeners on its parameters: the host must find them.
        add_library(km_planted_vst3 MODULE PlantedListener.cpp $<TARGET_OBJECTS:KicksMachine_VST3>)
        target_include_directories(km_planted_vst3 PRIVATE $<TARGET_PROPERTY:KicksMachine,INCLUDE_DIRECTORIES>)
        target_link_libraries(km_planted_vst3 PRIVATE KicksMachine km::engine km::presets)
        if(KM_SANITIZE STREQUAL "rtsan")
            # The runtime is in the host; JUCE links plugins with --no-undefined, and the last word counts.
            target_link_libraries(KicksMachine_VST3 PRIVATE -Wl,-z,undefs)
            target_link_libraries(km_planted_vst3 PRIVATE -Wl,-z,undefs)
        endif()
        add_dependencies(km_automation_host KicksMachine_VST3 km_planted_vst3)
        foreach(_km_plugin IN ITEMS KicksMachine_VST3 km_planted_vst3)
            set(_km_name plugin_automation)
            set(_km_message "")
            if(_km_plugin STREQUAL "km_planted_vst3")
                set(_km_name plugin_automation.plant.listener)
                set(_km_message "automation is not real-time safe")
            endif()
            add_test(NAME ${_km_name}
                COMMAND ${CMAKE_COMMAND} "-DPROBE=$<TARGET_FILE:km_automation_host>"
                    "-DARGS=$<TARGET_FILE:${_km_plugin}>" "-DMESSAGE=${_km_message}"
                    -P "${PROJECT_SOURCE_DIR}/tests/rtsafety/RunRtProbe.cmake")
            set_tests_properties(${_km_name} PROPERTIES LABELS "fast" TIMEOUT 300)
        endforeach()
        # The built plugin told to render offline by its host (P4-CCH-009 row 12).
        add_test(NAME plugin_offline
            COMMAND ${CMAKE_COMMAND} "-DPROBE=$<TARGET_FILE:km_automation_host>"
                "-DARGS=$<TARGET_FILE:KicksMachine_VST3> --offline" "-DMESSAGE="
                -P "${PROJECT_SOURCE_DIR}/tests/rtsafety/RunRtProbe.cmake")
        set_tests_properties(plugin_offline PROPERTIES LABELS "fast" TIMEOUT 300)
        # Every note plays the automation value of its own sample (P5-PAR-002).
        add_test(NAME plugin_points
            COMMAND ${CMAKE_COMMAND} "-DPROBE=$<TARGET_FILE:km_automation_host>"
                "-DARGS=$<TARGET_FILE:KicksMachine_VST3> --points" "-DMESSAGE="
                -P "${PROJECT_SOURCE_DIR}/tests/rtsafety/RunRtProbe.cmake")
        set_tests_properties(plugin_points PROPERTIES LABELS "fast" TIMEOUT 300)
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
