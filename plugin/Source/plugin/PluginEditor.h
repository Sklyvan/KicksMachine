#pragma once
// Interim editor (P5-PRE-001, P5-PAR-004): preset drop-down, macro knobs, a list of every host
// parameter. Stock JUCE widgets in the palette of BRIEF 12; the designed window of P7 replaces it.
// No timer: the parameter attachments and the processor's onPresetChanged bring every change.

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <memory>
#include <vector>

class KicksMachineProcessor;

class KicksMachineEditor final : public juce::AudioProcessorEditor {
public:
    explicit KicksMachineEditor(KicksMachineProcessor&);
    ~KicksMachineEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct MacroKnob {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };
    class ParameterRow;

    void fillPresetList();
    void choosePreset();
    /// Drop-down, knob names and mapped parameters of the current preset.
    void showPreset();

    KicksMachineProcessor& processor_;
    juce::LookAndFeel_V4 look_;
    juce::Label title_, presetLabel_, listLabel_;
    juce::ComboBox presets_;
    juce::GroupComponent macroGroup_;
    std::array<MacroKnob, 8> knobs_;
    juce::Component rowHolder_; ///< outlives the viewport that shows it
    std::vector<std::unique_ptr<ParameterRow>> rows_;
    juce::Viewport list_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KicksMachineEditor)
};
