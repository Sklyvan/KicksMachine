// P7-UI-001, P7-UI-002: what the theme makes of the palette and the bundled fonts
// (docs/contracts/P7-UI-001.md rows 1, 5).
#include "ui/Theme.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace km::ui;

TEST_CASE("the theme hands out the colours of the palette", "[ui][p7-ui-001]") {
    for (const auto& t : palette::kTones) CHECK(Theme::colour(t.tone).getARGB() == t.argb);
}

TEST_CASE("the bundled fonts load, and values have figures of one width", "[ui][p7-ui-002]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const Theme theme;
    CHECK(theme.font(Face::Display, 20.0f).getTypefaceName().startsWith("Archivo Black"));
    CHECK(theme.font(Face::Body, 20.0f).getTypefaceName().startsWith("Inter"));
    CHECK(theme.font(Face::Strong, 20.0f).getTypefaceName().startsWith("Inter"));
    CHECK(theme.font(Face::Strong, 20.0f).getTypefaceStyle() != theme.font(Face::Body, 20.0f).getTypefaceStyle());

    // Ten of each, so that the space beside a digit counts as well.
    const auto spread = [&theme](Face face) {
        float low = 1.0e9f, high = 0.0f;
        for (int digit = 0; digit <= 9; ++digit) {
            const float width = Theme::widthOf(theme.font(face, 100.0f), juce::String::repeatedString(juce::String(digit), 10));
            low = std::min(low, width);
            high = std::max(high, width);
        }
        CHECK(low > 100.0f);
        return 0.1f * (high - low);
    };
    CHECK(spread(Face::Value) <= 0.01f);
    CHECK(spread(Face::Body) > 1.0f); // else the line above proves nothing
}
