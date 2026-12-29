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

## Second look, 29 December 2026: how large it is, and why the stored render is clean
Numbers only, no engine change. 48 kHz, Live, velocity 127, 150 BPM. Two kicks at their worst note from 24 to 47: `raw_01` with a fully wet reverb on the tail (FDN, Size 0.5, Decay 1.5 s; 227 of 240 combinations of type, Size and note are over the limit), and `uptempo_08` as saved, the worst Uptempo. "Slow offset" is what the correction of the stored render takes out: everything under about 12 Hz.

| | `raw_01` with reverb, note 33 | the same without reverb | `uptempo_08`, note 40 |
|---|---|---|---|
| Length of the kick | 0.46 s | 0.46 s | 0.38 s |
| Mean after 100 ms (the rule) | 0.058, -24.8 dBFS, 48 times the limit | -72.7 dBFS, 0.2 times | 0.230, -12.8 dBFS, 204 times |
| Largest slow offset | -20.7 dBFS, 255 ms after the start | -37.2 dBFS | -10.8 dBFS, at 251 ms |
| Time over -30 dBFS | 274 ms | 0 | 243 ms |
| Energy against the kick | -24.7 dB | -44.0 dB | -13.3 dB |
| Peak of the kick without the offset | unchanged | unchanged | 1.9 dB higher |
| Offset 10 ms before the end | 0.010 | 0.000 | 0.167 (kick there: 0.84 RMS) |
| Mean, Reference voice before the correction | 0.058 | 0.000 | 0.229 |
| Mean, stored render | 0.0001 | 0.0000 | 0.0001 |

- **What it is:** a slow bulge under the kick that comes and goes within 0.2 to 0.4 s. Not a click: it starts at 0 and moves slower than 12 Hz. Not lost headroom in these two kicks: the peak does not get lower without it. In `uptempo_08` 0.167 is left just before the end and goes to 0 in the 5 ms end fade, together with the kick, which is much louder there.
- **Can it be heard?** By itself it lies under the range of hearing. It can still act on what comes after the plugin: a limiter or a clipper on the track works on one side more than on the other. Nobody has listened to live against stored for this, so "not audible" is likely, not shown.
- **Why the stored render is clean:** not because of a better voice. The Reference voice has the same offset. The stored render then goes through a correction that looks ahead (D-265), over the finished kick.
- **Can the same correction run live without latency? No.** The table shows its reading in times the limit when it may look ahead only so far:

  | Look-ahead | 0 | 5 ms | 10 ms | 20 ms | 30 ms | 50 ms | 80 ms |
  |---|---|---|---|---|---|---|---|
  | `raw_01` with reverb | 2.6 | 1.9 | 1.3 | 0.2 | 0.5 | 0.7 | 0.1 |
  | `uptempo_08` | 13.4 | 10.1 | 7.6 | 3.1 | 0.8 | 0.0 | 0.7 |

  With 0 ms it is an ordinary causal filter, the kind D-440 dropped: it raises the peak of `uptempo_08` from 1.13 to 1.49. It needs 20 to 30 ms. Two kicks only, so no bound for others.
- **Already ruled out:** a causal high-pass behind the clipper (P1-ENG-008, D-440: 4.9 to 5.8 dB of trim), taking off the mean of the last cycle behind the clipper, and feeding that mean back in front of it (D-601, above), and a search for other settings of `uptempo_08` (D-661).
- **Not tried, no latency:** a correction that is known before the note, as named above. The slow offset of a kick is a smooth curve that could be stored in few numbers. But it only exists once the kick has been rendered, and then the stored render itself can be played. It would help only where the live voice has to play although a render exists.
