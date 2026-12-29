# JUCE plugin target: VST3 + Standalone (BRIEF 8). JUCE glue only; DSP lives in km::engine.
if(KM_SANITIZE STREQUAL "rtsan") # the plugin and its probe do not take km::options (P5-PLG-009)
    add_compile_options(-fsanitize=realtime)
    add_link_options(-fsanitize=realtime)
    add_compile_definitions(KM_RTSAN=1)
endif()
juce_add_plugin(KicksMachine
    COMPANY_NAME "Sklyvan"
    COMPANY_WEBSITE "https://github.com/Sklyvan/KicksMachine"
    BUNDLE_ID "com.sklyvan.kicksmachine"
    PLUGIN_MANUFACTURER_CODE Skly
    PLUGIN_CODE KcMc
    PRODUCT_NAME "KicksMachine"
    VERSION ${PROJECT_VERSION}
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Drum Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

# The fonts and the mascot of the window as bytes; no JUCE in it.
set(_km_resources "${CMAKE_CURRENT_SOURCE_DIR}/Resources")
set(_km_assets "${CMAKE_CURRENT_BINARY_DIR}/ui/Assets.cpp")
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
add_library(km_ui_assets STATIC "${_km_assets}")
add_library(km::ui_assets ALIAS km_ui_assets)
target_include_directories(km_ui_assets PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
target_link_libraries(km_ui_assets PRIVATE km::options)
set_target_properties(km_ui_assets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_include_directories(KicksMachine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)

target_sources(KicksMachine PRIVATE
    Source/plugin/PluginProcessor.cpp
    Source/plugin/PluginEditor.cpp
    Source/plugin/ParameterBinding.cpp
    Source/plugin/HostPointReader.cpp
    Source/ui/Theme.cpp
    Source/ui/MacroRow.cpp
    Source/ui/KickPicture.cpp
    Source/ui/KickSource.cpp
    Source/ui/KickDisplay.cpp
    Source/ui/ViewState.cpp)

target_compile_definitions(KicksMachine PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(KicksMachine
    PRIVATE
        km::engine
        km::presets
        km::ui_assets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

km_refuse_network_links(KicksMachine KicksMachine_VST3 KicksMachine_Standalone) # P5-PRV-001, D-522

# Headless probe of the built processor (D-424): parameter list, latency, state round trip as JSON.
if(KM_BUILD_TESTS)
    enable_testing() # this directory is added before the root calls it
endif()
add_subdirectory(probe)

# The checks and pictures of the designed window (P7).
add_subdirectory(mockups)
