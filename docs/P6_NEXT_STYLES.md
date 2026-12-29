# P6: raw, euphoric and frenchcore, what is wanted and what is missing

Preparation only (29 December 2026): no preset, no engine change. Sources: BRIEF section 4, `feature_list.json` (P6-PRE-001, -008, -020), `data/targets/`, `plugin/Source/engine/Macros.cpp`, D-035, D-458, and the engine at `main` cac662d.

**In short**
- Frenchcore can start first: only the moving sub band has no way into the engine, and a macro or the Rumble layer can stand in for it.
- Euphoric needs no missing block for its basic sound.
- Raw lacks the most: two of its named blocks (upward multiband, transient shaper) only pass the sound through.
- All three need reference kicks Joan accepts. Presets made by hand from the brief and the medians failed by ear twice (D-458, D-559).

## What every row asks
- One hand-written preset and at least 3 fitted variations, 4 to 8 macros.
- Finite, bounded and DC-free on F1 to C2 (notes 29 to 36).
- Tail pitch, length in beats and spectral centroid inside the target.
- `verified` true only with library evidence. All three styles have it.
- **Blocked by plan:** each row depends on P6-FIT-003 and P6-FIT-005, both open. Without them a preset can be made, but the row can not pass.

## The three styles
| | Raw (P6-PRE-008) | Euphoric (P6-PRE-001) | Frenchcore (P6-PRE-020) |
|---|---|---|---|
| Tempo, brief | 155 to 160 and up | about 150 | about 200 |
| Tempo, library median (middle half) | 160 (155 to 160), 191 kicks | no tempo in the names | 200 (190 to 210), 83 kicks |
| Range in `Macros.cpp` | 155 to 165 | 148 to 152 | 195 to 205 |
| Library kicks | 1161 | 574 | 108 |
| Tail note, median (middle half) | 31.3 (29.2 to 33.5) | 33.8 (30.0 to 36.7) | 30.8 (28.8 to 33.0) |
| Home note to work on (proposal) | G1, 31 | A1, 33 | G1, 31 |
| Tail length, beats | 1.86 | not known, file length 0.77 s | 1.17 |
| Tail centroid | 143 Hz | 146 Hz | 345 Hz |
| Harmonics within 30 dB | 10 | 14 | 39 |
| Hard cut at the end | 71 percent | 51 percent | 89 percent |
| Side against mid, 2 to 4 kHz | -3.5 dB | -4.5 dB | -12.7 dB |
| Side against mid, 60 to 120 Hz | -26 dB | -30 dB | -34 dB |
| Joan on the preset of today | "nothing special" | "nothing special" | "sounds like Uptempo" |

## Macros
| Style | Starter set in `Macros.cpp` | In the `_01` preset | Proposal |
|---|---|---|---|
| Raw | Punch, Tail, Drive, Boost, Growl, Flange, Width | Punch, Growl, Drive, Boost, Flange | Punch, Growl, Drive, Boost, Flange, Length |
| Euphoric | Punch, Tail, Drive, Boost, Space, Click | Punch, Tail, Drive, Boost, Body | Punch, Tail, Drive, Body, Space |
| Frenchcore | Punch, Tail, Drive, Sub, Boost | Punch, Length, Drive, Sub, Boost | as it is: Sub is the resonant sub band the brief names |

- The brief names one macro only: Growl, a band-pass centre from 300 to 900 Hz.
- Width: the width stage sits after the stored kick. The accepted Uptempo presets save their width as a value, not as a macro. The same is proposed here.
- Every macro is measured at both ends before Joan hears the preset, live DC included.

## What the engine lacks
| Wanted (BRIEF) | State | For | Way without new code |
|---|---|---|---|
| Growl as a sweep inside one kick | missing: lanes move layer levels and shaper output gains only (`LevelLanes.h`) | Raw | macro or host automation. A crossfade of two bands with level lanes is an untested idea |
| Upward multiband | passed through (P3-DSP-018 open) | Raw | several bells after the shaper: louder bands, but no levelling over time |
| Transient shaper on the bus | passed through (P3-DSP-019 open) | Raw | level and decay of the punch layer |
| Automated gain of the resonant sub band | missing, the same lane limit | Frenchcore | the Rumble layer as sub, with a level lane |
| Saw or slice of the plugin's own render as a source ("resample") | the choice exists, but "wavetable" and "slice" play a sine | Euphoric | render and repitch of a layer works. Reprocess passes exist, but at high drive the extra ones are dropped in silence (D-560) |
| Reverb size and modulation | no effect (D-648) | Euphoric, macro Space | decay, damping and mix work |
| "EQ, distortion, EQ, distortion" on one layer | the second shaper group is dropped in silence at high drive, also with equalisers in between (D-560) | all three, Frenchcore most | an effect at mix 0 between the two groups keeps both, as in Zaag 02 and 03 (D-590). Aliasing and live DC then have to be measured, and an exception over a limit needs Joan's yes |

**There already:** triangle, saw and square tails, up to 3 octaves down; 20 equalisers; diode and inflator with Character; four shaper groups, enough for frenchcore's three distortions; the static flanger; soft clip on the bus; mono below an edge and width above it; tail length in beats; retrigger.

## Order proposed
1. **Frenchcore.** Smallest gap, and the comment is concrete: it must stop sounding like Uptempo. The library shows the traits: a tail of 1.2 beats, a pitch drop that can be followed in 70 percent of the kicks (raw 45, euphoric 28), and a tail centroid more than twice that of the other two styles. Against uptempo it has three times the harmonics (39 against 14 within 30 dB), a narrower range of centroids (230 to 494 Hz against 147 to 1041) and a slightly shorter tail (1.2 beats against 1.3). The rest has to come from the reference.
2. **Euphoric.** No missing block, but the comment gives no direction. A reference decides it.
3. **Raw.** Either after the multiband (P3-DSP-018), or now with bells in its place if a reference shows that this is enough.

## Needed from Joan
- For each style 2 or 3 reference kicks, kept private, as was done for zaag and uptempo.
- Later, by ear: whether raw without multiband compression is good enough.

## Not checked
- No sound was rendered for this note. The gaps are read from code and decisions, not heard.
- The proposed macros and home notes are proposals. They follow the library medians and the accepted Uptempo presets.
