#pragma once
// The one theme object of the window (P7-UI-001, P7-UI-002, BRIEF 12): colours, fonts, text. Components
// take every colour from a Tone and draw every text through Theme::text(). Never include this from the
// processor (P5-PLG-006).

#include "ui/Palette.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace km::ui {

enum class Face {
    Display, ///< Archivo Black: headers, style and preset names
    Body,    ///< Inter
    Strong,  ///< Inter SemiBold
    Value,   ///< Inter with tabular figures: every number that can change
};

/// One text as it was drawn, for the checks.
struct DrawnText {
    const juce::Component* owner;
    juce::String text;
    juce::Rectangle<float> area; ///< given to it, in the owner's coordinates
    juce::Rectangle<float> ink;  ///< that the letters need, not cut to the area
    Tone on;                     ///< the tone it says it stands on
    Tone tone;
};

class Theme {
public:
    static constexpr float kCardLine = 2.0f; ///< outline of cards and knob rims (BRIEF: 2 to 3 px)
    static constexpr float kStrongLine = 3.0f; ///< of the selected one
    static constexpr float kCorner = 6.0f;

    Theme();

    [[nodiscard]] static juce::Colour colour(Tone) noexcept;

    /// size: of the em square, in pixels at 100 percent.
    [[nodiscard]] juce::Font font(Face, float size) const;
    [[nodiscard]] static float widthOf(const juce::Font&, const juce::String&);

    /// One line in the middle of the area's height. What does not fit ends in dots.
    void text(juce::Graphics&, const juce::Component& owner, const juce::String&, juce::Rectangle<float> area, Face,
              float size, Tone ink, Tone paper, juce::Justification = juce::Justification::centredLeft) const;
    /// Words over several lines; returns the height used.
    float paragraph(juce::Graphics&, const juce::Component& owner, const juce::String&, juce::Rectangle<float> area,
                    Face, float size, float lineHeight, Tone ink, Tone paper) const;

    static void card(juce::Graphics&, juce::Rectangle<float>, Tone fill, Tone line, float width = kCardLine);

    /// The mascot, from the one SVG.
    void mascot(juce::Graphics&, juce::Rectangle<float>) const;

    std::function<void(const DrawnText&)> onText; ///< for the checks; empty in the plugin

private:
    juce::Typeface::Ptr display_, body_, strong_;
    std::unique_ptr<juce::Drawable> mascot_;
};

} // namespace km::ui
