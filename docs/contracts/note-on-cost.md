# Note-on cost: keep the parameter words of the render key, let a layer chain at rest sleep

Preparatory contract, no feature of its own (serves P4-PRF-004). Decision D-574. Written before the code (D-226). The code waits until `feat/level-lanes` is on main: it changes the same voice and level code. Contract, tests and stubs are prepared first.

## Problem (host simulator, live, 128 samples at 48 kHz, shared VM)
- Making the render key costs about 13 us in every block in which a note starts. It rounds every parameter to its display step again, although they rarely changed since the last note.
- A layer's chain (bells, oversamplers, shapers) runs until the kick ends, also long after its layer has. In `euphoric_01` the punch chain costs about 20 percent of a normal block.

## Rules
1. **Same bits.** No sample of any render and no word of any key changes. No golden file, tolerance or `KM_DSP_VERSION` changes.
2. **Key: compare, never flag.** `RenderKeyMemo` keeps the parameter words together with the `ParamValues` they came from and compares all its bytes at every note. Nobody has to report a change, so nobody can forget to. The header words (note, rate, quality, velocity bucket, tempo, curves) and the hash are made anew each time.
3. **Sleep only at exact rest.** A layer's chain is skipped for a run of samples only when all its input is zero and every state in the chain is exactly zero. No level threshold, also not -120 dBFS. The live filters reach exact zero by themselves: `StaticEq` flushes at 1e-20, `BusBandLimit` at 1e-30, the half-bands at 1e-15.
4. **Sleeping keeps time.** The half-bands flush every 32 samples and `BusBandLimit` every 256, counted since `reset()`. A skipped run moves these counters on, or a chain that wakes flushes at other samples than one that never slept.
5. **Any nonzero input sample wakes the chain,** in the same run. Rest is a property of the input and the states, never of "the envelope has finished".
6. **When in doubt, run.** A chain with an effect, the bus chain, and every chain of a Reference render (offline, second-order ADAA with cached values) never sleep. A state that cannot be shown to be zero counts as not at rest: a shaper with a bias, a gliding drive.

## Interface
- New `engine/RenderKeyMemo.h`: `make(effective, context, out)`, bit equal to `makeRenderKey()`; `walks()` counts how often the parameters were rounded.
- `LayerGraph`: `setRestSkip(bool)` (default on; off runs everything, as before) and `restSkippedSamples()`, summed over the layer chains.
- With the code: `atRest()` and `skip(n)` on `StaticEq`, `BusBandLimit`, `Oversampler` and the shaper stages, each with its own block test: after `skip(n)` from rest, the next samples equal those after `process()` of n zeros.
- With the code: `KickEngine` uses the memo in `startSource()`, nowhere else.

## Acceptance tests (written first)
| # | What | Where | Threshold |
|---|---|---|---|
| 1 | the memo equals a fresh key after every change | `test_render_key_memo.cpp` | every word, the count and the hash equal, for: each registry parameter on its own (one step away and back, keyed or not), every velocity with timbre depth on, tempo with and without a synced layer, curves, note, rate, quality, preset after preset and back, seeded random states |
| 2 | a missed invalidation is caught | same | seven planted memos (params never read again, only the first half compared, only the automatable ones, and velocity, tempo, curves or note forgotten) each fail row 1; the correct one passes |
| 3 | the memo saves the work | same | 1 walk for 64 notes in one state; one more per changed state |
| 4 | the engine files every note under its own state | `test_note_on_cost_engine.cpp` | after host parameter, internal parameter, macro, curve, tempo, velocity, preset load, restore of an earlier state and a new sample rate: the posted job has the freshly made key; a hit only in a state already rendered |
| 5 | sleeping changes no bit | `test_graph_rest_skip.cpp` | output with the skip on and off bit equal: 9 chains, 6 sources, 7 block patterns, Live, LiveHq and Reference, 44.1, 48 and 192 kHz |
| 6 | a source that rises again wakes the chain | same, the sources of row 5 | second bursts after 1 to 40000 zeros, at every offset in the grid of 32; restarts as faint as the states that are running out (1e-13 to 1e-17); one single sample; the control without the second burst differs |
| 7 | the skip happens | same | a punch chain skips at least half of 1 s when its source ends after 0.1 s; 0 skipped while the source sounds, and with an effect in the chain |
| 8 | a new note starts clean | same | `configure()` and `reset()` on a sleeping graph equal a fresh graph, also when the new chain is another one, with a ring modulator whose phase runs on in silence |
| 9 | real-time | rows 1 and 5 | no allocation in `AudioThreadScope`; `KM_REALTIME` |

Rows 3 and 7 fail on the stubs. The others hold on the stubs on purpose: they guard the change.

**Do the graph tests bite?** Tried with a prototype in a scratch copy, which passes all of them, and 13 faults planted in it. Ten are caught: no time or no band-limit time kept in the flush grids, only the first sample of a run looked at, a floor of -120 dBFS, the bell, the oversampler or the shaper not asked, a chain that never wakes, an effect that sleeps, a sleep kept over a note-on. Three are not, and cannot be heard: the band-limit, a bell inside a segment or the dry path not asked. The shaper behind them is at rest only when its last input was exactly zero, which already says so. The code asks them anyway.

## After feat/level-lanes is on main
- Read how lanes enter the render key. Whatever they add must be compared or made anew at every note. Row 1 then needs a lane, and each of its breakpoints moved on its own; row 2 a planted memo that forgets them. The test file has a `static_assert` on the fields of `RenderContext`, which stops the build if the lanes come in there. If they come in another way it does not, so this line has to be checked by hand.
- A lane can raise a layer again after silence, or move a drive while the chain sleeps. Row 6 then needs both, through the voice and at every block size.
- `KickEngine`, `LayerGraph` and `KickVoice` are rebased, the baseline is measured again.

## Budgets
- Host simulator, before and after, same machine, nothing else running: note-on p50 lower for all six bundled presets; no p50 or p99 more than 3 percent higher.
- Readings of the prototype are in D-574. The real code should come out the same, on the main of that day.
- Memory: at most 16 KB more per instance.

## Review
`dsp-architect-reviewer`, at most 3 rounds.
