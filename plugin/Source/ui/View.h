#pragma once
// What every component of the window is built on.

#include "ui/Theme.h"

#include <memory>
#include <utility>
#include <vector>

namespace km::ui {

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

} // namespace km::ui
