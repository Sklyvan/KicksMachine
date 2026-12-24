#include "plugin/ParameterBinding.h"

ParameterBinding::ParameterBinding(juce::RangedAudioParameter& parameter, juce::Slider& slider) : parameter_(parameter) {
    slider.valueFromTextFunction = [&parameter](const juce::String& text) {
        return static_cast<double>(parameter.convertFrom0to1(parameter.getValueForText(text)));
    };
    slider.textFromValueFunction = [&parameter](double value) {
        return parameter.getText(parameter.convertTo0to1(static_cast<float>(value)), 0);
    };
    slider.setDoubleClickReturnValue(true, static_cast<double>(parameter.convertFrom0to1(parameter.getDefaultValue())));
    // The parameter's own range, in the slider's double.
    const auto range = parameter.getNormalisableRange();
    juce::NormalisableRange<double> steps(
        static_cast<double>(range.start), static_cast<double>(range.end),
        [range](double, double, double v) { return static_cast<double>(range.convertFrom0to1(static_cast<float>(v))); },
        [range](double, double, double v) { return static_cast<double>(range.convertTo0to1(static_cast<float>(v))); },
        [range](double, double, double v) { return static_cast<double>(range.snapToLegalValue(static_cast<float>(v))); });
    steps.interval = static_cast<double>(range.interval);
    steps.skew = static_cast<double>(range.skew);
    steps.symmetricSkew = range.symmetricSkew;
    slider.setNormalisableRange(steps);

    set_ = [this, &slider](float v) {
        slider.setValue(static_cast<double>(parameter_.convertFrom0to1(v)), juce::sendNotificationSync);
    };
    typing_ = [&slider] {
        for (const auto* child : slider.getChildren())
            if (const auto* box = dynamic_cast<const juce::Label*>(child); box != nullptr && box->isBeingEdited()) return true;
        return false;
    };
    show();
    slider.updateText(); // when the slider stood at this value already
    slider.onDragStart = [this] { begin(); };
    slider.onDragEnd = [this] { end(); };
    slider.onValueChange = [this, &slider] { write(parameter_.convertTo0to1(static_cast<float>(slider.getValue()))); };
    release_ = [&slider] { slider.onDragStart = slider.onDragEnd = slider.onValueChange = nullptr; };
}

ParameterBinding::ParameterBinding(juce::RangedAudioParameter& parameter, juce::ComboBox& box) : parameter_(parameter) {
    set_ = [&box](float v) {
        box.setSelectedItemIndex(juce::roundToInt(v * static_cast<float>(box.getNumItems() - 1)), juce::sendNotificationSync);
    };
    show();
    box.onChange = [this, &box] {
        const int last = box.getNumItems() - 1;
        if (box.getSelectedItemIndex() >= 0 && last > 0)
            writeAsGesture(static_cast<float>(box.getSelectedItemIndex()) / static_cast<float>(last));
    };
    release_ = [&box] { box.onChange = nullptr; };
}

ParameterBinding::ParameterBinding(juce::RangedAudioParameter& parameter, juce::Button& button) : parameter_(parameter) {
    set_ = [&button](float v) { button.setToggleState(v >= 0.5f, juce::sendNotificationSync); };
    show();
    button.onClick = [this, &button] { writeAsGesture(button.getToggleState() ? 1.0f : 0.0f); };
    release_ = [&button] { button.onClick = nullptr; };
}

ParameterBinding::~ParameterBinding() {
    release_();
    if (gestures_ > 0) parameter_.endChangeGesture();
}

bool ParameterBinding::show() {
    JUCE_ASSERT_MESSAGE_THREAD
    const float value = parameter_.getValue();
    if (gestures_ > 0) return false;
    if (juce::exactlyEqual(value, shown_)) return true;
    if (typing_()) return false;
    shown_ = value;
    const juce::ScopedValueSetter<bool> setting(setting_, true);
    set_(value);
    return true;
}

void ParameterBinding::begin() {
    if (gestures_++ == 0) parameter_.beginChangeGesture();
}

void ParameterBinding::end() {
    if (gestures_ == 0 || --gestures_ > 0) return;
    parameter_.endChangeGesture();
    show(); // the value as the parameter has it now
}

void ParameterBinding::write(float normalised) {
    if (setting_ || juce::approximatelyEqual(parameter_.getValue(), normalised)) return;
    shown_ = std::numeric_limits<float>::quiet_NaN();
    parameter_.setValueNotifyingHost(normalised);
}

void ParameterBinding::writeAsGesture(float normalised) {
    if (setting_ || juce::approximatelyEqual(parameter_.getValue(), normalised)) return;
    begin();
    write(normalised);
    end();
}
