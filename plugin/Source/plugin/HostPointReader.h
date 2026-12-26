#pragma once
// What HostPointReader.cpp needs of the processor (P5-PAR-002).
#include "engine/HostPoints.h"

namespace juce {
class AudioProcessorParameter;
}

namespace km::plugin {

/// Takes the host's automation points of the block that follows, before JUCE gives the parameters their last
/// value. Audio thread.
class HostPointReceiver {
public:
    virtual void clearHostPoints() noexcept KM_REALTIME = 0;
    virtual void addHostPoints(const juce::AudioProcessorParameter& parameter,
                               const km::engine::PointQueue& queue) noexcept KM_REALTIME = 0;

protected:
    ~HostPointReceiver() = default;
};

} // namespace km::plugin
