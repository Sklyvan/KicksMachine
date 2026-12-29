# Contract: ten bundled Uptempo presets (exceptions: 02 to 08 accepted by Joan, D-661; 09 to 11 on 29 December 2026, D-666)

Joan accepted seven Uptempo kicks by ear on 26 December 2026 ("awesome and perfectly usable"). They heard the live render at the home note with the accepted side below. The decision ids are D-658 to D-669. Three more kicks, 09 to 11, have their own section at the end.

| Draft | Home note | High-pass of the accepted side | Linear side gain | `widener.freq` | `widener.width` | `widener.lowBypass` |
|---|---|---|---|---|---|---|
| uptempo_02 | 29 | 14000 | 1.38 | 16000 | 1.447 | 500 |
| uptempo_03 | 29 | 5226 | 0.82 | 13027 | 1.727 | 500 |
| uptempo_04 | 29 | 6365 | 0.48 | 14674 | 1.459 | 500 |
| uptempo_05 | 29 | none, mono | none, mono | off | off | off |
| uptempo_06 | 29 | 2893 | 0.42 | 6171 | 1.345 | 489 |
| uptempo_07 | 28 | 9439 | 1.72 | 16000 | 1.909 | 494 |
| uptempo_08 | 28 | 10417 | 1.52 | 16000 | 1.718 | 500 |

The accepted width was made outside the plugin: left is mid plus side, right is mid minus side, and the side is the mid through five allpasses and a second-order Butterworth high-pass, times the linear side gain. No ceiling. The plugin's side has a first-order high-pass and is turned down under a ceiling, so it can not make the same side. Its three values are fitted to the accepted one at the home note, live and reference, ceiling included. Side against the accepted side in dB per octave, live, 48 kHz:

| Preset | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k |
|---|---|---|---|---|---|---|---|---|
| uptempo_02 | +8.2 | +0.2 | -1.0 | +18.5 | +12.6 | +6.1 | -1.8 | -6.6 |
| uptempo_03 | +8.5 | -5.6 | -4.9 | +7.8 | +1.9 | -3.3 | -3.2 | +1.0 |
| uptempo_04 | +3.9 | +7.5 | +4.6 | +8.3 | +4.1 | -1.7 | -3.0 | +1.0 |
| uptempo_06 | +0.6 | -2.3 | -1.5 | +3.2 | -0.1 | -2.3 | -0.8 | +1.0 |
| uptempo_07 | +9.6 | +2.0 | +2.1 | +12.5 | +5.8 | -1.7 | -7.8 | -7.1 |
| uptempo_08 | +3.4 | -4.6 | -1.0 | +13.7 | +7.8 | +1.0 | -5.2 | -4.9 |

The high figures at 1 kHz are where the side is still 20 dB or more under the mid. All six are more than 2 dB off somewhere from 1 to 16 kHz, so Joan heard them again, in the plugin's width, and accepted them on 27 December 2026. The table is from the engine before every run of shapers was band-limited.

The drafts are schema 2 and hold no width.

The live DC is far over the rule for a shipped kick (P4-ENG-001, 0.1 percent of full scale). Joan accepted it (D-661). The stored render has no such offset.

## Acceptance cases
| # | Case | State |
|---|---|---|
| 1 | Files as `savePreset` writes them, schema 3, saved knobs give the saved values (`test_preset_corpus_contract.cpp`, `preset_canonical_valid`) | green |
| 2 | Mono sum bit for bit that of the draft, 84 renders each (D-658); checked by hand, no test holds it | done |
| 3 | "a bundled Uptempo preset keeps its attack over its range", notes 24 to 47 | green, 04 counts from 27 |
| 4 | "row 7: ... judged as saved", one case per kick | green with the listed readings |
| 5 | "live DC of the bundled presets at 44.1, 88.2 and 96 kHz, as saved" and the strict case of P4-ENG-001 | green with the listed readings |
| 6 | "live DC under the macros ... at the corners" and the slow macro positions (D-663) | green with a cap per kick |
| 7 | "the tail sits on the played note" | green; 02 at 33, 05 at 29 and 33, 06 at 36 are pinned |
| 8 | Sample rate cases, bass in the side, probe with both channels | green; the stored peak of 03 is listed |

Tempo in the tests: 200 BPM for 02 to 06, 160 for 07 and 08.

## Uptempo 09 to 11
Home note 30 and 180 BPM for all three. Joan heard them in the width of the plugin and accepted that (D-666). The exceptions were first the lead session's decision; Joan accepted them with the figures on 29 December 2026.

| Preset | `widener.freq` | `widener.width` | `widener.lowBypass` |
|---|---|---|---|
| uptempo_09 | 1403 | 2.0 | 92 |
| uptempo_10 | 2418 | 2.0 | 78 |
| uptempo_11 | 1366 | 2.0 | 79 |

Side against the accepted side in dB per octave, 48 kHz, note 30:

| Preset | 125 | 250 | 500 | 1k | 2k | 4k | 8k | 16k |
|---|---|---|---|---|---|---|---|---|
| uptempo_09, stored | -1.4 | -0.4 | -2.2 | -0.9 | -3.4 | -4.7 | -4.5 | -4.0 |
| uptempo_09, live | -2.1 | -3.6 | -4.7 | -3.0 | -5.1 | -6.2 | -5.9 | -4.9 |
| uptempo_10, stored | +1.1 | +1.0 | +1.2 | +1.0 | -1.8 | -4.3 | -3.6 | -2.1 |
| uptempo_10, live | +0.6 | -0.4 | -0.3 | -0.3 | -3.8 | -7.0 | -6.0 | -6.4 |
| uptempo_11, stored | -0.3 | -4.4 | -2.5 | -1.7 | -2.0 | -3.0 | -3.2 | -4.0 |
| uptempo_11, live | -1.2 | -5.9 | -3.3 | -2.5 | -3.0 | -4.4 | -4.6 | -4.8 |

The cases 1 to 8 above hold for them too, with these differences: the attack counts from 24 on all three; the tail is read from 150 ms (D-665), 10 is pinned on 29, 33 and 36, 11 on 29 and 33; 09 is pinned on notes 26 and 31 in the lane rule; no stored peak is listed.
