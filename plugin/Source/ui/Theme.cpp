#include "ui/Theme.h"

#include "ui/Assets.h"

namespace km::ui {

juce::Colour Theme::colour(Tone tone) noexcept { return juce::Colour(palette::kTones[static_cast<std::size_t>(tone)].argb); }

Theme::Theme() {
    const auto load = [](std::span<const unsigned char> bytes) {
        return juce::Typeface::createSystemTypefaceFor(bytes.data(), bytes.size());
    };
    display_ = load(assets::archivoBlackRegular());
    body_ = load(assets::interRegular());
    strong_ = load(assets::interSemiBold());
    mascot_ = juce::Drawable::createFromImageData(assets::mascot().data(), assets::mascot().size());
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
