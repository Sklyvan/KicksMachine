#pragma once
// The notes an instance played last, newest first, without repeats (P4-CCH-010, D-605, D-614): what is
// rendered first when the sound changes, and what the saved state may hold.

#include "dsp/Realtime.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace km::engine {

struct RecentNotes {
    static constexpr std::size_t kMax = 12;
    std::array<std::uint8_t, kMax> notes{};
    std::size_t count = 0;

    [[nodiscard]] bool contains(std::uint8_t note) const noexcept KM_REALTIME {
        for (std::size_t i = 0; i < count; ++i)
            if (notes[i] == note) return true;
        return false;
    }
    /// At the end; false when it is full, over 127 or there already.
    bool append(std::uint8_t note) noexcept KM_REALTIME {
        if (count == kMax || note > 127 || contains(note)) return false;
        notes[count++] = note;
        return true;
    }
    friend bool operator==(const RecentNotes& a, const RecentNotes& b) noexcept {
        if (a.count != b.count) return false;
        for (std::size_t i = 0; i < a.count; ++i)
            if (a.notes[i] != b.notes[i]) return false;
        return true;
    }
};

} // namespace km::engine
