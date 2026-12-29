#include "ui/KickDisplay.h"

#include "engine/TempoTime.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace km::ui {

using juce::Graphics;
using juce::Justification;
using juce::Path;
using juce::Rectangle;
using juce::String;

namespace {
juce::Colour c(Tone t) { return Theme::colour(t); }
} // namespace

KickPlot::KickPlot(const Theme& theme) : View(theme, "Kick") {
    setInterceptsMouseClicks(false, false);
}

void KickPlot::show(KickPicture kick, std::optional<double> playheadMs) {
    kick_ = std::move(kick);
    playheadMs_ = playheadMs;
    wave_ = {};
    repaint();
}

void KickPlot::resized() {
    plot_ = getLocalBounds().toFloat().withTrimmedLeft(46.0f).withTrimmedRight(54.0f).withTrimmedTop(28.0f).withTrimmedBottom(26.0f);
    wave_ = {};
}

std::vector<KickPlot::Mark> KickPlot::marks() const {
    std::vector<Mark> out;
    if (kick_.high.empty()) return out;
    if (kick_.tokEndMs > 0.0) out.push_back({"TOK", kick_.tokEndMs, xOf(kick_.tokEndMs)});
    if (kick_.punchEndMs > kick_.tokEndMs && kick_.lengthMs > kick_.punchEndMs) out.push_back({"PUNCH", kick_.punchEndMs, xOf(kick_.punchEndMs)});
    return out;
}

void KickPlot::paint(Graphics& g) {
    if (kick_.lengthMs <= 0.0) return; // the first kick is still being made
    if (kick_.high.empty()) {
        text(g, "This kick is too long to draw.", plot_, Face::Body, 13.0f, Tone::TextDim, Tone::Panel, Justification::centred);
        return;
    }
    drawGrid(g);
    drawWave(g);
    drawSections(g);
    if (!kick_.pitch.empty()) drawPitch(g);
    if (playheadMs_) {
        const float x = xOf(*playheadMs_);
        g.setColour(c(Tone::Window)); // yellow stands on black only, and the played wave is light
        g.fillRect(x - 3.0f, plot_.getY(), 6.0f, plot_.getHeight());
        g.setColour(c(Tone::Highlight));
        g.fillRect(x - 1.0f, plot_.getY(), 2.0f, plot_.getHeight());
    }
}

float KickPlot::xOf(double ms) const {
    return plot_.getX() + plot_.getWidth() * static_cast<float>(ms / kick_.lengthMs);
}

/// The pitch axis: logarithmic, from a little under the lowest pitch to a little over the highest.
std::pair<double, double> KickPlot::pitchRange() const {
    double low = 1.0e9, high = 0.0;
    for (const auto& line : kick_.pitch)
        for (const auto& p : line.points) low = std::min(low, p.hz), high = std::max(high, p.hz);
    return {low / 1.35, std::max(high * 1.35, 4.0 * low)};
}

float KickPlot::yOf(double hz) const {
    const auto [low, high] = pitchRange();
    return plot_.getBottom() - plot_.getHeight() * static_cast<float>(std::log(hz / low) / std::log(high / low));
}

void KickPlot::drawGrid(Graphics& g) const {
    const float width = plot_.getWidth();
    const double length = kick_.lengthMs;
    double step = 10.0;
    for (const double s : {20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0})
        if (static_cast<float>(step / length) * width < 60.0f) step = s;
    for (double t = 0.0; t <= length; t += step) {
        const float x = xOf(t);
        g.setColour(c(Tone::Track));
        g.fillRect(x, plot_.getBottom(), 1.0f, 4.0f);
        if (x + 25.0f > static_cast<float>(getWidth()) - 34.0f) continue; // room for the unit
        text(g, String(juce::roundToInt(t)), {x - 25.0f, plot_.getBottom() + 4.0f, 50.0f, 16.0f}, Face::Value, 11.0f, Tone::TextDim,
             Tone::Panel, Justification::centred);
    }
    text(g, "ms", {static_cast<float>(getWidth()) - 32.0f, plot_.getBottom() + 4.0f, 22.0f, 16.0f}, Face::Body, 11.0f,
         Tone::TextDim, Tone::Panel, Justification::centredRight);
    const auto [low, high] = pitchRange();
    for (const double hz : {20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0}) {
        if (hz < low * 1.1 || hz > high / 1.1) continue;
        const float y = yOf(hz);
        g.setColour(c(Tone::Track));
        g.fillRect(plot_.getX(), y - 0.5f, width, 1.0f);
        text(g, hz < 1000.0 ? String(juce::roundToInt(hz)) : String(juce::roundToInt(0.001 * hz)) + "k", {plot_.getRight() + 6.0f, y - 8.0f, 24.0f, 16.0f},
             Face::Value, 11.0f, Tone::Accent, Tone::Panel);
    }
    text(g, "Hz", {plot_.getRight() + 6.0f, plot_.getY() - 20.0f, 24.0f, 16.0f}, Face::Body, 11.0f, Tone::Accent, Tone::Panel);
}

/// The shape of the waveform in the pixels of the screen, one byte each: the whole display as an image would
/// hold eight times as much memory (D-688).
void KickPlot::makeWave(float scale) {
    ++wavesDrawn_;
    waveScale_ = scale;
    const auto area = plot_.getSmallestIntegerContainer().toFloat() * scale;
    wave_ = juce::Image(juce::Image::SingleChannel, juce::roundToInt(std::ceil(area.getWidth())), juce::roundToInt(std::ceil(area.getHeight())), true,
                        juce::SoftwareImageType());
    Graphics g(wave_);
    g.addTransform(juce::AffineTransform::translation(-area.getX() / scale, -area.getY() / scale).scaled(scale));

    float peak = 1.0e-6f;
    for (std::size_t i = 0; i < kick_.high.size(); ++i) peak = std::max({peak, kick_.high[i], -kick_.low[i]});
    const float middle = plot_.getCentreY();
    const float gain = 0.47f * plot_.getHeight() / peak;
    const auto x = [&](std::size_t i) {
        return plot_.getX() + plot_.getWidth() * (static_cast<float>(i) + 0.5f) / static_cast<float>(kick_.high.size());
    };
    // Filled in strips that end between two pixels. The table of a path has room for the edges of its fullest
    // line of pixels in every line: with a loud tail over the whole width several MB for a moment (D-688).
    constexpr int kStrip = 48; // pixels of the screen
    const std::size_t count = kick_.high.size();
    const auto column = [&](float at) { return (at - plot_.getX()) / plot_.getWidth() * static_cast<float>(count) - 0.5f; };
    // The outline at any place: from the zero line at both ends of the plot, straight between two columns.
    const auto level = [&](const std::vector<float>& values, float sign, float at) {
        const auto of = [&](std::ptrdiff_t k) {
            return k < 0 || k >= static_cast<std::ptrdiff_t>(count) ? 0.0f : sign * std::max(sign * values[static_cast<std::size_t>(k)], 0.0f);
        };
        const float place = column(at);
        const auto left = static_cast<std::ptrdiff_t>(std::floor(place));
        float part = place - static_cast<float>(left);
        if (left < 0) part = juce::jlimit(0.0f, 1.0f, 2.0f * place + 1.0f); // half a column wide, as at the end
        else if (left + 1 >= static_cast<std::ptrdiff_t>(count)) part = juce::jlimit(0.0f, 1.0f, 2.0f * part);
        return middle - gain * (of(left) + part * (of(left + 1) - of(left)));
    };
    g.setColour(juce::Colours::white);
    for (int pixel = 0; pixel < wave_.getWidth(); pixel += kStrip) {
        const float from = std::max((area.getX() + static_cast<float>(pixel)) / scale, plot_.getX());
        const float to = std::min((area.getX() + static_cast<float>(pixel + kStrip)) / scale, plot_.getRight());
        if (to <= from) continue;
        const auto first = static_cast<std::size_t>(std::max(std::floor(column(from)) + 1.0f, 0.0f));
        std::size_t last = first; // the first column behind the strip
        while (last < count && x(last) < to) ++last;
        Path wave; // between the zero line and the samples
        wave.startNewSubPath(from, middle);
        wave.lineTo(from, level(kick_.high, 1.0f, from));
        for (std::size_t k = first; k < last; ++k) wave.lineTo(x(k), middle - gain * std::max(kick_.high[k], 0.0f));
        wave.lineTo(to, level(kick_.high, 1.0f, to));
        wave.lineTo(to, level(kick_.low, -1.0f, to));
        for (std::size_t k = last; k-- > first;) wave.lineTo(x(k), middle - gain * std::min(kick_.low[k], 0.0f));
        wave.lineTo(from, level(kick_.low, -1.0f, from));
        wave.closeSubPath();
        g.fillPath(wave);
    }
}

void KickPlot::drawWave(Graphics& g) {
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (wave_.isNull() || !juce::exactlyEqual(scale, waveScale_)) makeWave(scale);
    const auto corner = plot_.getSmallestIntegerContainer().getPosition().toFloat();
    const auto place = juce::AffineTransform::scale(1.0f / scale).translated(corner);
    // In strips as well: the mask becomes such a table too.
    const auto draw = [&](Rectangle<int> area) {
        constexpr int kStrip = 48;
        // They meet at multiples of 48 in the window, which are between two pixels of the screen at every
        // quarter of a scale. Within a pixel both would draw it. A host may scale the editor inside its own
        // window: what counts is the place in the editor, before that.
        int inWindow = area.getX();
        for (const juce::Component* at = this; at->getParentComponent() != nullptr && !at->isTransformed(); at = at->getParentComponent())
            inWindow += at->getX();
        for (int width = kStrip - inWindow % kStrip; !area.isEmpty(); width = kStrip) {
            const Graphics::ScopedSaveState saved(g);
            if (g.reduceClipRegion(area.removeFromLeft(width))) g.drawImageTransformed(wave_, place, true);
        }
    };
    g.setColour(c(Tone::Wave));
    draw(plot_.getSmallestIntegerContainer());
    g.fillRect(plot_.getX(), plot_.getCentreY() - 0.5f, plot_.getWidth(), 1.0f);
    if (playheadMs_) {
        g.setColour(c(Tone::WavePlayed));
        draw(plot_.withRight(xOf(*playheadMs_)).toNearestInt());
    }
}

void KickPlot::drawSections(Graphics& g) const {
    const auto& kick = kick_;
    const auto band = plot_.withY(plot_.getY() - 22.0f).withHeight(18.0f);
    const auto mark = [&](double ms, bool throughNames = true) {
        g.setColour(c(Tone::Text));
        const float x = xOf(ms);
        for (float y = throughNames ? band.getY() : plot_.getY(); y < plot_.getBottom(); y += 6.0f) g.fillRect(x - 0.5f, y, 1.0f, 3.0f);
    };
    const auto name = [&](const char* word, Rectangle<float> area, Justification where = Justification::centredLeft) {
        text(g, word, area, Face::Display, 12.0f, Tone::Text, Tone::Panel, where);
    };
    const bool tok = kick.tokEndMs > 0.0, punch = kick.punchEndMs > kick.tokEndMs, tail = kick.lengthMs > kick.punchEndMs;
    // The click lasts a few milliseconds: its name stands before the start of the kick.
    if (tok) name("TOK", band.withX(10.0f).withWidth(plot_.getX() - 14.0f), Justification::centredRight), mark(kick.tokEndMs);
    // A short punch in a narrow display: its name reaches past its end, and TAIL makes room.
    const float punchName = xOf(kick.tokEndMs) + 6.0f, tailMark = xOf(kick.punchEndMs) + 6.0f;
    const float punchEnds = punch ? punchName + std::ceil(Theme::widthOf(theme_.font(Face::Display, 12.0f), "PUNCH")) + 6.0f : 0.0f;
    if (punch) name("PUNCH", band.withX(punchName).withWidth(60.0f));
    // At the very end of the kick there is no room for a name: the mark alone shows it.
    const float tailName = std::max(tailMark, punchEnds);
    const bool fits = tailName + std::ceil(Theme::widthOf(theme_.font(Face::Display, 12.0f), "TAIL")) <= plot_.getRight();
    if (tail && (tok || punch) && fits) name("TAIL", band.withX(tailName).withWidth(60.0f));
    if (punch && tail) mark(kick.punchEndMs, fits && tailMark >= punchEnds);
}

void KickPlot::drawPitch(Graphics& g) const {
    const auto stroke = [&](const PitchLine& line, Tone t, float width) {
        Path curve;
        curve.startNewSubPath(xOf(line.points.front().ms), yOf(line.points.front().hz));
        for (const auto& p : line.points) curve.lineTo(xOf(p.ms), yOf(p.hz));
        g.setColour(c(t));
        g.strokePath(curve, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    const auto& kick = kick_;
    // The punch, when it falls in another way: thin and without nodes, under the line of the note.
    for (std::size_t i = 1; i < kick.pitch.size(); ++i) {
        stroke(kick.pitch[i], Tone::Window, 4.0f);
        stroke(kick.pitch[i], Tone::Accent, 1.25f);
    }
    const PitchLine& main = kick.pitch.front();
    stroke(main, Tone::AccentGlow, 8.0f);
    stroke(main, Tone::Window, 5.0f);
    stroke(main, Tone::Accent, 2.5f);

    const auto node = [&](double ms, double hz) {
        const auto r = Rectangle<float>(11.0f, 11.0f).withCentre({xOf(ms), yOf(hz)});
        g.setColour(c(Tone::Window));
        g.fillEllipse(r.expanded(1.5f));
        g.setColour(c(Tone::Accent));
        g.drawEllipse(r.reduced(1.25f), 2.5f);
    };
    const auto widthOf = [&](const String& s) { return std::ceil(Theme::widthOf(theme_.font(Face::Value, 11.0f), s)) + 12.0f; };
    const auto tag = [&](const String& s, Rectangle<float> r) {
        g.setColour(c(Tone::Window));
        g.fillRoundedRectangle(r, 4.0f);
        text(g, s, r.reduced(5.0f, 0.0f), Face::Value, 11.0f, Tone::Accent, Tone::Window, Justification::centred);
    };
    if (main.sweepSemitones <= 0.0) return;
    const double top = main.noteHz * std::exp2(main.sweepSemitones / 12.0);
    node(0.0, top);
    const String fall = "+" + String(juce::roundToInt(main.sweepSemitones)) + " st";
    const Rectangle<float> first(xOf(0.0) + 12.0f, yOf(top) - 8.0f, widthOf(fall), 17.0f);
    if (juce::roundToInt(main.sweepSemitones) > 0) tag(fall, first); // "+0 st" says nothing
    if (main.sweepMs < kick.lengthMs) {
        node(main.sweepMs, main.noteHz);
        const String time = String(juce::roundToInt(main.sweepMs)) + " ms";
        const float width = widthOf(time), x = xOf(main.sweepMs), y = yOf(main.noteHz);
        const float side = x + 12.0f + width > plot_.getRight() ? x - 12.0f - width : x + 12.0f;
        // Above the line; under it or behind the first tag when the two nodes are close to each other.
        Rectangle<float> second(side, y - 22.0f, width, 17.0f);
        if (second.intersects(first)) second.setY(y + 9.0f);
        if (second.intersects(first) || second.getBottom() > plot_.getBottom()) second.setPosition(first.getRight() + 6.0f, first.getY());
        tag(time, second);
    }
}

KickDisplay::KickDisplay(const Theme& theme) : View(theme, "Kick display"), plot_(add<KickPlot>()) {}

void KickDisplay::show(DisplayState state) {
    note_ = state.note;
    bpm_ = engine::quantiseBpm(state.bpm); // as the kick is made
    playing_ = state.playheadMs.has_value();
    plot_.show(std::move(state.kick), state.playheadMs);
    repaint();
}

void KickDisplay::showTempo(double bpm) {
    const String before = line();
    bpm_ = engine::quantiseBpm(bpm);
    if (line() != before) repaint(line_.getSmallestIntegerContainer());
}

String KickDisplay::line() const {
    if (plot_.kick().lengthMs <= 0.0) return {};
    return note_ + "   " + String(juce::roundToInt(bpm_)) + " BPM   " + String(juce::roundToInt(plot_.kick().lengthMs)) + " ms";
}

void KickDisplay::setLineMargins(float left, float right) {
    left_ = left;
    right_ = right;
}

void KickDisplay::resized() {
    auto area = getLocalBounds();
    line_ = area.removeFromTop(34).withTrimmedTop(8).withTrimmedBottom(2).reduced(10, 0).toFloat().withTrimmedLeft(left_).withTrimmedRight(right_);
    plot_.setBounds(area);
}

void KickDisplay::paint(Graphics& g) {
    Theme::card(g, getLocalBounds().toFloat(), Tone::Panel, playing_ ? Tone::Highlight : Tone::Outline);
    auto area = line_;
    String words = line();
    if (words.isEmpty()) return;
    if (playing_) {
        Path triangle;
        triangle.addTriangle(0.0f, 0.0f, 0.0f, 10.0f, 9.0f, 5.0f);
        g.setColour(c(Tone::Highlight));
        g.fillPath(triangle, juce::AffineTransform::translation(area.getX(), area.getCentreY() - 5.0f));
        area.removeFromLeft(15.0f);
        words = "Playing   " + words;
    }
    text(g, words, area, Face::Value, 13.0f, playing_ ? Tone::Highlight : Tone::TextDim, Tone::Panel);
}

} // namespace km::ui
