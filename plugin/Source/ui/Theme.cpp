#include "ui/Theme.h"

#include "KmUiAssets.h"

#include <array>

namespace km::ui {
namespace {

constexpr juce::uint32 kWhite = 0xffffffff, kOrange = 0xffff6e00, kYellow = 0xffffe135, kGreen = 0xff01b308;

/// `amount` of a colour over black.
juce::Colour tint(juce::uint32 argb, float amount) { return juce::Colours::black.interpolatedWith(juce::Colour(argb), amount); }

constexpr std::array kPairs{
    TextPair{Tone::Text, Tone::Window},       TextPair{Tone::Text, Tone::Panel},
    TextPair{Tone::Text, Tone::Raised},       TextPair{Tone::TextDim, Tone::Window},
    TextPair{Tone::TextDim, Tone::Panel},     TextPair{Tone::TextDim, Tone::Raised},
    TextPair{Tone::Accent, Tone::Window},     TextPair{Tone::Accent, Tone::Panel},
    TextPair{Tone::Accent, Tone::Raised},     TextPair{Tone::Highlight, Tone::Window},
    TextPair{Tone::Highlight, Tone::Panel},   TextPair{Tone::Highlight, Tone::Raised},
    TextPair{Tone::State, Tone::Window},      TextPair{Tone::State, Tone::Panel},
    TextPair{Tone::State, Tone::Raised},      TextPair{Tone::Window, Tone::Accent},
};

} // namespace

std::span<const NamedTone> Theme::tones() noexcept {
    static const std::array<NamedTone, static_cast<std::size_t>(Tone::Count)> tones{{
        {Tone::Window, "Window", juce::Colours::black},
        {Tone::Panel, "Panel", tint(kWhite, 0.05f)},
        {Tone::Raised, "Raised", tint(kWhite, 0.08f)},
        {Tone::Track, "Track", tint(kWhite, 0.18f)},
        {Tone::Outline, "Outline", tint(kWhite, 0.26f)},
        {Tone::Rim, "Rim", tint(kWhite, 0.45f)},
        {Tone::Text, "Text", tint(kWhite, 0.90f)},
        {Tone::TextDim, "TextDim", tint(kWhite, 0.60f)},
        {Tone::Accent, "Accent", juce::Colour(kOrange)},
        {Tone::AccentGlow, "AccentGlow", tint(kOrange, 0.28f)},
        {Tone::Highlight, "Highlight", juce::Colour(kYellow)},
        {Tone::State, "State", juce::Colour(kGreen)},
        {Tone::Wave, "Wave", tint(kWhite, 0.38f)},
        {Tone::WavePlayed, "WavePlayed", tint(kWhite, 0.80f)},
    }};
    return tones;
}

std::span<const TextPair> Theme::textPairs() noexcept { return kPairs; }

juce::Colour Theme::colour(Tone tone) noexcept { return tones()[static_cast<std::size_t>(tone)].colour; }

Theme::Theme() {
    const auto load = [](const char* data, int size) {
        return juce::Typeface::createSystemTypefaceFor(data, static_cast<std::size_t>(size));
    };
    display_ = load(KmUiAssets::ArchivoBlackRegular_ttf, KmUiAssets::ArchivoBlackRegular_ttfSize);
    body_ = load(KmUiAssets::InterRegular_ttf, KmUiAssets::InterRegular_ttfSize);
    strong_ = load(KmUiAssets::InterSemiBold_ttf, KmUiAssets::InterSemiBold_ttfSize);
    mascot_ = juce::Drawable::createFromImageData(KmUiAssets::mascot_svg, static_cast<std::size_t>(KmUiAssets::mascot_svgSize));
}

juce::Font Theme::font(Face face, float size) const {
    const auto& typeface = face == Face::Display ? display_ : face == Face::Strong ? strong_ : body_;
    auto options = juce::FontOptions(typeface).withPointHeight(size);
    if (face == Face::Value) options = options.withFeatureEnabled("tnum");
    return juce::Font(options);
}

float Theme::widthOf(const juce::Font& font, const juce::String& text) {
    return juce::GlyphArrangement::getStringWidth(font, text);
}

void Theme::text(juce::Graphics& g, const juce::Component& owner, const juce::String& s, juce::Rectangle<float> area,
                 Face face, float size, Tone ink, Tone paper, juce::Justification where) const {
    const auto f = font(face, size);
    if (onText) {
        const float width = widthOf(f, s);
        // Capitals and digits are about 0.73 of the em square high.
        const auto box = where.appliedToRectangle(juce::Rectangle<float>(width, 0.73f * size), area);
        onText({&owner, s, area, box, paper, ink});
    }
    g.setColour(colour(ink));
    g.setFont(f);
    g.drawText(s, area, where, true);
}

float Theme::paragraph(juce::Graphics& g, const juce::Component& owner, const juce::String& s,
                       juce::Rectangle<float> area, Face face, float size, float lineHeight, Tone ink, Tone paper) const {
    const auto f = font(face, size);
    const auto words = juce::StringArray::fromTokens(s, " ", "");
    const float top = area.getY();
    juce::String line;
    for (int i = 0; i <= words.size(); ++i) {
        const auto longer = i < words.size() ? (line.isEmpty() ? words[i] : line + " " + words[i]) : juce::String();
        if (i < words.size() && widthOf(f, longer) <= area.getWidth()) {
            line = longer;
            continue;
        }
        if (line.isNotEmpty()) {
            // No room for another line after this one: the rest goes on this one and ends in dots.
            const bool last = area.getHeight() < 2.0f * lineHeight && i < words.size();
            text(g, owner, last ? line + "..." : line, area.removeFromTop(lineHeight), face, size, ink, paper);
            if (last) break;
        }
        line = i < words.size() ? words[i] : juce::String();
    }
    return area.getY() - top;
}

void Theme::card(juce::Graphics& g, juce::Rectangle<float> r, Tone fill, Tone line, float width) {
    g.setColour(colour(fill));
    g.fillRoundedRectangle(r.reduced(0.5f * width), kCorner);
    g.setColour(colour(line));
    g.drawRoundedRectangle(r.reduced(0.5f * width), kCorner, width);
}

void Theme::mascot(juce::Graphics& g, juce::Rectangle<float> area) const {
    if (mascot_ != nullptr) mascot_->drawWithin(g, area, juce::RectanglePlacement::centred, 1.0f);
}

} // namespace km::ui
