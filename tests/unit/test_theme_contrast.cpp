// P7-UI-001, P7-UI-002: palette, contrast, fonts (docs/contracts/P7-UI-001.md rows 1, 2, 5). The rules are
// written out here again and never read from the theme.
#include "ui/Theme.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <string>

using namespace km::ui;

namespace {

constexpr std::array<juce::uint32, 4> kPalette{0xffffff, 0xff6e00, 0xffe135, 0x01b308};

/// A tint of a colour over black keeps the ratio of its channels, to the rounding of 8 bits.
bool isTintOver(juce::Colour c, juce::uint32 rgb) {
    const juce::Colour base(0xff000000 | rgb);
    for (int amount = 0; amount <= 1000; ++amount) {
        const auto near = [&](int channel, int of) { return std::abs(channel - of * amount / 1000.0) <= 1.0; };
        if (near(c.getRed(), base.getRed()) && near(c.getGreen(), base.getGreen()) && near(c.getBlue(), base.getBlue())) return true;
    }
    return false;
}

bool isAllowed(juce::Colour c) {
    return c.isOpaque() && std::ranges::any_of(kPalette, [c](juce::uint32 base) { return isTintOver(c, base); });
}

/// WCAG 2.2 relative luminance.
double luminance(juce::Colour c) {
    const auto linear = [](int v) {
        const double s = v / 255.0;
        return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(c.getRed()) + 0.7152 * linear(c.getGreen()) + 0.0722 * linear(c.getBlue());
}

double contrast(juce::Colour a, juce::Colour b) {
    const double x = luminance(a) + 0.05, y = luminance(b) + 0.05;
    return std::max(x, y) / std::min(x, y);
}

} // namespace

TEST_CASE("every colour of the theme is in the palette or a tint of it", "[ui][p7-ui-001]") {
    REQUIRE(Theme::tones().size() == static_cast<std::size_t>(Tone::Count));
    std::set<std::string> names;
    for (std::size_t i = 0; i < Theme::tones().size(); ++i) {
        const auto& t = Theme::tones()[i];
        INFO(t.name << " " << t.colour.toString());
        CHECK(static_cast<std::size_t>(t.tone) == i); // colour() looks it up by position
        CHECK(names.insert(t.name).second);
        CHECK(isAllowed(t.colour));
    }
    CHECK(Theme::colour(Tone::Accent) == juce::Colour(0xffff6e00));
    CHECK(Theme::colour(Tone::Highlight) == juce::Colour(0xffffe135));
    CHECK(Theme::colour(Tone::State) == juce::Colour(0xff01b308));
    CHECK(Theme::colour(Tone::Window) == juce::Colour(0xff000000));
}

TEST_CASE("the palette rule refuses other colours", "[ui][p7-ui-001]") {
    for (const juce::uint32 other : {0xffff0000u, 0xff0080ffu, 0xff141420u, 0xffff8c00u, 0xff808000u, 0x80ffffffu})
        CHECK_FALSE(isAllowed(juce::Colour(other)));
}

TEST_CASE("text has a contrast of 4.5 to 1 on every background it may stand on", "[ui][p7-ui-001]") {
    CHECK(std::abs(contrast(juce::Colours::white, juce::Colours::black) - 21.0) < 1e-9);
    REQUIRE_FALSE(Theme::textPairs().empty());
    for (const auto& pair : Theme::textPairs()) {
        INFO(Theme::tones()[static_cast<std::size_t>(pair.ink)].name << " on " << Theme::tones()[static_cast<std::size_t>(pair.paper)].name);
        CHECK(contrast(Theme::colour(pair.ink), Theme::colour(pair.paper)) >= 4.5);
        // Yellow fails on white: it stands on black tints only.
        if (pair.ink == Tone::Highlight) CHECK(isTintOver(Theme::colour(pair.paper), 0xffffff));
        if (pair.ink == Tone::Highlight) CHECK(luminance(Theme::colour(pair.paper)) < 0.02);
    }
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
