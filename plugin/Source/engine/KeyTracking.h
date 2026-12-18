#pragma once
// Key tracking (BRIEF 8 "MIDI note sets tail pitch", feature P3-DSP-025). Each oscillator layer
// resolves its base note from the played note and its own settings:
//
//   base = fixedNote + keyTrack * (note - fixedNote) + 12 * octave + coarse + (fine + tune) / 100
//
// The tail tracks fully (keyTrack 1) and starts on its note; the punch tracks by default and
// carries the high start pitch in its pitch envelope; tok and tick sit on a fixed note. Uptempo
// is played on D2..A#2 while its tail sounds on D1..A#1 (Phase 2 analysis): presets set
// tail.octave = -1. Real-time safe.

#include "dsp/Realtime.h"
#include "engine/ParamValues.h"

#include <cmath>

namespace km::engine {

inline double midiNoteHz(double note) noexcept KM_REALTIME { return 440.0 * std::exp2((note - 69.0) / 12.0); }

inline double layerBaseNote(const ParamValues& v, pid::Layer l, int midiNote) noexcept KM_REALTIME {
    using S = pid::LayerSlot;
    const double fixed = v.get(pid::layer(l, S::FixedNote));
    const double kt = v.get(pid::layer(l, S::KeyTrack));
    const double octave = v.get(pid::layer(l, S::Octave));
    const double coarse = v.get(pid::layer(l, S::Coarse));
    const double fine = v.get(pid::layer(l, S::Fine));
    const double tune = v.get(pid::kTuneCents);
    return fixed + kt * (static_cast<double>(midiNote) - fixed) + 12.0 * octave + coarse + (fine + tune) / 100.0;
}

inline double layerHz(const ParamValues& v, pid::Layer l, int midiNote) noexcept KM_REALTIME {
    return midiNoteHz(layerBaseNote(v, l, midiNote));
}

} // namespace km::engine
