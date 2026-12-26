# Stereo width: a side signal made after the cache

Part of P3-DSP-019 (the widener and mono-below rows; the transient shaper stays open). Decisions D-606 to D-610. The three choices under Peaks, Render key and Parameters were confirmed by the lead session on 2026-12-25.

## Behaviour
1. The mid is today's output, untouched. side = g x low bypass (first-order high-pass (freq) (five second-order allpasses (mid))); left = mid + side, right = mid - side. Allpasses at 700, 1500, 3000, 6000, 11000 Hz, Q 0.7.
2. One stage on the sum of the players, inside KickEngine, for live and stored kicks alike. It is linear and time-invariant while a kick sounds, so overlapping, stolen and retriggered notes each keep their own side; no state per note.
3. Off (`widener.enabled` false, or width at most 1): the stage does not run and left = right = today's output, bit for bit.
4. A mono output bus never gets the stage: it plays today's kick.

## Parameters
| Key | State | Meaning |
|---|---|---|
| `widener.enabled` | exists, default off | the switch |
| `widener.width` | exists, 0 to 2, default 1 | side gain g = 2 (width - 1); at most 1: none, 1.5: 0 dB, 2: +6 dB |
| `widener.lowBypass`, `monoBelow.*` | exist, default 200 Hz | the side is at least 60 dB down below the higher of the two; steep high-pass, full from 1.6 times that |
| `widener.freq` | NEW, appended, schema v3, 500 to 16000 Hz, log, default 4000, automatable | corner of the first-order high-pass: the slope of the width over frequency |

Values count from the next note-on, as all others. If a kick still sounds, gain and corner move over the new note's fade; from silence they are set at once, so a note after silence never depends on the one before. So automation across width 1 is free of clicks: a sounding kick keeps its width, and a note that takes over moves it along its fade.

## Peaks
The side alone is reduced, with lookahead, so that |mid| + |side| stays under the ceiling. The lookahead is the delay the verification stage has already, so latency does not change. Headroom comes from `master.gain`, which already scales the finished kick below 1. A wide preset is therefore quieter; `plugin/presets/README.md` says by how much.

The gain on the side is smooth (window and average inside the lookahead) and the same for left and right. The engine's mono output is already held to -0.1 dBTP by the verification stage, for live kicks too, so left and right are compared with that ceiling. A voice outside the engine can pass 1.0; there (render_cli at a live quality) they are compared with the higher of the ceiling and the peak of the mono kick itself. The bound is tested, not proven by construction.

A dead end, measured offline on seven presets at note 33: a limiter on left and right takes up to 6.6 dB off the first 20 ms of the kick.

### Change of row 3 (lead session, 2026-12-25)
The review found that the side has bass below the edge while it is turned down: the reduction comes after the low bypass and follows the bass period, and the highs it scales are harmonics of that bass. Worst reading on note 33 -24 dB as a side (`zaag_01`, width 2, 500 Hz), -18 dB as left minus right; over notes 24 to 47 -18 dB as a side (`frenchcore_01`, note 46; -14 at 96 kHz), found by the evaluator after the decision. One filter after the reduction does not cure it: where the mid stands at the ceiling the side has to be exactly 0, and the filter leaves something there. A slower reduction takes most of the width. The peak limit and the untouched mono sum come first, so row 3 holds only while nothing is turned down, and row 3b caps the rest. **The acceptance line of P3-DSP-019 is not met in full; the feature stays open.**

## Render key
`widener.*` and `monoBelow.*` leave the key (`keyed` false): the stage is after the cache, and a moved knob must not cause a new render. The cache lives in memory only. The new `widener.freq` is not keyed either.

## Tests, written first
| # | Case | Threshold |
|---|---|---|
| 1 | off is today's output, all bundled presets, live and stored, four rates | bit-identical, left = right; above 48 kHz two presets, stored kicks at 48 kHz |
| 2 | mono sum | (left + right) / 2 equals the mono output within 1e-6 of full scale, any width |
| 3 | low bypass and mono below (P3-DSP-019), **while nothing is turned down** | side at least 60 dB under the mid below the edge, 5 to 500 Hz, all rates; also in the engine for every preset with `master.gain` 20 dB lower. See "Change of row 3" |
| 3b | bass in the side while it is turned down | per bundled preset, narrow (1.48, 8400 Hz), wide (1.65, 1400 Hz) and width 2 with 500 Hz, as saved and 6 dB lower, note 33 and (slow) the worst of notes 24 to 47, 48 kHz: at most the reading of 2026-12-26 plus 1 dB |
| 4 | shape against frequency | on noise: side to mid within 0.5 dB of the formula, 250 Hz to 14 kHz, up to 0.4 fs, all rates |
| 5 | the two reference groups | noise, freq and width from a fit: within 2 dB per octave |
| 6 | true peak of left and right | at most -0.1 dBTP for all bundled presets, live and stored, notes 24 to 47, width 2, freq 500, 44.1 to 192 kHz, blocks of 1, 64, 480 and 4096; hostile input printed and capped after measuring |
| 6b | the side reduction is smooth | the gain moves by at most 1/20 a sample; a steady tone next to a peak gets no step |
| 7 | block splits, reset, voice stealing, rolls, preset load while sounding | splits bit-identical; a roll equals the sum of its kicks' sides; no step |
| 8 | idle | exact zeros and `isIdle()` once the side has run out; a note after idle has the same bits each time |
| 9 | live and stored | the same mid gives the same side |
| 10 | key | moving the width renders nothing new and costs no miss; the five entries leave the exact list in `test_cache_key.cpp`; control: a parameter that is heard in the render still changes the key |
| 11 | real time | no allocation, lock or I/O; NaN and infinite values; no subnormals; latency as before |
| 11b | AVX2 and baseline path (D-625) | the filters give the same doubles, outputs and states; the peak search is left out only where no point between samples passes the ceiling; the stage is bit-identical at six rates, with settings that move, pieces from 1 to 480 samples, silence, an infinite sample |
| 12 | schema | v1 and v2 snapshots still pass; v3 is frozen; every bundled preset and every old state plays the same bits as before, left = right |
| 13 | mono bus | today's bits with width on; one buffer for both channels counts as one channel; a block with one channel ends the side at once, until the next note |
| 13b | two starts on one sample | the last one sets the side, from silence and over a sounding kick |
| 14 | render_cli `--stereo`, also in a batch | two channels; the same stage; the side rings out unless `--seconds` is given; without the flag the file is as today |
| 15 | automation of the width across 1 during a roll | no step beyond that of the mono kick |
| 16 | correlation of side and mid above 1 kHz, bundled presets | printed, no cap |
| 17 | controls | side reduction off breaks 6; a side fed into the mid breaks 2 |

## Tests that change, and why each is no weaker
| Case | Change |
|---|---|
| "exact list of keyed parameters that are not audible" (`test_cache_key.cpp`) | the five entries of `widener.*` and `monoBelow.*` leave the list, because they leave the key. They join the list of parameters outside the key in the same case, with `widener.freq`: there each must move neither key nor render. Row 10 has the control |
| schema version cases (`test_param_schema_freeze.cpp`, `test_next_schema.cpp`) | the present version is 3 and "the next one" 4. The v1 and v2 snapshots stay as they are and are still checked |
| planted faults of `test_check_audio_callgraph.py` | the source text they replace names the output `out`, not `mono`, and `outputOf(buffer)` in the plugin. The same faults are planted |
| "the macro knobs are inside the 208" (`test_engine_macros.cpp`) | the exact number of host parameters is 209 now, in the name as well |
| "current registry passes every frozen snapshot" | `param_schema_v3.json` (written by the evaluator) joins the list, and must be exactly what this build exports |
| `plugin/presets/*.json` (no test, but a test wants them exactly as the engine saves them) | version 3 and `"widener.freq": 4000`, nothing else; a new case takes both out again and wants the same values |
| `tests/fixtures/preset_cases.json` | written by its generator from the newest snapshot: version 3, three values of `widener.freq` |
| `test_fit_reference.py`, `test_fit_engine.py` (kicklab) | the first reads the v3 snapshot; the second gains a stereo case |

## Budget
The stage at most 4 us p99 per 128 samples at 48 kHz (0.15 percent of a core), aim 3; off: no measurable cost. Under 64 KB, latency 0 extra. Read by `BM_StereoWidth` (p99) and `BM_EngineCachedBlock/2`; not shown, see BLOCKERS "Stereo width".

## Out
Transient shaper, a side signal inside the render, new macros in presets, any preset with width on, kicklab comparing width in its loss (`Engine.render(..., stereo=True)` gives left and right, tested).
