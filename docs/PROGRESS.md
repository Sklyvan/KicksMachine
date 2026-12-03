# Progress

## Now
- **Phase:** P0 wrapping up (harness PR #1), then P1 reference renderer core in parallel with P2 analysis toolchain.

## Done
- Library path confirmed (read-only). Brief in `docs/BRIEF.md`, AGPLv3 licence, README and repo hygiene.
- Privacy guard: `scripts/privacy_scan.py` (tracked, staged, stdin modes), private library root and denylist in git-ignored `data/private/`.
- DSP seed: band-limited oscillator (PolyBLEP/BLAMP, phase reset), multi-stage envelope with tension, DC blocker, ADAA1 shapers (hard, tanh, cubic, sine fold), fast tanh/exp2/log2 with tested error bounds, deterministic block-size independent kick renderer, render_cli, JUCE placeholder plugin.
- P1 anti-aliasing core (branch `feat/dsp-oversampling`, awaiting review and evaluator): `Oversampler` (live IIR and reference FIR half-band cascades, 2x to 16x, exact FIR delay trimming), `Adaa2` with second antiderivatives for hard clip, tanh, cubic and sine fold, `NonlinearStage` (one up/down pair per shaper group, `RenderQuality` presets), coefficient design script `tools/dsp_design/`. Aliasing sweep gate in ctest label `aliasing`. Live 4x at high drive is logged in `docs/BLOCKERS.md`.
- P3 shapers, drawn curve, EQ and lanes (branch `feat/p3-shapers-eq-lanes`, awaiting review and evaluator; P3-DSP-001 to 005 and 027): diode, inflator, half-sine, rounded wavefolder, bitcrusher, selectable waveshaper (`Waveshapers.h`); drawn curve with LUT-integrated ADAA and a lock-free triple-buffer handoff (`DrawnCurve.h`); automation lanes on `Envelope` (`AutomationLane.h`); 20-bell EQ with RBJ static and TPT SVF automated bells (`ParametricEq.h`); DC blocker at the high rate after every asymmetric stage and FTZ/DAZ inside `NonlinearStage` and the EQ. Review round 1: lanes latch at note-on, EQ bells start clean on enable, single DrawnCurve consumer, `KM_REALTIME` (`Realtime.h`) for RTSan, kick-band aliasing gate at every drive with a drive-aware oversampling policy and bounded folder drive (D-019), bitcrusher depth from Character (D-020). Decisions D-019, D-020, D-040 to D-048; bitcrusher below 8 bits and the 20 kHz band above +12 dB logged in `docs/BLOCKERS.md`.
- Tests: 53 Catch2 (47 fast, 6 aliasing; local clang), 38 pytest (privacy scan, policy hooks, kicklab config). With the P3 branch: 111 Catch2 (91 fast, 20 aliasing).
- CI: first Windows MSVC build green end to end (build, ctest, pluginval strictness 10, VST3 artifact). Workflows registered; SHA-256 repository works with checkout.
- Harness: 11 agents, 11 skills, policy hooks with tests, settings with attribution disabled, 271 features in `feature_list.json`.

## Queued for ci-release-engineer (custom agents load at the next session start)
1. `ci.yml` and `release.yml`: quote the macOS matrix value (`"-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"`); bash splits it at `;` (macOS Configure fails with exit 127).
2. `privacy.yml`: commit-message scan must handle a head commit without a parent (failed on the first push and on the gh-pages branch).
3. Exclude the `gh-pages` branch from push-triggered workflows.
4. Branch ruleset on `main` once all required checks are green.

## Open issues
- MSVC not installed locally (`docs/FOR_JOAN.md` item 1): plugin builds only in CI. DSP core builds locally with the portable clang.
- Dependabot pip update failed once with a GitHub-side image error; recheck next week.

## Numbers
- Reference machine: Intel Core i5-12400F (6P cores, 12 threads), 32 GB RAM, Windows 11 Pro.
- Oversampling (clang 23 Release, 128-sample blocks, wall time): IIR round trip 2x / 4x / 8x 1.0 / 2.9 / 6.6 us; FIR 4x / 8x / 16x 5.2 / 7.6 / 13.1 us. One tanh stage in a NonlinearStage: live 4x 12.2 us (0.46% of a core at 48 kHz), live HQ 8x 22.7 us, reference 8x + ADAA2 38.4 us (29 ms per 2 s kick).
- Latency (base samples): IIR 2.70 / 2.99 / 4.18 / 5.33 at 2x / 4x / 8x / 16x; FIR 41 / 47 / 49 / 49 (exact).
- P3 blocks (clang 23 Release, 128 samples at 48 kHz, wall time, median of 3 to 9): one P3 shaper in a NonlinearStage, live 4x 4.5 to 11.4 us (0.17 to 0.43% of a core), reference 8x + ADAA2 12.9 to 38.2 us (10 to 29 ms per 2 s kick); drawn curve live 4.9 us, live HQ 10.2 us, reference 12.7 us, rebuild 65 us (worker thread). EQ: 20 static bells 6.1 us, 20 SVF bells 10.0 us, one modulated bell 1.7 us. Lane: active 0.88 ns per sample, inactive 0.32% of active.
- Shaper chain per 2 s kick (four groups: tanh, diode, wavefolder, inflator into hard clip; D-019 policy): reference 69 ms at +12 dB, 83 ms at +24 dB (8x), 85 ms at +48 dB. Real worst case just above the 16x threshold (drive 16.01, `BM_WorstCaseKick2s`, best of 9 to 13): 138 ms for four diode groups on a full-scale input, 128 ms at -20 dBFS, 127 ms for the mixed chain; budget 150 ms (8% margin; was up to 235 ms before the tanh tables). Live 26 ms (+0 dB, 4x), 52 to 60 ms (8x), 99 to 107 ms worst (16x, about 5% of a core).
