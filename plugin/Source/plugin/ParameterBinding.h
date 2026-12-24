#pragma once
// Keeps one control and one host parameter together without a listener (D-580). JUCE's VST3 wrapper calls
// every parameter listener on the audio thread when the host automates, before processBlock(), and JUCE's
// own attachments then allocate, lock and wake the message thread. Here the window asks instead: show() as
// the display refreshes. Message thread only.

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <limits>

class ParameterBinding {
public:
    ParameterBinding(juce::RangedAudioParameter&, juce::Slider&);
    ParameterBinding(juce::RangedAudioParameter&, juce::ComboBox&);
    ParameterBinding(juce::RangedAudioParameter&, juce::Button&);
    /// The control has to be there still. Ends a gesture that is under way.
    ~ParameterBinding();

    /// Moves the control when the parameter has another value than it shows. Not while a person drags it or
    /// types into it: false then. Never changes the parameter.
    bool show();

private:
    void begin();
    void end();
    void write(float normalised);
    void writeAsGesture(float normalised);

    juce::RangedAudioParameter& parameter_;
    std::function<void(float)> set_; ///< puts a normalised value on the control
    std::function<bool()> typing_ = [] { return false; };
    std::function<void()> release_; ///< the control calls nothing here any more
    float shown_ = std::numeric_limits<float>::quiet_NaN(); ///< equal to no value: show() acts
    int gestures_ = 0;
    bool setting_ = false; ///< the control is moved by show(), not by a person

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ParameterBinding)
};
