# Wide rolls: a listening experiment (P5-PRE-002, D-705)

Joan heard the first rolls and called them all the same. These rolls change several things clearly at once and start from the kicks Joan accepted.

This is not the product: a Python script, options set by hand, nothing bundled, no limit and no test changed. Seeds 1 to 4 were not picked. The options were narrowed with seeds from 1000000 up, and seeds 1 to 4 were rendered once, after that.

## Render
Stored quality, on the note and tempo each start preset was accepted on (`gabber_01`: as the first rolls were heard). Seeds 1 to 4 each, next to the start preset from `plugin/presets/`:

| Presets | Note | BPM |
|---|---|---|
| `presets/zaag_02_roll_1.json` to `4` | 32 | 150 |
| `presets/zaag_03_roll_1.json` to `4` | 29 | 150 |
| `presets/uptempo_04_roll_1.json` to `4` | 29 | 200 |
| `presets/uptempo_09_roll_1.json` to `4` | 30 | 180 |
| `presets/gabber_01_roll_1.json` to `4` | 30 | 175 |

```
render_cli --preset experiments/wide_rolls/presets/zaag_02_roll_1.json --note 32 --bpm 150 --quality reference --out renders/zaag_02_roll_1.wav
```

**Judge:** is each one a usable kick of its style? Which of the four sound the same, which clearly different? Pairs are more useful than one verdict for all four.

## What a roll changes
- **Zaag and Uptempo:** length (250 to 400 ms), punch (knock, classic, laser, thud), punch level, clipper type of the crunch, drive of the first clipper, crunch rhythm (six level curves), crunch colour (its bells move together), second crunch on or off, and its own rhythm and colour.
- **Gabber:** pitch drop and its time, length, clipper type and drive, low pass, rhythm, click on or off.

`python experiments/wide_rolls/roll.py OUT 1 2 3 4` writes the presets again and prints what each seed drew.

`uptempo_04` and `uptempo_09` were chosen as starts because they are clearly different from each other and their rolls stay near or under their own accepted offset. Rolls around 02, 03 and 06 read two to four times over it.

## Live figures against the limits
48 kHz, live, notes 24 to 47, `check.py 1 4`. **DC** is in times the general limit (0.1 percent of the peak): the general limit is **1**. **Tail off** has the general limit **5 cents**, **fundamental** at least **0.2**. "Accepted" is the exception of the start preset, which covers that preset only, not its rolls. The stored render has no such offset, so what is heard in stored quality does not contain it.

| Kick | DC, worst note (MIDI) | DC, home note | Tail off in cents, worst | home | Fundamental, least | home |
|---|---|---|---|---|---|---|
| **`zaag_02`**, accepted: 1.5 as saved, 9.0 under the knobs | 1.5 (45) | 0.2 | 1.4 | -0.2 | 0.94 | 0.95 |
| roll 1 | 3.3 (46) | 0.4 | 2.4 | +0.0 | 0.97 | 0.98 |
| roll 2 | 2.9 (36) | 1.4 | 0.4 | -0.1 | 0.98 | 0.98 |
| roll 3 | 1.9 (40) | 0.6 | 1.0 | +0.0 | 0.98 | 0.98 |
| roll 4 | 16.4 (25) | 10.5 | 1.9 | -0.1 | 0.91 | 0.93 |
| **`zaag_03`**, accepted: 1.1 as saved, 9.0 under the knobs | 1.1 (28) | 0.8 | 1.7 | +0.6 | 0.93 | 0.93 |
| roll 1 | 20.5 (46) | 1.0 | 7.1 | +0.2 | 0.85 | 0.86 |
| roll 2 | 10.3 (47) | 1.2 | 1.9 | -1.0 | 0.94 | 0.94 |
| roll 3 | 6.1 (39) | 5.8 | 1.8 | -1.0 | 0.92 | 0.92 |
| roll 4 | 8.0 (24) | 1.5 | 2.6 | -0.4 | 0.83 | 0.90 |
| **`uptempo_04`**, accepted: 10.2 as saved, 35 under the knobs | 10.2 (33) | 2.5 | 5.1 | +1.9 | 0.92 | 0.93 |
| roll 1 | 13.9 (30) | 0.5 | 1.6 | +1.0 | 0.91 | 0.93 |
| roll 2 | 11.7 (36) | 1.3 | 21.4 | -1.9 | 0.94 | 0.94 |
| roll 3 | 7.7 (32) | 0.3 | 8.5 | +1.0 | 0.95 | 0.95 |
| roll 4 | 10.7 (39) | 1.0 | 5.7 | +2.0 | 0.92 | 0.93 |
| **`uptempo_09`**, accepted: 137 as saved, 156 under the knobs | 137.1 (44) | 48.5 | 8.3 | +6.9 | 0.86 | 0.89 |
| roll 1 | 122.3 (40) | 10.9 | 6.4 | -3.5 | 0.90 | 0.92 |
| roll 2 | 11.1 (37) | 0.9 | 8.0 | too short | 0.92 | too short |
| roll 3 | 55.7 (37) | 9.2 | 3.6 | +2.3 | 0.87 | 0.88 |
| roll 4 | 99.8 (40) | 1.0 | 8.2 | -0.3 | 0.92 | 0.92 |
| **`gabber_01`**, accepted: none, the general limit | 0.2 (24) | 0.1 | 8.1 | +3.7 | 0.94 | 0.94 |
| roll 1 | 0.2 (24) | 0.1 | 6.9 | +3.5 | 0.95 | 0.95 |
| roll 2 | 2.3 (25) | 1.5 | 5.1 | +2.3 | 0.95 | 0.95 |
| roll 3 | 3.7 (24) | 1.2 | 3.3 | +1.6 | 0.94 | 0.94 |
| roll 4 | 6.9 (24) | 2.1 | 4.8 | -0.6 | 0.93 | 0.96 |

"Too short": the kick ends before the pitch of this note can be read. That holds for the eight lowest notes of each 250 ms roll, and the worst figures leave them out.

What a rule for such rolls would need:
- **Live DC is the problem.** Only one of the 20 rolls is inside the general limit (gabber 1). All eight zaag rolls are over what their start presets were accepted with as saved; the 9 times accepted under their knobs would cover 5 of the 8. All four `uptempo_09` rolls are under its accepted figure, one of four `uptempo_04` rolls is.
- **In 60 tuning rolls per start the middle roll reads** 11 (`zaag_02`), 9 (`zaag_03`), 10 (`uptempo_04`), 30 (`uptempo_09`) and 0.6 (`gabber_01`), the highest 38, 33, 27, 185 and 6.4. So four rolls say little about the worst case.
- **Tail:** 9 of 20 rolls are over 5 cents on some note, worst 21 (`uptempo_04` roll 2). On the note they are heard on, all that can be read are within 4 cents. The start presets `uptempo_04`, `uptempo_09` and `gabber_01` are over 5 on some note themselves, because this reads more notes than the tests of the Roll engine.
- **The fundamental is no problem:** 0.83 at the least.

These are figures for a decision, not a proposal: any limit for such rolls is Joan's.

## Do they differ?
The distance used so far (D-703) called rolls different that Joan heard as the same. Nine measures were tried on the kicks Joan has judged; `variety.py` keeps the one that separated best. It reads how the bands move in time and leaves out any fixed difference in tone or level.

| Pairs | Reads, dB |
|---|---|
| First rolls, "exactly the same": zaag, gabber (12 pairs) | 0.3 to 1.0 |
| Uptempo 09 to 11, "really similar" on their references (3 pairs) | 2.6 to 2.7 |
| Uptempo 02 to 08, different kicks (21 pairs) | 2.7 to 10.9, middle 6.3 |
| Wide rolls, `zaag_02` / `zaag_03` | 3.0 to 11.0 / 4.9 to 8.3 |
| Wide rolls, `uptempo_04` / `uptempo_09` | 4.5 to 11.1 / 7.2 to 15.0 |
| Wide rolls, `gabber_01` | 1.7 to 5.7 |

**This is not proven.** It was picked after seeing the answers, from few pairs, and nobody said "different" about pairs of Uptempo 02 to 08 in so many words. The wide rolls are its first real test. It expects all zaag and uptempo rolls to sound different, and gabber 1, 2 and 3 to sound close (1 and 3: 2.3, 2 and 3: 1.7). If Joan hears it otherwise, the measure is wrong. No test uses it.

## Can a roll be kept inside the accepted offset?
Analysis only, 29 December 2026. 250 new seeds per start (from 2000000), live at 48 kHz on notes 24 to 47, knobs as rolled. "Inside" is the offset of the start preset as saved (`gabber_01`: the general limit), and a tail within 5 cents or what the start preset itself reads. Time is for one core of a cloud machine, 17.5 ms a note, stopping at the first note that fails.

| Start | Inside | Draws until one fits | Time, about | Middle distance of pairs, all rolls | Of those inside |
|---|---|---|---|---|---|
| `zaag_02` | 2 of 250 | 125 | 4 s | 8.2 | only one pair |
| `zaag_03` | 1 of 250 | 250, a guess from one hit | 7 s | 8.5 | no pair |
| `uptempo_04` | 94 of 250 | 3 | 1 s | 8.0 | 7.5 |
| `uptempo_09` | 147 of 250 | 2 | 1 s | 8.3 | 8.3 |
| `gabber_01` | 116 of 250 | 2 | 1 s | 5.1 | 4.2 |

- **Uptempo:** redrawing is enough and the variety stays.
- **Gabber:** redrawing works, but the rhythms "two" and "pulse" never fit, and close pairs go from 9 to 17 percent.
- **Zaag:** redrawing alone does not work. With a square wave instead of the saw in the crunch and that crunch 6 dB lower, 46 (`zaag_02`) and 50 (`zaag_03`) of 100 rolls fit, 37 and 49 of them inside the general limit; their distance stays at 7.3 and 8.1. Nobody has heard that, and the saw is what BRIEF names for zaag.
- **What does not help:** the drive of the bus clipper, the flanger off, other start phases. Without the bus clipper most of the offset is gone, but so is its sound.

These counts say nothing about turned knobs, other sample rates or other machines.
