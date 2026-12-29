# Contract: reverb Size, a slice of P4-ENG-003

Status: ordered by the lead session on 29 December 2026, branch `feat/reverb-size`, decision D-678. `revA.size` and `revB.size` are saved and in the render key, but do nothing. No schema change. The `passes` flag of P4-ENG-003 stays false: the drawn curves are not in this slice.

## Behaviour
1. **Size scales every delay of the reverb by one factor:** the 8 lines of the FDN, and the diffusers, the tank and the output taps of the plate. Both types and both reverbs use the same law.

   | Size | Factor |
   |---|---|
   | 0 | 0.5 |
   | 0.5 (default) | 1 |
   | 1 | 1.8 |

   In between (5 + 7 Size + 6 Size^2) / 10: only sums and products, so that every platform picks the same delay lengths. The predelay and the depth of the modulation (ms) are not scaled.
2. **At 0.5 the reverb is the one every kick had before, bit for bit.**
3. **Decay stays the decay time in seconds.** The loop gains follow the new delays. A loop can not fade evenly in less time than a few passes take, so there is a shortest exact decay (FDN 0.2 s, plate 0.55 s at the default). It gets shorter with a smaller Size. The plate's grows with the factor, to about 1 s at Size 1; the FDN stays within 6 percent from 0.2 s up at every Size (D-678).
4. **Size is read once per note, like the other reverb parameters.** Moving it while a kick sounds changes the next kick, not this one: no jump and no pitch glide. In the bare blocks `setSize()` takes effect at the next `reset()`.
5. A value that is not finite is ignored, one out of range is held to the range.

## Memory
- The limit does not move: the test "memory at the highest rate" (59.5 MB for an engine at 192 kHz).
- An FDN and a plate of one reverb slot never sound together, so they share one block of memory, allocated in `prepare()`. At 192 kHz: 1024 KiB for both, against 256 + 800 before (without the predelays).
- The factor 1.8 is the largest for which the plate fits in 1024 KiB at 192 kHz. A factor of 2 would take 2048 KiB per slot. The FDN alone could go further; it keeps the same law, so that Size means the same after a change of type.
- No allocation, lock or I/O on the audio thread. A note clears only the memory that the reverb can read back.

## Acceptance tests
| # | Test | Checks |
|---|---|---|
| 1 | the first echo | FDN 7.1 ms, plate 266 / 29761 s, times the factor, within 3 percent, at 5 sizes, both slots, 44.1 to 192 kHz |
| 2 | default | graph at 0.5 equals the bare blocks, and those keep the golden record and all renders of main |
| 3 | decay | T60 within 10 percent of Decay at 5 sizes, 1.5 and 3 s, both types |
| 4 | shared memory | FDN, plate and FDN again at changing sizes in one graph: each kick like in a fresh graph |
| 5 | host blocks | the same bits for blocks of 1, 509 and 4096 |
| 6 | Size while it sounds | nothing before the next `reset()`, then like a fresh block; NaN ignored, range held |
| 7 | first arrivals | under `kReverbFirstArrivalSeconds` at Size 0 and 1 (existing test, more rows) |
| 8 | the plate's one ring | equals twelve endless delays within 1e-5, 5 sizes, modulation off and full, 44.1 to 192 kHz |
| 9 | memory | "memory at the highest rate", unchanged |

Level bound: the reverbs have none (`kUnboundedLevel`), so Size changes nothing there. Live DC over the range: measured, a reading over the limit goes into `docs/BLOCKERS.md` as open.

## Version
`KM_DSP_VERSION` 12 to 13. The golden record is taken by the evaluator.
