# Contract: level lanes for layers and shaper outputs, the first slice of P4-ENG-003

Status: APPROVED by the orchestrator (D-563), branch `feat/level-lanes`. Part of P4-ENG-003, whose `passes` flag stays false: bells, reverbs, bias, shape and curves are not in this slice. No schema change. Not touched: `InstanceRenderThread.*`, `processBlock`, golden files, workflows.

## Why
Private zaag references have a crunch layer that swells over 200 to 300 ms after a dip of the mids. A layer's attack ends at 100 ms, and the voice runs no lanes, so the engine cannot make that shape.

## Two ways
| | Wire lanes to layer levels | Longer attack range |
|---|---|---|
| Schema | none: `lane1..8.*` exist, are saved, are in the render key, and the presets carry them | changes the range of `*.ampAttack`: the frozen snapshot changes, and so does the meaning of a host's normalised value |
| Code | `dsp/AutomationLane.h` is finished and tested (P3-DSP-001, 002); the voice has to call it | one number |
| Reach | swell, dip, sub knock, any level shape of 3 to 5 points | only a swell from the note-on |
| Old sessions | a preset with an enabled lane sounds different, all others stay bit-identical | same sound, but host automation of the attack moves |

**Recommendation: lanes, for the six layer levels and the four shaper output gains (`shpA..D.outGain`).** The rest of P4-ENG-003 (bells, reverbs, bias, shape, curves) stays where it is.

## Why the layer level alone is not enough
A layer's level acts before its distortion. Measured with constant settings at reference quality: saw crunch through two hard shapers (10 dB drive each) beside a steady sub, change of the mids (250 Hz to 8 kHz) against the sub, 150 to 350 ms:

| Turned down by | 6 dB | 12 dB | 20 dB | 30 dB | 40 dB |
|---|---|---|---|---|---|
| `tail.level`, bus clipper at 12 dB | -0.5 | -0.6 | -0.6 | -3.0 | -9.8 |
| `outGain` of the last shaper, bus clipper at 12 dB | -5.8 | -8.4 | -9.4 | out of range | out of range |
| `tail.level`, bus clipper at 0 dB | 0.0 | +0.3 | +0.8 | -2.3 | -12.4 |
| `outGain` of the last shaper, bus clipper at 0 dB | -5.3 | -10.2 | -14.7 | out of range | out of range |

The references have a hollow of 10 to 15 dB after the punch. Through the layer level that takes about 40 dB, and the crunch loses its distortion on the way. The output gain reaches about 10 to 15 dB and keeps the character. The layer level stays useful for clean layers and for swells whose drive should grow.

## Behaviour
1. A lane acts when it is enabled and its target is the `level` of tok, tick, punch, tail, rumble or noise, or the `outGain` of a shaper group. Any other target does nothing, as today.
2. Everything is computed in dB. A breakpoint value runs from 0 to 1. Offset = `depth` x value x range, where the range is that of the target parameter in the registry:

   | Target | Range | Full depth | Clamp of base value plus all offsets |
   |---|---|---|---|
   | `*.level` | -60 to +12 dB | 72 dB | -60 to +12 dB |
   | `shpA..D.outGain` | -24 to +12 dB | 36 dB | -24 to +12 dB |

   Several lanes on one target add up in dB before the clamp. Ranges are read from the registry, not written as numbers in the voice.
3. Per sample while a lane runs, constant afterwards: the last value holds to the end of the kick. Time zero is the onset on output sample 0. An output gain sits behind the latency of its chain, so its lane is delayed by the latency up to that point: live and reference follow the same curve.
4. Retriggered punches: the lane runs once from the note-on, not per hit. A repitched layer gets its lane after the repitch, in output time, so the curve has the same length at every note.
5. The level walk (clipper tier, live quality, `busPeak`) uses the largest value the lane reaches, not the base value. This now also holds inside a chain, for the stages after a moving output gain.
6. Breakpoints are latched at note-on. Beat-synced lanes take the tempo of the note; `TempoTime.h` already counts them as tempo-dependent.
7. A core does not go idle while a lane that acts still runs. `voice.length` still ends the kick as it does today: a lane does not make a kick longer.

## Acceptance (tests first)
| # | Test | Passes when |
|---|---|---|
| 1 | Lane on each of the six levels and each of the four output gains against its breakpoints, with a repitched layer and with punch hits too | within 0.1 dB, and no step above 0.01 between samples that the lane adds |
| 1b | Clamp and sum on both kinds of target: full depth up and down, two lanes on one target | the range of the parameter, within 0.1 dB |
| 2 | 250 ms swell from -24 dB on the output gain of the tail's hard shaper, bus clipper off | envelope rises for 250 ms +/- 5 ms |
| 2b | The hollow: saw through two hard shapers beside a steady sub, output gain of the last one down 12 dB about 100 ms after the note-on, then back over 250 ms; bus clipper at 12 dB and at 0 dB | mids (250 Hz to 8 kHz) against the sub fall by at least 7.5 dB and at least 9.5 dB (measured with constant settings: 8.4 and 10.2), and are back within 1 dB at the end |
| 3 | Beat-synced lane at 100 and 260 BPM | breakpoints within 1 sample |
| 4 | KEY ROW. Every bundled preset and every fixture preset with lanes off, all qualities, several notes, tempos and velocities | bit-identical to `render_cli` of the base commit (compared by hash), and enabled lanes without an acting target are bit-identical to lanes off |
| 5 | Lane with another target | bit-identical to the lane off |
| 5b | A lane that lasts longer than every envelope, and one that starts far below the idle floor and swells late, both inside `voice.length` | the voice stays active until the lane has ended, the swell is heard, and the voice is idle after `voice.length` |
| 6 | Block sizes 1 to 1024, 44.1 to 192 kHz | the same render per rate |
| 7 | Live against reference, live DC, true peak, lanes that lift and lanes that lower | at notes 29 and 36, with the lanes of the test, a carrier inside a cap without lanes stays inside it with lanes; the caps are the existing tolerances, none changed. Carriers outside a cap without lanes (P4-ENG-002) are a fixed list, see D-576. Nine fixture readings that break the row because of lanes are a second one; two borderline readings of one fixture may be up to 2 percent above their cap, see D-577. **Over notes 24 to 47 (D-585), with the same lanes:** a reading over its cap is no worse than the worst constant level the lanes pass through, at the same note, for distance, live DC and clean peak; what breaks this because the level moves is a named list with figures. Other lanes can break it, mostly in live DC, on bundled presets too (BLOCKERS) |
| 7b | Live playback, cached playback and freeze of a kick with moving lanes | equal within the tolerances the cache equivalence tests use today; the render key changes with every lane field |
| 8 | Audio thread | no allocation or lock; benchmark within the budgets of BRIEF 9b with 0, 1 and 6 lanes |

## Also needed
- `KM_DSP_VERSION` goes up: a preset with an enabled lane renders differently. Cached renders are then rebuilt.
- The version record of the golden files follows the bump. Only the evaluator writes it.
- `dsp-engineer` implements, `dsp-architect-reviewer` reviews: this is audio-thread code.

## What changes for presets that exist
- **Bundled presets and fixture presets:** none of the 6 bundled and 19 fixture presets has an enabled lane or a lane target, so none changes.
- **Factory macros:** "Bounce", "Knock" and "Buzz" drive only the `depth` of lanes 1, 2 and 3. No template switches a lane on or gives it a target, and the defaults are off and target 0. So their lane part stays silent in the styles that use them (bounce, upzaag, krach, microwave). "Knock" and "Buzz" sound through their second target, as before.
- **A user's preset** changes only if it has an enabled lane that points at one of the ten targets.

## Risks
- An output gain between two shapers of one oversampling segment runs at the high rate: the lane's values have to be interpolated there without steps.
- The level walk decides clipper tier, live quality and the layout rule. A lane that raises a level can push a chain into a layout that is rejected, and the shaper is then dropped without a message (open item, D-560 on `feat/fit-single-reference`).
