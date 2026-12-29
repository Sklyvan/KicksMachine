# km_engine: voice, layer graph, parameters, presets, renderers, cache. No JUCE dependency.
add_library(km_engine STATIC
    KickRenderer.cpp
    ReferenceRenderer.cpp
    # Parameters, presets, macros, voice (P3-PAR-001..003, P3-PRE-001, P3-ENG-001, P3-DSP-024/025)
    Json.cpp
    ParamRegistry.cpp
    Macros.cpp
    Preset.cpp
    RenderKey.cpp
    KickVoice.cpp
    LayerGraph.cpp
    # Render cache and its thread handoff (P4-CCH-002, P4-CCH-007)
    RenderCache.cpp
    RenderHandoff.cpp
    IdleWait.cpp
    InstanceRenderThread.cpp
    # One pool of render threads for all instances (P4-CCH-008)
    SharedSamples.cpp
    RenderPool.cpp
    # Cached playback: one engine's renders and the jobs for new ones (P4-CCH-003)
    InstanceRenders.cpp
    # Host facade: parameters, MIDI, tempo, limiter (P5-PLG-001, P5-PAR-001, P5-PLG-002)
    HostParams.cpp
    HostPoints.cpp # automation inside a block (P5-PAR-002)
    RunningOutput.cpp # and what it does to a kick that sounds
    KickEngine.cpp
    AudioThreadGuard.cpp # empty without KM_ALLOC_GUARD (P4-CI-001)
    # Preset catalogue, favourites, load plan and atomic load (P5-PRE-001)
    PresetCatalog.cpp
    Roll.cpp # a new preset from a seed (P5-PRE-002)
    Favourites.cpp
    Session.cpp
    PresetLoader.cpp
    # Versioned state (P5-PLG-004)
    PluginState.cpp
    SessionController.cpp
)
add_library(km::engine ALIAS km_engine)
target_include_directories(km_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(km_engine PUBLIC km::dsp km::xxhash PRIVATE km::options)
# P1-ENG-011 (review N1): every consumer of km::engine gets the one DSP version, so a plugin source
# that includes engine/RenderKey.h builds without taking the warning and sanitizer flags of
# km::options. Same number as km_options (root CMakeLists.txt); CMake merges the equal definitions.
target_compile_definitions(km_engine PUBLIC KM_DSP_VERSION=${KM_DSP_VERSION})
if(KM_ALLOC_GUARD) # for the plugin and its probe, which do not take km::options
    target_compile_definitions(km_engine PUBLIC ${KM_ALLOC_GUARD_DEFINITION})
endif()
# std::thread of the background render thread (P4-CCH-007).
find_package(Threads REQUIRED)
target_link_libraries(km_engine PUBLIC Threads::Threads)
