#pragma once
// The components of the window (P7-UI-003, BRIEF 12), native JUCE, drawn from a ViewState. No mouse and no
// host yet: P7-UI-004 on adds them to these same classes. Nothing here has a timer.

#include "ui/Theme.h"
#include "ui/ViewState.h"

#include <memory>
#include <vector>

namespace km::ui {

inline constexpr std::size_t kBlocksPerCard = 9; ///< on a layer card; what is more is behind "n more"

/// A component with the theme. Children live as long as their parent.
class View : public juce::Component {
public:
    explicit View(const Theme& theme, const juce::String& title) : theme_(theme) {
        setTitle(title);
        setName(title);
    }

protected:
    template <typename T, typename... Args> T& add(Args&&... args) {
        auto child = std::make_unique<T>(theme_, std::forward<Args>(args)...);
        T& ref = *child;
        addAndMakeVisible(ref);
        children_.push_back(std::move(child));
        return ref;
    }
    void text(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> area, Face face, float size, Tone ink,
              Tone paper, juce::Justification where = juce::Justification::centredLeft) const {
        theme_.text(g, *this, s, area, face, size, ink, paper, where);
    }

    const Theme& theme_;

private:
    std::vector<std::unique_ptr<juce::Component>> children_;
};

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
