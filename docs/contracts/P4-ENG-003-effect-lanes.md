# Contract: lanes on bells, shaper drive and reverb Mix, a slice of P4-ENG-003

Status: ordered by the lead session on 29 December 2026, branch `feat/effect-lanes`, decision D-681. Follows `P4-ENG-003-level-lanes.md`; what is not said here is as there. No schema change. Not touched: `KickVoice.*`, the state, the cache, presets, limits. The `passes` flag of P4-ENG-003 stays false: drawn curves and the gated and distorted reverb are not in this slice.

## Behaviour
1. **New targets** (D-427): `eqNN.gain`, `eqNN.freq`, `shpX.drive`, `revA.mix` and `revB.mix`. The ten level targets stay as they are.
2. **Value = base + depth x breakpoint value x range of the parameter,** all lanes of a target added up, then held to the range:

   | Target | Counted in | Range at full depth |
   |---|---|---|
   | bell gain | dB | 60 dB |
   | bell frequency | octaves | 9.97 octaves (20 Hz to 20 kHz) |
   | shaper drive | dB | 48 dB |
   | reverb Mix | Mix | 1 |

   The frequency is counted in octaves because the registry marks it as logarithmic: a straight lane then is an even glide, and the same depth means the same interval at every base.
3. **Per sample while a lane runs, constant afterwards.** Inside an oversampled run of shapers the values are joined by lines. Time zero is the onset on output sample 0: every lane is delayed by the latency in front of its block, live and Reference alike.
4. **A moved bell** has the same response as the still one at every moment, for all seven types. The gain does nothing on types without gain (cuts, notch, band-pass), as without a lane.
5. **Judged at the top:** the oversampling, the layout rule, the bound of the output, Bias and Character use the highest drive a lane reaches, the largest bound of the bell at the ends of its way, and the reverb's bound as soon as its Mix leaves 0.
6. **A lane does nothing** when its block is off, sits on a layer that is off, is a shaper at Mix 0, or when the lane never leaves the base value. The render is then the one without the lane, bit for bit.
7. **A lane on any other parameter** does nothing and sets `kIssueLaneTarget` in the graph's description (D-427: never silently). Target 0 means "none" and is no issue.
8. A chain that sleeps lets its lanes run on.

## Acceptance (tests first)
| # | Test | Passes when |
|---|---|---|
| 1 | Lane on a bell's gain: peak and both shelves, alone and between two shapers, all qualities, 44.1 to 192 kHz | within 0.1 dB of the breakpoint curve at the bell's middle, no step above 0.01 |
| 2 | The knock: -24 dB for 5 to 40 ms | the band falls and comes back at the times of the lane, within 1 ms |
| 3 | Lane on a bell's frequency, all seven types | a steady tone follows the response of the still bell at the frequency of the moment, within 0.2 dB, for a slow lane; 200 to 900 Hz in 50 ms adds no step above 0.02 |
| 4 | Lane on the drive | a small signal follows it within 0.1 dB; at rest at any level it is the render with that drive, within 1e-5 |
| 5 | Lane on Mix, both types and both reverbs | the render is the blend of the ones at Mix 0 and 1, within 1e-5 |
| 6 | KEY ROW. Every bundled and every fixture preset without lanes on the new targets | bit-identical to `render_cli` of the base commit |
| 7 | Rules 6 and 7 | bit-identical to the lane off; the bit is set for other targets only |
| 8 | Rule 5 | same chains, factor, issues and bound as with the highest value set by hand; the bound of a moving bell holds for the worst input |
| 9 | Host blocks of 1 to 1024 samples, a new note in the middle of a lane, a sleeping chain | the same render |
| 10 | Aliasing with a drive lane | not over the limits (-60 dBFS live, -80 Reference) at its top and while it moves |
| 11 | Live against Reference, live DC, clean peak on the bundled presets, notes 24 to 47, lanes of the test on each new target | the rule of D-585: no worse than the worst constant value on the way. What breaks it is reported, not accepted |
| 12 | Audio thread | no allocation or lock; 8 running bell lanes at most 16 us per 128 samples at 48 kHz |

`KM_DSP_VERSION` 13 to 14: a preset with a lane on one of these targets sounds different.
Row 7 of the level lanes (D-585) is measured again in the same work, for the lead session to accept or not.
