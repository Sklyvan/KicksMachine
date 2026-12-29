#pragma once
// The macro row of the window (P7-UI-010) and how a knob answers the hand (P7-UI-011). The plugin and the
// mockups use the same class; the plugin binds each knob to its host parameter (plugin/ParameterBinding.h).

#include "ui/Theme.h"
#include "ui/ViewState.h"

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace km::ui {

/// Stock widgets in the colours and fonts of the theme: number boxes, menus.
class Look final : public juce::LookAndFeel_V4 {
public:
    explicit Look(const Theme&);
    juce::Label* createSliderTextBox(juce::Slider&) override;
    juce::Slider::SliderLayout getSliderLayout(juce::Slider&) override;
    juce::Font getPopupMenuFont() override;

private:
    const Theme& theme_;
};

/// A knob from 0 to 1, shown and typed in percent. Drag, Ctrl-drag and the wheel with Ctrl for a tenth of the
/// way, double click or menu for the value of the kick, typing, arrows. One action is one gesture.
class MacroKnob final : public juce::Slider {
public:
    MacroKnob(const Theme&, Look&, int number);
    ~MacroKnob() override;

    /// Percent in the number box. Again after a binding, which sets the texts of the host.
    void showPercent();
    /// Where a double click and the menu lead: the value the kick was made with (D-686).
    void setResetValue(double);

    /// Shows the menu of a right click; the checks look at it here.
    std::function<void(juce::PopupMenu&)> showMenu;

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }

    static constexpr float kFine = 0.1f; ///< of a plain drag

private:
    void openMenu();
    void reset();
    void type(const juce::String& start);

    const Theme& theme_;
    juce::Point<float> last_, virtual_; ///< the mouse, and where it would be had it moved slower
    bool held_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MacroKnob)
};

class MacroRow final : public juce::GroupComponent {
public:
    static constexpr std::size_t kKnobs = 8;

    MacroRow(const Theme&, const std::vector<MacroState>&);
    ~MacroRow() override;
    /// The names of the macros of the kick, in order. Knobs without a macro are off and not shown.
    void setNames(const juce::StringArray&);
    MacroKnob& knob(std::size_t);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class Name;
    const Theme& theme_;
    Look look_;
    std::array<std::unique_ptr<MacroKnob>, kKnobs> knobs_;
    std::array<std::unique_ptr<Name>, kKnobs> names_;
    int used_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MacroRow)
};

} // namespace km::ui
