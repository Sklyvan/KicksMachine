# Contract: lanes on bells, shaper drive and reverb Mix, a slice of P4-ENG-003

Status: ordered by the lead session on 29 December 2026, branch `feat/effect-lanes`, decision D-696. Follows `P4-ENG-003-level-lanes.md`; what is not said here is as there. No schema change. Not touched: `KickVoice.*`, the state, the cache, presets, limits. The `passes` flag of P4-ENG-003 stays false: drawn curves and the gated and distorted reverb are not in this slice.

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

## Measured (29 December 2026, Linux x64, clang 18, cloud VM)
- **Tests first:** 13 of the 18 first cases failed on the old engine; the other five guard what already held. Two references in the tests changed afterwards, no tolerance: row 5 compares at the graph's output, because the voice's 7 Hz DC blocker behind it does not commute with a moving Mix (2.9e-5 through it), and the still bell is compared at the frequency it was given, which is a float in octaves.
- **Row 6:** 938 renders of all bundled and fixture presets equal main bit for bit.
- **Row 8, a moving bell against its worst input:** the largest peak over the one of the still bell at the ends of its way. Every jump of a lane adds to it, near the top of the band. The worst way found jumps between 20 kHz and a low frequency on every sample. Search over all types, Q 0.1 to 40, 44.1 and 48 kHz (44.1 is worse), against `peakGrowth()`:

  | Lanes of five points on the bell | 1 | 2 | 3 | 5 | 8 |
  |---|---|---|---|---|---|
  | Largest growth found, lanes on frequency and gain | 2.6 | 4.0 | 5.8 | 8.4 | 11.1 |
  | Largest share of the bound | 0.89 | 0.88 | 0.89 | 0.88 | 0.92 |

  A gain that jumps once by 24 dB on a peak grew it by up to 2.7 in a later scan (44.1 kHz, bell at 11.5 kHz, Q 5.6), a little more than the 2.6 of the table; the bound allows 8.8 there, and is wider still for several gain lanes, so a chain behind such a bell can go to 8x without need. The first form of the bound did not count the lanes: one lane went over it by 15 percent, eight by 3.4 times. The review found that. The search is no proof. The usual form of the filter grew by up to 63 with one lane and was dropped.
- **Row 10:** a moving drive aliases less than the drive held at its top, for ten shapers (the bitcrusher's steps are its sound): at most -71 dBFS live and -98 in Reference, up to 48 dB of drive.
- **Row 11, open:** see `docs/BLOCKERS.md`, OPEN P4-ENG-003 effect lanes row 11.
- **Row 12, open at 4x and 8x:** eight moving bells take 12 us per 128 samples at the base rate, 41.5 us inside a run at 4x and 73.5 us at 8x. The budget of 16 us holds for the first only. Two earlier rows of figures (5.5, 15, 28 and 9.9, 32.5, 58) were of lanes that held for a part of the time. `BM_KickVoiceBlock64`, no lanes: -0.5 to +0.9 percent against the base commit, limit 3.
- **Also measured in the review:** a description with nothing cached costs 22 us instead of 5 with a frequency lane on each of eight bells, paid when such a bell or lane changes. A moving drive costs a folder about 5 us per group and 128 samples at 8x.
- **Evaluated on Linux** (29 December 2026, f39bd454): rows 1 to 10 pass, 11 and 12 stay open. Of 37 planted defects 17 went unseen.
- **Evaluated again** (29 December 2026, 820ec784): the engine is right wherever it was probed. Of the 17, tests then caught 13. The other four were the shelf margin named below and three that needed tests: a bell inside a run whose gain rests at 0 dB while its band rings (asleep too early, the ring was lost, up to -40 dBFS), a gain lane on a cut (up to -98.5 dBFS) and a lane on a layer that is off (up to -120 dBFS, and another length). They are in now. Unseen by choice: the wider margin for shelves in the bound, which no search needed.
