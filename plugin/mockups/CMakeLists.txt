# km_ui: theme, fonts and components of the window (P7-UI-001 to 003, plugin/Source/ui). The plugin does not
# link it yet; the tests and the mockup tool do. Never part of the processor (P5-PLG-006).
set(_km_ui "${PROJECT_SOURCE_DIR}/plugin/Source/ui")
set(_km_resources "${PROJECT_SOURCE_DIR}/plugin/Resources")
set(_km_assets "${CMAKE_CURRENT_BINARY_DIR}/Assets.cpp")
add_custom_command(
    OUTPUT "${_km_assets}"
    COMMAND "${CMAKE_COMMAND}" "-DOUT=${_km_assets}" "-DASSET_DIR=${_km_resources}"
            -P "${PROJECT_SOURCE_DIR}/cmake/EmbedAssets.cmake"
    DEPENDS
        "${_km_resources}/fonts/ArchivoBlack-Regular.ttf"
        "${_km_resources}/fonts/Inter-Regular.ttf"
        "${_km_resources}/fonts/Inter-SemiBold.ttf"
        "${_km_resources}/mascot.svg"
        "${PROJECT_SOURCE_DIR}/cmake/EmbedAssets.cmake"
    COMMENT "Embedding the fonts of the window"
    VERBATIM)

add_library(km_ui STATIC EXCLUDE_FROM_ALL
    "${_km_ui}/Theme.cpp"
    "${_km_ui}/KickPicture.cpp"
    "${_km_ui}/ViewState.cpp"
    "${_km_ui}/Views.cpp"
    "${_km_assets}")
add_library(km::ui ALIAS km_ui)
# The JUCE modules are compiled into this library once; its users take the definitions and the headers.
target_compile_definitions(km_ui
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
    INTERFACE
        $<TARGET_PROPERTY:km_ui,COMPILE_DEFINITIONS>)
target_include_directories(km_ui
    PUBLIC "${PROJECT_SOURCE_DIR}/plugin/Source"
    INTERFACE $<TARGET_PROPERTY:km_ui,INCLUDE_DIRECTORIES>)
target_link_libraries(km_ui
    PUBLIC km::engine
    PRIVATE juce::juce_gui_basics juce::juce_recommended_config_flags)
set_target_properties(km_ui PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

# km_ui_mockups (P7-UI-003): draws the window into PNGs without a display.
#   km_ui_mockups --out docs/img/ui            writes the six PNGs
#   km_ui_mockups --compare docs/img/ui        draws them again and compares
add_executable(km_ui_mockups MockupsMain.cpp)
target_link_libraries(km_ui_mockups PRIVATE km::ui km::presets)
if(NOT KM_BUILD_TESTS) # a developer tool: a build of the plugin alone does not need it
    set_target_properties(km_ui_mockups PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

if(KM_BUILD_TESTS)
    include(Catch)
    # Here and not in tests/, which holds no JUCE code.
    add_executable(km_ui_tests
        tests/test_ui_fonts.cpp
        tests/test_ui_mockups.cpp
        "${PROJECT_SOURCE_DIR}/tests/unit/no_error_dialogs.cpp")
    target_include_directories(km_ui_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(km_ui_tests PRIVATE KM_RETIRED_PRESET_DIR="${PROJECT_SOURCE_DIR}/tests/fixtures/retired")
    target_link_libraries(km_ui_tests PRIVATE km::ui km::presets Catch2::Catch2WithMain)
    catch_discover_tests(km_ui_tests PROPERTIES LABELS "fast" DISCOVERY_MODE PRE_TEST)
    # Letters are rasterised by each system in its own way: only the system that drew the PNGs compares.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_test(NAME ui_mockups_current COMMAND km_ui_mockups --compare "${PROJECT_SOURCE_DIR}/docs/img/ui")
        set_tests_properties(ui_mockups_current PROPERTIES LABELS "fast" TIMEOUT 120)
    endif()
endif()
