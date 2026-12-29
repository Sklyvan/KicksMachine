#include "ui/Views.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace km::ui {
namespace {

using juce::Graphics;
using juce::Justification;
using juce::Path;
using juce::Rectangle;
using juce::String;

constexpr int kGap = 8;
constexpr int kMargin = 12;

juce::Colour c(Tone t) { return Theme::colour(t); }

// Icons: paths in a unit square, so they are crisp at every scale.
enum class Icon { None, Previous, Next, Down, Undo, Redo, Dice, Close, Search, Heart, Plus, DragOut };

void drawIcon(Graphics& g, Icon icon, Rectangle<float> area, Tone tone, bool filled = false) {
    Path p;
    float line = 0.13f;
    switch (icon) {
    case Icon::None: return;
    case Icon::Previous: p.startNewSubPath(0.65f, 0.2f), p.lineTo(0.35f, 0.5f), p.lineTo(0.65f, 0.8f); break;
    case Icon::Next: p.startNewSubPath(0.35f, 0.2f), p.lineTo(0.65f, 0.5f), p.lineTo(0.35f, 0.8f); break;
    case Icon::Down: p.startNewSubPath(0.2f, 0.35f), p.lineTo(0.5f, 0.65f), p.lineTo(0.8f, 0.35f); break;
    case Icon::Undo:
    case Icon::Redo:
        p.startNewSubPath(0.36f, 0.12f), p.lineTo(0.12f, 0.36f), p.lineTo(0.36f, 0.6f);
        p.startNewSubPath(0.12f, 0.36f), p.lineTo(0.62f, 0.36f);
        p.cubicTo(0.95f, 0.36f, 0.95f, 0.86f, 0.62f, 0.86f), p.lineTo(0.38f, 0.86f);
        if (icon == Icon::Redo) p.applyTransform(juce::AffineTransform::scale(-1.0f, 1.0f).translated(1.0f, 0.0f));
        break;
    case Icon::Dice:
        p.addRoundedRectangle(0.1f, 0.1f, 0.8f, 0.8f, 0.16f);
        for (const float at : {0.32f, 0.5f, 0.68f}) p.addEllipse(at - 0.02f, at - 0.02f, 0.04f, 0.04f);
        break;
    case Icon::Close:
        p.startNewSubPath(0.2f, 0.2f), p.lineTo(0.8f, 0.8f);
        p.startNewSubPath(0.8f, 0.2f), p.lineTo(0.2f, 0.8f);
        break;
    case Icon::Search:
        p.addEllipse(0.12f, 0.12f, 0.5f, 0.5f);
        p.startNewSubPath(0.55f, 0.55f), p.lineTo(0.88f, 0.88f);
        break;
    case Icon::Heart:
        p.startNewSubPath(0.5f, 0.88f);
        p.cubicTo(-0.15f, 0.45f, 0.2f, -0.05f, 0.5f, 0.3f);
        p.cubicTo(0.8f, -0.05f, 1.15f, 0.45f, 0.5f, 0.88f);
        p.closeSubPath();
        line = 0.11f;
        break;
    case Icon::DragOut: // an arrow that leaves a tray
        p.startNewSubPath(0.12f, 0.5f), p.lineTo(0.12f, 0.88f), p.lineTo(0.88f, 0.88f), p.lineTo(0.88f, 0.5f);
        p.startNewSubPath(0.5f, 0.64f), p.lineTo(0.5f, 0.1f);
        p.startNewSubPath(0.28f, 0.32f), p.lineTo(0.5f, 0.1f), p.lineTo(0.72f, 0.32f);
        break;
    case Icon::Plus:
        p.startNewSubPath(0.5f, 0.2f), p.lineTo(0.5f, 0.8f);
        p.startNewSubPath(0.2f, 0.5f), p.lineTo(0.8f, 0.5f);
        break;
    }
    const auto place = juce::AffineTransform::scale(area.getWidth(), area.getHeight()).translated(area.getX(), area.getY());
    g.setColour(c(tone));
    if (filled) g.fillPath(p, place);
    g.strokePath(p, juce::PathStrokeType(line * area.getWidth(), juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                 place);
}

Rectangle<float> square(Rectangle<float> area, float side) { return area.withSizeKeepingCentre(side, side); }

/// On: a full green dot. Off: an empty ring.
void drawDot(Graphics& g, Rectangle<float> area, bool on) {
    g.setColour(c(on ? Tone::State : Tone::Rim));
    if (on) g.fillEllipse(area);
    else g.drawEllipse(area.reduced(0.75f), 1.5f);
}

/// A button with a word, an icon or both.
class Button final : public View {
public:
    struct Look {
        String word;
        Icon icon = Icon::None;
        bool enabled = true;
        bool active = false; ///< filled with the accent
        bool frame = true;
        bool iconAfter = false;
    };
    Button(const Theme& theme, const String& title, Look look) : View(theme, title), look_(std::move(look)) {}

    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat();
        const Tone paper = look_.active ? Tone::Accent : Tone::Raised;
        const Tone ink = look_.active ? Tone::Window : look_.enabled ? Tone::Text : Tone::Rim;
        if (look_.frame) Theme::card(g, area, paper, look_.active ? Tone::Accent : look_.enabled ? Tone::Rim : Tone::Outline);
        if (look_.word.isEmpty()) {
            drawIcon(g, look_.icon, square(area, 14.0f), ink);
            return;
        }
        area = area.reduced(9.0f, 0.0f);
        if (look_.icon != Icon::None) {
            drawIcon(g, look_.icon, square(look_.iconAfter ? area.removeFromRight(12.0f) : area.removeFromLeft(16.0f),
                                           look_.iconAfter ? 11.0f : 15.0f), ink);
            look_.iconAfter ? area.removeFromRight(4.0f) : area.removeFromLeft(6.0f);
        }
        text(g, look_.word, area, Face::Strong, 13.0f, ink, paper,
             look_.icon == Icon::None ? Justification::centred : Justification::centredLeft);
    }

private:
    Look look_;
};

class Mascot final : public View {
public:
    explicit Mascot(const Theme& theme) : View(theme, "Mascot") {}
    void paint(Graphics& g) override { theme_.mascot(g, getLocalBounds().toFloat()); }
};

/// The preset that is loaded, with the arrows to its neighbours. Opens the browser.
class PresetField final : public View {
public:
    PresetField(const Theme& theme, const HeaderState& state, bool open) : View(theme, "Preset"), state_(state), open_(open) {
        previous_ = &add<Button>("Previous preset", Button::Look{{}, Icon::Previous, true, false, false});
        next_ = &add<Button>("Next preset", Button::Look{{}, Icon::Next, true, false, false});
    }
    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat();
        Theme::card(g, area, Tone::Raised, open_ ? Tone::Accent : Tone::Rim);
        area = area.reduced(26.0f, 0.0f);
        drawIcon(g, Icon::Down, square(area.removeFromRight(14.0f), 12.0f), open_ ? Tone::Accent : Tone::Text);
        area = area.reduced(4.0f, 5.0f);
        text(g, state_.preset, area.removeFromTop(18.0f), Face::Display, 14.0f, Tone::Text, Tone::Raised);
        text(g, state_.style, area, Face::Body, 11.0f, Tone::TextDim, Tone::Raised);
    }
    void resized() override {
        auto area = getLocalBounds().reduced(3);
        previous_->setBounds(area.removeFromLeft(24));
        next_->setBounds(area.removeFromRight(24));
    }

private:
    const HeaderState& state_;
    bool open_;
    juce::Component* previous_;
    juce::Component* next_;
};

/// A small caption over a value.
class Readout final : public View {
public:
    enum class Kind { Status, Cpu };
    Readout(const Theme& theme, const String& title, const HeaderState& state, Kind kind)
        : View(theme, title), state_(state), kind_(kind) {}
    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat().reduced(0.0f, 5.0f);
        text(g, kind_ == Kind::Cpu ? "CPU" : "Render", area.removeFromTop(16.0f), Face::Body, 11.0f, Tone::TextDim, Tone::Window);
        if (kind_ == Kind::Cpu) {
            text(g, String(state_.cpuPercent, 1) + "%", area, Face::Value, 13.0f, Tone::Text, Tone::Window);
            return;
        }
        const bool ready = state_.status == RenderStatus::Ready;
        drawDot(g, square(area.removeFromLeft(8.0f), 8.0f), ready);
        area.removeFromLeft(5.0f);
        text(g, ready ? "Ready" : "Rendering", area, Face::Strong, 13.0f, ready ? Tone::State : Tone::Text, Tone::Window);
    }

private:
    const HeaderState& state_;
    Kind kind_;
};

class HeaderBar final : public View {
public:
    HeaderBar(const Theme& theme, const HeaderState& s, bool browserOpen) : View(theme, "Header") {
        preset_ = &add<PresetField>(s, browserOpen);
        roll_ = &add<Button>("Roll", Button::Look{"Roll", Icon::Dice});
        a_ = &add<Button>("Compare A", Button::Look{"A", Icon::None, true, !s.showsB});
        b_ = &add<Button>("Compare B", Button::Look{"B", Icon::None, true, s.showsB});
        undo_ = &add<Button>("Undo", Button::Look{{}, Icon::Undo, s.canUndo});
        redo_ = &add<Button>("Redo", Button::Look{{}, Icon::Redo, s.canRedo});
        quality_ = &add<Button>("Quality", Button::Look{"Quality: " + s.quality, Icon::Down, true, false, true, true});
        status_ = &add<Readout>("Render status", s, Readout::Kind::Status);
        cpu_ = &add<Readout>("CPU", s, Readout::Kind::Cpu);
    }
    void paint(Graphics& g) override {
        text(g, "KICKSMACHINE", {0.0f, 0.0f, 140.0f, static_cast<float>(getHeight())}, Face::Display, 15.0f, Tone::Text,
             Tone::Window);
    }
    void resized() override {
        auto area = getLocalBounds();
        const auto take = [&area](juce::Component* child, int width, int gap, int inset = 5) {
            child->setBounds(area.removeFromLeft(width).reduced(0, inset));
            area.removeFromLeft(gap);
        };
        area.removeFromLeft(146); // the name
        cpu_->setBounds(area.removeFromRight(52));
        area.removeFromRight(9);
        status_->setBounds(area.removeFromRight(84));
        area.removeFromRight(9);
        // What is left over goes to the name of the preset.
        const int rest = 4 * 10 + 74 + 32 + 32 + 36 + 36 + 134 + 2 * 4;
        take(preset_, area.getWidth() - rest, 10, 2);
        take(roll_, 74, 10, 7);
        take(a_, 32, 4, 7);
        take(b_, 32, 10, 7);
        take(undo_, 36, 4, 7);
        take(redo_, 36, 0, 7);
        quality_->setBounds(area.removeFromRight(134).reduced(0, 7));
    }

private:
    juce::Component *preset_, *roll_, *a_, *b_, *undo_, *redo_, *quality_, *status_, *cpu_;
};

/// The kick: waveform, pitch, sections, playhead.
class KickDisplay final : public View {
public:
    KickDisplay(const Theme& theme, const DisplayState& state) : View(theme, "Kick display"), state_(state) {
        pitch_ = &add<Button>("Pitch curve", Button::Look{"Pitch", Icon::None, true, true});
        lanes_ = &add<Button>("Automation lanes", Button::Look{"Lanes"});
        drag_ = &add<Button>("Drag the kick out as a WAV", Button::Look{"Drag WAV", Icon::DragOut});
    }

    void resized() override {
        auto top = getLocalBounds().reduced(10, 8).removeFromTop(24);
        pitch_->setBounds(top.removeFromLeft(58));
        top.removeFromLeft(4);
        lanes_->setBounds(top.removeFromLeft(58));
        drag_->setBounds(top.removeFromRight(108));
        info_ = top.reduced(14, 0).toFloat();
        plot_ = getLocalBounds().toFloat().withTrimmedLeft(46.0f).withTrimmedRight(54.0f).withTrimmedTop(62.0f).withTrimmedBottom(26.0f);
    }

    void paint(Graphics& g) override {
        const bool playing = state_.playheadMs.has_value();
        Theme::card(g, getLocalBounds().toFloat(), Tone::Panel, playing ? Tone::Highlight : Tone::Outline);
        const auto& kick = state_.kick;
        String info = state_.note + "   " + String(juce::roundToInt(state_.bpm)) + " BPM   " + String(juce::roundToInt(kick.lengthMs)) + " ms";
        auto infoArea = info_;
        if (playing) {
            Path triangle;
            triangle.addTriangle(0.0f, 0.0f, 0.0f, 10.0f, 9.0f, 5.0f);
            g.setColour(c(Tone::Highlight));
            g.fillPath(triangle, juce::AffineTransform::translation(infoArea.getX(), infoArea.getCentreY() - 5.0f));
            infoArea.removeFromLeft(15.0f);
            info = "Playing   " + info;
        }
        text(g, info, infoArea, Face::Value, 13.0f, playing ? Tone::Highlight : Tone::TextDim, Tone::Panel);
        if (kick.high.empty() || kick.lengthMs <= 0.0) return;
        drawGrid(g);
        drawWave(g);
        drawSections(g);
        if (!kick.pitch.empty()) drawPitch(g);
        if (playing) {
            const float x = xOf(*state_.playheadMs);
            g.setColour(c(Tone::Window)); // yellow stands on black only, and the played wave is light
            g.fillRect(x - 3.0f, plot_.getY(), 6.0f, plot_.getHeight());
            g.setColour(c(Tone::Highlight));
            g.fillRect(x - 1.0f, plot_.getY(), 2.0f, plot_.getHeight());
        }
    }

private:
    [[nodiscard]] float xOf(double ms) const {
        return plot_.getX() + plot_.getWidth() * static_cast<float>(ms / state_.kick.lengthMs);
    }
    /// The pitch axis: logarithmic, from a little under the lowest pitch to a little over the highest.
    [[nodiscard]] std::pair<double, double> pitchRange() const {
        double low = 1.0e9, high = 0.0;
        for (const auto& line : state_.kick.pitch)
            for (const auto& p : line.points) low = std::min(low, p.hz), high = std::max(high, p.hz);
        return {low / 1.35, std::max(high * 1.35, 4.0 * low)};
    }
    [[nodiscard]] float yOf(double hz) const {
        const auto [low, high] = pitchRange();
        return plot_.getBottom() - plot_.getHeight() * static_cast<float>(std::log(hz / low) / std::log(high / low));
    }

    void drawGrid(Graphics& g) const {
        const float width = plot_.getWidth();
        const double length = state_.kick.lengthMs;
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

    void drawWave(Graphics& g) const {
        const auto& kick = state_.kick;
        float peak = 1.0e-6f;
        for (std::size_t i = 0; i < kick.high.size(); ++i) peak = std::max({peak, kick.high[i], -kick.low[i]});
        const float middle = plot_.getCentreY();
        const float gain = 0.47f * plot_.getHeight() / peak;
        const auto x = [&](std::size_t i) {
            return plot_.getX() + plot_.getWidth() * (static_cast<float>(i) + 0.5f) / static_cast<float>(kick.high.size());
        };
        Path wave; // between the zero line and the samples
        wave.startNewSubPath(plot_.getX(), middle);
        for (std::size_t i = 0; i < kick.high.size(); ++i) wave.lineTo(x(i), middle - gain * std::max(kick.high[i], 0.0f));
        wave.lineTo(plot_.getRight(), middle);
        for (std::size_t i = kick.low.size(); i-- > 0;) wave.lineTo(x(i), middle - gain * std::min(kick.low[i], 0.0f));
        wave.closeSubPath();
        g.setColour(c(Tone::Wave));
        g.fillPath(wave);
        g.fillRect(plot_.getX(), middle - 0.5f, plot_.getWidth(), 1.0f);
        if (state_.playheadMs) {
            const Graphics::ScopedSaveState saved(g);
            g.reduceClipRegion(plot_.withRight(xOf(*state_.playheadMs)).toNearestInt());
            g.setColour(c(Tone::WavePlayed));
            g.fillPath(wave);
        }
    }

    void drawSections(Graphics& g) const {
        const auto& kick = state_.kick;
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
        if (tail && (tok || punch)) name("TAIL", band.withX(std::max(tailMark, punchEnds)).withWidth(60.0f));
        if (punch && tail) mark(kick.punchEndMs, tailMark >= punchEnds);
    }

    void drawPitch(Graphics& g) const {
        const auto stroke = [&](const PitchLine& line, Tone t, float width) {
            Path curve;
            curve.startNewSubPath(xOf(line.points.front().ms), yOf(line.points.front().hz));
            for (const auto& p : line.points) curve.lineTo(xOf(p.ms), yOf(p.hz));
            g.setColour(c(t));
            g.strokePath(curve, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        const auto& kick = state_.kick;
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
        const auto tag = [&](const String& s, float x, float y) {
            const auto f = theme_.font(Face::Value, 11.0f);
            const auto r = Rectangle<float>(x, y, std::ceil(Theme::widthOf(f, s)) + 12.0f, 17.0f);
            g.setColour(c(Tone::Window));
            g.fillRoundedRectangle(r, 4.0f);
            text(g, s, r.reduced(5.0f, 0.0f), Face::Value, 11.0f, Tone::Accent, Tone::Window, Justification::centred);
        };
        if (main.sweepSemitones <= 0.0) return;
        const double top = main.noteHz * std::exp2(main.sweepSemitones / 12.0);
        node(0.0, top);
        tag("+" + String(juce::roundToInt(main.sweepSemitones)) + " st", xOf(0.0) + 12.0f, yOf(top) - 8.0f);
        if (main.sweepMs < kick.lengthMs) {
            node(main.sweepMs, main.noteHz);
            tag(String(juce::roundToInt(main.sweepMs)) + " ms", xOf(main.sweepMs) + (main.sweepMs > 0.85 * kick.lengthMs ? -62.0f : 12.0f),
                yOf(main.noteHz) - 22.0f);
        }
    }

    const DisplayState& state_;
    juce::Component *pitch_, *lanes_, *drag_;
    Rectangle<float> info_, plot_;
};

class BlockChip final : public View {
public:
    BlockChip(const Theme& theme, const BlockItem& item, bool open)
        : View(theme, item.name + (item.on ? ", on" : ", off")), item_(item), open_(open) {}
    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat();
        g.setColour(c(Tone::Raised));
        if (item_.on || open_) g.fillRoundedRectangle(area, 4.0f);
        if (open_) {
            g.setColour(c(Tone::Highlight));
            g.drawRoundedRectangle(area.reduced(1.0f), 4.0f, 2.0f);
        }
        area = area.withTrimmedLeft(6.0f).withTrimmedRight(3.0f);
        drawDot(g, square(area.removeFromLeft(8.0f), 8.0f), item_.on);
        area.removeFromLeft(4.0f);
        text(g, item_.name, area, Face::Body, 12.0f, item_.on ? Tone::Text : Tone::TextDim,
             item_.on || open_ ? Tone::Raised : Tone::Panel);
    }

private:
    const BlockItem& item_;
    bool open_;
};

/// "+ Add", or how many blocks have no room.
class AddChip final : public View {
public:
    AddChip(const Theme& theme, int hidden) : View(theme, hidden > 0 ? "More blocks" : "Add a block"), hidden_(hidden) {}
    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat().withTrimmedLeft(6.0f).withTrimmedRight(3.0f);
        if (hidden_ == 0) drawIcon(g, Icon::Plus, square(area.removeFromLeft(8.0f), 11.0f), Tone::TextDim);
        if (hidden_ == 0) area.removeFromLeft(4.0f);
        text(g, hidden_ > 0 ? String(hidden_) + " more" : String("Add"), area, Face::Body, 12.0f, Tone::TextDim, Tone::Panel);
    }

private:
    int hidden_;
};

class LayerCard final : public View {
public:
    LayerCard(const Theme& theme, const LayerState& state, const String& openBlock, int rows)
        : View(theme, state.name + " layer"), state_(state), rows_(rows) {
        const std::size_t shown = std::min(state.blocks.size(), kBlocksPerCard);
        for (std::size_t i = 0; i < shown; ++i) {
            const bool open = openBlock.isNotEmpty() && state.blocks[i].id == openBlock;
            selected_ = selected_ || open;
            chips_.push_back(&add<BlockChip>(state.blocks[i], open));
        }
        chips_.push_back(&add<AddChip>(static_cast<int>(state.blocks.size() - shown)));
    }
    void paint(Graphics& g) override {
        const bool on = state_.level.isNotEmpty();
        auto area = getLocalBounds().toFloat();
        Theme::card(g, area, Tone::Panel, selected_ ? Tone::Accent : Tone::Outline, selected_ ? Theme::kStrongLine : Theme::kCardLine);
        area = area.reduced(12.0f, 7.0f).removeFromTop(22.0f);
        text(g, on ? state_.level : String("Off"), area.removeFromRight(62.0f), Face::Value, 12.0f, Tone::TextDim, Tone::Panel,
             Justification::centredRight);
        text(g, state_.name.toUpperCase(), area, Face::Display, 14.0f, selected_ ? Tone::Accent : on ? Tone::Text : Tone::TextDim,
             Tone::Panel);
    }
    void resized() override {
        const auto area = getLocalBounds().reduced(7, 0).withTrimmedTop(34).withTrimmedBottom(7);
        const int width = (area.getWidth() - 4) / 2;
        const float pitch = static_cast<float>(area.getHeight()) / static_cast<float>(rows_);
        for (std::size_t i = 0; i < chips_.size(); ++i) {
            const int row = static_cast<int>(i) / 2, column = static_cast<int>(i) % 2;
            chips_[i]->setBounds(area.getX() + column * (width + 4), area.getY() + juce::roundToInt(pitch * static_cast<float>(row)),
                                 width, juce::roundToInt(pitch) - 3);
        }
    }

private:
    const LayerState& state_;
    int rows_;
    bool selected_ = false;
    std::vector<juce::Component*> chips_;
};

class LayerStrip final : public View {
public:
    LayerStrip(const Theme& theme, const std::array<LayerState, 5>& layers, const String& openBlock) : View(theme, "Layers") {
        for (const auto& layer : layers) cards_.push_back(&add<LayerCard>(layer, openBlock, rowsFor(layers)));
    }
    /// Three rows of blocks, and more only for a kick that has more: the space goes to the waveform.
    static int rowsFor(const std::array<LayerState, 5>& layers) {
        std::size_t most = 0;
        for (const auto& layer : layers) most = std::max(most, std::min(layer.blocks.size(), kBlocksPerCard));
        return std::max(3, static_cast<int>(most) / 2 + 1); // with a place for "Add"
    }
    static int heightFor(const std::array<LayerState, 5>& layers) { return 41 + 26 * rowsFor(layers); }
    void resized() override {
        const int n = static_cast<int>(cards_.size());
        const int width = getWidth() + kGap;
        for (int i = 0; i < n; ++i)
            cards_[static_cast<std::size_t>(i)]->setBounds(i * width / n, 0, (i + 1) * width / n - i * width / n - kGap, getHeight());
    }

private:
    std::vector<juce::Component*> cards_;
};

class MacroKnob final : public View {
public:
    MacroKnob(const Theme& theme, const MacroState& state, int number)
        : View(theme, "Macro " + String(number) + ": " + state.name), state_(state), number_(number) {}
    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat();
        const auto words = area.removeFromBottom(20.0f);
        const auto knob = square(area.withTrimmedTop(4.0f), 96.0f);
        const auto centre = knob.getCentre();
        const float radius = 0.5f * knob.getWidth() - 5.0f;
        constexpr float from = -0.75f * std::numbers::pi_v<float>, to = -from;
        const float at = from + (to - from) * state_.value;
        const auto arc = [&](float a, float b, Tone tone, float width) {
            Path p;
            p.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, a, b, true);
            g.setColour(c(tone));
            g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        arc(from, to, Tone::Track, 6.0f);
        if (state_.value > 0.0f) {
            arc(from, at, Tone::AccentGlow, 10.0f);
            arc(from, at, Tone::Accent, 6.0f);
        }
        const auto face = Rectangle<float>(70.0f, 70.0f).withCentre(centre);
        g.setColour(c(Tone::Raised));
        g.fillEllipse(face);
        g.setColour(c(Tone::Rim));
        g.drawEllipse(face.reduced(1.0f), 2.0f);
        const auto tip = centre.getPointOnCircumference(32.0f, at), foot = centre.getPointOnCircumference(24.0f, at);
        g.setColour(c(Tone::Text));
        Path pointer;
        pointer.startNewSubPath(foot);
        pointer.lineTo(tip);
        g.strokePath(pointer, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        text(g, String(juce::roundToInt(100.0f * state_.value)), Rectangle<float>(40.0f, 22.0f).withCentre(centre), Face::Value, 17.0f, Tone::Text,
             Tone::Raised, Justification::centred);
        // The number links the knob to the "M2" in a block's panel.
        const float nameWidth = Theme::widthOf(theme_.font(Face::Strong, 14.0f), state_.name);
        const float numberWidth = Theme::widthOf(theme_.font(Face::Value, 12.0f), "M" + String(number_));
        auto line = words.withSizeKeepingCentre(std::ceil(nameWidth + numberWidth) + 9.0f, words.getHeight());
        text(g, "M" + String(number_), line.removeFromLeft(std::ceil(numberWidth) + 1.0f), Face::Value, 12.0f, Tone::TextDim, Tone::Panel);
        text(g, state_.name, line.withTrimmedLeft(6.0f), Face::Strong, 14.0f, Tone::Text, Tone::Panel);
    }

private:
    const MacroState& state_;
    int number_;
};

class MacroRow final : public View {
public:
    MacroRow(const Theme& theme, const std::vector<MacroState>& macros) : View(theme, "Macros") {
        for (std::size_t i = 0; i < macros.size(); ++i) knobs_.push_back(&add<MacroKnob>(macros[i], static_cast<int>(i) + 1));
    }
    void paint(Graphics& g) override { Theme::card(g, getLocalBounds().toFloat(), Tone::Panel, Tone::Outline); }
    void resized() override {
        if (knobs_.empty()) return;
        const auto area = getLocalBounds().reduced(8, 6);
        const int n = static_cast<int>(knobs_.size());
        for (int i = 0; i < n; ++i) {
            const int x = i * area.getWidth() / n;
            knobs_[static_cast<std::size_t>(i)]->setBounds(area.getX() + x, area.getY(), (i + 1) * area.getWidth() / n - x, area.getHeight());
        }
    }

private:
    std::vector<juce::Component*> knobs_;
};

class ParamLine final : public View {
public:
    ParamLine(const Theme& theme, const ParamRow& row) : View(theme, row.name + ": " + row.value), row_(row) {}
    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat();
        text(g, row_.name, area.removeFromLeft(114.0f), Face::Body, 12.0f, Tone::Text, Tone::Panel);
        const auto macro = area.removeFromLeft(24.0f);
        if (row_.macro > 0) text(g, "M" + String(row_.macro), macro, Face::Value, 12.0f, Tone::Highlight, Tone::Panel);
        if (row_.kind != ParamRow::Kind::Slider) {
            const auto field = area.reduced(0.0f, 1.0f);
            g.setColour(c(Tone::Raised));
            g.fillRoundedRectangle(field, 4.0f);
            auto inside = field.reduced(8.0f, 0.0f);
            if (row_.kind == ParamRow::Kind::Choice) drawIcon(g, Icon::Down, square(inside.removeFromRight(10.0f), 10.0f), Tone::TextDim);
            text(g, row_.value, inside, Face::Strong, 12.0f, Tone::Text, Tone::Raised);
            return;
        }
        text(g, row_.value, area.removeFromRight(62.0f), Face::Value, 12.0f, row_.macro > 0 ? Tone::Highlight : Tone::Text, Tone::Panel,
             Justification::centredRight);
        const auto track = area.withTrimmedRight(4.0f).withTrimmedLeft(5.0f).withSizeKeepingCentre(area.getWidth() - 9.0f, 4.0f);
        const float x = track.getX() + track.getWidth() * row_.position;
        const float zero = row_.centred ? track.getCentreX() : track.getX();
        g.setColour(c(Tone::Track));
        g.fillRoundedRectangle(track, 2.0f);
        g.setColour(c(row_.macro > 0 ? Tone::Rim : Tone::Accent)); // a macro holds it: the knob itself does nothing
        g.fillRoundedRectangle(track.withX(std::min(x, zero)).withWidth(std::abs(x - zero)), 2.0f);
        const auto thumb = Rectangle<float>(10.0f, 10.0f).withCentre({x, track.getCentreY()});
        g.setColour(c(row_.macro > 0 ? Tone::Rim : Tone::Text));
        g.fillEllipse(thumb);
    }

private:
    const ParamRow& row_;
};

class BlockPanel final : public View {
public:
    BlockPanel(const Theme& theme, const PanelState& state) : View(theme, state.title + " parameters"), state_(state) {
        close_ = &add<Button>("Close", Button::Look{{}, Icon::Close, true, false, false});
        for (const auto& row : state.rows) rows_.push_back(&add<ParamLine>(row));
    }
    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat();
        Theme::card(g, area, Tone::Panel, Tone::Accent, Theme::kStrongLine);
        area = area.reduced(14.0f, 8.0f).removeFromTop(24.0f).withTrimmedRight(28.0f);
        drawDot(g, square(area.removeFromLeft(10.0f), 10.0f), state_.on);
        area.removeFromLeft(8.0f);
        const float width = std::ceil(Theme::widthOf(theme_.font(Face::Display, 14.0f), state_.title)) + 2.0f;
        text(g, state_.title, area.removeFromLeft(width), Face::Display, 14.0f, Tone::Text, Tone::Panel);
        g.setColour(c(Tone::Rim));
        g.fillRoundedRectangle(bar_, 2.0f);
        text(g, state_.subtitle, area.withTrimmedLeft(8.0f), Face::Body, 12.0f, Tone::TextDim, Tone::Panel);
    }
    void resized() override {
        auto area = getLocalBounds().reduced(14, 8);
        close_->setBounds(area.removeFromTop(24).removeFromRight(24));
        area.removeFromTop(4);
        // An oscillator has 18 rows: those without room are reached by scrolling.
        const int n = static_cast<int>(rows_.size());
        const int shown = std::min(n, area.getHeight() / kRowHeight);
        if (shown < n) {
            bar_ = area.removeFromRight(4).toFloat();
            area.removeFromRight(6);
            bar_.setHeight(bar_.getHeight() * static_cast<float>(shown) / static_cast<float>(n));
        }
        for (int i = 0; i < n; ++i) {
            rows_[static_cast<std::size_t>(i)]->setVisible(i < shown);
            if (i < shown) rows_[static_cast<std::size_t>(i)]->setBounds(area.removeFromTop(kRowHeight));
        }
    }

private:
    static constexpr int kRowHeight = 22;
    const PanelState& state_;
    Rectangle<float> bar_; ///< of the scroll bar; empty when every row fits
    juce::Component* close_;
    std::vector<juce::Component*> rows_;
};

class FilterLine final : public View {
public:
    FilterLine(const Theme& theme, const BrowserState::Filter& filter) : View(theme, filter.name), filter_(filter) {}
    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat();
        const Tone paper = filter_.chosen ? Tone::Raised : Tone::Panel;
        if (filter_.chosen) {
            g.setColour(c(paper));
            g.fillRoundedRectangle(area, 4.0f);
            g.setColour(c(Tone::Accent));
            g.fillRoundedRectangle(area.withWidth(3.0f), 1.5f);
        }
        area = area.reduced(10.0f, 0.0f);
        text(g, String(filter_.count), area.removeFromRight(24.0f), Face::Value, 12.0f, Tone::TextDim, paper, Justification::centredRight);
        if (filter_.style) area.removeFromLeft(14.0f);
        text(g, filter_.name, area, filter_.style ? Face::Body : Face::Strong, 13.0f, filter_.style ? Tone::TextDim : Tone::Text, paper);
    }

private:
    const BrowserState::Filter& filter_;
};

class PresetLine final : public View {
public:
    PresetLine(const Theme& theme, const BrowserState::Row& row) : View(theme, row.name), row_(row) {}
    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat();
        const Tone paper = row_.chosen ? Tone::Raised : Tone::Panel;
        if (row_.chosen) {
            g.setColour(c(paper));
            g.fillRoundedRectangle(area.reduced(1.0f), 4.0f);
            g.setColour(c(Tone::Highlight));
            g.drawRoundedRectangle(area.reduced(1.0f), 4.0f, 2.0f);
        }
        area = area.reduced(10.0f, 0.0f);
        drawIcon(g, Icon::Heart, square(area.removeFromLeft(16.0f), 14.0f), row_.favourite ? Tone::Accent : Tone::Rim, row_.favourite);
        area.removeFromLeft(10.0f);
        const auto loaded = area.removeFromRight(56.0f);
        if (row_.loaded) text(g, "Loaded", loaded, Face::Strong, 12.0f, Tone::Accent, paper);
        text(g, row_.name, area.removeFromLeft(130.0f), Face::Strong, 13.0f, Tone::Text, paper);
        text(g, row_.style, area, Face::Body, 12.0f, Tone::TextDim, paper);
    }

private:
    const BrowserState::Row& row_;
};

class SearchField final : public View {
public:
    SearchField(const Theme& theme, const String& query) : View(theme, "Search presets"), query_(query) {}
    void paint(Graphics& g) override {
        auto area = getLocalBounds().toFloat();
        Theme::card(g, area, Tone::Raised, Tone::Rim);
        area = area.reduced(9.0f, 0.0f);
        drawIcon(g, Icon::Search, square(area.removeFromLeft(14.0f), 14.0f), Tone::TextDim);
        area.removeFromLeft(7.0f);
        text(g, query_.isEmpty() ? "Search name, style, tag" : query_, area, Face::Body, 13.0f,
             query_.isEmpty() ? Tone::TextDim : Tone::Text, Tone::Raised);
    }

private:
    const String& query_;
};

class PresetBrowser final : public View {
public:
    PresetBrowser(const Theme& theme, const BrowserState& state) : View(theme, "Preset browser"), state_(state) {
        search_ = &add<SearchField>(state.query);
        close_ = &add<Button>("Close", Button::Look{{}, Icon::Close, true, false, false});
        mascot_ = &add<Mascot>();
        for (const auto& f : state.filters) filters_.push_back(&add<FilterLine>(f));
        for (const auto& r : state.rows) rows_.push_back(&add<PresetLine>(r));
    }
    void paint(Graphics& g) override {
        const auto all = getLocalBounds().toFloat();
        Theme::card(g, all, Tone::Panel, Tone::Accent, Theme::kStrongLine);
        text(g, "PRESETS", {16.0f, 10.0f, 180.0f, 30.0f}, Face::Display, 16.0f, Tone::Text, Tone::Panel);
        g.setColour(c(Tone::Outline));
        g.fillRect(212.0f, 50.0f, 1.0f, all.getHeight() - 64.0f);
        g.fillRect(detail_.getX() - 13.0f, 50.0f, 1.0f, all.getHeight() - 64.0f);

        auto area = detail_;
        area.removeFromTop(static_cast<float>(mascot_->getHeight()) + 10.0f);
        text(g, state_.title, area.removeFromTop(26.0f), Face::Display, 20.0f, Tone::Text, Tone::Panel);
        text(g, state_.tempo.isEmpty() ? state_.style : state_.style + ", " + state_.tempo, area.removeFromTop(20.0f), Face::Value, 13.0f,
             Tone::Accent, Tone::Panel);
        area.removeFromTop(6.0f);
        auto tags = area.removeFromBottom(22.0f);
        for (const auto& tag : state_.tags) {
            const float width = std::ceil(Theme::widthOf(theme_.font(Face::Body, 11.0f), tag)) + 16.0f;
            if (width > tags.getWidth()) break;
            const auto chip = tags.removeFromLeft(width);
            g.setColour(c(Tone::Raised));
            g.fillRoundedRectangle(chip.reduced(0.0f, 1.0f), 4.0f);
            text(g, tag, chip.reduced(6.0f, 0.0f), Face::Body, 11.0f, Tone::TextDim, Tone::Raised, Justification::centred);
            tags.removeFromLeft(5.0f);
        }
        area.removeFromBottom(4.0f);
        const bool verified = state_.approval == "Verified";
        text(g, state_.approval, area.removeFromBottom(18.0f), Face::Body, 12.0f, verified ? Tone::State : Tone::TextDim, Tone::Panel);
        area.removeFromBottom(8.0f);
        theme_.paragraph(g, *this, state_.description, area, Face::Body, 13.0f, 18.0f, Tone::TextDim, Tone::Panel);
    }
    void resized() override {
        auto area = getLocalBounds().reduced(14, 10);
        auto top = area.removeFromTop(30);
        close_->setBounds(top.removeFromRight(30));
        area.removeFromTop(10);
        auto left = area.removeFromLeft(188);
        area.removeFromLeft(20);
        auto right = area.removeFromRight(236);
        area.removeFromRight(24);
        search_->setBounds(area.getX(), top.getY(), area.getWidth(), 30);
        detail_ = right.toFloat();
        mascot_->setBounds(right.removeFromTop(104).withSizeKeepingCentre(104, 104));
        const auto stack = [](std::vector<juce::Component*>& lines, Rectangle<int> where, int height) {
            for (auto* line : lines) {
                line->setVisible(where.getHeight() >= height); // the rest is reached by scrolling
                if (line->isVisible()) line->setBounds(where.removeFromTop(height).withTrimmedBottom(2));
            }
        };
        stack(filters_, left, 28);
        stack(rows_, area, 36);
    }

private:
    const BrowserState& state_;
    Rectangle<float> detail_;
    juce::Component *search_, *close_, *mascot_;
    std::vector<juce::Component*> filters_, rows_;
};

} // namespace

MainView::MainView(const Theme& theme, ViewState state) : View(theme, "KicksMachine"), state_(std::move(state)) {
    setOpaque(true);
    header_ = &add<HeaderBar>(state_.header, state_.browser.has_value());
    if (state_.browser) {
        browser_ = &add<PresetBrowser>(*state_.browser);
    } else {
        display_ = &add<KickDisplay>(state_.display);
        if (state_.panel) panel_ = &add<BlockPanel>(*state_.panel);
        layers_ = &add<LayerStrip>(state_.layers, state_.panel ? state_.panel->id : String());
    }
    macros_ = &add<MacroRow>(state_.macros);
    setSize(kWidth, kHeight);
}

void MainView::paint(Graphics& g) { g.fillAll(c(Tone::Window)); }

void MainView::resized() {
    auto area = getLocalBounds().reduced(kMargin, 10);
    header_->setBounds(area.removeFromTop(48));
    area.removeFromTop(kGap);
    macros_->setBounds(area.removeFromBottom(138));
    area.removeFromBottom(kGap);
    if (browser_ != nullptr) {
        browser_->setBounds(area);
        return;
    }
    layers_->setBounds(area.removeFromBottom(LayerStrip::heightFor(state_.layers)));
    area.removeFromBottom(kGap);
    if (panel_ != nullptr) {
        panel_->setBounds(area.removeFromRight(320));
        area.removeFromRight(kGap);
    }
    display_->setBounds(area);
}

} // namespace km::ui
