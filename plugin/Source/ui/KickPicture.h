#pragma once
// What the centre display shows of a kick (P7-UI-003, P7-UI-005): waveform, pitch curve, boundaries.
// No JUCE. Allocates: never on the audio thread. The functions that render take their time: the plugin only
// uses the one that gets the samples, see KickSource.h.

#include "engine/Preset.h"

#include <cstddef>
#include <vector>

namespace km::ui {

struct PitchPoint {
    double ms = 0.0;
    double hz = 0.0;
};

/// The pitch of one layer over time, and the sweep that its nodes stand for.
struct PitchLine {
    std::vector<PitchPoint> points;
    double sweepSemitones = 0.0, sweepMs = 0.0, noteHz = 0.0;
};

struct KickPicture {
    int note = 0;
    double lengthMs = 0.0;
    std::vector<float> low, high; ///< smallest and largest sample of each column, over the whole length
    /// First the layer that carries the note: the tail, else the punch, else the rumble. Then the punch, over
    /// its own length, when it moves in another way. Empty when none of them sounds.
    std::vector<PitchLine> pitch;
    /// Where the click ends and where the punch ends, with its last hit, in ms, from the envelopes of the layers (D-682).
    /// Equal to the start of their section when the kick has no such layer. tokEnd <= punchEnd <= length.
    double tokEndMs = 0.0, punchEndMs = 0.0;
};

/// The picture of a finished render of these values (macros applied). columns: at least 1.
KickPicture pictureOf(const engine::ParamValues& effective, int note, double bpm, std::size_t columns, const float* samples,
                      std::size_t frames, double sampleRate);
/// Renders them first, at 48 kHz.
KickPicture pictureOf(const engine::ParamValues& effective, int note, double bpm, std::size_t columns);
/// The kick of a preset with its macros applied.
KickPicture pictureOf(const engine::Preset& preset, int note, double bpm, std::size_t columns);

} // namespace km::ui
