---
name: kick-style-knowledge
description: Hard-dance kick anatomy and per-style construction (BRIEF section 4) plus analysis findings. Use when designing presets, choosing DSP blocks per style, or interpreting analysis results.
---
# Kick style knowledge

Source of truth: `docs/BRIEF.md` section 4 (style tables with confidence H/M/L). Measured findings are added below after MILESTONE 2 (`docs/02_analysis_report.md`, `data/targets/<style>.json`).

## Universal anatomy
- Layers: Tok (+ optional Tick), Punch (909-style), Tail, Rumble, Bus.
- Tok 5 to 15 ms, around 100 to 200 Hz, clean, low cut.
- Punch: sine or saw with a fast pitch envelope (0.5 ms attack, about 290 ms to coarse pitch). Longer decay sounds laser-like, shorter sounds tonal. Raw punches: low cut about 60 Hz, boost 350 to 700 Hz.
- Tail pitch: starts C4 to C5, falls to F1 to C2 within 100 to 200 ms, holds on the track key. The tail is the bassline.
- Pre-distortion EQ: low cut 30 to 50 Hz, resonant boost +8 to +15 dB between 400 Hz and 1 kHz; re-add bass after distortion.
- Reprocess passes (EQ, distortion) 3 to 5 times until tonal. Reverb often before distortion. Below about 200 Hz mono.
- No randomness: phase reset on every note-on.

## Block choice by style (initial; refine after analysis)
| Style | Key blocks |
|---|---|
| Euphoric | sine punch, EQ, reprocess, repitch tail |
| Raw | triangle/sine tail, 400 to 500 Hz boost, growl band-pass lane (300 to 900 Hz), diode clip, static flanger, upward multiband |
| Gated | distorted punch, 100% wet reverb with gain lane, formant-lowered second reverb, hard clip |
| Industrial | phaser hollowing, 300 Hz cut, two distortions, wavefolder, late rumble |
| Kloenk | static saw punch, diode, bass flanger, ring mod, gated reverb tail |
| Zaag | saw or looped own-render slice, hard distortion, 15 to 20 bells, bell lane for the punch |
| Color | allpass hollowing, resonator bank in a scale, vocoder, formant shift |
| Tonal | phaser, half-sine shaper, resonator bank on the note |
| Klaplong | punch retrigger at 1/16 or 1/8 with level and pitch offset |
| Uptempo, bounce, zaag, piep | multi-osc levels via lanes, square distortion, soft clip, EQ gain LFO lane |
| Krach | sub-knock lane (bell cut 6 to 24 dB, 5 to 40 ms), long saw tail |
| Frenchcore | mid EQ, distortion, resonant sub, cut 300 Hz, soft clips |
| Downtempo | uptempo chain; tail length in beats, not ms |

## Measured findings
_To be filled after MILESTONE 2._
