# km_ui: theme, fonts and components of the window (P7-UI-001 to 003). The plugin does not link it yet; the
# tests and the mockup tool do. Never part of the processor (P5-PLG-006).
juce_add_binary_data(km_ui_assets
    NAMESPACE KmUiAssets
    HEADER_NAME KmUiAssets.h
    SOURCES
        ${PROJECT_SOURCE_DIR}/plugin/Resources/fonts/ArchivoBlack-Regular.ttf
        ${PROJECT_SOURCE_DIR}/plugin/Resources/fonts/Inter-Regular.ttf
        ${PROJECT_SOURCE_DIR}/plugin/Resources/fonts/Inter-SemiBold.ttf
        ${PROJECT_SOURCE_DIR}/plugin/Resources/mascot.svg)

add_library(km_ui STATIC EXCLUDE_FROM_ALL Theme.cpp KickPicture.cpp ViewState.cpp Views.cpp)
add_library(km::ui ALIAS km_ui)
# The JUCE modules are compiled into this library once; its users take the definitions and the headers.
target_compile_definitions(km_ui
    PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
    INTERFACE $<TARGET_PROPERTY:km_ui,COMPILE_DEFINITIONS>)
target_include_directories(km_ui
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..
    INTERFACE $<TARGET_PROPERTY:km_ui,INCLUDE_DIRECTORIES>)
target_link_libraries(km_ui
    PUBLIC km::engine
    PRIVATE km_ui_assets juce::juce_gui_basics juce::juce_recommended_config_flags)
set_target_properties(km_ui PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
