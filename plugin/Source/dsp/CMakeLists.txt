# km_dsp: pure C++20 DSP blocks. No JUCE dependency (BRIEF 6).
add_library(km_dsp STATIC
    Envelope.cpp
    Oscillator.cpp
    Oversampler.cpp
    DrawnCurve.cpp
    AutomationLane.cpp
    ParametricEq.cpp
)
add_library(km::dsp ALIAS km_dsp)
target_include_directories(km_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(km_dsp PUBLIC km::xsimd PRIVATE km::options)
