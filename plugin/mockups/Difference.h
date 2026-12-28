#pragma once
// How far two pictures of the window are apart (P7-UI-003, contract row 9).

#include <juce_graphics/juce_graphics.h>

#include <algorithm>
#include <cstdlib>

namespace km::ui::mockups {

/// The worst tile of 16 x 16 pixels: the part of it in which a channel differs by more than 24 of 255.
/// 1 when the sizes differ. Tiles, because one changed word is next to nothing of a whole window.
inline double worstTile(const juce::Image& a, const juce::Image& b) {
    if (a.getBounds() != b.getBounds()) return 1.0;
    constexpr int kTile = 16;
    int worst = 0;
    for (int top = 0; top < a.getHeight(); top += kTile)
        for (int left = 0; left < a.getWidth(); left += kTile) {
            int differ = 0;
            for (int y = top; y < std::min(top + kTile, a.getHeight()); ++y)
                for (int x = left; x < std::min(left + kTile, a.getWidth()); ++x) {
                    const auto p = a.getPixelAt(x, y), q = b.getPixelAt(x, y);
                    const int d = std::max({std::abs(p.getRed() - q.getRed()), std::abs(p.getGreen() - q.getGreen()),
                                            std::abs(p.getBlue() - q.getBlue())});
                    differ += d > 24 ? 1 : 0;
                }
            worst = std::max(worst, differ);
        }
    return static_cast<double>(worst) / (kTile * kTile);
}

inline constexpr double kSameTile = 0.02; ///< up to 5 of the 256 pixels

} // namespace km::ui::mockups
