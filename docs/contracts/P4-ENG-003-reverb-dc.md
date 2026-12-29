# Contract and study: DC in front of the reverbs

Status: **closed without a change, no candidate reaches the goal** (29 December 2026, branch `feat/reverb-dc`). Nothing in the engine, the tests or the limits was changed. Ordered by the lead session with this rule: if nothing reaches the limit, report the best and stop. This file was written together with the measurements, not before them.

## Goal
With a reverb on, live DC after 100 ms within the existing limit, 1e-3 x max(1, peak): every bundled preset and fixture, fully wet, all Sizes, both types, bus and tail, all notes and rates. Latency 0. Without a reverb every render stays bit-identical.

## Method
Prototype outside the repository. 32 kicks: the plain kick, the bundled presets, and the fixtures that are not silent. ReverbA fully wet, predelay 0, Decay 1.5 s, Size 0 / 0.25 / 0.5 / 0.75 / 1, FDN and plate, on bus and tail, velocity 127, 150 BPM, quality Live. ReverbB off. The bus clipper is once off and once as saved. Readings are in times the limit.

## Why the goal is out of reach for a change in the reverb
48 kHz, notes 24 to 60 in steps of 6, 2310 readings per cell: how many are over the limit (worst reading).

| Candidate | Bus, clipper off | Tail, clipper off | Bus, as saved | Tail, as saved |
|---|---|---|---|---|
| today | 502 (28.7) | 416 (17.5) | 1422 (159.8) | 1078 (144.4) |
| in front: 1st order, 20 Hz | 111 (5.4) | 331 (17.5) | 1321 (140.3) | 992 (150.5) |
| in front: 2nd order, 20 Hz | 3 (1.2) | 317 (17.5) | 1302 (129.2) | 974 (160.7) |
| in front: 2nd order, 25 Hz | 0 (0.8) | 305 (17.5) | 1300 (113.6) | 984 (157.8) |
| in front: 3rd order, 25 Hz | 0 (0.9) | 317 (17.5) | 1309 (82.8) | 994 (147.3) |
| in front: 4th order, 25 Hz | 0 (0.9) | 308 (17.5) | 1322 (86.9) | 984 (160.2) |
| in each loop: 1st order, 5 Hz | 419 (19.5) | 391 (17.5) | 1367 (147.7) | 1035 (158.4) |
| in each loop: 1st order, 10 Hz | 295 (19.5) | 375 (17.5) | 1344 (114.0) | 993 (167.5) |
| 4th order 25 Hz in front, 2nd order 15 Hz behind the shapers | 0 (0.9) | 87 (17.5) | 1322 (86.9) | 923 (170.5) |

- **Two separate sources.** The first is the reverb, which adds up a small offset. A filter in front of it solves that: see the first column.
- **The second is the bus clipper, and it is the larger one.** It makes new DC out of a signal that has none, when kick and reverb overlap in it. More than half of the bus readings stay over, whatever the filter. `raw_01` reads 0.25 without a reverb and up to 53 with a wet one on the tail. This is the known P4-ENG-001 (D-440, D-453, D-601), where a filter behind the clipper and two other ways were tried and dropped.
- **Some kicks are over without any reverb:** `asym_diode_dc` reads 18 with the clipper off.
- **The stored render is not affected.** 768 stored renders with the clipper as saved: none over, worst 0.91 today and 0.40 with the filters. Only the live voice has the DC, as with the Uptempo presets (D-661).

## Best for the reverb's own part
A 3rd order high-pass at 25 Hz in front of the reverb and a 2nd order one at 15 Hz behind the shapers that follow it. Every note 24 to 60, 48 kHz, 12210 readings per cell, clipper off:

| In front (always with 15 Hz behind) | Bus: over (worst) | Tail: over (over and worse than without a reverb) | Worst on the tail where the kick holds without a reverb |
|---|---|---|---|
| 2nd order | 12 (2.5) | 464 (82) | 15.7 |
| 3rd order | 3 (2.6) | 461 (79) | 4.7 |
| 4th order | 5 (3.2) | 448 (72) | 7.2 |

What is left on the bus with the 3rd order is `eq_stack_extreme` alone. So the limit is not met everywhere even with the clipper off.

- **Sub.** The filters act on the wet path and on the tail behind a reverb, not on a dry bus signal:

  | Filter | 30 Hz | 40 Hz | 50 Hz | 60 Hz |
  |---|---|---|---|---|
  | in front, 3rd order, 25 Hz | -1.3 dB, +110 deg | -0.3 dB, +78 deg | -0.1 dB, +60 deg | 0.0 dB, +49 deg |
  | in front, 4th order, 25 Hz | -0.9 dB, +143 deg | -0.1 dB, +100 deg | 0.0 dB, +78 deg | 0.0 dB, +64 deg |
  | behind, 2nd order, 15 Hz | -0.3 dB, +43 deg | -0.1 dB, +32 deg | 0.0 dB, +25 deg | 0.0 dB, +21 deg |

- **Level of the kick (4th order in front).** The phase moves how dry and wet add up. At Mix 0.3 the peak changes by +0.12 dB on average and by +4.4 dB at most, the level under 100 Hz by up to +5.7 dB for single notes (`effects_all_on` has the largest peak). That is a change of sound to be heard, not only measured.
- **Decay.** Filters outside the loop leave it alone. A blocker in each loop shortens the FDN at 40 Hz from 1.5 s to 1.38 s (5 Hz) or 1.11 s (10 Hz); the plate by at most 0.04 s (calculated).
- **Cost.** 0.57 us per 128 samples and filter (prototype, cloud machine), of a budget of 133 us. Latency 0.
- **Other settings (4th order in front):** Decay 0.5, 5 and 10 s, Mix 0.3, and 44.1, 96 and 192 kHz give the same picture. On the bus with the clipper off at most 1.4, except Mix 0.3, where the dry part keeps its own DC.

## Not measured
- The 3rd order at other rates, Decays and Mixes. Every note at other rates than 48 kHz.
- Both reverbs in one chain, routes other than bus and tail, other velocities and tempos, Eco and LiveHq.
- Bit equality with a real implementation, real-time checks, and the aliasing sweep.
- "Live against rendered" only as DC. The distance between the two was not measured.

## Decided: way 2 (lead session, 29 December 2026, D-679)
The filters stay here as a measured candidate. A follow-up study of the clipper's DC is in `docs/drafts/P4-ENG-001_live_dc_study.md`. The three ways as they were put:

1. **Take the filters for the reverb's own part,** with version 14, and leave the clipper's DC in P4-ENG-001. Rule for the test: with the bus clipper off, a reverb does not take a kick over the limit that is inside it without one. `eq_stack_extreme` and `heavy_drive_chain` break that rule today and would have to be solved or named.
2. **Leave it,** and judge each new preset with a reverb by its own live reading, as was done for Uptempo.
3. **Reopen the DC of the clipper.** That is the only way to the goal as it was set.
