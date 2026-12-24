# Proposal: level lanes for layers and shaper outputs, the first slice of P4-ENG-003

Status: PROPOSAL, waits for the orchestrator (D-559). Nothing is implemented. No feature id, flag or schema changes with this file.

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
2. Offset in dB = `depth` x value x the width of the target's range (72 dB for a level, 36 dB for an output gain). The sum of base value and offsets is clamped to the target's range. Several lanes on one target add up in dB.
3. Per sample while a lane runs, constant afterwards: the last value holds to the end of the kick.
4. Retriggered punches: the lane runs once from the note-on, not per hit.
5. The level walk (clipper tier, live quality, `busPeak`) uses the largest value the lane reaches, not the base value. This now also holds inside a chain, for the stages after a moving output gain.
6. Breakpoints are latched at note-on. Beat-synced lanes take the tempo of the note; `TempoTime.h` already counts them as tempo-dependent.

## Acceptance (tests first)
| # | Test | Passes when |
|---|---|---|
| 1 | Lane on each of the six levels and four output gains against its breakpoints | within 0.1 dB, and no step above 0.01 between samples that the lane adds |
| 2 | 250 ms swell from -24 dB on the output gain of the tail's hard shaper, bus clipper off | envelope rises for 250 ms +/- 5 ms |
| 2b | Dip of 12 dB on the last shaper's output gain, saw through two hard shapers beside a sub | the mids fall by at least 8 dB and come back |
| 3 | Beat-synced lane at 100 and 260 BPM | breakpoints within 1 sample |
| 4 | Every corpus preset with lanes off | bit-identical to the render before the change |
| 5 | Lane with another target | bit-identical to the lane off |
| 6 | Block sizes 1 to 1024, 44.1 to 192 kHz | the same render per rate |
| 7 | Live against reference, live DC, true peak | inside the existing tolerances, none changed |
| 8 | Audio thread | no allocation or lock; benchmark within the budgets of BRIEF 9b with 0, 1 and 6 lanes |

## Also needed
- `KM_DSP_VERSION` goes up: a preset with an enabled lane renders differently. Cached renders are then rebuilt.
- Factory macros already point at `lane1..3.depth` ("Bounce", "Knock", "Buzz"). Check which of them become audible.
- `dsp-engineer` implements, `dsp-architect-reviewer` reviews: this is audio-thread code.

## Risks
- An output gain between two shapers of one oversampling segment runs at the high rate: the lane's values have to be interpolated there without steps.
- A large negative depth can put a layer below the voice's idle floor before it swells: the voice must not end while a lane runs.
