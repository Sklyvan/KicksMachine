#pragma once
// The components of the window (P7-UI-003, BRIEF 12), native JUCE, drawn from a ViewState. No mouse and no
// host yet: P7-UI-004 on adds them to these same classes. Nothing here has a timer.

#include "ui/View.h"
#include "ui/ViewState.h"

namespace km::ui {

inline constexpr std::size_t kBlocksPerCard = 9; ///< on a layer card; what is more is behind "n more"

/// The whole window. Default size 960 x 620.
class MainView final : public View {
public:
    static constexpr int kWidth = 960, kHeight = 620;

    MainView(const Theme&, ViewState);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    ViewState state_;
    juce::Component* header_ = nullptr;
    juce::Component* display_ = nullptr;
    juce::Component* panel_ = nullptr;
    juce::Component* layers_ = nullptr;
    juce::Component* browser_ = nullptr;
    juce::Component* macros_ = nullptr;
};

} // namespace km::ui
