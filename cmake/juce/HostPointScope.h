#pragma once
// Included by the build's copy of JUCE's VST3 wrapper (cmake/JuceWithHostPoints.cmake, P5-PAR-002, D-650).
// For the length of one process() call the processor can read the host's automation points. The functions
// are in plugin/Source/plugin/HostPointReader.cpp.
#include <pluginterfaces/vst/ivstparameterchanges.h>

namespace juce {
class AudioProcessor;
class AudioProcessorParameter;
}

namespace km::plugin {

class HostPointReceiver;

/// JUCE's own lookup of a VST3 parameter ID; null for one it does not know.
using FindParameter = juce::AudioProcessorParameter* (*)(void* wrapper, Steinberg::Vst::ParamID id);

/// Returns who got the points, for endHostPoints(); null when the processor takes none.
HostPointReceiver* beginHostPoints(juce::AudioProcessor& processor, Steinberg::Vst::IParameterChanges* changes, void* wrapper,
                     FindParameter lookup) noexcept;
void endHostPoints(HostPointReceiver* receiver) noexcept;

class HostPointScope {
public:
    HostPointScope(juce::AudioProcessor& processor, Steinberg::Vst::IParameterChanges* changes, void* wrapper,
                   FindParameter lookup) noexcept
        : receiver_(beginHostPoints(processor, changes, wrapper, lookup)) {}
    ~HostPointScope() { endHostPoints(receiver_); }
    HostPointScope(const HostPointScope&) = delete;
    HostPointScope& operator=(const HostPointScope&) = delete;

private:
    HostPointReceiver* receiver_;
};

} // namespace km::plugin
