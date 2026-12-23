# km_plugin_probe (D-424): constructs the plugin's processor without an editor and prints JSON for
# scripts/check_plugin_probe.py. It links the plugin's shared code, so it checks the objects the VST3 is
# made of, and takes that target's own definitions and include directories (JUCE keeps them private).
# A plain executable: juce_add_console_app would redefine JUCE_STANDALONE_APPLICATION.
# alloc_counter.cpp counts the allocations of the thread that plays while the editor opens and closes.
add_executable(km_plugin_probe ProbeMain.cpp ${PROJECT_SOURCE_DIR}/tests/unit/alloc_counter.cpp)
target_include_directories(km_plugin_probe PRIVATE
    $<TARGET_PROPERTY:KicksMachine,INCLUDE_DIRECTORIES>
    ${PROJECT_SOURCE_DIR}/tests)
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
            "-DPRESET_DIR=${PROJECT_SOURCE_DIR}/plugin/presets"
            "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/out"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/RunProbe.cmake")
    set_tests_properties(plugin_probe PROPERTIES LABELS "fast" TIMEOUT 300)

    # No binary of the build reaches the network (P5-PRV-001, D-523). dumpbin lies next to MSVC's linker.
    set(_km_listing_tool "")
    if(MSVC AND CMAKE_LINKER)
        get_filename_component(_km_linker_dir "${CMAKE_LINKER}" DIRECTORY)
        if(EXISTS "${_km_linker_dir}/dumpbin.exe")
            set(_km_listing_tool --tool "${_km_linker_dir}/dumpbin.exe")
        endif()
    endif()
    add_test(NAME no_network_binaries
        COMMAND "${KM_PYTHON}" "${PROJECT_SOURCE_DIR}/scripts/check_no_network.py"
            --binary "$<TARGET_FILE:KicksMachine_VST3>" "$<TARGET_FILE:KicksMachine_Standalone>"
                     "$<TARGET_FILE:km_plugin_probe>"
            ${_km_listing_tool})
    set_tests_properties(no_network_binaries PROPERTIES LABELS "fast" TIMEOUT 120)
endif()
