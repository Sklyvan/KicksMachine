# Study: taking the DC out of the live voice (P4-ENG-001, D-601)

Result: neither of two methods can go in. The live DC stays accepted as in D-453 and D-586. No engine code changed; the prototypes were never committed.

**The question.** The bus clipper leaves an offset on hard kicks in the live voice (limit 0.1 percent, Blackman-Harris mean from 100 ms on). Stored renders are clean (D-265). Can the live voice lose it too, in real time and without more latency?

All figures: 48 kHz, Live, lengths and notes as given, built with clang on a cloud VM. The presets ending in `draft1` are in `docs/drafts/presets/`.

## Method 1: subtract the mean of the last cycle after the clipper
Per voice, over exactly one cycle of the pitch envelope. Only once the pitch has settled, and in a decay only where there was an offset before.

| Worst DC, notes 24 to 47, percent | Off | On |
|---|---|---|
| `raw_01_draft1` | 16.0 | 0.08 |
| `uptempo_01_draft1` | 8.9 | 0.40 |
| `asym_diode_dc` | 3.0 | 0.93 |
| `heavy_drive_chain` | 0.64 | 0.24 |
| bundled presets of the study | at most 0.07 | at most 0.07 |

It breaks rules that exist, whatever the pitch threshold:
- **Bus ceiling:** a driven sine tail peaks at 0.908; 0.892 is allowed. What is subtracted after a clipper is not bounded by it.
- **Kicks without an offset change:** the default voice by up to 0.098, and live against reference reads -17 dB where -55 is required. Likely cause, not proven: in a decay the mean over one cycle is not zero even without an offset.
- **Moving levels:** `gabber_01` reaches 1.07 to 1.32 dB live to stored with a lane (cap 1.0).

Full suite, 1424 tests: 27 fail with it on, 3 with it off. Those 3 came from the prototype: two crashes, fixed since, and its memory (62.3 MB at the highest rate, 59.5 allowed), not fixed in this version. Some of the 27 are expected of any fix, such as the lists of known DC failures.

**Zaag 02 and 03 with Hollow, Drive and Growl** (2048 sampled positions each, not the climbing search of D-600): over the limit 940 to 367 and 981 to 250, worst 1.05 and 0.59 percent. They keep four macros.

## Method 2: the same mean drives a bias in front of the clipper
Acts only after a full steady cycle with an offset over a threshold, holds between, fades in a decay. The condition set beforehand: the six older bundled presets and the plain kick stay bit-identical, or the idea is dropped.

- **Better than method 1:** the tests for the ceiling, the default voice, the note range and live against reference pass (loop gain 0.7, threshold 0.5 percent).
- **The condition fails.** Of 150 renders per preset (notes 24 to 48, two velocities, three rates), four presets never change. `raw_01` changes in 116 at a threshold of 0.5 percent, 96 at 1 and 62 at 2; `euphoric_01` in 24, 12 and 4. `raw_01` has an offset over 2 percent for a whole cycle and then loses it by itself.
- **It makes DC there:** `raw_01` goes from 0.025 to between 2.9 and 6.7 percent, `retrig_hits_repitch` from 0.28 to between 1.0 and 7.3.
- **And cures less:** `raw_01_draft1` 1.2 to 2.4 percent, `uptempo_01_draft1` 2.7 to 4.2. The wanted 1 percent is not reached. `asym_diode_dc`, `heavy_drive_chain` and `reverb_fdn_long` do not improve.

Nine settings of gain, threshold and fade were tried, the other eight with a lower gain than the first. The Zaag macros, the cost, the full suite and lanes were not measured for this method: the condition had already failed.

## If it is taken up again
- An offset that comes and goes within a few cycles looks the same as one that stays, until it has gone. Any causal method has this problem.
- What is known before the note is not used yet: the stored render of the same preset, or a figure computed when the preset loads, could say whether a kick needs a correction. That would keep the other kicks bit-identical by construction.
