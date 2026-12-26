// The host's automation points for the engine (P5-PAR-002, D-650): called by the build's copy of JUCE's VST3
// wrapper (cmake/JuceWithHostPoints.cmake) around each process(), on the audio thread. Every other wrapper,
// and a processor used directly, never calls it and has one value per block.
#include "plugin/HostPointReader.h"

#include <juce_audio_processors/juce_audio_processors.h>

#define JUCE_VST3HEADERS_INCLUDE_HEADERS_ONLY 1
#include <juce_audio_processors_headless/format_types/juce_VST3Headers.h>

#include "../../../cmake/juce/HostPointScope.h"

namespace km::plugin {

namespace {
bool readPoint(void* host, int index, int& sample, double& normalised) noexcept KM_REALTIME {
    Steinberg::int32 offset = 0;
    Steinberg::Vst::ParamValue value = 0.0;
    if (static_cast<Steinberg::Vst::IParamValueQueue*>(host)->getPoint(index, offset, value) != Steinberg::kResultTrue)
        return false;
    sample = offset;
    normalised = value;
    return true;
}
} // namespace

HostPointReceiver* beginHostPoints(juce::AudioProcessor& processor, Steinberg::Vst::IParameterChanges* changes, void* wrapper,
                     FindParameter lookup) noexcept KM_REALTIME {
    auto* const receiver = dynamic_cast<HostPointReceiver*>(&processor);
    if (receiver == nullptr) return nullptr;
    receiver->clearHostPoints();
    if (changes == nullptr) return receiver;
    const Steinberg::int32 count = changes->getParameterCount();
    for (Steinberg::int32 i = 0; i < count; ++i) {
        auto* const queue = changes->getParameterData(i);
        if (queue == nullptr) continue;
        if (const auto* parameter = lookup(wrapper, queue->getParameterId()))
            receiver->addHostPoints(*parameter, {queue, queue->getPointCount(), readPoint});
    }
    return receiver;
}

void endHostPoints(HostPointReceiver* receiver) noexcept KM_REALTIME {
    if (receiver != nullptr) receiver->clearHostPoints();
}

} // namespace km::plugin
