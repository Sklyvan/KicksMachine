# Progress

## Now
- **Phase:** P0 wrapping up (harness PR #1), then P1 reference renderer core in parallel with P2 analysis toolchain.

## Done
- Library path confirmed (read-only). Brief in `docs/BRIEF.md`, AGPLv3 licence, README and repo hygiene.
- Privacy guard: `scripts/privacy_scan.py` (tracked, staged, stdin modes), private library root and denylist in git-ignored `data/private/`.
- DSP seed: band-limited oscillator (PolyBLEP/BLAMP, phase reset), multi-stage envelope with tension, DC blocker, ADAA1 shapers (hard, tanh, cubic, sine fold), fast tanh/exp2/log2 with tested error bounds, deterministic block-size independent kick renderer, render_cli, JUCE placeholder plugin.
- P1 anti-aliasing core (branch `feat/dsp-oversampling`, awaiting review and evaluator): `Oversampler` (live IIR and reference FIR half-band cascades, 2x to 16x, exact FIR delay trimming), `Adaa2` with second antiderivatives for hard clip, tanh, cubic and sine fold, `NonlinearStage` (one up/down pair per shaper group, `RenderQuality` presets), coefficient design script `tools/dsp_design/`. Aliasing sweep gate in ctest label `aliasing`. Live 4x at high drive is logged in `docs/BLOCKERS.md`.
- PR #3 review round 1: `NonlinearStage::process` holds FTZ/DAZ and the `Oversampler` states (and debug-asserts on x86) that its caller must; decaying tails now flush to exact zero (D-015 note). Three aliasing shortfalls no contract covered are logged in `docs/BLOCKERS.md` (P3-DSP-026B to 026D; 026B added to `feature_list.json`), and D-017 is qualified.
- Tests: 55 Catch2 (49 fast, 6 aliasing; local clang), 38 pytest (privacy scan, policy hooks, kicklab config).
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
- Follow-ups from the PR #3 DSP review (no fix yet):
  - RTSan passes vacuously on this branch: only `NonlinearStage::process` carries `KM_REALTIME` (`Realtime.h`, taken from PR #7); every other audio-path function lacks `[[clang::nonblocking]]`, so the rtsan job checks almost nothing.
  - Drive and output gain are unsmoothed in `NonlinearStage`/`ShaperStage`: a 100 ms drive ramp from 1 to 8 applied per 32-sample block steps at -44.6 dBFS. `ShaperStage::glideDrive` (D-130, used by `GatedReverb`) is available for the shaper groups; they still call the stepping `setDrive`.
  - `BM_Adaa1Tanh` and `BM_Adaa2Tanh` measure degenerate input (the in-place output feeds the next iteration and converges); refill the buffer each iteration.
  - Silent clamps: `Oversampler::upsample`/`downsample` truncate n > maxBlock, and `FirHalfbandUp/Down::setTaps` drop taps beyond `kMaxSide`, both without an assert.
  - Latency rounding is defined three ways: `std::lround` in `Oversampler` and `NonlinearStage`, D-015 "pad to 4 samples", D-018 "rounded up to whole samples (5)". Pick one rule before P5 reports plugin latency.

## Numbers
- Reference machine: Intel Core i5-12400F (6P cores, 12 threads), 32 GB RAM, Windows 11 Pro.
- Oversampling (clang 23 Release, 128-sample blocks, wall time): IIR round trip 2x / 4x / 8x 1.0 / 2.9 / 6.6 us; FIR 4x / 8x / 16x 5.2 / 7.6 / 13.1 us. One tanh stage in a NonlinearStage: live 4x 12.2 us (0.46% of a core at 48 kHz), live HQ 8x 22.7 us, reference 8x + ADAA2 38.4 us (29 ms per 2 s kick).
- Latency (base samples): IIR 2.70 / 2.99 / 4.18 / 5.33 at 2x / 4x / 8x / 16x; FIR 41 / 47 / 49 / 49 (exact).
- Distorted reverb (P3-DSP-015, PR #8, D-076 correction): the loop runs at 8x for Live at every drive; the aliasing sweep now covers decays of 1 s and 20 s for every quality and both shapes. Worst Live -62.0 dBFS (hard clip, drive 31.6, 20 s; gate -60), Reference -82.2 dBFS (gate -80). 128 samples at 48 kHz, machine shared: Live drive 1 19.5 us (4x) before, 26.0 us (8x) after (0.98% of a core); Live drive 8 28.2 us; LiveHq 27.4 us; Reference 16x 49.7 us; Eco 6.5 us.
- Reverbs, third review of PR #8 (D-085 to D-087): the distorted reverb loop is Hadamard only (Householder read Live -57.7 and Reference -76.0 dBFS at 48 kHz); below 48 kHz its input is band-limited (elliptic, flat to 17.5 kHz), and the sweep now gates 44.1 kHz too: Live worst -61.6 dBFS, Reference -82.6 (before: -53.2 and -62.5); 48 kHz unchanged (-62.0, -82.1). Decay, damping, modulation depth, drive and the loop shape ramp per sample over 10 ms: stepped changes read -78 to -119 dBFS after a 4 kHz high-pass (-28 to -67 before). 128 samples at 48 kHz, before and after run alternately: steady state unchanged within noise (FDN AVX2 2.0 to 2.1 us, distorted Live 24.6 us, Reference 48 to 49 us) except the plate (3.0 us before, 3.2 to 3.5 after); while ramping FDN +17%, distorted Live +6% (1.0% of a core). Band-limit 0.93 us.
- Reverbs, fourth review of PR #8 (D-130): the gated reverb drive glides per sample (10 ms linear ramp through two 0.5 ms one-poles, at the oversampled rate) instead of stepping once per process call. Stepped drive changes after a 4 kHz high-pass, Live 48 kHz, before / after: FDN 1 to 8 -17.5 / -111.0 dBFS, 2 to 2.2 -48.1 / -133.9, 4 to 4.05 -60.3 / -125.5; plate 1 to 8 -9.1 / -84.7 (its steady drive-8 floor is -83.6), 2 to 2.2 -34.0 / -110.3, 4 to 4.05 -52.4 / -102.7. Every automation case now also has an absolute -70 dBFS cap. A settled drive is bit-identical to the fixed-drive chain. 128 samples at 48 kHz: gated steady state unchanged within noise (Live 13.6 to 14.7 us), gliding every block Live 16.0 us (0.6% of a core), Reference 39.8 us. Plate steady state recorded by the review at 3.58 us per 128 samples at 48 kHz (0.13% of a core; 3.0 before D-087); here 3.2 to 3.8 us, same binary run to run. D-086 now says only the loop input is band-limited; the 44.1 kHz distorted tail is in `docs/LISTENING_TODO.md`.
