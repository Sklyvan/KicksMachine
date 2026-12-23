# Limiter split: one smoothing stage per note, one verification stage on the sum

Preparatory contract, no feature of its own. Lands after P5-PLG-002 and before the tests of P4-CCH-003, as one small PR. Decision D-452 (amends D-421 and D-460, closes D-467 and the open point of D-470).

## Problem
On the live path one limiter runs over the sum, after the playback gain, and keeps its state from note to note. A limited kick below velocity 127 is therefore 0.67 to 2.70 dB louder live than the cached product, and the third hit of a roll can differ from the first by up to -19.4 dBFS.

## Rules
1. Per note: timbre times max(gain, 1) goes through the note's own smoothing stage (stage 1 of `TruePeakLimiter`), reset at every note-on, then times min(gain, 1), then the declick weight. A note enters the mix `smoothingLatencySamples()` after its note-on (36 at 48 kHz), sample accurate across blocks.
   The input of the smoothing stage is clamped to the voice's safety ceiling of 16, as today's voice output is (D-454).
2. Sum: one verification stage (stage 2, ceiling -0.1 dBTP), always in the path, reset only when a note finds the engine idle. The fixed idle point of D-460 stays.
3. Latency stays `TruePeakLimiter::latencySamples()`: 75 at 48 kHz.
4. When no player is free, the one that will be quietest when the new note enters the mix is taken.

## Interface (additive)
- `dsp/TruePeak.h`: `void processSmoothingOnly(float* data, std::size_t n) noexcept KM_REALTIME;` and `int smoothingLatencySamples() const noexcept;`. `processVerificationOnly` becomes a product entry point.
- `engine/KickVoice.h`, appended: `noteOnSlot(slot, midiNote, velocity)`, `processSlot(slot, out, n, prefetch)`, `slotActive(slot)`, `slotPlaybackGain(slot)`, `releaseSlot(slot)`, all noexcept and `KM_REALTIME` where they run on the audio thread. `process()`, `processTimbre()` and `noteOn()` stay untouched.
- `KickEngine`: 3 players, each with its own limiter object and fade state, and one final limiter object.

## Acceptance tests (write first)
| # | Test case | Threshold |
|---|---|---|
| 1 | "two stages in two objects equal one limiter" | bit equal to `process()` for noise, tones and preset kicks, at 44.1, 48, 96 and 192 kHz, chunks of 1, 7, 64 and 333 |
| 2 | "a lone live note follows the oracle" | output bit equal to an oracle built from rules 1 and 2 with `KickVoice::processTimbre`, 6 presets, velocity 127, 100, 64, master 0, -6, +12 dB, every block size and offset of the P5-PLG-002 tests |
| 3 | "every hit of a roll is the first hit" | `raw_01`, `euphoric_01`, `zaag_01`, `frenchcore_01`: third hit bit equal to a single hit from the first sample after the fade, periods 4801, 9600, 19200 and 19207 |
| 4 | "overlapping limited kicks stay under the ceiling" | 4x true peak at most the ceiling + 0.001 dB; fades 2 to 5 ms, offsets in steps of at most 2 samples, same and different notes, master 0 and +12 dB, bursts of five notes |
| 5 | "the loudness step follows the velocity" | below unity gain, peak at velocity 100 and 64 equals the velocity 127 peak times the gain ratio within 0.01 dB, for the limited presets |
| 6 | "the latency does not move" | 73, 75, 92 and 125 at 44.1, 48, 96 and 192 kHz; onset equals the voice onset plus the latency |
| 7 | "the extreme state stays bounded" | `eq_stack_extreme`: finite, under the ceiling + 0.001 dB, same bits for every block size |
| 8 | "the split allocates nothing" | `AudioThreadScope` over retrigger bursts, `KM_REALTIME`, RTSan clean |

Existing tests: no threshold changes. Where a facade test models the old order for a limited kick below unity gain, its oracle is rebuilt from the rules above, in its own commit with the reason.

## Budgets
Live block of 128 samples under 133 us, and at most 1 us above the figure before the split; three notes in a fade: limiter stages at most 20 us; memory at most 100 KB more per instance. Readings from a shared VM are indicative.

## Constraints
No change to `ReferenceRenderer`, product B, golden files or `KM_DSP_VERSION`. Review by dsp-architect-reviewer, up to 3 rounds.

## Amendment 1 (before implementation, D-454)
- The clamp of rule 1 stays, because the existing case "every corpus entry through the facade" needs it for `eq_stack_extreme` above unity gain, and no existing test changes.
- With the clamp the verification stage did not act on any probed state, so its presence and its reset are guarded by the source check in `tests/scripts/test_limiter_split_interface.py` and by row 1, not by a sound. It stays in the path as the guarantee.
- Measured today: row 5 fails by 0.38 to 2.94 dB, row 3 by differences of -16.1 to -38.0 dBFS.
- No existing oracle needs a rebuild. `tests/EngineHost.h` still models the old order and passes because the default kick is not limited; a comment says so.

## Not proven yet
The ruling was measured on offline streams with the real limiter stages. The slot interface, the delayed entry and the choice of the player to take are designs until this PR builds them.
