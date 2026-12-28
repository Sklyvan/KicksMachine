# km_ui_mockups (P7-UI-003): draws the window into PNGs without a display.
#   km_ui_mockups --out docs/img/ui            writes the six PNGs
#   km_ui_mockups --compare docs/img/ui        draws them again and compares
add_executable(km_ui_mockups MockupsMain.cpp)
target_link_libraries(km_ui_mockups PRIVATE km::ui km::presets)
# Letters are rasterised by each system in its own way, so only the system that drew the PNGs compares.
if(KM_BUILD_TESTS AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME ui_mockups_current COMMAND km_ui_mockups --compare "${PROJECT_SOURCE_DIR}/docs/img/ui")
    set_tests_properties(ui_mockups_current PROPERTIES LABELS "fast" TIMEOUT 120)
endif()
