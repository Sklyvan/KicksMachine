#include "ui/MacroRow.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <utility>

namespace km::ui {
namespace {

using juce::Graphics;
using juce::Justification;
using juce::Path;
using juce::Rectangle;
using juce::String;

constexpr int kNameHeight = 20;
constexpr double kStep = 0.001;        ///< of the host parameter
constexpr double kPercent = 0.01;      ///< of the arrows and of a screen reader
constexpr double kWheelTravel = 0.15;  ///< JUCE's: of the range, for a wheel movement of 1
const char* const kNoMacros = "This preset has no macro knobs.";

juce::Colour c(Tone t) { return Theme::colour(t); }

/// The middle of the drawn knob inside its component.
juce::Point<float> middleOf(const juce::Component& knob) {
    return knob.getLocalBounds().toFloat().withTrimmedTop(4.0f).getCentre();
}

/// The number in a knob. The mouse goes through to the knob, but for the editor while a person types.
class NumberBox final : public juce::Label {
public:
    explicit NumberBox(const Theme& theme) : theme_(theme) {
        setInterceptsMouseClicks(false, true);
        setJustificationType(Justification::centred);
        setFont(theme.font(Face::Value, 17.0f));
        setBorderSize({});
        setColour(textWhenEditingColourId, c(Tone::Text));
        setColour(backgroundWhenEditingColourId, c(Tone::Window));
        setColour(outlineWhenEditingColourId, c(Tone::Highlight));
    }
    std::function<void()> onLostKeyboard; ///< the editor closes, and something else has the keyboard already
    void editorAboutToBeHidden(juce::TextEditor* editor) override {
        if (onLostKeyboard && !editor->hasKeyboardFocus(true)) onLostKeyboard();
        Label::editorAboutToBeHidden(editor);
    }
    void paint(Graphics& g) override {
        if (!isBeingEdited())
            theme_.text(g, *this, getText(), getLocalBounds().toFloat(), Face::Value, 17.0f, Tone::Text, Tone::Raised, Justification::centred);
    }

private:
    juce::TextEditor* createEditorComponent() override {
        auto* editor = Label::createEditorComponent();
        editor->setJustification(Justification::centred);
        editor->setInputRestrictions(7);
        return editor;
    }
    const Theme& theme_;
};

/// A typed percentage as 0 to 1, or nothing when the text is no number.
std::optional<double> fractionOf(const String& text) {
    String number = text.trim();
    const bool percent = number.endsWithChar('%');
    if (percent) number = number.dropLastCharacters(1).trimEnd();
    number = number.replaceCharacter(',', '.');
    const String digits = number.startsWithChar('-') || number.startsWithChar('+') ? number.substring(1) : number;
    if (!digits.containsAnyOf("0123456789") || !digits.containsOnly("0123456789.") ||
        digits.indexOfChar('.') != digits.lastIndexOfChar('.'))
        return {};
    const double typed = number.getDoubleValue();
    // "0.25" is how the host writes a quarter; nobody means a quarter of a percent.
    const bool fraction = digits.containsChar('.') && !percent && typed >= 0.0 && typed <= 1.0;
    return fraction ? typed : typed / 100.0;
}

/// Whole percent for a screen reader, spoken with the sign.
class PercentValue final : public juce::AccessibilityValueInterface {
public:
    PercentValue(juce::Slider& knob, std::function<void(double)> turn) : knob_(knob), turn_(std::move(turn)) {}
    bool isReadOnly() const override { return !knob_.isEnabled(); }
    double getCurrentValue() const override { return knob_.getValue(); }
    void setValue(double value) override { turn_(value); }
    String getCurrentValueAsString() const override { return String(juce::roundToInt(100.0 * knob_.getValue())) + "%"; }
    void setValueAsString(const String& text) override {
        if (const auto value = fractionOf(text)) turn_(*value);
    }
    AccessibleValueRange getRange() const override { return {{0.0, 1.0}, kPercent}; }

private:
    juce::Slider& knob_;
    std::function<void(double)> turn_;
};

} // namespace

// ---- Look

Look::Look(const Theme& theme) : theme_(theme) {
    // Window, widget, menu, outline, text, fill, highlighted text, highlighted fill, menu text.
    setColourScheme({c(Tone::Window), c(Tone::Panel), c(Tone::Panel), c(Tone::Outline), c(Tone::Text), c(Tone::Accent), c(Tone::Window),
                     c(Tone::Accent), c(Tone::Text)});
    setColour(juce::TextEditor::highlightColourId, c(Tone::Accent));
    setColour(juce::TextEditor::highlightedTextColourId, c(Tone::Window));
}

juce::Label* Look::createSliderTextBox(juce::Slider&) { return std::make_unique<NumberBox>(theme_).release(); } // the slider owns it

juce::Slider::SliderLayout Look::getSliderLayout(juce::Slider& slider) {
    return {slider.getLocalBounds(), Rectangle<float>(40.0f, 22.0f).withCentre(middleOf(slider)).toNearestInt()};
}

juce::Font Look::getPopupMenuFont() { return theme_.font(Face::Body, 14.0f); }

// ---- MacroKnob

MacroKnob::MacroKnob(const Theme& theme, Look& look, int number)
    : Slider(RotaryHorizontalVerticalDrag, TextBoxBelow), theme_(theme) {
    setComponentID("macroKnob" + String(number));
    setLookAndFeel(&look);
    setVelocityModeParameters(1.0, 1, 0.0, false); // fine drags are made here
    setRepaintsOnMouseActivity(true);
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false); // the space bar stays with the host
    setRange(0.0, 1.0, kStep);
    setResetValue(0.0);
    showPercent();
    enablementChanged();
    showMenu = [this](juce::PopupMenu& menu) { menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition()); };
}

MacroKnob::~MacroKnob() { setLookAndFeel(nullptr); }

void MacroKnob::showPercent() {
    textFromValueFunction = [](double v) { return String(juce::roundToInt(100.0 * v)); };
    valueFromTextFunction = [this](const String& text) { return fractionOf(text).value_or(getValue()); };
    updateText();
}

void MacroKnob::setResetValue(double value) { setDoubleClickReturnValue(true, value); }

juce::Label* MacroKnob::number() const {
    for (auto* child : getChildren())
        if (auto* box = dynamic_cast<juce::Label*>(child)) return box;
    return nullptr;
}

void MacroKnob::enablementChanged() {
    Slider::enablementChanged(); // makes the number editable, and with it a stop of its own for Tab
    if (auto* box = number()) {
        box->setWantsKeyboardFocus(false);
        box->setFocusContainerType(FocusContainerType::none);
    }
}

void MacroKnob::focusGained(FocusChangeType) {
    repaint();
    // The keyboard comes here from the number that was typed. The menu took it from the host.
    if (std::exchange(returnsKeyboard_, false)) giveAwayKeyboardFocus();
}

void MacroKnob::turnTo(double value) {
    if (!isEnabled()) return;
    const ScopedDragNotification gesture(*this);
    setValue(value, juce::sendNotificationSync);
}

// Both may come from a menu that was open while another preset took the knob away.
void MacroKnob::reset() {
    turnTo(getDoubleClickReturnValue());
}

void MacroKnob::type(const String& start, bool fromKeyboard) {
    if (!isEnabled()) return;
    returnsKeyboard_ = false;
    showTextBox();
    returnsKeyboard_ = !fromKeyboard;
    static_cast<NumberBox*>(number())->onLostKeyboard = [this] { returnsKeyboard_ = false; };
    if (auto* editor = number()->getCurrentTextEditor(); editor != nullptr && start.isNotEmpty()) {
        editor->setText(start, false);
        editor->moveCaretToEnd();
    }
}

void MacroKnob::openMenu() {
    const juce::Component::SafePointer<MacroKnob> knob(this); // the window can close under the menu
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    menu.addItem("Reset to " + getTextFromValue(getDoubleClickReturnValue()), [knob] { if (knob != nullptr) knob->reset(); });
    menu.addItem("Type a value", [knob] { if (knob != nullptr) knob->type({}, false); });
    showMenu(menu);
}

void MacroKnob::mouseDown(const juce::MouseEvent& e) {
    held_ = !e.mods.isPopupMenu();
    if (!held_) {
        if (isEnabled()) openMenu();
        return;
    }
    start_ = last_ = virtual_ = e.position;
    startValue_ = getValue();
    Slider::mouseDown(e);
}

void MacroKnob::mouseDrag(const juce::MouseEvent& e) {
    if (!held_) return;
    const bool fine = e.mods.isCommandDown();
    if (fine) { // what a plain drag went past an end would take ten times as long to come back
        const auto full = static_cast<double>(getMouseDragSensitivity());
        const auto up = static_cast<double>((virtual_.x - start_.x) + (start_.y - virtual_.y));
        virtual_.y += static_cast<float>(up - std::clamp(up, -startValue_ * full, (1.0 - startValue_) * full));
    }
    virtual_ += (e.position - last_) * (fine ? kFine : 1.0f);
    last_ = e.position;
    Slider::mouseDrag(e.withNewPosition(virtual_));
}

void MacroKnob::mouseUp(const juce::MouseEvent& e) {
    if (std::exchange(held_, false)) Slider::mouseUp(e);
}

void MacroKnob::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) {
    if (!e.mods.isCommandDown() || !isEnabled()) {
        fineWheel_ = 0.0;
        Slider::mouseWheelMove(e, wheel);
        return;
    }
    if (e.eventTime == lastWheel_ || e.mods.isAnyMouseButtonDown()) return; // some systems send an event twice
    lastWheel_ = e.eventTime;
    // A trackpad sends moves far smaller than a step: they are collected.
    const float amount = (std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? -wheel.deltaX : wheel.deltaY) * (wheel.isReversed ? -1.0f : 1.0f);
    fineWheel_ += static_cast<double>(amount * kFine) * kWheelTravel;
    const double steps = std::trunc(fineWheel_ / kStep + (fineWheel_ < 0.0 ? -1e-6 : 1e-6));
    if (juce::exactlyEqual(steps, 0.0)) return;
    fineWheel_ -= steps * kStep;
    hideTextBox(false);
    turnTo(getValue() + steps * kStep);
}

bool MacroKnob::keyPressed(const juce::KeyPress& key) {
    if (!isEnabled()) return false;
    const auto mods = key.getModifiers();
    const auto character = key.getTextCharacter();
    if (character >= '0' && character <= '9' && !mods.isCtrlDown() && !mods.isAltDown() && !mods.isCommandDown()) {
        type(String::charToString(character), true); // with Shift too: a French keyboard
        return true;
    }
    if (mods.isAnyModifierKeyDown()) return false;
    const bool up = key == juce::KeyPress::upKey || key == juce::KeyPress::rightKey;
    if (up || key == juce::KeyPress::downKey || key == juce::KeyPress::leftKey) {
        turnTo(getValue() + (up ? kPercent : -kPercent));
        return true;
    }
    if (key != juce::KeyPress::returnKey) return false;
    type({}, true);
    return true;
}

std::unique_ptr<juce::AccessibilityHandler> MacroKnob::createAccessibilityHandler() {
    return std::make_unique<juce::AccessibilityHandler>(
        *this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
        juce::AccessibilityHandler::Interfaces(std::make_unique<PercentValue>(*this, [this](double v) { turnTo(v); })));
}

void MacroKnob::paint(Graphics& g) {
    const auto centre = middleOf(*this);
    constexpr float radius = 43.0f;
    constexpr float from = -0.75f * std::numbers::pi_v<float>, to = -from;
    const auto value = static_cast<float>(valueToProportionOfLength(getValue()));
    const float at = from + (to - from) * value;
    const auto arc = [&](float a, float b, Tone tone, float width) {
        Path p;
        p.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, a, b, true);
        g.setColour(c(tone));
        g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    arc(from, to, Tone::Track, 6.0f);
    if (value > 0.0f) {
        arc(from, at, Tone::AccentGlow, 10.0f);
        arc(from, at, Tone::Accent, 6.0f);
    }
    const auto face = Rectangle<float>(70.0f, 70.0f).withCentre(centre);
    g.setColour(c(Tone::Raised));
    g.fillEllipse(face);
    g.setColour(c(isMouseOverOrDragging() || hasKeyboardFocus(false) ? Tone::Highlight : Tone::Rim));
    g.drawEllipse(face.reduced(1.0f), 2.0f);
    const auto tip = centre.getPointOnCircumference(32.0f, at), foot = centre.getPointOnCircumference(24.0f, at);
    g.setColour(c(Tone::Text));
    Path pointer;
    pointer.startNewSubPath(foot);
    pointer.lineTo(tip);
    g.strokePath(pointer, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// ---- MacroRow

/// "M1 Punch" under its knob; the text of the label is "1 Punch". The number links the knob to the "M1" in a
/// block's panel.
class MacroRow::Name final : public juce::Label {
public:
    explicit Name(const Theme& theme) : theme_(theme) {
        setInterceptsMouseClicks(false, false);
        setBorderSize({});
        setFont(theme.font(Face::Strong, 14.0f));
    }
    void paint(Graphics& g) override {
        const String number = "M" + getText().upToFirstOccurrenceOf(" ", false, false), name = getText().fromFirstOccurrenceOf(" ", false, false);
        const float nameWidth = Theme::widthOf(theme_.font(Face::Strong, 14.0f), name);
        const float numberWidth = Theme::widthOf(theme_.font(Face::Value, 12.0f), number);
        auto line = getLocalBounds().toFloat().withSizeKeepingCentre(std::ceil(nameWidth + numberWidth) + 9.0f, static_cast<float>(getHeight()));
        theme_.text(g, *this, number, line.removeFromLeft(std::ceil(numberWidth) + 1.0f), Face::Value, 12.0f, Tone::TextDim, Tone::Panel);
        theme_.text(g, *this, name, line.withTrimmedLeft(6.0f), Face::Strong, 14.0f, Tone::Text, Tone::Panel);
    }

private:
    void componentMovedOrResized(juce::Component& knob, bool, bool) override {
        setBounds(knob.getX(), knob.getBottom(), knob.getWidth(), kNameHeight); // under it, not above
    }
    const Theme& theme_;
};

MacroRow::MacroRow(const Theme& theme, const std::vector<MacroState>& macros) : theme_(theme), look_(theme) {
    setText("Macro knobs");
    setTitle("Macro knobs");
    juce::StringArray names;
    for (std::size_t i = 0; i < kKnobs; ++i) {
        knobs_[i] = std::make_unique<MacroKnob>(theme, look_, static_cast<int>(i) + 1);
        names_[i] = std::make_unique<Name>(theme);
        addChildComponent(*knobs_[i]);
        addChildComponent(*names_[i]);
        names_[i]->attachToComponent(knobs_[i].get(), false);
        if (i >= macros.size()) continue;
        names.add(macros[i].name);
        knobs_[i]->setValue(static_cast<double>(macros[i].value), juce::dontSendNotification);
        knobs_[i]->setResetValue(static_cast<double>(macros[i].value));
    }
    setNames(names);
}

MacroRow::~MacroRow() = default;

void MacroRow::setNames(const juce::StringArray& names) {
    used_ = std::min(names.size(), static_cast<int>(kKnobs));
    for (int i = 0; i < static_cast<int>(kKnobs); ++i) {
        auto& knob = *knobs_[static_cast<std::size_t>(i)];
        auto& name = *names_[static_cast<std::size_t>(i)];
        const bool used = i < used_;
        knob.hideTextBox(true); // a number half typed was meant for the kick before
        name.setText(String(i + 1) + " " + (used ? names[i] : String("unused")), juce::dontSendNotification);
        knob.setTitle(name.getText());
        knob.setEnabled(used);
        knob.setVisible(used);
        name.setVisible(used);
    }
    setDescription(used_ == 0 ? kNoMacros : "");
    resized();
    repaint();
}

MacroKnob& MacroRow::knob(std::size_t i) { return *knobs_.at(i); }

void MacroRow::paint(Graphics& g) {
    Theme::card(g, getLocalBounds().toFloat(), Tone::Panel, Tone::Outline);
    if (used_ == 0)
        theme_.text(g, *this, kNoMacros, getLocalBounds().toFloat().reduced(16.0f), Face::Body, 14.0f, Tone::TextDim,
                    Tone::Panel, Justification::centred);
}

void MacroRow::resized() {
    const auto area = getLocalBounds().reduced(8, 6);
    const int n = used_ > 0 ? used_ : 1;
    for (int i = 0; i < static_cast<int>(kKnobs); ++i) {
        const int cell = std::min(i, n - 1), x = cell * area.getWidth() / n;
        knobs_[static_cast<std::size_t>(i)]->setBounds(area.getX() + x, area.getY(), (cell + 1) * area.getWidth() / n - x,
                                                       area.getHeight() - kNameHeight);
    }
}

} // namespace km::ui
