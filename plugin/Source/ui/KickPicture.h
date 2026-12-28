#pragma once
// What the centre display shows of a kick (P7-UI-003, later P7-UI-005): waveform, pitch curve, boundaries.
// No JUCE. Allocates and renders in reference quality: never on the audio thread, and not on the message
// thread of the plugin either.

#include "engine/Preset.h"

#include <cstddef>
#include <vector>

namespace km::ui {

struct PitchPoint {
    double ms = 0.0;
    double hz = 0.0;
    bool begins = false; ///< starts a new line: another layer has taken over
};

struct KickPicture {
    double lengthMs = 0.0;
    std::vector<float> low, high; ///< smallest and largest sample of each column, over the whole length
    std::vector<PitchPoint> pitch;
    /// Where the click ends and where the punch ends, in ms, from the envelopes of the layers (D-682).
    /// Equal to the start of their section when the kick has no such layer. tokEnd <= punchEnd <= length.
    double tokEndMs = 0.0, punchEndMs = 0.0;
    /// The sweep that the two big nodes stand for.
    double sweepSemitones = 0.0, sweepMs = 0.0, noteHz = 0.0;
};

/// The kick of a preset with its macros applied. columns: at least 1.
KickPicture pictureOf(const engine::Preset& preset, int note, double bpm, std::size_t columns);

} // namespace km::ui
