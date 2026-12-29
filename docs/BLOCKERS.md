# Blockers

Format: `BLOCKED <feature id>`: what failed, what was tried (models, efforts), flag that hides it, what would unblock it.

## OPEN P5-PAR-002 points through the wrapper on Windows and macOS
- `plugin_points` runs on Linux only, so nobody has checked the samples with points through the wrapper on Windows or macOS. There the changed copy of JUCE's wrapper (D-650) is compiled, the unit tests of `HostPoints` run and pluginval loads the plugin.
- **Would unblock it:** a port of the host in `plugin/probe/AutomationHost.cpp`. Not now (lead session). "Extra 2" of item 6 in `docs/03_ableton_checklist.md` checks it by ear in Live on Windows.

## OPEN P5-PAR-002 a stored kick with automation costs more than BRIEF 9b allows
- BRIEF 9b wants under 0.3 percent for stored playback. Linux cloud VM with other work running, 48 kHz, block of 128 (2667 us), `zaag_01` in stereo with the widener on, median:

| Points in every block | Values move | Values stand |
|---|---|---|
| none | | 4.1 us (0.16 %) |
| `master.gain` | 14.7 us (0.6 %) | 4.3 us (0.16 %) |
| `widener.width` | 19 us (0.7 %) | 4.3 us (0.16 %) |
| all five that reach a sounding kick | 57 us (2.2 %) | 4.7 us (0.18 %) |
| all 209, four points each | no stored kick fits | 21 us (0.8 %) |

- Points that only repeat a value are left out since D-655; before, the five cost 44 to 50 us standing and all 209 about 55. Best of two to four runs; the VM is at times 1.6 times slower for all rows alike.
- **Would close the rest:** a cheaper way to work out a moving value, or a budget row of its own. The 209 standing ones cost their reading, 836 points.
- **What D-655 costs** (reviewer, `clear()`, 209 `addQueue()` and `setLast()` alone, before 4 us): 209 queues that move at the first point 21 us, 209 that repeat a value on all 128 samples 81 to 142 us. With five moving queues under 0.5 us.
- Not measured on the reference machine.

## OPEN P5-PAR-002 a note beside a preset load can depend on the block size
- Only with automation that leaves a value and comes back to it in the block or two between a preset load and the host's own values. See "Known gap" in D-651.

## NOTE P4-CCH-010 `prepare()` can wait a few ms for a pool thread (Linux, under load)
- `RenderPool::add()` and `remove()` notify the pool's threads, and glibc 2.39 then sometimes waits for a thread it woke before that has not had a core since. Seen with 4 busy loops on 4 cores: 3 of 656 calls, up to 8 ms; the futex waits were read with strace, that they are glibc's own is an inference. Never on the audio thread, never seen on a quiet machine. No change to the pool (lead session).

## OPEN Stereo width (part of P3-DSP-019, D-606 to D-610)
Only with `widener.enabled` on. No preset has it on.
- **Bass in the side:** below the edge the side is only 60 dB down while nothing turns it down. Otherwise, on the worst note, up to -23 dB of the mid for a wide kick and -18 at width 2 with 500 Hz (6 dB higher as left minus right; -14 at 96 kHz), table in `plugin/presets/README.md`. 6 dB less `master.gain` helps a narrow and a wide kick (-49 dB or better), but not reliably at width 2 with 500 Hz (-18 to -19). Would unblock it: a reduction that makes no bass and still lets the side be 0 where the mid stands at the ceiling. Filtering and reducing in turns lowers it but needs a longer lookahead, so more latency (D-607).
- **Known limit, nothing to change (lead session):** left and right stay under -0.1 dBTP on the 4x meter of the project. A 16x meter read up to +0.26 dBTP on one random roll at 48 kHz (evaluator), with the mono kick at -0.15.
- **Cost:** all figures from a loaded shared cloud VM (2.1 GHz Xeon), 128 samples at 48 kHz. Owed: p99 on the reference machine, `km_bench --benchmark_filter="StereoWidth|EngineCachedBlock"`.

| | mean | p99 | best of 400 passes, p99 over the blocks | budget (p99) |
|---|---|---|---|---|
| stage alone, width 2 | 3.1 us | 4.8 us | 2.9 us | 4 us |
| stage alone, settings moving | 3.0 us | 5.5 us | 3.2 us | 4 us |
| stored kick, width 2 | 4.3 us | 7.3 us | not read | 8 us |

  After D-625, which took a third off. As measured the p99 is over the budget. The third column leaves the noise of the VM out and is under it. Without AVX2 only the search for peaks got cheaper; not measured (before: 4.6 us mean for the whole stage).

## OPEN P1-DSP-020 cost (true-peak limiter against the 0.2% budget)
Linked stereo, 128 samples at 48 kHz, against a budget of 5333 ns (0.2% of one core). History: CI GCC 7551 ns (6669c7d), 5857 ns median (f023004). Both float kernels now run on the AVX2 dispatch path (D-252).
- CI at fe03704: `BM_TruePeakLimiter/2` median 3742 ns; stage 2 acting on every segment (`BM_TruePeakLimiterStage2Active`) p99 4.67 us (median of runs), 4.98 us (mean).
- Normal content, AVX2 (round 3 review, per-block minimum over 400 passes of the hot kick): p99 4.7 to 4.9 us per block. The costly blocks are where stage 1 reduces gain, not stage 2. `BM_TruePeakLimiterKickBlocks` reports p50 and p99 of the bench kick.
- Local clang, machine loaded at 82 to 84% by other applications: median 5493 ns; back to back in one harness baseline 5.02 us, AVX2 3.94 us (min).
Still owed: p99 on the idle reference machine (P1-ENG-004, P4-PRF). If it is over: profile stage 1 on gain-reducing blocks and `decide()`.

## NOTE P1-DSP-020 cost without AVX2 (x86 SSE2 baseline, arm64)
On x86 without AVX2 the SSE2 baseline kernels run: normal-content p99 5.8 us per block, 25 of 187 blocks over 5.333 us (round 3 review). arm64 NEON is unmeasured (universal macOS builds have no AVX2 dispatch).

## NOTE P1-DSP-020 ceiling change during audio (for P1-ENG-004)
`TruePeakLimiter::setCeilingDb` during audio can mute one 20-sample segment. The reviewer measured a kick at +6 dB moved from -0.1 to -6 dBTP: segment gains -5.5 dB, then silence, then -1.2 dB. The verification stage's invariant assumes the previous segment's gain was chosen under the same ceiling. Options:
- never call it mid-render: set it at `reset()` or between renders;
- switch stage 2's target only once stage 1 output under the new limit has arrived. This needs its own review.

## NOTE P1-DSP-020 latency (for P1-ENG-004)
The limiter's latency is 73 samples at 44.1 kHz, 75 at 48 kHz and 125 at 192 kHz (stage 1 `A + 19` plus stage 2's 39). Engine priming and trim must use `latencySamples()`, never a constant. The contract covers 44.1 to 192 kHz; below that the latency is over 2 ms: 66 samples (2.99 ms) at 22.05 kHz and 69 samples (2.16 ms) at 32 kHz.

## NOTE P1-DSP-020 gain report after a huge burst (for P1-ENG-004)
`maxGainReductionDb()` returns +inf after a burst of 1e30: the minimum gain underflows to 0. The output stays bounded. A UI meter must clamp the value (or the engine reports a capped figure).

## BLOCKED P1-DSP-019 (live 4x at high drive)
- **What fails:** the live default (IIR 4x + ADAA1) cannot keep sweep aliasing below -60 dBFS when a shaper is driven hard. At +12 dB drive the worst tones read hard clip -55.5, cubic -47.9 and tanh -59.9 dBFS (sine fold passes at -61.1); only fundamentals of 10 kHz and up fail (2, 3 and 1 of 27 tones). The literal 0 dBFS gate (unity drive) passes for every shaper (worst -74.8 dBFS, cubic) and is in CI.
- **What was tried (Opus 5.5, high effort):** stronger 4x filters (6 + 4 coefficients, 96 / 132 dB): no change, so the limit is ADAA1 aliasing at 192 kHz, not filtering. 8x IIR + ADAA1 with an 80 dB first stage reaches -71.4 dBFS worst (tested, `RenderQuality::LiveHq`, 4.18 samples latency). 16x gets to -75.8 at +20 dB drive. ADAA2 is reference-only by rule (BRIEF 6.2). Python simulation and C++ agree within 0.1 dB.
- **Flag that hides it:** `RenderQuality::LiveHq` (IIR 8x + ADAA1) passes at +12 dB drive and is available to the live renderer.
- **What would unblock it:** a P3 live-renderer policy decision: either select `LiveHq` for shaper groups driven above about +3 dB (costs about 1.9x the 4x CPU: 22.7 vs 12.2 us per 128-sample block for one tanh stage, and 4.18 vs 2.99 samples latency), or accept the shortfall for fundamentals of 10 kHz and up (kick fundamentals are below 200 Hz). The cache-miss-only role of the live renderer (BRIEF 9b) makes the first option affordable.

- **Orchestrator decision (D-018):** take the first option. Tracked as feature P3-ENG-AA01; this blocker closes when that feature passes.
- **Fix on branch feat/p3-aa-gate (D-312, D-313, D-357), evaluator to confirm:** the policy is pinned at every boundary for the bus clipper and every graph group type (Eco now switches too, and the +3.0 dB tie holds for groups); the +12 dB sweep through every live group on the tok and bus routes and through the voice clipper is under -60 dBFS (`test_live_group_sweep.cpp`). Close this entry when the evaluator passes P3-ENG-AA01.

## NOTE P3-ENG-AA01 (gate the whole-kick reference time)
- The feature's description and acceptance tests in `feature_list.json` (protected) cover only the live renderer. The reference renderer has a hard budget too (BRIEF 9b: background render of a 2 s kick under 150 ms), and today only its shaper groups are gated: `BM_WorstCaseKick2s` fails the benchmark run when four reference groups of any shaper type exceed the 120 ms shaper share (D-022), which leaves 30 ms for everything else at the base rate (oscillators, EQ, dispersers, repitch, layer mix).
- **To add when the engine assembles whole kicks (planner or evaluator, for P3-ENG-AA01 or the reference renderer feature):** a whole-kick reference benchmark over the worst preset and drive combinations (every group at the top of its drive range, drive just above 16 included) that fails the run above 150 ms best-of, and an acceptance line for it. Without it the 30 ms remainder is an assumption, not a check.

## NOTE D-022 reopened: multi-shaper groups (reference shaper gate over the 120 ms share)
- **Reopened (PR #7 review round 4):** the gate did not cover groups with more than one shaper. `BM_WorstCaseKick2s` now runs three: a diode at asymmetry 0.5, a tanh or a waveshaper atan at the case's drive into a unity hard clip, four groups each, every input. Full gate pass on the reference machine, idle (thread CPU, D-125): [diode asymmetry 0.5, hard clip] runs reference 16x (behind the diode the clipper clips, D-124) and is over the 120 ms share on all 26 of its cases, 127.8 to 154.2 ms (drive 16.01: 139.1 to 153.0; drive 32: 127.8 to 154.2), confirmed on every re-measure round; the worst is above the 150 ms budget itself. [tanh, hard clip] (51.2 to 90.3 ms, FIR 8x) and [waveshaper atan, hard clip] (58.0 to 77.7 ms, FIR 8x with the D-126 group opt-in) are under. `km_bench` exits 1 on the reference machine (26 cases).
- **What was tried (Opus 5.5, high effort), per the orchestrator decision:** the share is unchanged. First lever, 16x from the level each stage sees (D-124): [tanh, hard clip] runs FIR 8x (the clipper cannot clip behind tanh), 51.2 to 90.3 ms. It cannot help the diode group: behind the diode the clipper does clip. Second lever, D-121's 8x for the group only where the kick-band gate passes with measured margin and the ratchet covers it (D-126): taken for [waveshaper atan, hard clip] (kick band -90.6 dBFS worst at 8x, 10.6 dB inside the gate), 58.0 to 77.7 ms. Not available for [diode asymmetry 0.5, hard clip]: at FIR 8x its kick band reads -73.9 to -52.5 dBFS.
- **What would unblock it:** a faster ADAA2 at 16x (SIMD: AVX2 dispatch of the ADAA2 first pass, feature P3-DSP-023), or a fix for the diode into clipper aliasing (NOTE multi-shaper chains) that lets the group pass the kick band at 8x. Until then `km_bench` exits 1 on the reference machine for this group (report only on CI, D-140); the share and the budget stay.
- **Superseded (PR #7 round 5, D-139):** SIMD fixes the cost only; the same group misses the kick band at 16x too, so it is a quality defect as well (NOTE multi-shaper chains). D-139 rejects the layout above drive 16 (and every layout with two shapers outside their linear range there). Its cases, and those of the three pairs added in round 5, stay in `BM_WorstCaseKick2s` on the known-over list (`bench/BenchGate.h`), each with a cost bound; the gate exits 0 on the reference machine when nothing else is over the share and no listed case is over its bound. See NOTE D-139 rejected group layouts.

## RESOLVED NOTE D-022 flat tops (reference shaper gate over the 120 ms share on noisy flat tops)
- **Resolved for single-shaper groups (PR #7 round 5, D-120 and D-121; multi-shaper groups reopened above):** the tanh family runs the ADAA2 near-region fallback and reference FIR 8x above drive 16. All 442 `BM_WorstCaseKick2s` reference cases are under the 120 ms share on the reference machine (worst 110.8 ms, waveshaper atan; the tanh family 38.7 to 71.3 ms, was up to 138.3), minimum of two full runs, and `km_bench` exits 0. The share and the budget are unchanged. History below.
- **What fails:** `BM_WorstCaseKick2s` with flat-topped inputs under a noise floor (inputs 3 to 12, each group fed): four reference groups of diode (asymmetry 0.5 and 1), tanh and waveshaper tanh take up to 135.8 ms per 2 s kick (drive 16.01, tops 1.0, -80 dBFS noise; 20 of 340 flat-input cases over, drive 32 included) (DECISIONS D-022, Remainder), over the 120 ms shaper share and under the 150 ms budget. `km_bench` exits 1 on the reference machine.
- **What was tried (Opus 5.5, high effort):** four bit-identical restructurings of `Adaa2` (shared exp, cached F2 at re-entry, full precompute, branch-free packed pass 1); none gave a consistent gain over every input (numbers in D-022). The cost is branch mispredictions at the ill-conditioning threshold, which the eager form's semantics require.
- **What would unblock it:** a decision between an 8x reference for the tanh family between drive 16 and 20, SIMD evaluation (SIMD feature), or a non-bit-identical fallback in the doubly ill-conditioned region with its own tests. The gate and the 120 ms share stay as they are.

## BLOCKED P3-DSP-004 (bitcrusher below 8 bits)
- **What fails:** the bitcrusher pre-quantiser misses the aliasing gate below 8 bits. Worst dBFS at 0 dBFS (drive 1): 7 bits reference -80.6 (passes narrowly), 6 bits reference -74.5 (live -61.2 passes), 4 bits reference -61.2 and live -47.5. From 8 bits up every gate passes (8 bits: reference -89.6 / -87.3, live -75.7, live HQ -71.4; 12 bits: -118.0 / -87.3, -105.5, -71.4). Every other P3 shaper passes at its full parameter range (wavefolder after D-042).
- **What was tried (Opus 5.5, high effort):** exact closed-form F and F2 of the staircase (ADAA1 and ADAA2 are exact, tested); reference FIR 8x + ADAA2; offline FIR 16x + ADAA2 (4 bits -85.0, 6 bits -78.9, 7 bits -83.6: not monotone and still short at 6 bits). The limit is the quantiser itself: a coarse staircase is dense high-order distortion by design.
- **Flag that hides it:** the gate test (`tests/unit/test_aliasing_p3.cpp`) covers 8 and 12 bits; `shape::Bitcrusher::setBits` still accepts 1 to 24 bits. The engine or parameter registry should limit the bit-depth parameter to 8 to 24 until this is resolved, or mark lower values as a lo-fi mode outside the gate.
- **What would unblock it:** a product decision: either restrict the parameter to 8 bits and up, or accept aliasing below 8 bits as part of the lo-fi effect (the reference render at 16x reaches about -79 to -85 dBFS there). A higher-order ADAA (third order) for the reference renderer is a possible technical route, not tried.
- **Orchestrator decision (D-020):** the registry has no bit-depth parameter; the generic Character parameter (0 to 1) maps to 8 to 16 bits (`shape::Bitcrusher::bitsForCharacter`). The parameter range therefore excludes depths below 8 bits, and every reachable depth passes the gate (Character 0, 0.3 and 1 are in the gate test). `setBits` still accepts 1 to 24 bits for internal and offline use; a lo-fi mode below 8 bits would reopen this entry.

## NOTE P3-DSP-004 drive range (20 kHz gate above +12 dB, fundamentals above 5 kHz)
- **Status:** the kick-band gate (20 Hz to 5 kHz, drives +0 to +48 dB, every shaper, D-019) passes everywhere: reference worst -98.2 dBFS, live worst -64.9 dBFS. The literal 1 to 20 kHz gate passes at +0 and +12 dB as before. Above +12 dB the 1 to 20 kHz sweep still fails in places, always for fundamentals of 11.3 kHz and up (no kick fundamental or strong kick harmonic is there).
- **Numbers with the D-019 policy (worst dBFS on the 1 to 20 kHz sweep, lowest failing tone):**
  - Reference between +12 and +24 dB (FIR 8x + ADAA2), at +24 dB: wavefolder sharpest -62.2 (from 12.7 kHz), wavefolder -72.4 (from 12.7 kHz), half-sine -75.7, cubic -75.8, inflator -75.8 and curve +50 -75.6 (from 18.0 kHz), hard clip and bitcrusher 8 bit -76.8, drawn kinked -77.1, drawn smooth -77.7, tanh -79.4, diode -79.8 (20 kHz only). Atan -81.3, algebraic -80.4 and sine fold -103.0 pass. Above +24 dB the reference runs 16x and every shaper passes (worst -81.3, wavefolder sharpest at +36 dB).
  - Live between +12 and +24 dB (IIR 8x + ADAA1), at +24 dB: wavefolder sharpest -46.0 (from 18.0 kHz), wavefolder -49.8 (20 kHz), inflator curve +50 -51.7 (from 11.3 kHz), half-sine -52.0, cubic -52.1, inflator -52.2, hard clip, bitcrusher and both drawn curves -53.8 (from 12.7 kHz), tanh -57.2, algebraic -57.8, atan -58.5, diode -59.4 (from 16.0 kHz). Above +24 dB (IIR 16x): only the diode at +48 dB, -59.6 at 16 kHz.
  - Reference above +24 dB for the tanh family (FIR 8x since D-121; the shape-aware settings only): over -80 dBFS on the 18.0 and 20.0 kHz tones, tanh and waveshaper tanh -79.3 / -74.8 / -74.5 at drive 16.01 / 63.1 / 251.2, diode asymmetry 0.5 -79.7 / -72.5 / -71.9, diode asymmetry 1 -72.6 / -68.1 / -64.4 (20 kHz). At 16x they passed (tanh -96.9 to -113.8, diode asymmetry 0.5 -86.2 to -87.0). The kick band keeps at least 2.5 dB of margin (D-121). Since PR #7 round 4 the in-tree ratchet (`test_aliasing_kick_band.cpp`, D-121 entry) pins these at 32768 samples of settling: tanh -79.29 / -74.82 / -74.50, diode asymmetry 0.5 -80.45 / -72.68 / -72.02, asymmetry 1 -84.78 / -70.65 / -65.37 (the figures above settled 8192 samples, inside the DC blocker decay). D-121 is an interim trade (orchestrator decision); P3-DSP-026D stays open.
- **What would close it:** reference 16x from +12 dB (passes, but 154 to 158 ms per kick for four diode groups, over the 150 ms budget) or a faster ADAA2 tanh family (SIMD, owned by the SIMD feature); live 16x from +12 dB (about 2x the 8x cost on a cache miss). Not needed for the kick band; revisit if a style needs fundamentals above 5 kHz at high drive.

## NOTE multi-shaper chains (kick-band aliasing of two shapers outside their linear range, even at 16x)
- **What fails:** any saturator driven above 16 followed, in the same oversampling group, by a shaper outside its exactly linear range (a clipper that can clip, or any curved shaper). It is not specific to the diode. Reference FIR 16x + ADAA2, kick-band gate (48 tones 20 Hz to 5 kHz, -80 dBFS), worst dBFS at drive 16.01 / 22.4 / 63.1 / 125.9 / 251.2:
  - [diode asymmetry 0.5 at d, unity hard clip] (the clipper clips because the diode stage's DC blocker moves its output past 1): -95.7 / -87.0 / -76.6 / -62.7 / -59.4, fails from drive 63.1 (tones from 1.27 kHz up at 251.2); at FIR 8x it fails from drive 16.01 (-73.9).
  - The next three at 16x measured in tree in PR #7 round 5 (they match the review); their 8x figures are the review's. [diode asymmetry 0.5 at d, unity tanh]: -120.56 / -116.87 / -79.15 / -69.90 / -66.62, fails from 63.1; at 8x -95.3 / -81.9 / -63.8 / -60.6 / -59.7.
  - [diode asymmetry 0.5 at d, diode asymmetry 0.5 at d]: -79.42 / -73.30 / -71.73 / -65.87 / -61.71, fails from 16.01; at 8x -63.2 to -52.9.
  - [tanh at d, tanh at d]: -77.96 / -74.27 / -73.93 / -66.17 / -63.23, fails from 16.01; at 8x -67.1 to -55.1.
  - [waveshaper atan at d, hard clip at 2.0] (round 5 review): 16x -84.5 / -85.7 / -63.7 / -60.7 / -59.2; at 8x -65.5 to -52.4.
  Every single shaper passes the same gate (D-019, D-121), and a tanh-family shaper or the atan curve into a clipper that cannot clip passes at 8x, so this is a property of two nonlinearities in one group: the second is fed an already broadband signal. SIMD (P3-DSP-023) changes the cost only, not this.
- **Splitting into two oversampling pairs is worse (measured, in tree):** [diode asymmetry 0.5 at d] in its own pair (FIR 8x, D-121) and [unity hard clip] in a second pair reads -40.79 / -40.51 / -40.26 / -40.23 / -40.22 dBFS with the clip pair at FIR 8x and -40.54 / -40.27 / -40.01 / -39.99 / -39.98 at FIR 16x, every worst tone at 4.56 kHz, against -95.73 to -59.41 for one pair (`test_aliasing_kick_band.cpp`, "splitting a rejected layout into two oversampling pairs is worse than one pair (D-139, printed)"; the round-5 review's probe read -40.2 to -40.8). Probable mechanism, not isolated: the unprotected 20 to 24 kHz band at the base-rate handover between the pairs (NOTE P3-DSP-026B).
- **What was tried:** measurement only, plus the split above.
- **Flag that hides it:** D-139 as amended by D-165 (PR #7 round 6), D-190 (round 8) and D-210 to D-213 (round 9): a group with two shapers outside their exactly linear range runs reference FIR 8x only when both are monotone saturators at second-order ADAA, at most one of them with a corner in its shape, and the largest slope-weighted shaper argument (each shaper judged at full scale or above) is 3.25 or lower; `NonlinearStage::checkLayout()` rejects everything else with two outside (above the limit; a folder, a bitcrusher or a drawn curve next to another shaper; two corner shapes; a stage held below ADAA2) and every group with three or more. There is no accepted 16x tier. The engine (P3-ENG-AA01) must reject such a layout, or cap its drives and call `checkLayout()` again, keeping the cap only when that re-check passes; capping at drive 16 is not a remedy (at drive 16 the 8x the policy picked then read -67.1 to -73.9 dBFS). It never splits a group. Every point the check accepts is gated at -80 dBFS at the policy factor, with 3 dB of margin for every shape in the grid (`test_aliasing_multi_shaper_grid.cpp`: the D-190 equal-drive families, and since D-210 every saturator pair with each stage at its own limit, knee points and rejection pins; worst accepted point -90.6 dBFS; also "several shapers outside their linear range at the policy factor", `test_aliasing_kick_band.cpp`). The ratchets in `test_aliasing_kick_band.cpp` ("kick-band aliasing of a diode into a hard clip does not get worse" and the three pairs in "kick-band aliasing of multi-shaper groups at the per-stage reference factor") pin today's worst per drive at 16x, with -80 dBFS as the target.
- **What would unblock it:** a chain-level kick-band gate at -80 dBFS that passes (a DC blocker after the clipper instead of between diode and clipper, a higher factor such as 32x offline, or a different topology), together with the cost inside the 120 ms share (NOTE D-139 rejected group layouts).

## NOTE D-139 rejected group layouts (product limitation to revisit)
- **Limitation:** an oversampling group with two or more shapers outside their exactly linear range is limited by its shapes and by its largest slope-weighted shaper argument (max(1, level reaching the shaper) x drive x steepest slope, D-139 amended by D-165, D-190 and D-210 to D-213): two such shapers only when both are monotone saturators at ADAA2, at most one of them with a corner (hard clip, waveshaper hard clip, inflator below 100 % effect), up to 3.25 (+10.2 dB); three or more not at all; above drive 16 at most one. A wavefolder, a sine fold, a bitcrusher or a drawn curve outside its linear range cannot share a group with any other shaper outside its own (D-211); alone in a group each keeps the single-shaper policy. This restricts heavy sound-design chains: two saturators in series in one layer group, or a saturator into a clipper that can clip, cannot both be driven past about +10 dB (an overdrive, slope 4, past drive 0.81), a folder, a bitcrusher or a drawn curve can be combined only with a second shaper that stays inside its linear range (a clipper that cannot clip), and two hard clippers cannot both clip in one group. Relaxing it needs a larger offline render budget (FOR_JOAN item 6). The engine (P3-ENG-AA01) calls `NonlinearStage::checkLayout()` for every group at the top of its drive ranges, with the input peak at the oversampled rate, and rejects a failing layout, or caps its drives and keeps the cap only when `checkLayout()` passes again; it never splits the group into two oversampling pairs (about -40 dBFS, NOTE multi-shaper chains).
- **Why:** quality and cost both fail. Quality: two shapers outside their linear range miss the -80 dBFS kick-band gate even at FIR 16x (NOTE multi-shaper chains). Cost: at 16x the four-group reference cost is over the 120 ms shaper share (D-022) for every such layout measured (table in D-139).
- **Gate:** the cases of rejected layouts stay in `BM_WorstCaseKick2s` and are printed as KNOWN OVER. Each is on the known-over list in `bench/BenchGate.h` with a cost bound (worst confirmed reading + 10%); the gate exits 0 on the reference machine only when no other case is over the share and no listed case is over its bound.
- **When it lifts:** only when both hold for a layout: its cost is inside the 120 ms share (SIMD, P3-DSP-023, is the route for cost) AND a chain kick-band gate at -80 dBFS passes for it. Then its known-over entry is removed and D-139 is amended for that layout.

## RESOLVED NOTE D-165 accepted multi-shaper groups at reference 16x over the share
- **Resolved by D-190 (PR #7 round 8):** the 16x tier is dropped, so no accepted layout runs 16x; the ten `kKnownOverAccepted16x` entries are removed and the list is empty. Accepted pairs now run FIR 8x up to a slope-weighted argument of 3.25, worst 111.2 ms with each stage at its own limit (D-214, which corrects the 112.3 ms that D-190 gave for the equal-drive cases). Rejected cases at the new drives are on `kKnownOverRejectedPerDrive` (D-191). History below.
- **What (round 6):** D-165 (PR #7 round 6) moves groups with two or more shapers outside their linear range to reference FIR 16x from a largest shaper argument of 4.5 (three: 3.4, four: 2.45) up to their rejection limit, so they pass the -80 dBFS kick-band gate. At 16x these accepted layouts cost more than the 120 ms shaper share (D-022) on the four-group gate. Their cases run in `BM_WorstCaseKick2s` at drive index 2 (largest argument 4.51, just above the switch) and 3 (10.2, the rejection limit) and are listed per case name and drive on `kKnownOverAccepted16x` (`bench/BenchGate.h`), each with a bound by the D-139 formula (worst of three fresh runs + 10%). Ten entries, worst over the 13 inputs (ms per 2 s kick, thread CPU, reference machine): [diode asym 0.5, hard clip] 157.6 / 164.4, [diode asym 0.5, tanh unity] 209.4 / 204.5, [tanh, tanh] 191.2 / 195.9, [waveshaper atan, hard clip 2.0] 150.8 / 149.4, [waveshaper atan, hard clip at drive] 158.8 / 148.0 (drive 4.51 / 10.2). Per input 107 to 209 ms; the two atan pairs (both drives) and [diode asym 0.5, hard clip] at 4.51 are under the share on some inputs, the rest are over on every input. Before D-165 these layouts ran at 8x up to argument 16 and missed the kick band well before it ([tanh, tanh] -71.7 dBFS at 10, two shapers -67.1 to -73.9 at 16); readings in D-165.
- **Why accepted rather than rejected:** the orchestrator decision for round 6 puts the audio-quality gate first: every accepted layout must pass at the factor the policy picks; cost over the share is tracked here, not traded for aliasing.
- **What would unblock it (optimisation follow-up):** a faster reference 16x path for ADAA2 groups: a polyphase FIR half-band cascade (compute only the outputs kept by the decimator and skip the zero-stuffed inputs of the interpolator) and SIMD evaluation of the FIR taps and the ADAA2 first pass (P3-DSP-023, AVX2 dispatch with an SSE2 baseline). When a listed case reads under the share on the reference machine in two runs, its entry is removed.

## NOTE D-190 live path of multi-shaper groups (a live sweep is required before P3-ENG-AA01)
- **What:** the D-190 limits are measured for the reference renderer only. The live renderer (IIR, ADAA1, D-018 / D-089 policy: 8x for these groups) was not swept for multi-shaper groups. The PR #7 round-7 review read, live, against the -60 dBFS gate: [tanh d, tanh d] -57.0 at 10.2, [waveshaper atan d, hard clip d] -52.4 (10.2), [tanh d] x3 -49.0 at 4.65, [overdrive d, hard clip d] -50.2 at 4.5. All four layouts are now rejected there by `checkLayout()`.
- **Re-measured at the D-190 limit (scratch probe, live policy, IIR 8x, kick band, worst dBFS; round-7 points reproduced: -56.96, -52.44, -49.02, -50.21):** [tanh 3.25, tanh 3.25] -82.1; [waveshaper atan 3.25, hard clip 3.25] -76.7; [waveshaper atan 3.25, hard clip 2.0] -81.6; [hard clip 3.25, hard clip 3.25] -77.8; [overdrive 0.8125, hard clip 0.8125] -98.6 (the clip stays linear); [hard clip 3.25, wavefolder 3.25] -66.4; [wavefolder softness 0.25 at 3.25, x2] -67.2. Every point read passes -60, the folder pairs with 6 to 7 dB only.
- **Round 9 (D-210 to D-213), re-measured with the final rule (scratch probe, the factor `liveQuality()` picks, kick band, worst dBFS):** all 720 accepted ordered pairs of 28 saturator setups with each stage at its own limit run IIR 8x and read -76.7 or lower ([atan 3.25, hard clip 3.25], the same with the waveshaper atan first or with the waveshaper hard clip or the 0 % inflator second; [algebraic 3.25, hard clip 3.25] -77.6; [overdrive 0.8125, hard clip 3.25] -77.8; [tanh 3.25, tanh 3.25] -82.1). 1661 knee points (a hard clip, cubic, half-sine or 100 % inflator 2 to 20 % past its corner or knee behind every setup at arguments 1.05, 2 and 3.25) read -80.5 or lower, the 40 of them that run IIR 4x -88.8 or lower. Every point passes -60 with 16 dB or more. Of the round-8 points above, [hard clip 3.25, hard clip 3.25] and the two folder pairs that passed with 6 to 7 dB only are rejected now (D-213, D-211).
- **Required before P3-ENG-AA01:** a committed live sweep of the D-190 grid families at the live policy factor, gated at -60 dBFS, before the engine relies on `checkLayout()` for live groups. If it fails, the live path needs its own (lower) limit or LiveHq 16x for multi-shaper groups.

## NOTE P3-DSP-005 (drawn curves with sharp corners at live 4x)
- A drawn curve with slope breaks of about 2.6 mid-range reads -53.5 dBFS at live 4x for a 16 kHz fundamental (same ADAA1-at-4x limit as BLOCKERS P1-DSP-019). Decided in D-044: groups with drawn curves run in LiveHq, where it passes (-67.5 / -68.9 dBFS); `CurveTable::maxSlopeBreak()` lets the live policy keep smooth curves at 4x (a smooth drawn soft clip passes the full 4x gate at -67.5 dBFS). Depends on the live renderer policy feature P3-ENG-AA01.

## NOTE P3-DSP-026B (chained nonlinear stages: the unprotected 20 to 24 kHz band at 48 kHz)
- **What happens:** every half-band stage protects 0 to 20 kHz only (D-015), so the 20 to 24 kHz band is unprotected in both directions. On the way down, the stage-1 decimator folds 24 to 28 kHz into it: -26 to -35 dBFS at +12 dB drive in every mode, reference included. On the way up, a following group's interpolator images it above 24 kHz, and that group's nonlinearity mixes it into the audio band. One shaper alone passes its gate because the sweep analyses up to 20 kHz only (D-017); no contract lists the chained case.
- **Measured (PR #3 DSP review):** aliased energy up to 20 kHz, hard clip at +12 dB then hard clip at +6 dB; one shaper / both in one group / two groups in series. Reference -87.3 / -57.0 / -26.7 dBFS (limit -80). Live HQ -71.4 / -46.1 / -18.9; Live 4x -55.5 / -31.1 / -21.5 (limit -60). Kick-body tones (55 and 150 Hz at +24 dB) stay below -78 dBFS even through two groups. The exposure is bright material: tok, click, noise, reprocess, and a master clipper after a layer group.
- **Proposed tracking feature:** P3-DSP-026B (added to `feature_list.json`, `passes: false`, depends on P3-DSP-026): the aliasing sweep through a multi-stage group and through two groups in series, in every render quality, below -80 dBFS reference and -60 dBFS live.
- **Done (D-670, Joan's yes of 27 December 2026):** the band-limit of D-355 before every run of shapers, not only the first of a route. The sweep above, hard clip +12 dB then +6 dB: two runs -18.9 to -75.7 live and -26.7 to -92.2 Reference; one run holds the limits already (-71.3 / -92.5), because the layout rule takes the second clipper out: only one sounds. On 105 tones instead of 27 (evaluator): two runs -70.3 / -91.1, one run -67.5 / -90.8. `tests/unit/test_split_chain_bandlimit.cpp` holds both. The feature's `passes` is untouched.
- **Changes the sound** of `zaag_02` and `zaag_03` only; the other six bundled presets and the fixtures stay bit-identical. Kick held on its note, energy between the multiples, worst of notes 24 to 47: `zaag_02` -24 to -55 live and -32 to -51 stored, `zaag_03` -34 to -65 and -41 to -52. The stored figures are at the floor of that measure.
- **Still over with it:** the tail tones of `zaag_02` (-46.6 / -69.0) and `zaag_03` (-43.9 / -75.8), and a clipper into a hard clip at +0 dB. Hard clip +12 dB then +0 dB reads -58.6 live from 1 to 20 kHz, and in Eco -42.6 there and -56.8 in the band of a kick (tanh +12 dB first: -57.7, hard clip +24 dB first: -56.2). The same pair with +1 dB in the second clip reads -88.8 in the band of a kick. Hard clip +24 dB then +0 dB reads -57.2 live from 1 to 20 kHz.
- **Also over, on main as well (evaluator, 48 kHz, 1 to 20 kHz):** one run in which the layout rule keeps both shapers. Of 59 such pairs of hard clip and tanh (0 to +12 dB in 3 dB steps) 2 are over the live limit and 9 over the Reference limit, worst tanh +9 dB into a hard clip +9 dB with -53.6 / -67.8. All 59 hold both limits in the band of a kick (25 Hz to 4.56 kHz), which is what the layout rule is set by. There is no decimator between the two, so the band-limit does not reach this. The pair in the acceptance test is not one of them.
- **Why the gentle pair is the worse one (review):** the walk says 0 dB reaches the second run, so a clip at +0 dB counts as one that never clips and gets no higher tier. The peaks that arrive are 1.6 times higher: 1.57 to 1.62 behind the decimator already, 1.60 to 1.66 with the filter; in Reference 1.27 becomes 1.63 to 1.69. Choosing the tier of a later run by that level would close it. Not done.
- **Goes over a limit for it, accepted by Joan (D-670): live DC.** At 48 kHz every note of both kicks was inside; now `zaag_02` is over on notes 34, 37, 44 and 45, up to 1.50 times the limit (0.15 percent of the peak), and `zaag_03` on note 28, 1.08 times. Over all rates the worst goes from 2.63 to 2.77 times. Live only. Listed by note in `test_level_lanes.cpp` (`kOverAt48`, `kOverAtRate`).
- **New readings:** live against stored of `zaag_03` 3.4 to 4.2 dB on average, `zaag_02` unchanged at 4.7. Bass in the side with a wide setting and 6 dB less gain: `zaag_02` -57.2 dB of the mid instead of about -64 (note 33) and -51.2 at worst, `zaag_03` -68.4 (note 33). Those caps are pins of readings (D-607).
- **OPEN, so `passes` stays false (evaluator on main 1f09fad2, 28 December 2026; the lead session keeps the acceptance sentence as it is):**
  1. **"Through a two-shaper group" is not met by two shapers.** In one run the rule refuses the second clipper of the acceptance pair, and what is swept is one hard clip +12 dB, byte for byte. The test now says so and checks the refusal. Two shapers that both sound are swept too: hard clip +6 dB into tanh +6 dB (-73.7 live, -81.5 Reference) and tanh into tanh, both +6 dB (-82.0 / -104.3).
  2. **Kept pairs over the limits from 1 to 20 kHz:** of the 59 above, Eco 5, Live 2, LiveHq 2, Reference 9. Cause, measured: harmonics that fold at the oversampled rate, as in P3-DSP-026D. The worst pair falls from -53.6 to -71.5 live and from -67.8 to -91.1 Reference at 16x, and does not move when 20 to 28 kHz is taken out between the two shapers. Three of the five in Eco are only its 2x tier.
  3. **A clipper into a hard clip at +0 dB in two runs** (figures above). Cause, measured: the tier of the second run. -42.6 / -58.6 / -76.6 at 2x / 4x / 8x, the same with everything above 20 kHz taken out before it.
  - **Next step:** together with P3-DSP-026D: a higher factor for such pairs, and the tier of a later run chosen by the level that arrives. Cost and sound to be measured first.
- **Redesign options (later, none decided):** one final decimation per voice chain (groups hand over at the high rate); a stage-1 stopband that starts at Nyquist (24 kHz) for groups that feed another nonlinear group; a band-limiter between stages.

## NOTE P3-DSP-026C (44.1 kHz: the unprotected band moves into the sweep)
- **What happens:** the half-band designs are normalised (D-015), so at 44.1 kHz the passband ends at 18.4 kHz and the unprotected band is 18.4 to 22.05 kHz, inside the 1 to 20 kHz sweep. The CI gate runs at 48 kHz only.
- **Measured (PR #3 DSP review):** reference at +12 dB hard clip: 3.5 kHz tone -74.7 dBFS, 20 kHz tone -36.0; reference cubic at unity -41.8 (limit -80). Live 4x at unity: cubic -36.6, tanh -44.7 (limit -60). FIR round trip -0.45 dB at 20 kHz.
- **Tracking feature:** P3-DSP-026C (in `feature_list.json`, `passes: false`): the aliasing sweep gate and passband flatness to 20 kHz at 44.1 kHz in every render quality. Options: designs with a 20 kHz passband at every rate (steeper stage 1 at 44.1 kHz, more latency), or a logged decision on a rate-dependent analysis band.

## NOTE P3-DSP-026D (+24 dB drive misses the 1 to 20 kHz gate)
- **Measured (PR #3 DSP review), 1 to 20 kHz sweep at +24 dB drive:** Live HQ hard clip -53.7, tanh -57.1, cubic -52.1, sine fold -55.5 dBFS (limit -60); reference hard clip -76.7, tanh -79.3, cubic -75.8 (limit -80).
- **Why it matters:** D-018 justifies LiveHq with "hard-dance kicks are driven far above +12 dB", but LiveHq only meets the gate up to +12 dB, so that reason does not hold at +24 dB. PR #7 (D-019, not merged here) switches to 16x only above drive 16 (+24.08 dB), so +24 dB itself (drive 15.85) still runs at 8x; that branch logs the same shortfall for the P3 shapers and adds a kick-band gate (20 Hz to 5 kHz) that passes at every drive.
- **Tracking feature:** P3-DSP-026D (in `feature_list.json`, `passes: false`, depends on P3-ENG-AA01): the 1 to 20 kHz sweep at +24 dB drive for every shaper in the reference and live renderers, or a logged decision that limits the 20 kHz gate to +12 dB and relies on the kick-band gate above it.

## NOTE P1-DSP-016 (acceptance wording)
- **Resolved by D-025 (Joan approved): the clause is judged by P1-DSP-016B.** The criterion "energy before peak below -80 dB" cannot be met by any causal filter band-limited to 20 kHz at 48 kHz: the main lobe itself spans about 3 samples, so its rising edge already holds about 5 to 34% of the energy (2x to 4x). The implemented test checks what pre-ringing means: before the peak the round-trip impulse response is non-negative and rises monotonically (no oscillation), and all zeros are on the unit circle (minimum phase). The evaluator or planner should reword the criterion, for example "no sign change before the main peak".

## NOTE P4-ENG-002 (live repitch above +12 semitones, D-083)
- Live qualities varispeed upwards by at most +12 semitones and move the base note for the rest; Reference varispeeds up to +24 (D-083). Today a repitched layer is an oscillator with envelopes, so the difference is small, but once per-layer processing sits inside the repitched render, live and reference (and a cache-miss hit against the cached render of the same note) differ by up to an octave of transposition above fixedNote + 12. The P4 equivalence set (notes F1, A1, C2, G2) stays below that range. When P4-ENG-002 is planned, add a note above fixedNote + 12 (for example fixedNote + 19 on a preset with every tonal layer repitched) to its note set, and either meet the tolerance or log the accepted difference. Tracked here until that feature's contract carries it.

## OPEN (margin risk) P3-DSP-021/022 (live repitch worst case at 48 kHz, p99)
- **Status:** inside the 5% budget on clang and MSVC, but MSVC has 0.7 to 1.3 points of margin at the median in the no-sharing case (PR #9 round-5 review). Kept open as a margin item until that margin is recovered (headroom item in `docs/PROGRESS.md`). The gate stays at 5%.
- **Was:** `BM_KickVoiceWorstCase` at 48 kHz live (5 tonal layers repitched +24 st, 8 punch retriggers, 150 BPM) had p99 per-block thread time 5.05 to 7.2% of the block period against the BRIEF 9b 5% live budget (D-083).
- **Resolved by D-084 (Opus 5.5), no flag, same samples:** shared retrigger hits (one render, delayed copies), repitch work ahead of need, exact-length latency priming, no libm floor on the hot path. p99 at 48 kHz is now 2.8 to 4.7% (p50 1.8 to 3.1%) in all four cases, 5 repetitions each; the gate passes 20 of 20 runs. 192 kHz p99 13 to 21% (gate 50%).
- **Update (D-110):** the gate now also covers hits beyond the shared-hit history (1/2 and 1 beat apart), which render themselves per hit, and km_bench exits nonzero on a failed gate. 48 kHz p99 2.3 to 3.7% in every gated case on a quiet machine. Second and third re-review: the case where no hit can share (1 beat at 43.9 BPM, hold 4 s and decay 8 s on every layer, 12 s note interval: 13 repitched streams, 26 base samples per output sample at the peak, checked by the benchmark setup) is gated too. The figures first logged held the decay on the punch only and never reached 13 streams. With 13 streams MSVC 19.44 was over the budget (p99 median 4.49 and 5.14%, 13 of 30 runs over 5%; reviewer 4.94 to 6.45%), clang under (median 4.24 and 4.26%). Resolved by D-112 without a flag and without changing a sample (aligned SIMD scatter, paired base samples, block fast math): MSVC p99 3.51 to 4.98% (64 samples) and 3.68 to 4.74% (128), clang 2.85 to 4.22% and 3.28 to 4.22%, 0 of 60 runs over 5% with one other busy process on the machine. Under heavy load (other benchmarks beside it) MSVC still had 8 of 30 runs over (max 5.30%), and a later full-set run had 2 of 30 MSVC runs at 5.06 and 5.12%: inside the budget with little margin on MSVC; measure the gate on an idle machine.
- **Measurement protocol (round-5 review, D-113):** a gate verdict (pass, fail, regression) needs a quiet reference machine: no other process above about 2% of one core during the run (check with Task Manager or `Get-Process` before and after; `docs/FOR_JOAN.md` item 7 names the known background agent). Otherwise label the run "pinned, High priority" (one core pinned, process at High priority) and treat it as an indication, not a verdict. A repetition over 5% counts as a regression only if p50 moved as well, or if it reproduces in an interleaved A/B run against the previous head (the two binaries alternating, same configuration, same session). The gate stays at 5% (BRIEF 9b); it is never moved to fit a noisy run.

## NOTE P4 host simulator (a note-on on every block with the heaviest patch exceeds the 5% live budget, D-248)
- With the gate's worst-case patch (5 tonal layers repitched +24 semitones, 8 punch hits at 1/32 beat, 150 BPM, 5 ms declick), 48 kHz Live, 64-sample blocks, a note-on on every block (750 per second) keeps all three render cores sounding in every block. Reviewer's clang probe (DSP review 1 of the PR #9 port): p50 5.1%, p99 8% of the block period. Musical bursts stay inside the budget: 1, 2 and 3 note-ons on consecutive blocks every 300 ms read p99 2.6 to 3.7%, and the 2 and 3 note-on bursts are gated at 5% at a 200 ms interval in `BM_KickVoiceWorstCase`. The storm is reported, not gated (`BM_KickVoiceRetriggerStorm64` Arg 2): the budget applies to musical use (D-248).
- For P4: the host simulator should play this storm (MIDI note-on on every block) on the heaviest patch and show it; the reference machine decides the verdicts (CI's bench job is report only on a shared runner about 1.85 times slower, D-140). Remedies if it must fit: a note-on rate limit inside one declick, or a shorter declick under a storm.
- Local clang (report only, other load): `BM_KickVoiceRetriggerStorm64` Arg 2 68.4 us per 64-sample block at 48 kHz (5.1%) and 67.4 us at 192 kHz (20%); bursts of 2 and 3 note-ons every 200 ms (the gated configurations) p99 3.2 to 4.2%; with the MSVC to clang ratio of about 1.19 (D-112) burst 3 lands near 5.0% on MSVC (margin risk P3-DSP-021/022).

## RESOLVED P1-DSP-011 (ADAA1 20 dB sweep improvement: tanh at live IIR 8x)
- **What fails:** "ADAA1 aliasing at 1 to 20 kHz 0 dBFS sweep is at least 20 dB below non-ADAA output", read per D-026 (D-017 sweep, drive 4, live IIR 8x, `AdaaOrder::First` against `AdaaOrder::None` in one `NonlinearStage`, worst tone against worst tone). Test "ADAA1 improves the live sweep over the naive shaper" (`tests/unit/test_aliasing.cpp`, label `aliasing`). Measured, identical on clang and MSVC: HardClip 34.2 dB, Cubic 27.3, Overdrive 29.4 pass; **Tanh 19.3 dB fails** (worst -63.8 dBFS without ADAA, at the 20 kHz tone, against -83.1 dBFS with ADAA1, at the 10 kHz tone).
- **Why:** below about 14 kHz the naive tanh at 8x already sits at the round-trip floor of the IIR 8x filters (-82 to -146 dBFS, D-015 80 dB first stage, D-017 unprotected band), and ADAA1 changes those tones by -0.9 to +1.6 dB: there is no shaper aliasing left for it to remove. The ADAA1 worst tone (10 kHz, -83.1 with, -82.1 without) is a filter-floor tone, so worst against worst measures the floor, not ADAA1. Per tone, at the tones where the naive shaper aliases above the floor, the improvement is 13.8 dB (16 kHz), 15.5 dB (18 kHz) and 21.9 dB (20 kHz, the naive worst). At IIR 4x Tanh improves 29.3 dB (its naive output is far above the floor there).
- **What was tried (Opus 5.5):** nothing changed in DSP or in the number; this is the first measurement of the D-026 reading, which the contract and D-026 flagged as unmeasured. Per the contract and the D-025 precedent the 20 dB stays.
- **Flag that hides it:** none. The test failed in the `aliasing` label until the resolution below.
- **What would unblock it (Joan or the evaluator):** one of: (a) read the text per tone over the tones where the naive output is above the oversampler floor (Tanh then passes at the 20 kHz naive worst tone, 21.9 dB, but misses at 16 and 18 kHz); (b) measure with a lower-floor oversampler (reference FIR 8x, where the sine fold reads about -109 dBFS, `test_aliasing.cpp`) so that worst against worst isolates the shaper; (c) a different drive for Tanh (at drive 4 it barely aliases at 8x); (d) accept 19.3 dB for Tanh as a logged exception. Each changes the D-026 reading, not the acceptance text.
- **Resolved by D-088 (approved by Joan, 2026-12-03):** the 20 dB is gated at the live default IIR 4x (worst tone against worst tone, drive 4): HardClip 29.6, Cubic 26.1, Overdrive 23.0, Tanh 29.3 dB, all pass on clang and MSVC. IIR 8x, the base rate and SineFold are printed only.
- **Reviewer's check (PR #3 DSP review), FIR 8x:** with the reference FIR 8x oversampler (floor about -109 dBFS) Tanh improves 39.2 dB worst against worst, so the 19.3 dB at IIR 8x measured the IIR 8x decimator leakage floor, not ADAA1.
- **Corrections to the "Why" above (PR #3 review):** (1) real shaper aliasing does exist below 14 kHz at IIR 8x: at the 12.7 and 14.25 kHz tones the naive tanh is above the floor, so "no shaper aliasing left" holds only below about 11 kHz. (2) The 16 and 18 kHz per-tone improvements (13.8 and 15.5 dB) were limited by the ADAA1 output reaching the floor; at FIR 8x every tone from 12.7 kHz up improves by at least 24.6 dB.

## NOTE P3-DSP-010 (acceptance scope: resonator peaks within 1 cent)
- Each resonator peaks at its tuned frequency within 1 cent at every setting (tested 44.1 to 192 kHz, F1 to E7). When the whole bank sounds at once, the skirts of neighbouring resonators pull the composite spectral peaks, and the pull grows as resonators get closer together or ring shorter. Measured in the tests: within 0.38 cents for 32 harmonics of A2 (T60 1 s), 16 of F1 (2 s) and 24 of C3 (1 s at 96 kHz). A model of the same bank gives 1.6 cents for 32 harmonics of F1 at T60 1 s, and 4 to 5 cents, or peaks merging, for scale tunings a semitone or tone apart at T60 of 1 s or less. That is physics, not tuning error, so no flag hides anything.
- **Tests:** `tests/unit/test_resonator_bank.cpp`, "a single resonator peaks ..." (every setting) and "impulse response peaks ..." (whole bank, the settings above).
- **Suggested wording:** "Each resonator's impulse-response peak at its tuned frequency within 1 cent; the whole harmonic bank within 1 cent for T60 >= 1 s at A2". Pre-compensating the tuning for the composite peaks is possible (an iterative solve when parameters change) if the evaluator wants it.
- **Update (review of PR #6, D-059):** the pre-compensation is now in: on a settings change the bank solves for centres that put the whole bank's peaks on the tuned frequencies (at most 6 rounds, 7 to 131 us). Measured whole-bank peaks within 0.05 cents at the hard settings above (32 harmonics of F1 at T60 1 s and 0.1 s, chromatic from F1 at 1 s, dense scales at 0.25 to 0.5 s). What remains is physics: with r = smallest neighbour spacing / bandwidth (bandwidth = ln(1000) / (pi T60) Hz), every tuning resolves when r >= 0.75; below about r = 0.64 neighbouring peaks merge into one and no compensation can separate them (for example chromatic from F1 at T60 0.25 s, r = 0.30). `ResonatorBank::peaksResolved()` reports which side a setting is on. Tests: "whole-bank peaks within 1 cent at the hard settings" and "resolvable boundary" in `tests/unit/test_resonator_bank.cpp`.
- **Suggested wording (updated):** "Whole-bank impulse-response peaks within 1 cent of the tuned frequencies whenever neighbouring resonators are at least 0.75 bandwidths apart; closer, the peaks merge and the bank reports it."
- **Resolved (PR #6 merge-readiness, D-176):** the wording above is now the acceptance reading in `docs/contracts/P3-DSP-010.md` ("neighbouring resonators at least 0.75 bandwidths apart"; the feature_list text is unchanged), tested by "whole-bank peaks within 1 cent whenever neighbours are at least 0.75 bandwidths apart" (83 settings measured, worst 0.048 cents). The solve no longer runs on the audio thread: setters and `process()` apply a published design or the plain tuning, and the contract sets a 13.3 us p99 block budget (`BM_ResonatorBankAudioPath`). Nothing is left open here; P3-DSP-010 waits only for its dependency P1-DSP-009 (D-153).
- **Amended (PR #6 third review, D-176):** the 0.75 boundary was the solver's limit. With each peak bracketed in its window and damped rounds the bank resolves from 0.6 bandwidths, with tilt up to +-6 dB/oct when the lowest Q is at least 1.4 (and, without tilt, from 0.75 at any Q); an independent solver confirms the settings outside that region that the bank leaves unresolved. Wording in `docs/contracts/P3-DSP-010.md`.

## NOTE P3-DSP-026C (44.1 kHz transition band: the distorted reverb loop part)
- **Context:** P3-DSP-026C (`feature_list.json` on PR #3's branch, with its own NOTE there) tracks the 44.1 kHz gap of the normalised half-bands: the passband ends at 18.4 kHz, inside the 1 to 20 kHz sweep. The third review of PR #8 measured the same family inside `DistortedReverb`'s loop: Live -53.2 to -59.5 dBFS and Reference -62.5 / -62.7 dBFS at 44.1 kHz (gates -60 / -80), worst tone 19996 Hz.
- **Status for the loop:** closed by D-086 (an elliptic band-limit on the loop input below 48 kHz). The sweep now gates 44.1 kHz for every quality and passes (numbers in D-086). The shared half-bands are unchanged, so P3-DSP-026C stays open for the shaper groups (`NonlinearStage`, including the distortion after `GatedReverb`): nothing here fixes them.

## RESOLVED P2-ANA-013 (punch/tail boundary with a louder second harmonic, under a 25 Hz tremolo, and asym under noise; tok against a bright body; hard cuts): narrowed to limits, evaluator re-run pending
- **Was:** the third evaluation of PR #19 read the 120 ms boundary at 16.7 to 201.8 ms in 98 of 252 probes whose body has its second harmonic 6 dB above the fundamental, and the tremolo kick of seed 16 at 435 to 450 ms in 3 of 7 phases.
- **Diagnosis and fix:** (1) the zero-crossing phase model of D-219 assumed two crossings per cycle; that body has four, unevenly spaced, and leaves 0.357 rad on a steady tail. The model now reads crossing patterns of 2, 4 and 6 per cycle (D-270), with two guards for the longer patterns and an edge-of-scan fix (D-272). (2) The tremolo kick has an exponential pitch fall (no kink) and a flat envelope (no corner), so no cue applied and the flux and knee fallback returned an arbitrary point on the hold (349.9 ms even without tremolo); the tremolo only moved it. The boundary of such a kick is now the pitch settle time read on the crossing pattern (one semitone, as `pitch_settle_ms`), which no level change moves, and `analyze_signal` keeps it instead of the median of flux, knee and settle (D-271).
- **Evaluation round 1 of PR #41 (FAIL) and round 2:** with other noise seeds and body start phases the asym body with a punch decaying at tau 80 ms under -60 dBFS noise still read 18.7 ms (12 of 28 in the evaluator's probe). The noise at the quiet end put the settle fallback's pattern gate just over its fixed 0.03 rad. The gate is now relative (a longer pattern must halve the error), and a fine scan that lands near its edge is run again around its answer (D-274).
- **Re-run (`tools/kicklab/tests/test_acc_boundary_grid.py`, slow tests with `KICKLAB_RUN_SLOW=1`):** the reconstructed 2016-probe grid at 5 ms, main 138 misses, now 0 (h2loud 133 of 252 to 0); the same grid with one of 7 body start phases per probe, boundary 0 misses; asym at -60 dBFS for 30 seeds x 7 start phases, 0 of 210 (74 at 959aa19); the noise family of the grid for 30 seeds across 7 start phases, 0 of 10080 (44 at 959aa19, asym and one tanh2). The tremolo kick of seed 16 at 7 phases and without tremolo reads 78.8 ms against an analytic 78.35 ms, and end to end within 5 ms with AM 25 Hz and 30 percent at every phase. The evaluator's probes at 959aa19, then now: asym phase probe 15 to 0 of 392; random-start-phase grid 40 to 35 of 2016 (main 165; the 35 were square-body tok misreads, fixed in round 3 by D-277: now 0); -50 dBFS noise 2 to 0 of 294; vibrato tail 8 to 0 of 56.
- **Limits that remain (none asserted; counts in D-275):** tail that keeps falling 55 to 50 Hz after a linear sweep, 14 of 28 linear-ramp probes read 125 to 127 ms; sub-octave louder than the fundamental, 40 of 84 (11.7 to 19.3 ms or 125 to 130 ms; at 0.8 sub level 1 of 84); inharmonic partial at 2.41 x (-4.4 dB) or 2.76 x (-12 dB), 72 of 168 (16.7 to 95.8 ms); asym at -50 dBFS with a 150 ms punch, 2 of 2016; a fast exponential fall (tau 15 ms) of a body with a pattern of 4 under tremolo reads a clear sweep end at about 1.6 times the one-semitone settle time (36 of 576 tremolo-family probes, D-219 limit 4, unchanged in kind); a body whose shape changes during the sweep has no fixed pattern; patterns of more than 6 crossings per cycle are not tried.
- **Tok and gate type (evaluation round 2 of PR #41, fixed in D-277 and D-278):** the tok end is read against the body's own high band, with a 2 dB floor below which the tok is NaN with `tok_status` `low_contrast`; the release slope is read on samples near the end of the hold. Evaluator probes at 9bbba4d, then now: click contrast 22 to 0 of 630, random-start-phase grid 35 to 0 of 2016, hard-clipped h2loud tok 28 to 0, hard cuts 45 to 0 of 108 (natural decays 12 of 12 kept). The NOTE on these items is removed: all three are fixed.
- **Limits of the tok (none wrong, counted in D-277):** a click less than 2 dB above the body's high band is not measurable (48 kHz, start pitch 220 Hz: square x0.4 38 of 126, saw x0.4 62 of 126; none at x0.6 or above); the floor is 0.47 dB under the lowest of the evaluator's x0.6 cases (2.47 dB, square at 96 kHz), because wrong ends occur up to 1.93 dB.
- **Real kicks (198 sampled full kicks, read-only, D-279):** boundaries of `segment` against main: 185 within 1 ms, 12 moved by more than 5 ms. Tok: 41 not measurable (36 read the 30 ms cap before), 55 of 157 measured shorter by more than 5 ms (median 14 to 9 ms). Gate: 15 `gated_fade` to `hard_cut`. `FEATURE_VERSION` is 9; `data/targets` and the report keep version 7 numbers until the next `kicklab analyze` and targets run.
- **Blocks:** P2-ANA-013 stays `passes: false` until the evaluator re-runs it; P2-ANA-014, 015, 016, 019, 021 and 024 wait for that flip (014 to 016 also have their own entries below).

## BLOCKED P2-ANA-015 (SHS reads the octave on a steady, heavily clipped tail)
- **What fails:** the acceptance "heavily clipped synthetic tonal tail fundamental recovered within 30 cents where pYIN fails". Fixture of `test_acc_pitch_families.py`: `0.8 clip(drive (sin 2 phi + mix sin(phi + 0.3)))`, f0 40 to 70 Hz. Steady tail, **drive 16, mix 0.15: SHS reads the octave (1200.0 to 1200.2 cents) in 18 of 18 cases** (every f0 of the grid at 44.1, 48 and 96 kHz), with 100 percent of the tail frames voiced, and pYIN fails there too, so the criterion applies. After an exponential sweep the error is 1201.6 to 1203.2 cents, and a log sweep reads the octave as well. The evaluator's probe had 486 cases (drive 4, 8, 16; mix 0.15, 0.2, 0.25; steady, exponential and log sweeps; three rates). Where pYIN does not fail (mix 0.25, drive 16, after an exponential sweep) SHS is at 41.5 to 43.2 cents, and after log sweeps at 1095 to 1215 cents; those are not covered by the criterion and the second one is the warp blocker in the entry below.
- **Cause, as far as known:** the fundamental line is 22.4 dB below the octave line, the same level as for drive 8 with mix 0.15, which passes, so the line ratio alone does not explain it. D-217 documents mix 0.12 as the limit of this fixture and fixed the steady tail at octave mix 0.22 to 0.3; this case is mix 0.15 at a heavier clip, inside the stated working range. Hypothesis, not traced: the heavier clip changes the harmonic series of the octave line enough that the odd-against-even test of the octave check (D-217, -30 dB) no longer moves the pick down.
- **What was tried:** D-217 (octave check on peaks, bounded refinement, seed octave fold; Fable 5.2, high effort, after Opus 5.5). The steady drive-16 case was in neither D-217 nor the entry below, which covers SHS on corner sweeps only (up to 243 cents).
- **Flag that hides it:** none. How the consensus of P2-ANA-017 treats these frames was not measured here.
- **Blocks:** P2-ANA-015 itself (`passes: false`). It adds to P2-ANA-014 and 016 behind P2-ANA-017 and everything that waits for it (018, 022, 023, 025, 027, 028, 029, P2-DOC-002), so clearing 014 and 016 alone would not release them.
- **What would unblock it:** a period-doubling check that does not depend on the line ratio: for a pick f, compare the autocorrelation of the hard-limited signal at lag 1/f and at lag 2/f (the cycles of the fixture alternate because of the fundamental term, so lag 2/f should be clearly higher whatever the clip) and move the pick down an octave when the doubled lag wins. Untested. It must also be judged on real kicks (accepted frames and files with a tail pitch at par with the committed code, as for the entry below).

## BLOCKED P2-ANA-014, P2-ANA-015, P2-ANA-016 (pitch trackers on sweeps the warp model cannot describe) and P2-ANA-017 (consensus shares the error)
- **What fails:** each tracker alone must stay within 20 (pYIN), 30 (SHS) and 50 (PESTO) cents. On sweeps outside the stretched-exponential family of the shared warp model they do not (48 kHz, confident frames from 30 to 375 ms, worst cents, sine / tanh; the same within 1 cent at 44.1 and 96 kHz for the sine):
  - linear in semitones over 100 ms then flat: pYIN 134.2 / 134.5, SHS 121.4 / 120.8, PESTO 135.8 / 130.9;
  - linear in semitones over 150 ms then flat: pYIN 145.7 / 16.1 (on 38 frames), SHS 109.4 / 1669.4 (an octave error on single frames), PESTO 127.8 / 346.4;
  - linear in Hz over 150 ms then flat: pYIN 52.2 / 23.1, SHS 242.1 / 199.3, PESTO 306.0 / 323.3;
  - two exponentials (15 and 80 ms): pYIN 26.1 / 25.6 (SHS 28.8 and PESTO 16.6 are inside their tolerances).
  The three trackers read the same warped copy, so they are wrong together and the consensus of P2-ANA-017 accepts the frames: `track_pitch` accepts 9 to 12 of 67 to 69 frames that are more than 50 cents off on the two linear-in-semitones sweeps (worst 146 cents) and 3 to 4 on the linear-in-Hz sweep, at all three sample rates.
  Fixed in this round and tested: stretched exponentials, a hyperbolic fall, an exponential fall in Hz and steady tones at 44.1, 48 and 96 kHz; the steady clipped tail at octave mix 0.22 to 0.3; the octave check (D-217).
- **This is a limit of the method, not a physical one.** The pitch of these signals is measurable: a prototype that refits the warp per frame from the phase of the fundamental line reads all of them within 10.1 (pYIN), 14.2 (SHS) and 31.5 (PESTO) cents.
- **What was tried (Fable 5.2, high effort, after Opus 5.5):** the free-form warp with a verification step and four variants of it, each measured on synthetic sweeps and on 60 to 120 sampled real kicks (D-217 has the numbers). All of them lose accepted frames on real kicks (27 to 44 percent), and the plain free-form warp loses whole files where a harmonic is stronger than the fundamental. A tighter acceptance threshold for the parametric model trades one failing shape for another.
- **Flag that hides it:** none is needed. The shipped code is the committed warp plus fixes that are neutral on real kicks (D-217). The failing shapes are defined in `tools/kicklab/tests/test_acc_pitch_families.py` as `UNRESOLVED` and are not asserted. The four features stay `passes: false`.
- **What would unblock it:** a warp or tracker that (1) follows the pitch frame by frame without a parametric family, (2) uses every harmonic, so that a second harmonic 12 dB above the fundamental cannot pull it between lines, and (3) is judged on real kicks as well as on fixtures: accepted frames per file, files with a tail pitch and the error against a model-free arbiter must be at par with the committed code before it ships. Candidates: a harmonic-comb phase tracker for the warp, or tracker windows of 2 to 3 periods with a path search across octaves so that no warp model is needed. For P2-ANA-017, a check of the warp by a measurement the trackers do not share; the phase-residual check that was tried blinds a third of real frames because real kicks contain pitch steps and wobble that it reads as model error.
- **Not covered by this entry:** SHS on the steady drive-16, mix-0.15 clipped tail reads the octave (18 of 18); it has its own entry, BLOCKED P2-ANA-015, above.

## NOTE P2-ANA-013, P2-ANA-019, P2-ANA-020, P2-ANA-022 (fixed in the PR #19 second round; limits that remain)
- The evaluator's findings on these four features were fixed and tested at the acceptance tolerances (D-219 to D-221). The third evaluation found P2-ANA-013 still failing for a body with a louder second harmonic and for a tremolo kick; both are fixed by D-270 to D-272, the asym misses under noise of the PR #41 evaluation by D-274, and the tok and gate-type misses of its second evaluation by D-277 and D-278 (RESOLVED P2-ANA-013 entry above; limits in D-275 and D-277). Each decision lists what the method still cannot do, with counts. None of these limits is asserted in a test and none is claimed to be physical, with two exceptions that carry their proof: a bell whose bandwidth holds no partial of a noiseless stationary tail (D-220), and tremolo on a pulse-train carrier, where the rates fm and fc - fm give identical samples (D-221).
- The ones most likely to matter on real kicks: the boundary of a kick whose body has more than six zero crossings per cycle, or a shape that changes during the sweep, falls back to the envelope cues (D-219, D-270); a comb weaker than about gain 0.26, or with a delay within 4 percent of a multiple of half the pitch period, is reported as no comb (D-220); a tail whose pitch never settles inside the window keeps the one-band AM estimate and its bias near half the tail pitch (D-221).

## BLOCKED P3-DSP-026, P4-ENG-001 (rich layers at high notes: saw, square and triangle layers miss the aliasing gates through the bus clipper)
- **What fails:** a kick whose layers are saw, square or triangle (not sine) misses the aliasing gates at high fundamentals, in the voice's bus clipper at 4x and 8x alike. Reviewer's sweep (PR #5 round 2, drive +3 dB, 232 fundamentals from 65 Hz to 21.6 kHz, aliased tones below 20 kHz, FFT 65536, non-harmonic bins):
  - Live (IIR 4x or 8x + ADAA1, gate -60 dBFS), worst: square +6 dB -41.5 dBFS (fails from f0 3230 Hz, worst between 5 and 10 kHz), saw +6 dB -42.3 (from 3311 Hz), square 0 dB -45.5 (from 3311 Hz), saw 0 dB -52.5 (from 4688 Hz), triangle +6 dB -53.4 (from 7330 Hz). `LiveHq` (8x) fails almost the same points: -42.9 saw, -41.7 square, -53.7 triangle. Up to f0 2 kHz every waveform passes (worst -68.9, square +6 dB at 500 Hz to 2 kHz; below 500 Hz at most -85).
  - Reference (FIR 8x + ADAA2, gate -80 dBFS): square +6 dB has 26 of 138 points below 2 kHz over the gate (worst -71.8), square 0 dB 13 (worst -73.6); saw +6 dB worst -53.7 between 2 and 5 kHz and -44.4 above 5 kHz.
  - Sine layers pass (worst -65.6 live at +6 dB), and a sine plus its octave misses (-48.8 at f0 10542 Hz, whose 2f0 = 21084 Hz sits in the transition band). With the bus clipper off every case is below -96 dBFS.
- **Cause:** layer content between 20 and 24 kHz (a high note's upper harmonics, up to the Nyquist of the 48 kHz base rate) is only partly removed by the half-band decimator and image filters, whose transition band reaches 24 kHz. It is oversampled and clipped as if it were in band: the clipper's intermodulation of that content with the fundamental, and its images, fall below 20 kHz as inharmonic tones. This comes from the oversampler of main (`dsp/Oversampler.h`, D-015) and from the voice summing the full-band layers before the clipper, not from the 4x / 8x rule (D-236).
- **Candidate fixes (a separate change):** (1) band-limit the bus below the transition band (for example a linear-phase or steep IIR low-pass at about 19 kHz at the base rate) before the clipper, at the cost of removing the top octave of high notes; (2) render the layers at the oversampled rate (band-limited oscillators at 4x or 8x, then the clipper, then one decimation), which keeps the harmonics up to 20 kHz and removes the base-rate transition band from the signal path, at several times the oscillator cost.
- **Owner (moved from P1-ENG-004 by D-255):** P3-DSP-026, the aliasing gate for every nonlinear block and for the full chain (the voice's bus clipper fed by rich layers is that chain). The fix is a voice change (band-limited bus or layers at the oversampled rate), not a renderer change: P1-ENG-004's `ReferenceRenderer` only wraps the voice, so its output and its golden file move with the fix (`KM_DSP_VERSION` bump), and its contract does not claim the -80 dBFS gate for these layers.
- **Features affected:** the reference render through the voice (-80 dBFS gate, HQ settings), P4-ENG-001 (live renderer with the same algorithms: the -60 dBFS gate) and through them P4-PRF-004 (the 5 percent live budget moves if the layers are rendered at the oversampled rate) and P3-ENG-AA01 (live drive-aware oversampling: its sweeps used sine inputs). Not a new feature: the follow-up is named in PROGRESS.
- **Flag that hides it:** the voice test gates the three waveforms up to 2 kHz only (`test_voice_aliasing_stacked.cpp`, "saw, square and triangle layers up to 2 kHz ..."); the bus clipper sweeps of main use sine inputs.
- **What would unblock it:** one of the candidate fixes, then the same sweep (232 fundamentals, five waveforms, 0 and +6 dB) at the two gates.
- **Fix on branch feat/p3-aa-gate (D-310, D-355, D-356), evaluator to confirm:** candidate fix (1), a band-limit (elliptic, 0.375 to 0.4167 fs) before the bus clipper and before each route's first shaper segment. The same sweep now reads, worst per rate: Live 48 kHz -63.2 dBFS, 96 kHz -75.5, 44.1 kHz to 0.4167 fs -62.3; Reference 48 kHz -92.3, 96 kHz -98.2, 44.1 kHz -89.9; tanh +12 dB group on the tok chain -76.2 Live and -96.0 Reference (`test_voice_aliasing_rich_layers.cpp`). Close this entry when the evaluator passes P3-DSP-026.

## BLOCKED P4 (reprocess passes above a few dB of drive: D-254 drops them)
- **What:** since D-254 every reprocess pass of a shaper group is a shaper in the D-190 layout rule. Two passes outside their linear range are accepted only as two monotone saturators at an argument of at most 3.25 with at most one corner; three or more never. So tanh at +12 dB (argument 3.98) keeps one pass of five; a hard clip keeps one pass at any drive outside its linear range; folders and the bitcrusher keep one. `describeGraph` raises `kIssueLayoutRejected` and `GraphBlock::passes` says what runs.
- **Why:** measured at 48 kHz, 0 dBFS tones, before D-254 (one oversampling pair per group, every pass inside it): tanh +12 dB two passes -45.5 Live / -66.4 Reference on the 1 to 20 kHz sweep, three passes -53.9 / -75.3 in the kick band; inflator +12 dB five passes -43.1 / -64.1; sinefold +12 dB four passes -22.2 / -33.9 (gates -60 / -80).
- **Where to reopen (P4):** a higher factor per pass (each pass with its own pair, at the cost of filters), an offline 16x or 32x tier for the reference render, or a lower internal level between passes (a gain stage that keeps each pass's argument under 3.25, made up after the group). The style presets (P6) that want stacked passes are the trigger.
- **Gate that holds it:** `test_layer_graph_round1.cpp` "reprocess passes count as shapers ..." (11 types x passes 1 to 5 x +6 and +12 dB, both qualities, label aliasing).

## KNOWN EXCEPTION P4 (diode at +48 dB in Live: -59.5 dBFS against the -60 gate)
- **What:** one shaper group of type diode at +48 dB of drive (argument 251) reads -59.5 dBFS of aliasing in the kick band in Live, 0.5 dB over the -60 gate. D-019 asks for 16x above an argument of 16, but BRIEF 6.2 keeps 16x offline only (D-254 round 2), so Live stays at IIR 8x and `describeGraph` sets `kWarnLiveQualityReduced` in `GraphDesc::warnings`. Every other type meets -60 at every drive to +48 dB at 8x; Reference (FIR 8x) reads -89.6 at worst.
- **Wider than the pin (2026-12-26, D-645):** between the 6 dB steps of that sweep the same diode reads -59.92 at +46 and -59.70 at +47 dB. +44 dB passes with -60.5. Same cause, same sound as before. Held by "the live diode just below +48 dB is no worse than its known exception".
- **Pinned by:** `test_layer_graph_round1.cpp` "one shaper group meets the kick-band gates ...": the diode +48 dB Live case is gated at exactly -59.5, every other case at -60. A change that makes it worse fails.
- **Both figures (DSP review round 3):** on the 16 committed kick-band tones the diode +48 dB Live case reads -59.509 dBFS (pinned at -59.5). Over all 48 kick-band tones it reads -58.81 dBFS at 3618 Hz, 1.2 dB over the gate. On that tone at +48 dB every other type is only 0.1 to 0.7 dB inside the gate: overdrive -60.08, halfsine -60.15, cubic and inflator -60.16, hard clip and bitcrusher -60.29, tanh -60.70.
- **Follow-up:** add the 3618 Hz tone to the +42 and +48 dB cases of the sweep, each pinned at its measured value. The -59.5 pin has 0.009 dB of margin on other compilers: if it trips on MSVC or macOS, re-pin at the measured value plus a stated tolerance, no looser.
- **Where to reopen:** P4 (live rendering): a Live 16x tier needs a change to BRIEF 6.2 (Joan), or a lower drive ceiling for the diode in Live, or a better ADAA for the diode's corner.

## OPEN F1 P6 (bell bound blows up near repeated real poles, `biquadL1`)
- **What:** `biquadL1` stays an upper bound, but its partial-fraction tail divides by the pole gap, so it is far too loose where the two poles meet: at Q 0.5 for cuts and shelves, and at Q x A = 0.5 for a peak cut (-6 dB at Q 0.707). Reviewer's figures (DSP review round 3): low cut 30 Hz Q 0.5, bound 32,407 against a true L1 of 2.26; low shelf 40 Hz +6 dB Q 0.5, bound 11,946 against 2.00; peak 200 Hz -6 dB Q 0.707, bound 22.4 against 1.71.
- **Effect:** spurious 8x, a spurious `kWarnLiveQualityReduced`, and pair rejection at one exact Q or gain: `[tanh +6 | low shelf 100 Hz +3 dB Q 0.5 | tanh +6]` drops the second tanh; at Q 0.6 it is kept.
- **Fix:** also compute the convolution-form tail `|y0| / (1 - rho) + |y1 - p1 y0| / (1 - rho)^2` (rho the larger pole modulus) and take the minimum of the tails.
- **Test to add:** bound / true L1 <= 3 across a fine Q sweep through the singular point, for every bell type, 20 Hz to 18 kHz.
- **Close before:** P6 preset fitting.

## OPEN P4-PRF, P6 (a worst-case legal graph is over the live and background budgets: per-preset budget check needed)
- **Numbers, re-measured after D-254 round 2 (no Live 16x tier; local clang Release, loaded machine, wall clock per 64-sample block, CPU time for the render; median of 3; not the reference machine):** `BM_KickVoiceWorstGraph2s`, variant 1 (four groups at +30 dB, diode, tanh, overdrive and hard clip on tok, punch, tail and bus, every segment on the top Live tier, IIR 8x; 12 bells; flanger, ring, disperser, phaser, resonator, both reverbs): 48 kHz Live p50 54 us, p99 137 us per block against 66.7 us (5 percent of a core), 2 s render 68 ms CPU (budget 60 ms); 48 kHz Reference p50 56 us, p99 141 us, 2 s render 89 ms CPU (budget 150 ms); 192 kHz Live p50 49 us, p99 98 us against 16.7 us, 2 s render 297 ms CPU; 192 kHz Reference p50 54 us, p99 132 us, 359 ms CPU. Variant 0 (the requested five passes at +24 dB, cut to one pass per group): 48 kHz Live p50 44 us, p99 95 us, 68 ms CPU; Reference p50 61 us, p99 155 us, 89 ms CPU. Round 1 (with the 16x tier) read 141 ms Live for variant 1. The heavy graph of PR #33: 39 us CPU per 64-sample block Live (2.9 percent), 69 ms CPU per 2 s kick Live, 81 ms Reference. `describeGraph` + `configure` (DSP review round 3, F2; min of 9 x 400 calls, loaded machine): 12 bells 16.6 us, 20 bells 31.0 us, 20 bells with 4 groups x 5 passes and 7 effects 34.3 us, over the contract's 30 us (P1-ENG-003 contract, section 7). About 1.4 us per enabled bell goes to `bellBound` over 11 rates on every `setParams` (D-254 round 2).
- **Fix before P4 wires automation to `setParams`:** cache the bound per bell (recompute only when that bell's settings change), or bound only the rates in use (host rate and its oversampled rates). Also: round the stored `GraphBlock::bound` up when it is narrowed to float (today it can sit up to 1e-7 relative below the double bound); and a finite, decay-dependent reverb bound in place of `kUnboundedLevel` to recover Live CPU after reverbs.
- **Gate (to add with P4/P6):** a per-preset budget check: every committed style preset renders a 2 s kick within the background budget (60 ms standard, 150 ms reference) and its live p99 block stays under 5 percent of a core on the reference machine; a preset over budget fails CI. Optimisation waits for that gate (D-254 changed the worst legal patch). A per-preset gate does not protect a hand-dialled patch: a user can still build the worst legal graph above, which stays over the live budget until the graph is optimised or the editor warns (P6).

- **First p99 per bundled preset (P4-PRF-001, host simulator, three runs on a shared 2.1 GHz cloud VM, not the reference machine):** live 3.6 to 6.8 percent of a core at 128 samples and 3.7 to 6.9 at 64; five of six presets are over 5 percent there. The median block takes half of that. Cached hits read 0.31 to 0.36 percent at 128 samples against 0.3. Which part of a kick makes the costly blocks was not looked into.
- **Blocks in which a note starts** read far more: live 7.0 to 14.9 percent of the block period, cached 1.0 to 2.0. They are under 1 percent of all blocks, so a p99 over all blocks passes without them. The budget holds for the p99 of all sounding blocks; these get a limit of their own after the reading on the reference machine (D-573).
- **Needed:** the reading of `scripts\bench.ps1 -HostSimulator` on the reference machine (FOR_JOAN section 7) before those two set limits.

## HOLD torch 2.16 (pull request 81): compare the pitch figures first
- **Why:** the PESTO pitch tracker runs on torch, and its readings are part of the pitch statistics in `data/targets`. The tests pass with 2.16 within their tolerances, but no stored target was computed with it.
- **Also not covered by a test in CI, as far as known:** the PANN embeddings, whose weights are downloaded separately. 2.16 removes `torch.jit.script`, `trace` and `load`; the installed pesto, panns, torchlibrosa and torchaudio code was searched and does not call them.
- **What would unblock it:** one `kicklab analyze` of the library with 2.15 and one with 2.16, and a comparison of the pitch figures. If they agree, merge with the licence row; if not, decide about new targets.

## OPEN P4-CCH-007 idle CPU of the render thread (measure on the reference machine)
- **What is open:** contract row 6 asks for under 0.05 percent of a core when idle. A 10 ms poll reads 0.24 to 0.44 percent on the cloud VM, and so does a thread that only sleeps, so the absolute figure cannot be shown there. The test passes on the difference (D-493).
- **Unblocks it:** run `ctest --test-dir build -L perf` on the reference machine before the processor starts the executor (P4-CCH-003), and read the case "the worker is quiet and low priority".
- **Where to read it:** the case prints `KM_READING` lines, and CI shows them in the step "Measured readings" of each build job (`scripts/print_readings.py`), Windows included.
- **Windows CI (2026-12-24), not passed:** 0.034, 0.071, 0.085, 0.038 and 0.038 percent in five runs, over 0.05 in two of them, at 64 wakes a second. D-420 as amended leaves that as it is; the ways out with figures are in D-459. Read it on the reference machine, and also inside the host: `ctest` runs with the default clock tick, and a host that asked for a faster one makes the idle worker wake about 95 times a second.
- **macOS CI (2026-12-24), not passed:** 0.148 and 0.163 percent at 156 and 168 calls in two seconds (runs 51490094712, 51501800002); a bare wait on the same timer costs as much. Next levers: one periodic timer that stays instead of one per wait, and one worker for all instances (P4-CCH-008).
- **Fallback if it is over:** a longer wait after several idle passes (planner decision), or the shared pool (P4-CCH-008).
- **Also open there:** the p99 of `RenderCache::find` (budget 0.5 us, D-491) and the p99 of `RenderCache::insert` with one eviction (budget 2 us). Both were only measured as medians on a cloud VM (0.28 and 0.17 us).

## CLOSED P4-CCH-003 contract (the five demands of the cache lane are in it)
All in `docs/contracts/P4-CCH-003.md`, Amendment 1, and in the code:
- **Bytes in flight (D-494):** at most one finished render outside the cache (D-532), test "one finished render in flight".
- **Shutdown exclusion (D-494):** the engine guards itself with `CallbackGate`: no callback overlaps `stop()` (D-531). The executor outlives the engine.
- **Pins (D-491):** `release()` ends every player before `stop()`, so every pin is back at 0.
- **Cache fill (D-495):** rule 2 and `renderNext()`: default ceiling, no playback gain. `InstanceRenders::render()` passes no other options.
- **Sample rate (D-495):** `KickEngine::prepare()` uses `quantiseSampleRate(rate)` for everything (D-535), test "a render at a fractional rate is the render its key names".

## NOTE P6 (graph parameters that do not reach the sound yet: do not fit them)
- Shaper `shape` (Character) on every type but the diode, the inflator, the wavefolder (D-645) and the waveshaper (D-676), and the drawn curves of the groups are keyed and saved but not rendered by the layer graph (D-253 item 5). Vocoder, formant, multiband and transient pass through (reserved, `kIssueReservedBlock`). Notch and band-pass bells sound since D-644. Reverb `damping` had no effect either until D-674, and was missing here. Reverb `mod` and phaser `spread` sound since D-675 and D-677. Reverb `size` sounds since D-678. The fitter must hold these at their defaults until their mapping lands.


## RESOLVED P1-ENG-008 (DC after 100 ms: the bus clipper makes DC again, and no causal filter after it removes it without reshaping the kick)
- **Resolved for the rendered products by D-265 (option A):** an offline zero-phase 12 Hz subsonic removal in `ReferenceRenderer`, before the normaliser and after the limiter where it reduced gain. Worst DC 3.4e-4 over the 19 fixtures, products A and B, 44.1 to 192 kHz; the fuzz case passes. The live voice keeps the defect: see ACCEPTED LIMITATION P4-ENG-001 below. History below.
- **What fails:** "DC after 100 ms below 1e-3" (D-260, Blackman-Harris weighted mean from 100 ms to L) on the delivered and cached kick and on the live voice: `asym_diode_dc` 0.024 to 0.029 (every note, 44.1 to 96 kHz), `effects_all_on` 0.0016 to 0.0122, `reverb_fdn_long` 0.006 to 0.014, `heavy_drive_chain` 0.0011 to 0.0077, `retrig_hits_repitch` 0.0013 (A1) and 0.0024 (C2 at 60 BPM), fuzz seed 1 iteration 3 0.0021. The live voice reads the same values (it is the same voice before the limiter).
- **The meter is sound:** decaying sines fitted to each failing tail (43.6 to 98 Hz, the measured decay) read at most 2.4e-5; each render high-passed at 25 Hz (zero phase) reads at most 2.3e-4. The readings are real content below about 13 Hz (4 / T).
- **Cause (taps before and after the voice's DC blocker and bus clipper, F1 to G2):** the bus clipper (tanh, default +6 dB, ceiling -1 dB) is the main source. Its input after the 7 Hz blocker reads 1.9e-5 to 2.3e-3 (5.1e-3 on `effects_all_on` F1, the phaser below); its output reads 1.3e-3 to 0.030, and an ideal `0.891 tanh(2 x)` on the same input reproduces the output DC to 3 digits (0.02937 against 0.02934 on `asym_diode_dc` F1). A symmetric clipper fed a fundamental with its second harmonic makes a constant cubic term, (3/4) a^2 b cos(phi), that follows the envelope (on `asym_diode_dc` it rises from 0.004 at 100 ms to 0.05 at 300 ms). Second source: the phaser of `effects_all_on` (resonance 0.95, 12 stages, 1 Hz loop high-pass, D-058) rings near 5 Hz at up to 0.15 before the clipper (5e-3 on its own at F1; disabling it cuts content below 15 Hz from 0.099 to 0.011 RMS). `asym_diode_dc`'s `shpA.bias` is inert (NOTE P6 above): the fixture's DC comes from the diode's shape, not its bias.
- **What was tried (Opus 5.5):** (1) a one-pole 5, 7 or 10 Hz DC blocker after the clipper (BRIEF 6.3 placement, the limiter being the final clipper): worst 1.1e-3 to 3.8e-3 on the voice, and its recovery tail after the onset makes `retrig_hits_repitch` worse (2.4e-4 to 2.3e-3). A causal filter cannot follow a DC that moves by 0.05 in 200 ms to within 1e-3 without a lag under about 4 ms, which is the kick's own band. (2) A third-order Butterworth high-pass at 15 Hz after the clipper (C++, in the voice): voice DC at most 6.1e-4 on every failing case, but its phase at the fundamental (40 to 70 degrees at 33 to 65 Hz) tilts the clipped flat tops: the voice peak rises from 0.89 to 1.16 to 1.42 on `all_layers_default` and to 2.06 on `heavy_drive_chain`, the true-peak limiter then takes 1.6 to 6.6 dB, and its gain riding on the asymmetric waveform makes DC again in the delivered kick: `asym_diode_dc` 2.2e-3 to 4.6e-3, `reverb_fdn_long` up to 3.2e-3, `effects_all_on` 1.2e-3. Not committed: it fails and changes every clipped kick. (3) Second-order 10 to 20 Hz and fourth-order 10 to 20 Hz variants (simulated on the taps): the ones that meet 1e-3 on the voice raise peaks the same way.
- **What would work, each a decision for the orchestrator (sound and contract trade-offs):**
  - A. Offline zero-phase DC removal in `ReferenceRenderer` before the limiter (subtract a forward-backward 10 Hz low-pass of the voice): simulated on the delivered kicks, worst 9.4e-4 with peaks moving by at most +0.09 (most +0.01 to +0.05). Passes products A and B but not the live voice; the onset gets a small baseline step (the low-pass looks ahead into the attack), and live and reference then differ by that baseline.
  - B. A causal 15 Hz high-pass in the voice (option 2 above) plus headroom for its overshoot before the limiter (a lower bus clip ceiling or output trim): passes the live voice; the delivered kick still needs A or a limiter that does not work in the tail. Changes the waveform of every clipped kick.
  - C. Keep the voice as it is and state the DC rule for the signal before the final clipper (BRIEF 6.3 wording): a contract change (test-engineer and planner), not an engine fix.
  - Separately, the phaser's near-5 Hz resonance is a P3 phaser defect worth fixing at its cause (a steeper loop high-pass or a high-pass at its output), whatever is chosen above.
- **Flag that hides it:** none; the fast cases "every corpus entry ... no DC after 100 ms", "the live voice path keeps the invariants", "other requests keep the invariants" and the fuzz case stay red on DC only (every other invariant passes).

## RESOLVED P4-ENG-001 (two golden files waited for the evaluator, KM_DSP_VERSION 7)
- **Resolved 2026-12-23:** the evaluator regenerated both files (D-448, D-450); the four tests and the version gate below pass. The rest of this entry is the record of why they failed.
- **What fails until then, after the merge of main 8d2e076:** ctest fast, exactly 4 of 815, and the version gate:

| Test or gate | File | Reason |
|---|---|---|
| "the golden record carries the DSP version of this build" | `dsp_version.json` | it records version 6, the build is 7 |
| "the DSP fingerprint matches the golden record" | `dsp_version.json` | all 15 renders move, by 0.045 to 0.110 against 5e-4; no table moves |
| "the reference render golden compares through the shared harness" | `reference_renderer_default.json` | case 3 only (heavy graph, ceiling -1 dBTP): 0.0335 against 5e-4 |
| "the reference render of the default preset matches its golden file" | `reference_renderer_default.json` | the same case 3 |
| `scripts/check_dsp_version.py --base origin/main` exits 1 (`scripts/test.ps1` and CI) | `dsp_version.json` | version 6 in the record, 7 in `CMakeLists.txt` |

- **Cause: the phaser change of D-444 and the bump, nothing else.** Every kick of the record has the phaser on (bus, mix 0.3); their disperser has 16 stages, so the live cap never applies. Bit-exact comparison with an unmodified build of main 8d2e076 (Linux clang, 15 renders each):
  - this branch with the phaser switched off in the kicks: 15 of 15 equal main;
  - this branch with only the phaser put back (1 Hz corner, no output flush): 15 of 15 equal main, and with version 6 all four tests pass.
- **What the evaluator regenerates (D-009, `docs/DSP_VERSION.md`):** `reference_renderer_default.json` first, then `dsp_version.json`, which also holds the hash of the first; both Windows tags are required. `layer_graph_default_voice.json`, `param_schema_*` and `tolerances.json` stay as they are.
- **Why it is not fixed here:** only the evaluator may change an existing golden file (D-009, D-447). The local stop hook stays red on this branch until it does.

## OPEN DC in front of the reverbs: a reverb multiplies the offset of a hard driven kick (own item, found with D-678)
**To be decided before the first bundled preset has a reverb on** (rumble and raw styles will). Not part of the Size slice (lead session, 29 December 2026). A later change of the sound of a reverb is allowed with a version step, since nothing is released.

Live DC after 100 ms in times the limit, 48 kHz, bus clipper off, Decay 1.5 s, fully wet, worst of the notes 24 to 60 in steps of 3 (`effects_all_on`: every note, its own Decay and Mix). Size 0.5 is the sound from before D-678.

| Kick and place of the reverb | No reverb | Type | Size 0 | 0.25 | 0.5 | 0.75 | 1 |
|---|---|---|---|---|---|---|---|
| `uptempo_05`, bus | 1.63 | FDN | 5.48 | 6.01 | 4.20 | 3.15 | 3.58 |
| `uptempo_05`, bus | 1.63 | plate | 13.66 | 9.02 | 3.57 | 8.28 | 14.50 |
| `uptempo_05`, tail, before its shapers | 1.63 | FDN | 3.09 | 4.12 | 7.84 | 2.93 | 3.85 |
| `uptempo_05`, tail, before its shapers | 1.63 | plate | 2.89 | 3.15 | 2.05 | 2.30 | 3.32 |
| `zaag_02`, bus | 0.65 | FDN | 3.04 | 2.57 | 2.14 | 1.44 | 1.52 |
| `zaag_02`, bus | 0.65 | plate | 6.03 | 5.40 | 1.42 | 4.66 | 2.14 |
| `effects_all_on` | 0.59 | FDN | 1.85 | 0.89 | 0.43 | 0.44 | 0.63 |
| `effects_all_on` | 0.59 | plate | 2.12 | 4.84 | 0.38 | 3.21 | 1.19 |

- `uptempo_01`, `raw_01` and the default kick stay under 0.3 of the limit everywhere. 44.1 and 96 kHz read much the same, but for the tail rows of `uptempo_05`: its 7.84 is 2.63 at 44.1 and 1.45 at 96 kHz.
- **No bundled preset has a reverb on,** no test sweeps these settings, and no limit or test was changed.
- **Cause:** the loop of a reverb passes an offset many times, so it adds up. Size moves the frequencies of the loop, and with them the reading.
- **Tried outside the repository:** a first-order high-pass in front of the reverb. At 20 Hz the bus rows fall to at most 2.7 and `zaag_02` to 1.4, at 10 Hz to 5.2 and 2.9. The tail rows of `uptempo_05` stay, up to 4.0: there the shapers behind the reverb make the offset. It would change every saved kick with a reverb.

## OPEN P4-ENG-003 phaser Spread near 1 goes over the live DC limit on one fixture (D-677)
- **Reading:** `effects_all_on` (phaser with 12 stages, 1 kHz, resonance 0.95) with its bus clipper off, live voice at 48 kHz, worst over notes 24 to 60 (velocity 127, 150 BPM), as a multiple of the limit (1e-3 x max(1, peak)):

  | Setting | x limit |
  |---|---|
  | Spread up to 0.5 (default 0.5) | 0.67 |
  | Spread 0.6 / 0.7 / 0.8 | 0.83 / 0.78 / 0.96 |
  | Spread 0.9 | 1.04 |
  | Spread 1 | 1.25 |
  | Spread 0.5, Frequency 300 Hz (possible before D-677 too, 44.1 to 96 kHz) | 1.53 |

- **Cause:** the lower stages of the fan move the resonance peak near the loop's high-pass down (15.9 Hz to 10.9 Hz), into the subsonic range. A lower Frequency does the same.
- **Not affected:** every bundled preset (none uses it), and the fixture itself, which holds Spread 0.5. No test sweeps this range.
- **State:** open. No limit, test or fixture was changed for it, and the knob is not limited for now.

## ACCEPTED LIMITATION P4-ENG-001 live voice DC after the bus clipper (D-453)
- **Status: accepted for now by Joan (2026-12-23, D-453).** The project reads this as valid for the usable-plugin milestone. Older documents cite this entry as "BLOCKED P4-ENG-001". The limitation is still there: the listed combinations break the DC rule and stay listed and guarded. They no longer block the feature; the evaluator judges the other rows and decides the flip. Everything else in the contract is in place (D-440 to D-447). Readings per row, 48 kHz unless noted:
  - Row 1: finite, under the safety ceiling, exactly silent after the end; sine tail peak at most the bus ceiling x 1.001. Overshoot of wide-band onsets, reported only: up to 1.52 x (`heavy_drive_chain`), 1.50 x among the presets (`frenchcore_01`, G2).
  - Row 2: 0 allocations, the first cached `describeGraph` included.
  - Row 3: **not met** (strict case on branch `tests/p4-live-dc-strict`, D-443). Row 4: all 21 listed combinations still fail alone, so none left the list.
  - Row 5: met. Voice with the clipper off 0.20 to 0.67 x the limit (4.31 on main); block 9.1 up to 15 Hz against a bound of 10 (18.2 on main). The phaser's low resonance is not gone: it moved from 18.2 at 6.5 Hz to 9.7 at 15.9 Hz, and for breaks of 1 kHz and up it can now lie on kick fundamentals (D-444, open question there).
  - Row 7: steps and bit identity met; the 12 listed 60 BPM combinations still break the DC rule. Row 6 fell away (D-440).
  - Rows 8 and 9: met.
- **What still fails, live DC with the bus clipper on (limit 1e-3 x max(1, peak)), the same at the three qualities:** `asym_diode_dc` 0.026 to 0.029; `effects_all_on` 3.0e-3 (F1) and 1.25e-2 (C2); `heavy_drive_chain` 7.3e-3 (C2); `reverb_fdn_long` 6.0e-3; a saw tail 8.5 to 71 x the limit, up to 62 x without a flanger (126 listed combinations); `retrig_hits_repitch` at 60 BPM 1.36 to 3.52 x. The phaser's own ringing no longer breaks the rule before the clipper (at most 0.67 x the limit), but it still shapes what the clipper turns into DC: at C2 `effects_all_on` reads 12.5 x the limit with the phaser on and 0.07 x with it off, at F1 3.0 x and 5.4 x.
- **What would remove it:** a fix that keeps flat tops, for example a bias before the clipper (D-443), as its own feature; or the high-pass of contract step 3 with a trim above 3 dB (D-440).
- **Shaper Bias adds to it (D-646, 2026-12-26):** with Bias on every group the live voice reads up to 12.7 percent of full scale (`raw_01` at C2, bias 1.0), 5.4 at 0.3 and 1.9 at 0.1; the table is in D-646. `asym_diode_dc` as saved reads 0.090 (F1) and 0.092 (C2) since its Bias sounds, the 0.026 to 0.029 above are the fixture at bias 0. Stored kicks stay inside the rule, and a test holds that. No bundled preset uses Bias; one that does must meet the rule.
- **For the user guide** (none exists yet):
  - "Bias makes a shaper push harder on one side of the wave and adds even overtones. Even a very small Bias changes the shape of the lows a little. It works best at low and medium drive: above +30 dB it does less and less, and from +44 dB nothing."
  - "High Bias shifts the wave off its centre while you play live, by up to about 13 percent of full scale in our tests. The stored version of the kick, which takes over once it has been rendered in the background, does not have that shift."
  - "Bias may have no effect in a kick with a hard clip that is not clipping, next to another shaper: Bias would make it clip, and the two together would add false tones. Switch that hard clip off and try again."
  - "Character of the diode: above +36 dB of drive the upper half of the knob does less, and from +44 dB everything above the middle sounds like the middle."
- **Tried 2026-12-25 and dropped (D-601):** the mean of the last cycle subtracted after the clipper, and the same mean as a bias in front of it. Figures and what is left to try: `docs/drafts/P4-ENG-001_live_dc_study.md`.
- The rest of this entry is the history before the implementation.
- **What fails:** the live-path DC check, formerly in "the live voice path keeps the invariants" (P1-ENG-008), now the flagged case below (D-260 meter, limit 1e-3 x max(1, peak)), 21 of 114 checks at 48 kHz, Eco, Live and LiveHq alike:
  - `asym_diode_dc` 0.026 to 0.029;
  - `effects_all_on` 4.3e-3 (F1) and 1.2e-2 (C2);
  - `heavy_drive_chain` 7.3e-3 (C2);
  - `reverb_fdn_long` 6.0e-3.
  Every other live invariant passes. The rendered products pass since D-265.
- **Causes:**
  - Bus clipper intermodulation: tanh, default +6 dB, ceiling -1 dB. A fundamental with its second harmonic gives a constant cubic term (3/4) a^2 b cos(phi) that follows the envelope; an ideal `0.891 tanh(2 x)` reproduces the output DC to 3 digits.
  - Phaser ringing: resonance 0.95, 12 stages, 1 Hz loop high-pass (D-058). It rings near 5 Hz at up to 0.15 before the clipper.
  - Both come after the voice's one-pole DC blocker.
- **Rejected filters (BLOCKERS P1-ENG-008 history):**
  - A one-pole 5, 7 or 10 Hz blocker after the clipper: worst 1.1e-3 to 3.8e-3, and its recovery tail worsens `retrig_hits_repitch`.
  - A third-order Butterworth high-pass at 15 Hz: voice DC 6.1e-4, but its 40 to 70 degree phase at the fundamental tilts clipped flat tops (peaks 0.89 to 1.42, 2.06 on `heavy_drive_chain`).
  - Second and fourth-order 10 to 20 Hz variants: the same peak rise.
  - The zero-phase filter of D-265 cannot run in a voice: it reads the whole kick.
- **Live against reference (review round 1 finding 3, PR #40):** step 1b of D-265 moves the reference waveform after 100 ms, against the live voice, by:
  - 6.0e-3 on `layer_tail_sine_beats` F1, inside the BRIEF 6 item 3 equivalence figure (peak sample difference under -40 dBFS, 0.01, on clean layers);
  - 1.4e-2 on `layer_rumble_fixed_c1`, outside it;
  - 1.8e-2 on `all_layers_default` F1, outside it.

  Where the limiter works, the D-265 DC passes change the kick on top of that (corrected in review round 2: 2.3e-4 is the final reading, not the change). The correction peaks at 1.39 times the reading before the pass, and the limiter then works on it. Largest sample change against the single-limiter chain: 1.8e-2 on `heavy_drive_chain` C1 at the default -0.1 dBTP, 4.2e-3 at C2, and 4.8e-2 on `asym_diode_dc` C1 at -6 dBTP. At most 2 passes in the corpus. P4 must either apply an equivalent stage before the live against reference comparison or state the exclusion in its equivalence contract.
- **Option B (open):** a causal 15 Hz high-pass in the voice plus headroom for its overshoot before the bus clipper's ceiling (a lower clip ceiling or an output trim). It passes the live voice but changes the waveform of every clipped kick, and live and reference then differ by the D-265 baseline. Fixing the phaser at its cause (a steeper loop high-pass or a high-pass at its output) removes the `effects_all_on` share whatever is chosen.
- **Flag (applied, Joan approved on 2026-12-19, D-265):** this DC check moved, unchanged, into its own case "BLOCKED P4-ENG-001 live voice DC after the bus clipper" in `tests/unit/test_live_voice_dc_p4.cpp`, tagged `[p4-eng-001][fast][!shouldfail]`. Same corpus, notes, qualities and threshold (1e-3 x max(1, peak)); every other live invariant stays in the P1-ENG-008 case. It is the BRIEF 13.6 "behind a flag" step: it runs in the fast suite, turns red the moment the defect is fixed, and **removing the tag is the P4-ENG-001 unblock check**.

## NOTE P3-DSP-026 (found while band-limiting the clipper path: the clipper's floor at low level)
- **What:** at -60 dBFS (where the tanh, or a hard clip, is linear) the bare clipper path leaves a broadband floor: Reference (FIR 8x + ADAA2) about 80 dB under the signal, Live (IIR + ADAA1) about 135 dB under it. A hard clip in its linear range reads the same, so it is the oversampling and ADAA path, not the tanh. Inside the band this is far below audibility (-140 dBFS for a -60 dBFS signal in Reference); above 0.4167 fs the voice now removes it (D-356).
- **Open question for P4 (not blocking):** where in the Reference path the -80 dB floor comes from (the ADAA2 near and flat fallbacks switching on quiet, slow inputs are the first suspect). It matters for quiet reference renders and for any future null test against the reference.

## NOTE P3-DSP-026 (the level walks do not count the band-limit's overshoot)
- **What:** the band-limit of D-310 and D-355 overshoots: a full-scale square leaves it at up to 1.56 (L1 norm of the impulse response 3.64). The live policy (D-236 for the bus clipper, D-254 for graph segments) judges the level reaching a shaper without it, as it judges without the oversampler's 1.161 overshoot, because the P3-ENG-AA01 tests pin the switch for "a 0 dBFS source". So a group just under its switch point can be driven up to 3.9 dB harder than the walk says by a rich layer. Every gate (rich layers, every group type, +0 and +12 dB) passes with the overshoot in place; the closest is the Live rich-layer square +6 dB at bus +3 dB, -63.2 dBFS.
- **Where to reopen:** if a P6 preset sits just under a switch point with a square or saw layer and misses the live gate, count a crest allowance for band-limited segments in the walk (and move the pinned tie tests with a decision).

## OPEN P1-HAR-001 (tests that read tests/golden/tolerances.json wait for the evaluator, PR #49)
- **What fails until the file exists:** ctest fast, 4 cases: "the committed tolerances.json holds the existing thresholds and a tighter default", "the default voice golden compares through the shared harness", "the reference render golden compares through the shared harness", "thresholds are per file: no global constant". pytest, 5 cases: `test_hooks.py` on `tolerances.json` as an existing golden file. Every other fast test passes (local 733 of 737; CI Windows MSVC, macOS, Linux Debug, asan and rtsan fail only these 4).
- **Why it is not fixed here:** the orchestrator assigned the creation of `tests/golden/tolerances.json` to the evaluator only (D-285). The exact content is in the PR #49 body. With that file in a scratch copy of the golden folder, ctest fast passes 734 of 734 and `test_hooks.py` 109 of 109.
- **Also open (D-331):** `python.yml` collects `tests/scripts/test_preset_agreement.py` without a render_cli build; queued for ci-release-engineer.
- **Close when:** the evaluator commits the file and the python workflow ignores the agreement test (ctest runs it).

## OPEN render_cli path hardening (follow-ups from review round 3 of PR #49, not blocking)
Round 3 was the last review round; its one blocking finding took the conservative fallback (the over-long path message shows no excerpt, and `main` catches any exception, D-335). These non-blocking items are left as follow-ups, each recorded as a known limit in D-333 or D-335:
- **Hard link of a library file at a staging or schema path:** a hand made hard link of a file inside `KICKLAB_LIBRARY_ROOT` at `<out>.part`, or at the `--param-schema` or `--param-attrs` path, is written through (exit 0, the library file holds the new bytes); on POSIX a dangling symlink at `<out>.part` is followed the same way. Fix: delete an existing `<out>.part` before creating it (D-302 already treats a stale part as disposable) and write the schema and attrs through a staging file and a rename, or refuse a write target that exists with a link count above 1.
- **Colon in an out name on Windows:** `--out NUL:` leaves a file `NUL` (it needs a `\\?\` path to delete) and `--out x.wav:` an empty `x.wav`, both with exit 1, because the staging file becomes an NTFS stream of a new file. Fix: refuse a colon after the drive part on Windows.
- **Validation time of lists that cannot succeed:** past 8 missing levels each folder falls back to `weakly_canonical` with nothing cached above it, and below a level that answers an error other than "not found" the walk asks about every level. Lists of many missing deep folders validate slower than round 2 (8000 missing folders of depth 31: 10.2 s against 2.5 s; 8000 outs below a junction loop: 70 s against 43 s). They all fail anyway (render_cli creates no folders).
- **Ancestor cache:** caching the ancestor where the 8 level walk gives up would restore the round 2 times for the previous item.
Close when: each item is fixed with a test, or explicitly accepted in DECISIONS.

## NOTE render-key coverage test runs close to its time limit (for the test-engineer)
- **What:** `every parameter that changes the render changes the key, and a parameter outside the key changes neither` (`tests/unit/test_render_key_coverage.cpp`) took 587 s in the Linux Debug job against `ctest --timeout 600`. It grows with every new parameter.
- **Done for now:** its own ctest `TIMEOUT` of 1200 s (`tests/CMakeLists.txt`). No assertion changed.
- **To do (test-engineer):** split it into several test cases (by parameter group, keeping the check that every parameter is covered exactly once), then remove the override.

## NOTE P3-DSP-012, P3-DSP-013 (formant shift on driven kicks, for the feature that wires the blocks in)
- **What is weak:** both blocks shift vowels, pulse trains and noise as specified, but do little on a kick. A single sweeping tone cannot be told from a moving formant, and shifting it gave up to 27x the input level, so both blocks hold back while the pitch falls fast (D-504, D-508). BRIEF 6.1 names the color punch as a user.
- **Before wiring:** listen to a color punch with the shift placed after the distortion (`docs/LISTENING_TODO.md`). If it is too weak, a control input with the voice's known pitch envelope would let the block separate tone from formant; that is a new API, not a threshold change.
- **Budget for the wiring:** the reference costs 22 ms for 2 s of sustained sound at 48 kHz, not the 7 ms of the gated kick, and twice that with a second instance on the gated style's second reverb. Its latency (512 samples at 48 kHz) must go into the layer alignment.
- **Note-on:** the voice must call `reset()` on the formant block at every note-on, with an acceptance row "the same note after different histories is bit-identical". If the block is ever placed where it is not reset per note, the slot order must be fixed first (D-509). Without the reset the live analysis of an onset depends on inaudible residue of the previous hit around its -180 dBFS gate, and on which slots the tracks took after a pause (D-509).
- **Broken input:** after input near the largest float the reference puts out up to the largest float and rings for up to 1.7 s, so the next stage needs a guard or the block a `reset()`. In bypass `LiveFormant` passes NaN and Inf through, while `FormantShifter` counts them as 0 at every setting.
- **Judge the wiring feature on the color punch:** its acceptance has to include the color punch of BRIEF 6.1, measured and by listening, not only vowels and noise. On a driven fast sweep both blocks have little effect, and Live ends up to 2.18 dB farther from the reference than the dry signal does (hard kick with vowel bells, +4 semitones). A gate that only asks for "no harm" would pass a block that is not heard.

## NOTE P3-DSP-013 (the raw worst-block timing row fails on a busy machine)
- "LiveFormant: p99 per 128-sample block under 1% of a core" (label `perf`) also bounds the raw worst block at 53.3 us. On a shared virtual machine that figure is scheduler time: 52 to 370 us, in runs where the costliest block index, minimum of 5 repetitions, took 6.6 to 7.9 us and p99 10 to 16.4 us.
- The limit is unchanged (rule 8). "costliest block index" is an added, tighter row that filters interruptions. Decided in D-509: with `KM_BENCH_REPORT_ONLY=1` the raw row prints its reading; without it the row still gates, so set the variable where the machine is not the reference machine.

## CLOSED the glue of cached playback (P4-CCH-003, Amendment 3)
- **Closed 2026-12-23 (D-538):** the plugin hands an `InstanceRenderThread` to its engine, and `km_plugin_probe --cache` proves the hits. The idle cost it asked to measure first is the entry of its own below.

## CLOSED The loudness normaliser made a hit louder than its miss
- **Closed 2026-12-23 (D-537):** the engine plays as if the switch were off, live and cached.

## CLOSED The memory of a whole plugin instance is near its budget at 192 kHz (P4-CCH-003, budget 64 MB)
- **What:** with a cache of 22 MiB the worst sum with the editor open was about 3 MB over the budget.
- **Closed 2026-12-23 (D-539):** the cache holds 18 MiB. Worst sum 63.8 MB: engine 59.4 (measured in its worst order of events), drawn editor 4.1, rest of the processor 0.3. Row 26 holds the engine under 59.5 MB. The margin is 0.2 MB, so a larger editor (P7) needs a new count. About 8 MB that JUCE keeps once per process after the first drawing are not counted. Measured on Linux only.

## OPEN The idle cost of the render thread on the reference machine (P4-CCH-003)
- **What:** an idle instance wakes its render thread 100 times a second (`IdleWait::kWaitMs`). BRIEF 9b allows 0.05 percent for an idle instance. A shared cloud VM shows 0.45 percent of one core, but a bare wait of 10 ms with no work at all costs the same there (47 us per wake), so the figure says nothing about a real machine. The budget leaves 5 us per wake.
- **If it is over there:** wait longer the longer nothing was asked for (10 to 100 ms; on the VM 0.06 percent at 100 ms). The price is that much delay before the first render after a pause.
- **Since P4-CCH-008** one thread polls for all instances (`IdleWait::kWaitMs`), so twenty idle instances cost what one did. Windows CI read 0.0513 percent for twenty, 0.0434 for one and 0.0375 for a bare sleeper (D-615). On #114: 0.0648 for twenty over a sleeper of 0.0487.
- **Cloud VM, 26 Dec, otherwise idle:** "twenty idle instances cost one poll" fails now and then at `judged < 1.0` with exactly 1.0. Alternating runs: 3 of 12 on main 77e0910, 6 of 12 with P4-ENG-003, which does not touch that code. The limit stays.
- **macOS CI (17c241de):** 0.232 percent for twenty instances and 0.220 for one, 166 and 157 polls in two seconds, about 28 us per wake; a bare critical timer costs 26.4 us there (D-616). So the wake itself is over the budget. Next lever: one timer that repeats instead of one per wait.
- **Also open, P4-CCH-010:** `prepareToPlay` under 5 ms with the pre-warm running (contract row 16). The case mostly passes on a cloud VM that is otherwise idle (alternating runs with nothing else running on its 4 cores: 5 of 20 failed on main 77e0910, 3 of 20 with P4-ENG-003, and it failed in one full suite run); on a busy one `prepare()` was held up for 5.8 to 8.2 ms, and up to 8.0 ms before the pre-warm existed. The limit stays. Read the case "pre-warm does not block prepareToPlay" on the reference machine.
- **Close when:** it is measured there.

## OPEN A kick cut off by the host can go over the ceiling between two samples (D-452, not from the cache)
- **What:** `KickEngine::reset()`, `release()` and `prepare()` silence a kick at once, without a fade. The cut itself is a step, and the true-peak meter sees it ring: 5 of 40 random sessions with cuts were over -0.1 dBTP, 150 sessions without cuts were not. No sample is over: the largest is -0.256 dBFS in all five.
- **Seeds and size (true peak):** 9001 +0.82 dBTP, 9007 -0.006, 9019 -0.098, 9021 -0.002, 9031 -0.049. In each the peak is at a cut, and with the 64 samples before every cut faded all five are at -0.250. Without the cache the same sessions are over as well (+0.82 to -0.007).
- **Smallest case:** one kick of `raw_01` at 48 kHz, `reset()` 5933 samples after its note: +0.55 dBTP. `heavy_drive_chain`, 1991 samples: +0.11.
- **Can a host do it in normal use:** yes, when it stops, bypasses or changes the sample rate while a kick sounds. It is heard as the click of the cut, once, and only if the host keeps playing the stream after it. Notes, automation and preset loads never do it.
- **To do:** a short fade in the bypass path and in `reset()`. That is a new rule for "silence at once" (D-421), so it is not done in this lane.
- **Close when:** a reset in mid-kick ends in a fade and a test holds the ceiling over it.

## CLOSED P5-PRE-001 must add a probe case for the host tempo (evaluation of PR #71, G4)
- **What:** the plugin glue could read the host tempo and not pass it on, and every check would stay green. The default kick does not depend on the tempo, the tempo-synced modes are not host parameters, and the glue cannot load a preset yet, so nothing audible shows it. The engine side is covered (`test_engine_midi.cpp`).
- **To do (P5-PRE-001, once the processor loads presets):** in `checkGlue()` of `plugin/probe/ProbeMain.cpp`, load a preset with `tail.lengthMode` in beats and require different kick lengths at 90 and 150 BPM. Prove it by planting the defect: the tempo read, but NaN passed to the engine.
- **Close when:** that case is in the probe.
- **Closed 2026-12-23:** `km_plugin_probe --presets` plays `frenchcore_01` through the real processor and its play head: 41370 samples at 90 BPM, 25370 at 150. With the defect planted (tempo read, NaN passed on) both are 31370, which `check_plugin_probe.py` rejects (at least 1.3 times as long is required).

## OPEN The preset catalogue is over its budget at 200 presets (P5-PRE-001, budget 50 ms)
- **What:** building a catalogue of 200 presets takes 84 ms (median) on a shared cloud VM, about 0.42 ms per preset. The six bundled presets take 2.5 ms, once per process. Not measured on the reference machine, which the budget names.
- **Why:** 80 percent is `json::parse`: a string stream for every number, many small allocations, and `Value::set()` comparing each new key with all earlier ones. An index for the keys alone gives 0.34 ms per preset (tried, not committed).
- **To do (before P6 ships more than about 100 presets):** measure on the reference machine; if it is over there too, make the number parsing in `engine/Json.cpp` cheaper and index the keys while parsing, with bit-identical values.
- **Close when:** 200 presets are at most 50 ms on the reference machine.

## CLOSED P5-PRV-001 the macOS plugin is expected to link WebKit (row 8)
- **What it was:** `juce_gui_extra` names WebKit in its header and JUCE passes it to the linker whatever `JUCE_WEB_BROWSER` says.
- **Fixed:** `km_juce_without_webkit()` in `cmake/JuceWithoutNetwork.cmake` (D-522, tests in `tests/scripts/test_juce_without_network.py`).
- **Proven:** `ci.yml` run 51355301964 on 18e37f04, macOS build green. `otool -L` lists no WebKit, CFNetwork or Network in the VST3, the Standalone and the probe, and the control refuses the system's curl for `libcurl.4.dylib`. That run read one architecture of the universal files; the check reads both since D-528, and `ci.yml` run 51530955004 on main (facb9ca0) passed that way. The link flag was removed for both.

## OPEN The plugin has never been seen running on an Intel Mac
- **Known:** the macOS files hold x86_64 and arm64, and the network check reads both. The macOS job runs tests and pluginval on one kind of machine only.
- **Close when:** pluginval or a host has loaded the x86_64 half.

## OPEN P5-PRV-001 the network check in `release.yml` has never run
- **Known:** the step runs right before the plugin is packaged. `release.yml` has had no run so far; the same script passes in `ci.yml` on Windows and macOS.
- **Close when:** the first release run shows the step green on both systems.

## CLOSED P5-PAR-005 the version 1 state fixture was not protected
- **Closed by:** the evaluator moved both files, bytes unchanged, to `state/` in the golden folder. `check_frozen_files.py` refuses any later change of them.

## OPEN The policy hook takes a grep behind ctest for a skip flag
- **Seen:** a full test run whose output went through `grep -E` on the same line was refused with "test-skip flags are forbidden". No test was left out.
- **Cause:** `SKIP_FLAGS` in `.claude/hooks/policy.py` (line 205) takes any " -E " after "ctest" on a line for ctest's own exclude flag.
- **Also refused, and rightly in general:** `-p no:` behind pytest, because it can switch off any plugin. That includes the harmless `cacheprovider`: leave the option out.
- **Until it is fixed:** write the output of ctest to a file and read that in a second command.
- **Close when:** the pattern stops at a pipe or the end of the command, and `test_policy_hook.py` still refuses every real skip flag. The hook is unchanged so far.

## OPEN P4-ENG-002 live against reference is over the stop rule, so nothing is frozen
Linux x86_64, clang 18 Release, `KM_DSP_VERSION` 7, 48 kHz, velocity 127, 150 BPM. Worst note of F1, A1, C2 and G2 (`uptempo` also D2, F#2 and A#2, where it is played). LSD in dB per time region, worst STFT size, with the subsonic stage on both sides (D-549). Limits: cap 1.0, stop rule 0.8; clean peak 0.01, stop rule 0.008.

| Preset | 0 to 20 ms | 20 to 150 ms | from 150 ms | Level, dB | Clean peak |
|---|---|---|---|---|---|
| `euphoric_01` | 3.12 | 1.12 | 0.06 | +0.14 | 0.0003 |
| `frenchcore_01` | 2.99 | 1.38 | 1.55 | +0.48 | 0.0052 |
| `gabber_01` | 0.06 | 0.14 | 0.54 | +0.03 | 0.0000 |
| `raw_01` | 3.09 | 0.93 | 0.36 | +0.11 | 0.0001 |
| `uptempo_01` | 0.44 | 0.42 | 0.65 | +0.14 | 0.0000 |
| `zaag_01` | 0.70 | 0.80 | 0.79 | +0.39 | 0.0179 |
| `euphoric_01_draft1` | 3.49 | 1.03 | 0.05 | +0.11 | 0.0000 |
| `frenchcore_01_draft1` | 1.53 | 0.78 | 0.85 | +0.17 | 0.0028 |
| `raw_01_draft1` | 3.00 | 1.24 | 2.58 | +1.09 | 0.0032 |
| `uptempo_01_draft1` | 0.72 | 0.59 | 1.49 | +0.71 | 0.0052 |
| `zaag_01_draft1` | 1.81 | 0.82 | 0.66 | +0.23 | 0.0179 |

- **Onset (every preset with a punch into a driven bus clipper).** The live oversamplers are IIR, the reference's are linear phase. Before the bus clipper both sides have the same magnitudes (within 0.06 dB for `euphoric_01`), but other phases above about 6 kHz, and the clipper turns that into other levels. Proof: the reference's own clipper path fed with the two inputs reads 1.0 to 1.2 dB on `euphoric_01`. With one filter type on both sides (scratch build) its onset falls from 2.1 to 3.1 dB to 0.9 to 1.4, `raw_01` from 2.4 to 3.1 to 0.9 to 1.2. The rest is ADAA order, the second band-limit of the reference and the limiter behind higher reference peaks (D-441). More oversampling does not help: 16x IIR reads worse than 4x.
- **Tail (saw tail into the bus clipper: drafts Raw and Uptempo).** The clipper leaves content below 20 Hz that the reference's zero-phase stage takes out afterwards. That raises the reference's peaks (G2 on the Raw draft: +2.31 against +0.78 dBTP after 150 ms), its limiter pulls it down, and live is up to 1.1 dB louder. With the same stage on the live side, ahead of its limiter, the Raw tail falls from 3.16 to 0.56 dB (G2; read before D-549, as is the next figure). A causal high-pass after the clipper (3, 7 or 12 Hz) makes it worse overall. With a triangle tail instead of a saw the tail region reads 0.10 instead of 3.16 (Raw draft, G2) and 0.35 instead of 1.46 (Uptempo draft, D2).
- **Tail of `frenchcore_01` (1.55).** Not isolated. The stage makes no difference; it falls to 0.5 to 0.8 with the bus clipper off (drive 24 dB), and live lacks 1 to 3 dB above 12.8 kHz.
- **Clean peak of `zaag_01` and its draft at F1: 0.0179.** The repitched square tail through the live varispeed kernel; 0 with `tail.repitch` off, 0.0044 at 96 kHz.
- **Note 60 (row 6).** Of the bundled presets only `uptempo_01` is inside the caps (`gabber_01` fails on the clean peak alone, 0.0177): live reads its base render at most +12 semitones up, the reference up to +24 (D-083). With the reference held to +12 the tail difference goes from 0.56 to 0.06 dB on `raw_01`; the onset stays.
- **Domain (row 7).** `zaag_01` with macro 2 above 0.92 carries `kWarnLiveQualityReduced` (saved at 0.80). The drafts Euphoric, Raw and Uptempo carry it as saved, each through shaper A behind its EQ boost.
- **Why a wider cap alone is no answer:** the smallest planted defect of row 9 (bus drive +1 dB on `zaag_01`) reads 1.6 dB against the reference, and on `frenchcore_01` that defect is worth only 0.91 dB against live itself. A frozen value near 3.5 would hide it, and so would 1.0.
- **Experiment, not on any branch: the reference with the live IIR oversampler (8x, ADAA2 kept).** Onset, before and after: `euphoric_01` 3.12 to 1.42, `raw_01` 3.09 to 1.21, `frenchcore_01` 2.99 to 1.95; drafts Euphoric 3.49 to 1.83, Raw 3.00 to 1.70, Zaag 1.81 to 1.24, Frenchcore 1.53 to 1.44, Uptempo 0.72 to 1.01. Still over the gate, and both Frenchcore tails get worse (1.55 to 2.62 and 0.85 to 1.65).
  - **Price:** 12 aliasing cases miss their -80 dBFS limit (the grids that require the FIR by name fail before they measure), the worst reading is -65 dBFS (one shaper group), the voice with rich layers reads -77.6. Two golden files and the DSP fingerprint move. Render time is the same within 2 percent.
  - **What is left:** the second band-limit of the reference after the bus clipper (D-356). With the live Nyquist zero in its place as well, the onset reads 0.22 on `euphoric_01`, 0.23 on `raw_01` and the Euphoric draft, 0.19 on the Zaag draft and 0.15 on the Uptempo draft (F1 to G2). Aliasing of that pair was not measured. Both Frenchcore presets (1.23, 1.03) and the Raw draft (1.07) stay above 0.8, not isolated.
- **Options and decision (D-550):**
  1. Reference FIR plus an allpass with the live phase, and a D-356 stage that matches live: chosen, its own feature after the presets are final. Costs goldens, a version bump and a DSP review; nothing live. Untested.
  2. Live IIR filter in the reference plus the live Nyquist zero: fixes most onsets (figures above), aliasing up to -65 dBFS. Rejected.
  3. Linear-phase FIR live: onsets of the driven presets still read 0.8 to 2.2 dB, about 49 samples of latency. Not pursued.
  4. A wider onset limit: hides a real difference. Rejected.
- **With level lanes (P4-ENG-003, D-576, accepted by the orchestrator):** a lane that lifts by 6 dB widens the difference; a constant lift of the same size widens it more in all seven bundled readings (not compared for the fixtures). Linux, clang 18:

  | Preset | Note | Reading | Without lanes | Lowering lane | Lifting lane | Constant lift |
  |---|---|---|---|---|---|---|
  | `euphoric_01` | 29 | distance, dB | 2.137 | 1.747 | 2.559 | 2.681 |
  | `euphoric_01` | 36 | distance, dB | 2.877 | 2.498 | 3.198 | 3.239 |
  | `frenchcore_01` | 29 | distance, dB | 1.740 | 1.427 | 1.943 | 2.215 |
  | `frenchcore_01` | 36 | distance, dB | 2.471 | 2.099 | 3.048 | 3.223 |
  | `raw_01` | 29 | distance, dB | 2.364 | 1.463 | 3.067 | 3.468 |
  | `raw_01` | 36 | distance, dB | 2.580 | 2.193 | 2.838 | 3.111 |
  | `zaag_01` | 29 | clean peak | 0.0179 | 0.0146 | 0.0326 | 0.0332 |

  More than 0.5 dB is added on `raw_01` at 29 (+0.70) and `frenchcore_01` at 36 (+0.58), and on the fixtures `asym_diode_dc` (+0.69, +0.97) and `decay_short_clipped` (+0.93, +3.26). The figures of the fixtures without lanes are in `tests/unit/test_level_lanes.cpp`; its row 7 cases print those with lanes. Live DC grows as well: `effects_all_on` at 36 from 0.0125 to 0.0264, `reverb_fdn_long` at 29 from 0.0060 to 0.0187.
- **Close when:** option 1 is in, the two Frenchcore presets are diagnosed, and the final presets read under the stop rule on Windows, macOS and Linux.

## OPEN A shaper or reprocess pass that the layout rule drops is not reported (D-560)
- **What:** `describeGraph` sets `kIssueLayoutRejected` and makes the block inactive. `render_cli` prints nothing, and the plugin's parameter list shows the shaper as on. A sound designer turns a knob that does nothing.
- **Wanted:** a warning in `render_cli` that names the group, and a mark at that shaper in the plugin's parameter list. The same for reserved blocks (`kIssueReservedBlock`) and chains that are too long.
- **Same kind of defect:** a preset without a `macros` key gets the macro template of its style, which overwrites parameters of the file, without a message. (Unknown keys such as `eq21.gain` are reported: `render_cli` warns on stderr, in batches too.)
- **Not now:** no fix in this branch (orchestrator). The fitter avoids it with an effect at mix 0 between two groups.

## OPEN The "Bounce" macro does nothing (preset item, D-563)
- **Seen:** "Bounce" drives only the depth of lane 1. No style template and no bundled preset switches that lane on or gives it a target, so turning the macro changes no sound. The styles bounce and upzaag use it. "Knock" (krach) and "Buzz" (microwave) have the same silent lane part, but each has a second target that sounds.
- **Not fixed by the level lanes:** they let an enabled lane act on layer levels and shaper output gains. The lane still has to be set up.
- **Close when:** the presets of these styles carry an enabled lane with a target and breakpoints, and a test shows that each of the three macros changes the render through its lane.

## OPEN macOS: "automation lane tail has no denormal cost" was red once
- **Seen:** `ci.yml` job 162191052576, main 57cea799: 0.439 ms against 0.245 ms, ratio 1.79, bound 1.5. Green on macOS one commit earlier and on Windows; the commit does not touch lanes. Taken for noise, not proven: each measurement was a quarter of a millisecond, best of three.
- **Changed since:** each measurement takes 40 times as long, and 100 of each kind alternate instead of 3. The bound stays. On x86-64 a planted lane whose state is subnormal has to go over it, so the measurement can see denormals. A real lane cannot get there: its recursion is in double, and without its own flush guard it still reads 1.00 (Linux x64).
- **Close when:** macOS has passed with it. A red run now is a real finding.

## OPEN P4-ENG-003 effect lanes row 11: a moving kick can read worse than the worst constant value on the way
- **Measured:** 15 bundled presets (not `uptempo_09` to `11`, which came later), notes 24 to 47, live at 48 kHz, one lane each: 2424 kicks (`gabber_01` has no bell on its tail). The rule is that of D-585. No reading in Reference was over its DC limit. Kicks that break it:

  | Lane on the tail | Distance live against Reference | Live DC | Largest over the worst constant value |
  |---|---|---|---|
  | bell gain, -24 dB from 5 to 40 ms, jumps | 89 | 64 | 1.63 and 2.3 times |
  | bell gain, up to 8 dB | 11 | 22 | 1.17 and 3.7 |
  | bell frequency, up to 1.35 octaves | 2 | 20 | 1.01 and 2.1 |
  | bell frequency, down to 0.9 octaves | 14 | 19 | 1.08 and 2.8 |
  | drive, down to -11 dB | 13 | 14 | 1.09 and 1.3 |
  | drive, up to +5 dB | 21 | 22 | 1.04 and 1.7 |
  | Mix of a reverb, 0 to 0.27 | 20 | 17 | 1.15 and 1.8 |

  Clean peak: 5 kicks of `zaag_01` at the reading of the worst constant value.
- **In 8 of the 178 live DC cases** the kick is inside the limit at every constant value and goes over it only because it moves. In all others a constant value is over it too.
- **Not the new targets as such, as far as shown:** a lane of the same shape on the tail's level, which acts since D-563, breaks the rule as often: the -24 dB jump in 112 (distance) and 43 (DC) of 360 kicks, a ramp up to 8 dB in 57 and 60.
- **No preset has such a lane today.** A preset that gets one is judged as saved, like those with level lanes. No limit changed.
- **Stays open (orchestrator, 29 December 2026):** it has the root of the level lanes, so it is worked on with live DC as a whole (P4-ENG-001), not by itself.
- **Close when:** P4-ENG-001 (live DC) and P4-ENG-002 (live against Reference) are settled.

## OPEN Eight moving bells inside an oversampled run are over the budget (effect lanes, D-696)
- **Budget:** 16 us per 128 samples at 48 kHz. `BM_BellLanes`, Linux x64 cloud VM, medians: 12 us at the base rate, **41.5 us at 4x, 73.5 us at 8x**. That is up to 9 us a bell. After their lanes have ended the eight cost 5.3 us at the base rate and 28 us at 8x.
- **Tried:** working the steps ahead in vectors of two gave the same bits and no gain.
- **Decided (orchestrator, 29 December 2026):** the budget stays and this stays open; no work on the cost now. Until it is closed no bundled preset gets eight moving bells, and the lane editor has to know this entry.
- **Close when:** coefficients are worked out for fewer samples at high rates with the state still bounded, and the eight bells are inside the budget at 4x and 8x.

## OPEN P4-ENG-003 contract row 7 outside notes 29 and 36: new rule, holds for the lanes of the test only (level lanes, D-585)
- **Seen by the evaluator** (605619c1, Linux, clang 18, every note from 24 to 47, own lanes): 69 of 4520 readings that are inside a cap without lanes go over it with lanes. Those on bundled presets, all with lifting lanes:

  | Preset | Note | Reading | Without lane | Lifting lane |
  |---|---|---|---|---|
  | `gabber_01` | 26 | distance, dB | 0.764 | 1.376 |
  | `gabber_01` | 28 | distance, dB | 0.599 | 1.110 |
  | `uptempo_01` | 27 | distance, dB | 0.925 | 1.790 |
  | `zaag_01` | 47 | distance, dB | 0.988 | 1.224 |
  | `zaag_01` | 33, 34, 35 | clean peak | 0.0091, 0.0075, 0.0060 | 0.0167, 0.0136, 0.0111 |
  | `frenchcore_01` | 24 | clean peak | 0.0078 | 0.0103 |
  | `uptempo_01` | 32 | live DC | 0.00035 | 0.00101 |
  | `uptempo_01` | 38 | live DC | 0.00067 | 0.00127 |

- **Not a fault of the lane code, as far as shown:** in all of these but one a constant lift of the same size reads worse, which fits the known live against reference difference (P4-ENG-002). The exception is `uptempo_01` at 38 (constant 0.00034). Seven planted lane defects were all caught by cases outside row 7.
- **Since then (D-585):** over notes 24 to 47 a lane may read no worse than the worst constant level on its way. All readings of the table pass this except `uptempo_01` at 38 (live DC 0.00127 against 0.00115), which is on the list of exceptions with 55 readings of other kicks or notes.
- **Judged again by the evaluator (2ad7097):** passes for the lanes of the test; eleven planted lane defects were all caught. With other lanes the rule breaks on bundled presets, see the next entry.
- **What the tests cover:** the lanes of the test only, at 48 kHz, velocity 127, notes 24 to 47, with 56 listed exceptions. Two of those are bundled presets with the test's lanes put on them, `uptempo_01` at 38 (live DC) and `zaag_01` at 24 (clean peak, a close call); both have been on the list since 25 December 2026 (#102). As shipped the two presets have no lanes.
- **What they do not cover:** other lanes, rates and velocities, and the presets with lanes of their own, which are judged as saved.
- **Not accepted with that scope (orchestrator, 29 December 2026):** it would make the acceptance smaller. The tests stay as they are and the row stays open.
- **Close when:** the row holds without the exceptions, or Joan accepts them.

## OPEN A moving gain makes DC in the live voice, on bundled presets too (level lanes, D-585; related: D-453)
- **Seen by the evaluator** (random lanes, 2 to 12 dB, 60 to 600 ms, 360 kicks on the bundled presets, notes 24 to 47). Those more than 1 percent over the rule of row 7:

  | Preset | Note | Reading | Lane | Worst constant level |
  |---|---|---|---|---|
  | `raw_01` | 28 | live DC | 0.00358 | 0.00026 |
  | `frenchcore_01` | 33 | live DC | 0.00277 | 0.0000018 |
  | `raw_01` | 31 | live DC | 0.00225 | 0.00017 |
  | `zaag_01` | 24 | live DC | 0.00205 | 0.0000060 |
  | `zaag_01` | 35 | live DC | 0.00143 | 0.0000021 |
  | `zaag_01` | 38 | live DC | 0.00136 | 0.0000025 |
  | `frenchcore_01` | 33 | live DC | 0.00132 | 0.0000082 |
  | `euphoric_01` | 31 | live DC | 0.00114 | 0.00023 |
  | `uptempo_01` | 37 | live DC | 0.00134 | 0.00124 |
  | `uptempo_01` | 26 | distance, dB | 1.177 | 1.099 |
  | `zaag_01` | 33 | distance, dB | 1.042 | 0.774 |
  | `zaag_01` | 40 | distance, dB | 1.099 | 1.061 |
  | `gabber_01` | 27 | distance, dB | 1.628 | 1.586 |

  A patch bred from `zaag_01` and `frenchcore_01` reads 0.0074 at 26, the fixture `heavy_drive_chain` 0.024 (about -32 dBFS). The limit is 0.001.
- **Cause, shown for `zaag_01`, `uptempo_01` and `reverb_fdn_long`:** while the gain moves, the bus clipper clips the cycles of the bass unevenly. The Reference voice does the same. In `heavy_drive_chain` 0.011 of the 0.024 is there without the clipper.
- **Shape:** in `heavy_drive_chain` at 26, 82 percent of it is in one cycle; in `zaag_01` at 26, 55 percent. In `uptempo_01` at 38 it is spread over many cycles.
- **The stored render is not affected:** 2.2e-4 or less in every case tried. Only live playback has it.
- **Not covered by D-453.** Joan accepted listed combinations, with all six bundled presets inside the rule. With moving lanes five of the six are not. Accepted for now in D-586; every preset with lanes is measured and heard live before it goes in.
- **Not known:** whether it can be heard. Nobody has listened to it.
- **Close when:** Joan or the orchestrator has accepted it, or a fix that keeps flat tops is in, for example the bias before the clipper of D-443.

## OPEN Punch hits above 0 dB: the graph's level bound is too low (found in the review of P4-ENG-003, older than it)
- **Seen:** the level walk does not count `punch.level` in the retrigger hits when it is above 0 dB. Punch at +12 dB with three hits at 0 dB: bound 6.98, true worst case 15.92. The oversampling tier inside the graph can then be chosen too low. The bus clipper is not affected, it uses the real hit gains.
- **Today:** only a lane on `punch.level` corrects the bound (D-564). Without one it stays as it was, because a correction could change existing renders.
- **Close when:** the bound counts the punch level always, with a check of which presets change and a `KM_DSP_VERSION` decision.

## NOTE P5-PLG-009: parameter changes before processBlock
- **What:** while the editor is open and the host automates a parameter, JUCE's VST3 wrapper tells the editor's attachments on the audio thread, before `processBlock`. They end in JUCE's `triggerAsyncUpdate`, which posts a message and may lock or allocate. That is JUCE's standard way for every plugin with attachments. Solved by D-580: the window has no listeners any more.
- **Measured on Linux** (Release VST3, 1500 blocks of 128 samples, D-581). Before, with the window open and one parameter changed per block: 1468 allocations, 1466 `write()` calls, a lock shared with the window's thread (at worst 4 ms of waiting with all 208 parameters per block, on a shared machine). Now: none of the three, with one parameter or with all.
- **What remains is JUCE's own** and there with or without a window: three locks nobody else held in any run, one per `process()` call (the processor's callback lock) and two per change (the parameter's listener lock, the listener lock of `AudioProcessorValueTreeState`). On glibc the first change on a new audio thread also allocates once, for a `thread_local` of JUCE. Removing them means leaving `AudioProcessorValueTreeState` or patching JUCE.
- **Not measured:** Windows and macOS. The listeners are gone there too.
- **Not covered by** P5-PLG-009, which asks for the `processBlock` call graph.
- **For the designed editor (P7):** `ParameterBinding`, no JUCE attachments; `check_plugin_glue.py` refuses them.

## OPEN GCC 13: one exact comparison in the ADAA2 tests is off by one rounding step (older than P4-ENG-003)
- **Seen:** "ADAA2 cached and pending values follow a curve change (D-022)" fails in a local GCC 13.3.0 Release build (Ubuntu 24.04, x86_64), every time. `tests/unit/test_adaa2.cpp:378` compares `cached.tick(0.8) == 0.5 * std::tanh(0.8)`: 0.33201838513392457 against 0.33201838513392451, a difference of one unit in the last place (5.6e-17). The other 140 checks of the case pass.
- **Not affected:** clang 18 passes, and the Linux quality jobs use clang. The level lanes do not touch this code.
- **Not found out:** the cause. A guess: GCC computes `std::tanh(0.8)` in the test at compile time and the engine calls the library at run time.
- **Close when:** the cause is known, and the test either compares two values from the same source or GCC is declared unsupported for it. The test stays as it is until then.

## OPEN Zaag 02 and 03: aliasing, live cost and live DC (D-590, D-591)
Shared cloud VM, clang 18 Release, 48 kHz, notes 24 to 47. No test has a limit for the first two.
- **Aliasing:** energy between the partials of the kick held still, live: `zaag_02` median -35 and worst -23 dBFS (note 45), `zaag_03` median -45 and worst -33 dBFS (note 38). `zaag_01`: -66 at worst. It falls when the rate goes up (without the punch layer, `zaag_02` at 45: -22 at 48 kHz, -49 at 96, -72 at 192; `zaag_03` at 38: -33, -56, -75), so in the held kick it is aliasing. Within the real 0.4 s most of the energy between the partials is not: it hardly falls with the rate (README). Cause of the aliasing: two hard clippers in a row; the second lifts what the first leaves over by up to its drive and the bells between them.
- **The cure:** the band-limit before every run of shapers (P3-DSP-026B, D-670). By the same measure `zaag_02` now reads median -65 and worst -55 dBFS live (note 27), `zaag_03` -69 and -65; stored -54 / -51 and -57 / -52, which is the floor of the measure. Steady tones at the level of the layer are still over the limits (NOTE P3-DSP-026B).
- **Live cost:** p99 228 and 235 us a block of 128 samples, about 1.7 times the budget of 133 us. Mean per block, by switching off one part at a time (first draft of Zaag 02, same blocks): tail with its two clippers 43 of 122 us, punch layer 30, second crunch 23, bus clipper 22, phaser 14 to 16, lanes 7. Paid only while a kick plays live. To be decided when P4-PRF-002 sets the limit on the reference machine.
- **Live against reference** (P4-ENG-002): 3.9 to 5.7 and 2.9 to 3.9 dB, cap 1 dB. Listed by note in `kOwnLanes`. Since D-670 4.1 to 5.4 and up to 5.0 dB.
- **Live DC as saved** (D-599; Joan accepted what the question named, D-599 lists what it did not): inside the limit at 48 kHz. `zaag_02` is over it at every other rate measured, up to 2.6 times (88.2 kHz, note 45). `zaag_03` is over it at 96 kHz and above, up to 1.09 times (192 kHz, note 28). Listed by note in `kOverAtRate` for 44.1, 88.2 and 96 kHz. **Since D-670** also at 48 kHz: `zaag_02` on four notes, up to 1.50 times, and `zaag_03` on one, 1.08 times (`kOverAt48`). At 192 kHz (evaluator, no test holds it): `zaag_02` up to 2.60 times (note 34; 2.36 before), `zaag_03` up to 1.20 times (note 28; 1.09 before).
- **Live DC under the macros** (D-600): up to 8.1 times the limit of P4-ENG-001 (`zaag_02`) and 7.8 (`zaag_03`), 0.81 and 0.78 percent of the peak. Found by a search, so another position can read more; a test holds the positions it checks to 9.0. Length is short for the same reason: a kick that stops earlier read up to 13.9 times. The first version had seven macros and reached 43 and 55 times; Hollow, Drive and Growl went for it. `uptempo_01` reaches 2.6 times with one knob (Sub at 1, note 30; 9 notes over) and `frenchcore_01` 4.9 times with several.
- **The real fix:** a DC correction after the live bus clipper. The stored render has one, the live path has not. It would take out the DC of the saved kicks as well and let the three macros and a longer Length range return. It changes the live sound of every preset with that clipper, so it needs its own feature and listening.
- **Close when:** P4-PRF-002 has decided on the cost, and the live path takes the DC out after the bus clipper or the limit is settled for good.

## ACCEPTED Uptempo 02 to 08: live DC and other exceptions (D-661)
- **Joan accepted them on 27 December 2026** after hearing the kicks. They were named with the figures of the engine before, 18.1 percent of live DC as saved and a cap of 22.1 under the macros (limit 0.1); it now reads up to 21.0 as saved and 22.0 under the macros. Joan then said yes to the seven final caps (D-663). Also accepted: the pitch reading of the tail on four notes, live against stored, the attack of 04 below D#1, the stored peak of 03 between sample rates (0.071 against 0.05 dB), the live cost.
- **Still true:** the live sound sits off zero, takes headroom and can click where a kick is cut. The stored render and an export do not.
- **Watch:** `uptempo_08` has 0.6 percent of room under its cap (D-663). The width does not reach the accepted side (D-659).

## DECIDED Uptempo 09 to 11: live DC and other exceptions (D-666)
- **Decided by the lead session on 28 December 2026** under Joan's delegation, not a yes from Joan to the figures: live DC up to 13.7 percent of the peak as saved and 15.6 under the macros (limit 0.1), the tail pitch of 10 on three notes and of 11 on two, the lane rule of 09 on two notes, live against stored, the live cost.
- **Watch:** the tail of 09 on note 33 is 0.2 cents under its limit and not listed.

## OPEN The treble depends on the sample rate (P1-ENG-007, D-630 to D-635)
- **Seen:** against 48 kHz the bundled presets differ by up to 5.9 dB between 8 and 16 kHz at 88.2 kHz and up, and stored kicks are up to 1.8 dB louder there. At 44.1 kHz it is 1.5 dB at most up to 16 kHz.
- **Cause:** mainly the band-limit before the clippers, whose edge moves with the rate; also the EQ and the noise layer. A prototype (D-635) brings 8 to 16 kHz within 2.3 dB and waits for Joan's ears.
- **Until then:** 44.1 and 48 kHz are the rates that sound alike.
- **Close when:** the prototype is decided, and the contract has a distance limit that can be met or another measure.

## OPEN Level bound of a group the layout rule dropped (found in the review of D-646, as on main)
- **What:** a group that the layout rule drops plays nothing, but the level walk still multiplies by its output gain. Example without any bias: tanh +12 dB into tanh +12 dB with output -12 dB. The second group is dropped, the chain peaks at 0.9993 and its bound says 0.2510.
- **Effect:** the bound chooses the oversampling of what follows, the bus clipper included, so that can run at a lower rate than its level asks for. No bundled preset or fixture was seen to do it.
- **Not fixed in slice 1:** a fix can change kicks that sound today, and the slice promises that nothing else moves. A bias drops no group (D-646), but it can raise the level under such a bound: in the review, 72 of 34560 chains were inside the bound at bias 0 and up to 4 percent over it with a bias.
- **Bench:** the worst legal graph at full Bias is variant 2 of `BM_KickVoiceWorstGraph2s` and Arg 4 of `BM_ReferenceRenderer2s`. On one cloud VM the live p99 per 64 samples is 96 us at full Bias and 79 us without, against a budget of 67; the stored render of a 2 s kick is 122 ms against 101 (budget 150). Both belong in the next run on the reference machine, next to the known live overrun of variant 1.

## OPEN Bias has no effect in a chain with an idle hard clip (P4-ENG-003, D-646)
- **What:** if a bias would make a hard clip clip that does not without it, and the layout rule would not take one more shaper, the whole kick plays at Bias 0 (`kIssueBiasRejected`). Example: tanh +12 dB into hard clip +0 dB.
- **Why:** conservative fallback after three review rounds (what each earlier version lost: D-646). Within one run of shapers the limits hold; the control is silent there. Two runs: next entry.
- **Where to reopen:** the editor work (show it, D-649), or a rule per group with an aliasing measurement of its own.

## OPEN Bias and Character over the aliasing limits: loud layers, and two runs of shapers (P4-ENG-003, D-645, D-646)
Limits: -60 dBFS live, -80 Reference, tones from 25 Hz to 4.56 kHz. The sweeps that Bias and Character pass have the layer at 0 dB. Behind a louder layer they can go over: Bias and the diode's Character close with the drive of the group and not with the level that reaches it, and the Character of the wavefolder and the inflator does not close at all. One group on Tok, layer at +3, +6, +9 and +12 dB, drive 0 to +48 dB in 1 dB steps, 15680 points. Reference is given at the worst live point; over -80 it is only in the wavefolder:

| Shape | What | Over in this sweep from layer | Worst reading, live / Reference | The same point at Bias 0 and Character 0.5 |
|---|---|---|---|---|
| sinefold | Bias | +9 dB | -58.91 / -91.20 (+12 dB, drive +34) | -58.84 / -91.20 |
| overdrive | Bias | +3 dB | -59.56 / -87.18 (+6 dB, drive +30) | -62.29 / -92.52 |
| diode | Bias | +3 dB | -58.76 / -88.85 (+12 dB, drive +48) | the same |
| diode | Character | +3 dB | -54.12 / -82.48 (+12 dB, drive +36) | -59.51 / -89.60 |
| diode | both | +3 dB | -53.61 / -81.59 (+12 dB, drive +36) | -59.51 / -89.60 |
| inflator | both, never one alone | +6 dB | -59.90 / -87.60 (+9 dB, drive +28) | -62.72 / -92.88 |
| wavefolder | Bias | +12 dB | -37.33 / -63.93 (drive +29) | -40.09 / -69.51 |
| wavefolder | Character | +6 dB | -39.46 / -68.85 live, -39.59 / -67.92 Reference (+12 dB, drive +29 and +30) | -40.09 / -69.51, -40.11 / -68.98 |
| wavefolder | both | +3 dB | -36.59 / -62.89 (+12 dB, drive +29) | -40.09 / -69.51 |

- **It starts lower than +3 dB.** A check at layer 0, +1 and +2 dB (Bias 0 and 1, Character 0.5, 0.75 and 1): the wavefolder is over from +1 dB (-59.66 with Character 1 at drive +48 dB, -58.89 with both at +41 dB), overdrive with Bias (-59.98) and the diode with Character (-59.79) from +2 dB. All of it is live only. At 0 dB neither control takes a shape over a limit. The test holds no row for these levels.
- **New, not on main: the stored kick too.** Inside the Reference limit without them and over it with them: the wavefolder behind a layer at +12 dB with drive +26 dB (-84.88; with Bias 1 -76.42, with Character 1 -78.53, with Bias 1 and Character 0.75 -76.28), and the split chain below with Bias 0.2.
- **New, not on main: live.** Inside the live limit without them and over it with them: overdrive with Bias from layer +3 dB; the diode with Character (-60.19 to -56.40), with Bias (-60.19 to -59.31) and with both (-60.19 to -55.65); the wavefolder with Bias (-61.59 to -58.15 at layer +12 dB, drive +25), with Character (-62.42 to -57.18 at layer +12 dB, drive +17) and with both (-63.15 to -56.69 at layer +3 dB, drive +27); the inflator with both; the sinefold by 0.05 dB at most.
- **Two runs of shapers.** An effect or a group at mix 0 splits a chain, and the layout rule never judges the two runs together. Tanh +6 dB, ring modulator at mix 0, hard clip +0 dB: -53.67 live and -140.55 Reference without bias, -59.98 and -61.77 with Bias 0.2 on both.
- **Already on main,** without either: the wavefolder behind +12 dB from drive +26 dB, the sinefold from layer +9 dB, the diode from layer +3 dB, and split chains, with more drive in Reference too (tanh +12 dB, ring modulator at mix 0, hard clip +0 dB: -42.49 / -46.41). The cause is there as well: the layout rule sees the level that reaches a group, but it only limits several shapers in one run, never a single group and never two runs together.
- **The first table for Bias was too good.** It came from drives in 2 dB steps at two layer levels, +6 and +12 dB. It gave the wavefolder -37.86 / -65.10 at worst and named +6 dB as the start.
- **Not covered by the sweep:** tones above 4.56 kHz (main is over the limits there too; from 1 to 20 kHz the diode with both, layer +12 dB and drive +36 dB, goes from -47.35 / -74.90 to -41.19 / -68.37), rates other than 48 kHz, Eco and Live HQ, layer levels between the four (the knob ends at +12 dB), drives between whole dB, Bias other than 0, 0.5, 1 and -1 (0.5 only at Character 0.5), Character between steps of 0.25, a mix under 1, the bus and layers other than Tok, several layers adding up on the bus, split chains with Character (and more than one with Bias), two groups in one run behind a loud layer, reprocess passes, levels that lanes or bells raise.
- **Accepted for slice 1,** because no bundled preset uses Bias or a Character other than 0.5, the cause is on main already, and a rule for one knob at a time is the wrong place to fix it. `tests/unit/test_bias_gap.cpp` holds the worst and the first points per shape and layer level with 0.05 dB of margin. It also fails when a bundled preset breaks a limit with a Bias or a Character, as saved or through its macros: each alone at five positions, all at 0 and at 1, and the ones that move a Bias or a Character combined at 0, 0.5 and 1. The limits stay.
- **What that test does not say:** it judges only presets that use a Bias or a Character, and today none does. The bundled presets are not all inside the limits: on the same tones, at the level of the layer and with effects dry, `zaag_02` reads -11.3 / -12.2 and `zaag_03` -16.9 / -22.8 on the tail, from two hard clips split by a ring modulator (NOTE P3-DSP-026B). The other six are inside both limits.
- **Close when:** the follow-up in `docs/contracts/P4-ENG-003.md` ("Proposed follow-up") is done. P4-ENG-003 is not passed while this is open.

## OPEN Twenty idle instances are at the limit on Windows (P4-CCH-008, row 12)
- **Readings of `pool_idle_added`, limit 0.05 percent:** 0.0752 on 1f09fad, red after five attempts (job 162076657703). 0.0312 on f802eb0, green, but on the third of five attempts (job 162128253577). In both runs twenty instances cost 2 to 6 us more per wake than one, in every pair.
- **So the case can turn red again** without a change to the code. That is a reading of the pool and not of the runner alone: the limit stays.
- **macOS, red on main 6bc1acc (job 162153224545), not by its CPU limit:** 0.0241 percent at the fourth of five attempts. What failed is that one instance and twenty must be polled equally often, within 10 percent: 149 and 173 passes, 14 percent apart. The two are counted one after the other, in windows of about two seconds.
- **More instances do not wake it more often:** an earlier macOS run read it the other way round, 171 with one and 160 with twenty. A thread that only sleeps, without a pool, wakes 72 to 75 times a second there instead of 100. So the 10 ms wait itself comes back late, by a varying amount.
- **Not known:** what makes it late. Grouped timers or a busy runner are guesses. The case tries again when the sleeper woke at another rate than the twenty, but never looks whether the one did. To be measured: pool and sleeper side by side in the same window. If their rates move together, it is the machine. The 10 percent stay as they are until then.
- **Next:** Amendment 6 of the contract, an idle poll that visits nobody. Until it is in, P4-CCH-008 stays open, and P4-CCH-010 with it.
