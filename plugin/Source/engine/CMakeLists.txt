# km_engine: voice, layer graph, parameters, presets, renderers, cache. No JUCE dependency.
add_library(km_engine STATIC
    KickRenderer.cpp
)
add_library(km::engine ALIAS km_engine)
target_include_directories(km_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(km_engine PUBLIC km::dsp km::xxhash PRIVATE km::options)
