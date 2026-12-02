#pragma once
// Placeholder editor (P0). The real UI (BRIEF 12) is built in P7 after the parameter schema freezes.

#include <juce_audio_processors/juce_audio_processors.h>

class KicksMachineProcessor;

class KicksMachineEditor final : public juce::AudioProcessorEditor {
public:
    explicit KicksMachineEditor(KicksMachineProcessor&);
    void paint(juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KicksMachineEditor)
};
