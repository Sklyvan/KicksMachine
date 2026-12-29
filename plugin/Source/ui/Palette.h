#pragma once
// The colours of the window (P7-UI-001, BRIEF 12), without JUCE, so that tests/unit can read them.

#include <array>
#include <cstdint>

namespace km::ui {

/// Everything that has a colour. All are opaque: the five of the palette and tints of them over black.
enum class Tone {
    Window,     ///< behind everything
    Panel,      ///< cards, the display
    Raised,     ///< a field or chip on a card
    Track,      ///< the empty part of a slider, grid lines
    Outline,    ///< of a card
    Rim,        ///< of a knob or button that is not active
    Text,
    TextDim,    ///< secondary, and what is off
    Accent,     ///< orange: active, pitch curve, selected layer
    AccentGlow, ///< orange, faint: the glow under an active arc or curve
    Highlight,  ///< yellow: selection, a hit, an important value; on black tints only
    State,      ///< green: on, ready, verified; never without a shape or a word
    Wave,       ///< waveform
    WavePlayed, ///< waveform behind the playhead
    Count
};

struct NamedTone {
    Tone tone;
    const char* name;
    std::uint32_t argb;
};

/// Letters of tone `ink` may stand on `paper`.
struct TextPair {
    Tone ink;
    Tone paper;
};

namespace palette {

inline constexpr std::uint32_t kWhite = 0xffffffff, kOrange = 0xffff6e00, kYellow = 0xffffe135, kGreen = 0xff01b308;

/// `amount` of a colour over black.
constexpr std::uint32_t tint(std::uint32_t argb, double amount) {
    const auto channel = [&](int shift) {
        return static_cast<std::uint32_t>(((argb >> shift) & 0xffu) * amount + 0.5) << shift;
    };
    return 0xff000000u | channel(16) | channel(8) | channel(0);
}

/// In the order of Tone.
inline constexpr std::array kTones{
    NamedTone{Tone::Window, "Window", tint(kWhite, 0.0)},
    NamedTone{Tone::Panel, "Panel", tint(kWhite, 0.05)},
    NamedTone{Tone::Raised, "Raised", tint(kWhite, 0.08)},
    NamedTone{Tone::Track, "Track", tint(kWhite, 0.18)},
    NamedTone{Tone::Outline, "Outline", tint(kWhite, 0.26)},
    NamedTone{Tone::Rim, "Rim", tint(kWhite, 0.45)},
    NamedTone{Tone::Text, "Text", tint(kWhite, 0.90)},
    NamedTone{Tone::TextDim, "TextDim", tint(kWhite, 0.60)},
    NamedTone{Tone::Accent, "Accent", kOrange},
    NamedTone{Tone::AccentGlow, "AccentGlow", tint(kOrange, 0.28)},
    NamedTone{Tone::Highlight, "Highlight", kYellow},
    NamedTone{Tone::State, "State", kGreen},
    NamedTone{Tone::Wave, "Wave", tint(kWhite, 0.38)},
    NamedTone{Tone::WavePlayed, "WavePlayed", tint(kWhite, 0.80)},
};
static_assert(kTones.size() == static_cast<std::size_t>(Tone::Count));

/// Every pair that a text may use.
inline constexpr std::array kPairs{
    TextPair{Tone::Text, Tone::Window},       TextPair{Tone::Text, Tone::Panel},
    TextPair{Tone::Text, Tone::Raised},       TextPair{Tone::TextDim, Tone::Window},
    TextPair{Tone::TextDim, Tone::Panel},     TextPair{Tone::TextDim, Tone::Raised},
    TextPair{Tone::Accent, Tone::Window},     TextPair{Tone::Accent, Tone::Panel},
    TextPair{Tone::Accent, Tone::Raised},     TextPair{Tone::Highlight, Tone::Window},
    TextPair{Tone::Highlight, Tone::Panel},   TextPair{Tone::Highlight, Tone::Raised},
    TextPair{Tone::State, Tone::Window},      TextPair{Tone::State, Tone::Panel},
    TextPair{Tone::State, Tone::Raised},      TextPair{Tone::Window, Tone::Accent},
};

} // namespace palette
} // namespace km::ui
