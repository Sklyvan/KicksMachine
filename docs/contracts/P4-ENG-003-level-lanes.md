# Proposal: layer level lanes, the first slice of P4-ENG-003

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

**Recommendation: lanes, for the six layer levels only.** The rest of P4-ENG-003 (bells, reverbs, bias, shape, curves) stays where it is.

## Behaviour
1. A lane acts when it is enabled and its target is the `level` of tok, tick, punch, tail, rumble or noise. Any other target does nothing, as today.
2. Offset in dB = `depth` x value x 72, the width of the level range. The sum of base level and offsets is clamped to -60 to +12 dB. Several lanes on one level add up in dB.
3. Per sample while a lane runs, constant afterwards: the last value holds to the end of the kick.
4. Retriggered punches: the lane runs once from the note-on, not per hit.
5. The level walk (clipper tier, live quality, `busPeak`) uses the largest level the lane reaches, not the base level.
6. Breakpoints are latched at note-on. Beat-synced lanes take the tempo of the note; `TempoTime.h` already counts them as tempo-dependent.

## Acceptance (tests first)
| # | Test | Passes when |
|---|---|---|
| 1 | Lane on each of the six levels against its breakpoints | within 0.1 dB, and no step above 0.01 between samples that the lane adds |
| 2 | 250 ms swell from -40 dB on the tail, through a hard shaper and the bus clipper | envelope rises for 250 ms +/- 5 ms |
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
- The level is applied before a layer's distortion, so a swell also changes the drive. For a crunch that is wanted, but a constant sound with a rising level needs a gain after the shaper, which this slice does not have.
- A large negative depth can put a layer below the voice's idle floor before it swells: the voice must not end while a lane runs.
