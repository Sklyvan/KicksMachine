# Proposal: one rule for drive, Bias and Character that sees the arriving level (P4-ENG-003)

Not started and not decided. Measured in throwaway copies on 26 December 2026, 48 kHz, 16 tones from 25 Hz to 4.56 kHz, limits -60 dBFS live and -80 Reference.

## In short
- Aliasing of a single shaper follows the sum of its drive and the level that arrives, not the drive knob. A rule on that sum takes all five affected types inside both limits.
- No bundled preset, no Uptempo draft and no fixture changes: the ones with overdrive have no Bias, and none has a fold, a diode or an inflator. The two fixtures with a diode (`asym_diode_dc`, with Bias) and a wavefolder (`heavy_drive_chain`) stay under the point where the rule starts.
- One question is open and decides the cost for the user: the engine does not know the arriving level well. **Recommendation: build it in two steps, Bias and Character first.**

## The rule
A is the drive in dB plus the arriving level in dB, the level counted from 0 up. For the sinefold and the wavefolder the drive goes in after its own bound (`boundedFoldDrive`), which ends at +24 dB.

| What | Types | Full up to | Gone from |
|---|---|---|---|
| Bias | all but the two folds | A = 30 | A = 44 |
| Bias | sinefold, wavefolder | A = 30 | A = 33 |
| Character above 0.5 | diode | A = 36 | A = 44 |
| Character above 0.5 | wavefolder | A = 24 | A = 26 |
| Drive, capped so that A stays at or below | sinefold 31.4, wavefolder 33.1, diode 45 | | |

At a level of 0 dB the first and third row are what runs today. The second is not: today Bias on the two folds closes with the knob from +30 to +44 dB, though their drive is bounded. With the rule it stays there at 0 dB, so a fold with Bias and more than +30 dB sounds different.

## Measured
Layer 0, 1, 2, 3, 6, 9, 12 and 18 dB, drive 12 to 48 in steps of 2, Bias 0 and 1, Character 0.5, 0.75 and 1.

| Type | Settings over a limit with the rule | Worst live / Reference |
|---|---|---|
| sinefold | 0 of 304 | -60.25 / -95.10 |
| overdrive | 0 of 304 | -60.24 / -87.82 |
| diode | 0 of 912 | -60.19 / -89.51 |
| inflator | 0 of 912 | -60.95 / -88.60 |
| wavefolder | 0 of 912 | -60.14 / -87.72 |

- **Bias and Character alone are not enough** for sinefold, diode and wavefolder: without the drive cap 482 of 2128 settings stay over. These are over at Bias 0 too, as on main.
- **The other six types** hold both limits up to a layer of +30 dB with Bias 0 and 1 (816 settings, worst -60.09 / -87.75). They need nothing.
- **The margin is small,** 0.14 dB at the closest. The implementation needs the whole sweep in 1 dB steps, and probably each number 0.5 dB lower.

## What it costs where people set a layer, 0 to +3 dB
- At 0 dB: the diode above drive +45 plays as at +45, and the folds get their Bias back above +30 (see above).
- Per dB of layer level, Bias starts to close and is gone 1 dB of drive earlier. At +3 dB: from +27, gone at +41, instead of +30 and +44. The diode's Character: from +33, gone at +41.
- The diode's drive ends at +42 with a layer at +3 dB.
- The wavefolder's Character above 0.5 starts to close at drive +31 (layer +1), +26 (+2) and +24 (+3), and is gone only at +3 dB from drive +31.
- Sinefold and wavefolder keep their drive up to a layer of about +7 and +9 dB.
- What is over a limit there today is over by little: -57.3 live at worst, never in Reference.

## The open question: the arriving level
The engine has an upper bound of the level per group. It is safe, but far too high behind boosting EQ bells. 53 groups of the bundled presets, drafts and fixtures, against the real peak on notes 24, 29, 33 and 36:

- **The bound of the engine:** from 2 dB below to 65 dB above the real peak. After a reverb it says 120 dB.
- **Layer level plus the gains of the bells in front:** from 9 dB below to 30 dB above. Not safe and not close either.

So a drive cap on the bound would turn a fold behind strong bells down to nothing. The bound itself was passed by up to 2.1 dB in one draft (`uptempo_03`, tok), which has to be understood first: the peak was read at the oversampled rate, where the interpolator can overshoot.

| Way | For | Against |
|---|---|---|
| A. Bias and Character on the engine's bound, no drive cap | safe; two of the five types (overdrive, inflator) are done; nothing plays quieter | Bias does nothing behind a reverb or strong bells; the folds and the diode stay over at high level, as on main |
| B. A plus the drive cap on the bound | everything inside the limits | a fold behind strong bells loses its drive for no reason |
| C. A plus the drive cap on a level measured once per kick | closest to the sound | the live kick does not know its peak in advance; a second pass for the stored one |

**Recommendation: A now,** then the three folding types on their own with a higher oversampling tier compared to B. That tier has not been measured.

## Split chains
- With the band-limit before every run (P3-DSP-026B, waits for Joan) two runs no longer need to be judged together: tanh +6 dB into a hard clip +0 dB with Bias 0.2 on both goes from -59.98 / -61.77 inside both limits.
- Judging runs together would take a clipper out of `zaag_02`, `zaag_03` and all seven drafts. Not proposed.

## Cost
- **CPU: none expected per sample.** A few sums per group at note start; the level walk exists already. Not measured. Starting a note takes 2 to 23 us for the graph today.
- **Work:** the rule, the full sweep, the rows of `tests/unit/test_bias_gap.cpp` replaced by the limits for the types that are done, a DSP version step (the sound of a user's kick with Bias and a loud layer changes) and a golden record.
- **Listening:** none for the bundled presets. One check that Bias going quiet behind a loud layer does not feel broken. The user guide has to say it.

## Not covered
Tones above 4.56 kHz, other rates, Eco and Live HQ, Bias between 0 and 1 and below 0, Character between the steps, several shapers in one run with the rule, and the idle hard clip (D-646), which has to be judged again.
