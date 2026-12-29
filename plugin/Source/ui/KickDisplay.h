#pragma once
// The centre display (P7-UI-003, P7-UI-005): waveform, pitch curve and where tok and punch end. One class for
// the plugin and the mockups. The waveform is drawn when a kick is given to it and at no other time.

#include "ui/View.h"
#include "ui/ViewState.h"

#include <string>
#include <utility>
#include <vector>

namespace km::ui {

/// Everything of the kick but the line above it. The shape of the waveform is kept as an image.
class KickPlot final : public View {
public:
    /// Where a section ends.
    struct Mark {
        std::string name; ///< "TOK" or "PUNCH"
        double ms = 0.0;
        float x = 0.0f; ///< in the plot component
    };

    explicit KickPlot(const Theme&);
    void show(KickPicture, std::optional<double> playheadMs);
    [[nodiscard]] const KickPicture& kick() const noexcept { return kick_; }
    /// The marks as they are drawn, at the present size.
    [[nodiscard]] std::vector<Mark> marks() const;
    [[nodiscard]] juce::Rectangle<float> plot() const noexcept { return plot_; } ///< start to end of the kick
    [[nodiscard]] int wavesDrawn() const noexcept { return wavesDrawn_; } ///< for the checks

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    [[nodiscard]] float xOf(double ms) const;
    [[nodiscard]] std::pair<double, double> pitchRange() const; ///< Hz, lowest and highest of the axis
    [[nodiscard]] float yOf(double hz) const;
    void drawGrid(juce::Graphics&) const;
    void makeWave(float scale);
    void drawWave(juce::Graphics&);
    void drawSections(juce::Graphics&) const;
    void drawPitch(juce::Graphics&) const;

    KickPicture kick_;
    std::optional<double> playheadMs_;
    juce::Rectangle<float> plot_;
    juce::Image wave_; ///< empty until it is drawn
    float waveScale_ = 1.0f; ///< pixels of the screen for one of the window
    int wavesDrawn_ = 0;
};

class KickDisplay : public View {
public:
    explicit KickDisplay(const Theme&);
    void show(DisplayState);
    /// The tempo of the host, when it changes and the kick does not.
    void showTempo(double bpm);
    [[nodiscard]] const KickPlot& plot() const noexcept { return plot_; }
    [[nodiscard]] juce::String line() const; ///< note, tempo and length; empty before the first kick

    void paint(juce::Graphics&) override;
    void resized() override;

protected:
    /// Room beside the line.
    void setLineMargins(float left, float right);

private:
    KickPlot& plot_;
    juce::String note_;
    double bpm_ = 0.0;
    bool playing_ = false;
    juce::Rectangle<float> line_;
    float left_ = 0.0f, right_ = 0.0f;
};

} // namespace km::ui
