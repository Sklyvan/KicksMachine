// P7-UI-001: palette and contrast (docs/contracts/P7-UI-001.md rows 1, 2). The rules are written out here
// again and never read from the theme. That every text uses an allowed pair is tested where the window is
// drawn: plugin/mockups/tests/test_ui_mockups.cpp.
#include "ui/Palette.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>

using namespace km::ui;
using palette::kPairs;
using palette::kTones;

namespace {

constexpr std::array<std::uint32_t, 4> kPalette{0xffffff, 0xff6e00, 0xffe135, 0x01b308};

int red(std::uint32_t c) { return static_cast<int>((c >> 16) & 0xff); }
int green(std::uint32_t c) { return static_cast<int>((c >> 8) & 0xff); }
int blue(std::uint32_t c) { return static_cast<int>(c & 0xff); }

std::uint32_t colourOf(Tone t) { return kTones[static_cast<std::size_t>(t)].argb; }

/// A tint of a colour over black keeps the ratio of its channels, to the rounding of 8 bits.
bool isTintOver(std::uint32_t c, std::uint32_t base) {
    for (int amount = 0; amount <= 1000; ++amount) {
        const auto near = [&](int channel, int of) { return std::abs(channel - of * amount / 1000.0) <= 1.0; };
        if (near(red(c), red(base)) && near(green(c), green(base)) && near(blue(c), blue(base))) return true;
    }
    return false;
}

bool isAllowed(std::uint32_t c) {
    return c >> 24 == 0xff && std::ranges::any_of(kPalette, [c](std::uint32_t base) { return isTintOver(c, base); });
}

/// WCAG 2.2 relative luminance.
double luminance(std::uint32_t c) {
    const auto linear = [](int v) {
        const double s = v / 255.0;
        return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(red(c)) + 0.7152 * linear(green(c)) + 0.0722 * linear(blue(c));
}

double contrast(std::uint32_t a, std::uint32_t b) {
    const double x = luminance(a) + 0.05, y = luminance(b) + 0.05;
    return std::max(x, y) / std::min(x, y);
}

} // namespace

TEST_CASE("every colour of the theme is in the palette or a tint of it", "[ui][p7-ui-001]") {
    REQUIRE(kTones.size() == static_cast<std::size_t>(Tone::Count));
    std::set<std::string> names;
    for (std::size_t i = 0; i < kTones.size(); ++i) {
        const auto& t = kTones[i];
        INFO(t.name << " " << std::hex << t.argb);
        CHECK(static_cast<std::size_t>(t.tone) == i); // the theme looks it up by position
        CHECK(names.insert(t.name).second);
        CHECK(isAllowed(t.argb));
    }
    CHECK(colourOf(Tone::Accent) == 0xffff6e00);
    CHECK(colourOf(Tone::Highlight) == 0xffffe135);
    CHECK(colourOf(Tone::State) == 0xff01b308);
    CHECK(colourOf(Tone::Window) == 0xff000000);
}

TEST_CASE("the palette rule refuses other colours", "[ui][p7-ui-001]") {
    for (const std::uint32_t other : {0xffff0000u, 0xff0080ffu, 0xff141420u, 0xffff8c00u, 0xff808000u, 0x80ffffffu})
        CHECK_FALSE(isAllowed(other));
}

TEST_CASE("text has a contrast of 4.5 to 1 on every background it may stand on", "[ui][p7-ui-001]") {
    CHECK(std::abs(contrast(0xffffffff, 0xff000000) - 21.0) < 1e-9);
    REQUIRE_FALSE(kPairs.empty());
    for (const auto& pair : kPairs) {
        INFO(kTones[static_cast<std::size_t>(pair.ink)].name << " on " << kTones[static_cast<std::size_t>(pair.paper)].name);
        CHECK(contrast(colourOf(pair.ink), colourOf(pair.paper)) >= 4.5);
        // Yellow fails on white: it stands on black tints only.
        if (pair.ink == Tone::Highlight) CHECK(isTintOver(colourOf(pair.paper), 0xffffff));
        if (pair.ink == Tone::Highlight) CHECK(luminance(colourOf(pair.paper)) < 0.02);
    }
}
