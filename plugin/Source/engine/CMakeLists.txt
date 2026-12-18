# km_engine: voice, layer graph, parameters, presets, renderers, cache. No JUCE dependency.
add_library(km_engine STATIC
    KickRenderer.cpp
    # Parameters, presets, macros, voice (P3-PAR-001..003, P3-PRE-001, P3-ENG-001, P3-DSP-024/025)
    Json.cpp
    ParamRegistry.cpp
    Macros.cpp
    Preset.cpp
    RenderKey.cpp
    KickVoice.cpp
    # STUB until P1-ENG-003 lands
    LayerGraph.cpp
)
add_library(km::engine ALIAS km_engine)
target_include_directories(km_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(km_engine PUBLIC km::dsp km::xxhash PRIVATE km::options)
