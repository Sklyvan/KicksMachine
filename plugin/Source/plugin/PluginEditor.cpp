#include "plugin/PluginEditor.h"

#include "plugin/PluginProcessor.h"

KicksMachineEditor::KicksMachineEditor(KicksMachineProcessor& p) : AudioProcessorEditor(&p) {
    setSize(960, 620);
}

void KicksMachineEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff000000));
    g.setColour(juce::Colour(0xffff6e00));
    g.drawRect(getLocalBounds().reduced(8), 3);
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.setFont(juce::FontOptions(28.0f, juce::Font::bold));
    g.drawText("KicksMachine", getLocalBounds(), juce::Justification::centred);
}
