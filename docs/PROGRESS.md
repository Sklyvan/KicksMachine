# Progress

## Now
- **Phase:** P0 wrapping up (harness PR #1), then P1 reference renderer core in parallel with P2 analysis toolchain.

## Done
- Evaluator (fresh context, d6def2f): P0-BLD-001, P0-BLD-002, P0-BLD-006 PASS (clean-clone configure with the C++20 status line, DSP-only build without a JUCE download, pinned requirements installing on Windows and Ubuntu in CI; each new pytest check mutation-tested). First features flipped to `passes: true`.
- Local MSVC (Build Tools 2022, cl 19.44): `scripts\build.ps1 -Config Release` builds the VST3 locally and the fast suite passes (D-002).
- Library path confirmed (read-only). Brief in `docs/BRIEF.md`, AGPLv3 licence, README and repo hygiene.
- Privacy guard: `scripts/privacy_scan.py` (tracked, staged, stdin modes), private library root and denylist in git-ignored `data/private/`.
- DSP seed: band-limited oscillator (PolyBLEP/BLAMP, phase reset), multi-stage envelope with tension, DC blocker, ADAA1 shapers (hard, tanh, cubic, sine fold), fast tanh/exp2/log2 with tested error bounds, deterministic block-size independent kick renderer, render_cli, JUCE placeholder plugin.
- P1 anti-aliasing core (branch `feat/dsp-oversampling`, awaiting review and evaluator): `Oversampler` (live IIR and reference FIR half-band cascades, 2x to 16x, exact FIR delay trimming), `Adaa2` with second antiderivatives for hard clip, tanh, cubic and sine fold, `NonlinearStage` (one up/down pair per shaper group, `RenderQuality` presets), coefficient design script `tools/dsp_design/`. Aliasing sweep gate in ctest label `aliasing`. Live 4x at high drive is logged in `docs/BLOCKERS.md`.
- PR #3 review round 1: `NonlinearStage::process` holds FTZ/DAZ and the `Oversampler` states (and debug-asserts on x86) that its caller must; decaying tails now flush to exact zero (D-015 note). Three aliasing shortfalls no contract covered are logged in `docs/BLOCKERS.md` (P3-DSP-026B to 026D; 026B added to `feature_list.json`), and D-017 is qualified.
- Foundation gaps closed on PR #3, tests first (D-026 contracts, D-027): block interface concept with negative cases (`test_block_interface.cpp`), `Oversampler::process(data, n, callable)` and two-argument `prepare` on every block (P1-DSP-001); `KM_FASTMATH_REFERENCE` std:: path in inline namespaces with a second test binary `km_tests_refmath`, exp2 NaN guard, subnormal log2, bounds in the header (P1-DSP-003); `shape::Overdrive`, DC equality through `process()` for every shaper, ADAA1-vs-naive live sweep (P1-DSP-011, gated at IIR 4x per D-088); layout, no-JUCE, pinned-requirements and hot-path pytest checks, `CMAKE_CXX_STANDARD` status line, README placeholders in the four empty layout directories (P0-BLD-001, 002, 006); ADAA1 1e-9 ramp (P1-DSP-012) and off-block-edge causality (P1-DSP-016B) tests.
- PR #3 review round 2 (D-088, D-089): Joan's D-088 gates the ADAA1 20 dB sweep at the live default IIR 4x (BLOCKERS entry resolved). Overdrive joins the aliasing gate, the ADAA2 comparison and the near-equal test; each shape declares its small-signal gain and the D-018 8x switch counts it (`liveQualityFor`, `NonlinearStage::liveQuality`). A stage at `AdaaOrder::None` or locked keeps its order under quality presets. `Oversampler::process` holds FTZ/DAZ and carries `KM_REALTIME`. Exact midpoint checks beside the 1e-6 ramp assertions; fastmath edge values pinned and log2 checked on every subnormal (worst 9.34e-6); configure fails with `KM_FASTMATH_REFERENCE` and `KM_BUILD_PLUGIN` both ON.
- PR #3 review round 4 (D-089 amended): `NonlinearStage::liveQuality()` carries the signal level through the group (output gains, linear `peakGain()`, each shape's exact `peak()`), so HardClip x4 into Overdrive 0.35 and into Tanh 1 now run at 8x: -75.9 and -84.5 dBFS (were -53.7 and -61.0 at 4x). `Shape` concept required by `ShaperStage`. Presets alone skip `AdaaOrder::None` stages; the explicit group `setAdaaOrder()` skips only `lockOrder()` stages.
- PR #3 review round 5 (D-089 amended): per-shape 8x switch level (`kLiveHqSwitchLevel`): HardClip at level 1, so any clipping runs at 8x; the others at +3 dB. HardClip at drive 1.1 to 1.41 and three chains feeding a clipper at level 1 to 1.41 read -70.3 to -78.0 dBFS at 8x (were -51.8 to -59.9 at 4x). The gate tests every shape just below its own switch level. `liveQuality(inputPeak)`; NaN gives LiveHq.
- PR #3 review round 6 (D-089 amended): `liveQuality()` also carries the composite small-signal gain (|drive| x slope x |output gain| along the chain, linear stages by `smallSignalGain()` or `peakGain()`, no saturation credit) and runs at 8x above +3 dB at any shaper. Seven smooth chains that read -53.5 to -59.2 dBFS at 4x now run at 8x: -67.4 to -84.7. New gate for chains kept at Live just under the boundary: 8 fixed chains -68.6 to -78.5 at 4x; 48 seeded random chains, 21 Live (worst -61.7 at 4x), 27 LiveHq (worst -76.3 at 8x); identical on clang and MSVC; aliasing label 17 s. A NaN or infinite gain on the last stage gives LiveHq. `DcBlocker::smallSignalGain()` = 2 / (1 + r).
- Tests: 85 ctest cases on clang and MSVC (76 fast incl. 6 in `km_tests_refmath`, 9 aliasing), 99 pytest in `tests/scripts`; all pass.
- CI: first Windows MSVC build green end to end (build, ctest, pluginval strictness 10, VST3 artifact). Workflows registered; SHA-256 repository works with checkout.
- Harness: 11 agents, 11 skills, policy hooks with tests, settings with attribution disabled, 271 features in `feature_list.json`.

## Queued for ci-release-engineer (custom agents load at the next session start)
1. `ci.yml` and `release.yml`: quote the macOS matrix value (`"-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"`); bash splits it at `;` (macOS Configure fails with exit 127).
2. `privacy.yml`: commit-message scan must handle a head commit without a parent (failed on the first push and on the gh-pages branch).
3. Exclude the `gh-pages` branch from push-triggered workflows.
4. Branch ruleset on `main` once all required checks are green.

## Queued for bench code owners (DSP PRs)
- `bench/bench_dsp.cpp` `main()`: honour `KM_BENCH_REPORT_ONLY=1` (set by `bench.yml`, D-140): print the budget verdicts but exit 0. Without the variable keep exiting 1 when a gated benchmark is over budget (reference machine, local runs).

## Open issues
- Dependabot pip update failed once with a GitHub-side image error; recheck next week.
- Follow-ups from the PR #3 DSP review (no fix yet):
  - RTSan passes vacuously on this branch: only `NonlinearStage::process` and `Oversampler::process` carry `KM_REALTIME` (`Realtime.h`, taken from PR #7); every other audio-path function lacks `[[clang::nonblocking]]`, so the rtsan job checks almost nothing.
  - Drive and output gain are unsmoothed in `NonlinearStage`/`ShaperStage`: a 100 ms drive ramp from 1 to 8 applied per 32-sample block steps at -44.6 dBFS.
  - `BM_Adaa1Tanh` and `BM_Adaa2Tanh` measure degenerate input (the in-place output feeds the next iteration and converges); refill the buffer each iteration. ADAA1 now also has `BM_Adaa1HardClip`, `BM_Adaa1TanhSine`, `BM_Adaa1Cubic` and `BM_Adaa1Overdrive` on a refilled driven sine; `BM_Adaa2Tanh` is unchanged.
  - Silent clamps: `Oversampler::upsample`/`downsample` truncate n > maxBlock, and `FirHalfbandUp/Down::setTaps` drop taps beyond `kMaxSide`, both without an assert.
  - Latency rounding is defined three ways: `std::lround` in `Oversampler` and `NonlinearStage`, D-015 "pad to 4 samples", D-018 "rounded up to whole samples (5)". Pick one rule before P5 reports plugin latency.

## Numbers
- Reference machine: Intel Core i5-12400F (6P cores, 12 threads), 32 GB RAM, Windows 11 Pro.
- Oversampling (clang 23 Release, 128-sample blocks, wall time): IIR round trip 2x / 4x / 8x 1.0 / 2.9 / 6.6 us; FIR 4x / 8x / 16x 5.2 / 7.6 / 13.1 us. One tanh stage in a NonlinearStage: live 4x 12.2 us (0.46% of a core at 48 kHz), live HQ 8x 22.7 us, reference 8x + ADAA2 38.4 us (29 ms per 2 s kick).
- Latency (base samples): IIR 2.70 / 2.99 / 4.18 / 5.33 at 2x / 4x / 8x / 16x; FIR 41 / 47 / 49 / 49 (exact).
- After the `Oversampler::process` wrapper (clang Release, median of 5, reference machine, 2026-12-03): IIR round trip 2x / 4x / 8x 0.9 / 2.6 / 6.2 us, FIR 4x / 8x / 16x 4.3 / 6.9 / 11.3 us; NonlinearStage tanh live 4x / HQ 8x / reference 10.0 to 11.3 / 21.2 to 24.1 / 30.7 to 33.4 us across two runs. All inside the D-021 budgets.
- Fast math, 128 floats per call (clang Release): tanh 240 ns fast against 832 ns std (3.5x), exp2 129 against 245 ns (1.9x), log2 107 against 299 ns (2.8x). Tested bounds: tanh abs < 1e-4 on [-5, 5]; exp2 rel < 1e-6 on [-126, 127]; log2 abs < 1e-5 on every positive finite float, subnormals included.
- ADAA1 per high-rate sample on a driven sine (budget 26 ns, D-026): HardClip 2.6, Cubic 1.9, Overdrive 8.3, Tanh 15.0 ns.
- ADAA1 against no ADAA, D-017 sweep, drive 4, worst tone against worst tone (identical on clang and MSVC), gate 20 dB at live IIR 4x (D-088): HardClip 29.6 dB, Cubic 26.1, Overdrive 23.0, Tanh 29.3, SineFold 7.8 (printed). IIR 8x (printed): 34.2 / 27.3 / 29.4 / 19.3 / 1.0; base rate: 6.0 / 5.9 / 6.2 / 7.2 / 8.4.
- Overdrive sweep gate (D-089, worst tone): reference unity / drive 4 -102.6 / -82.5 dBFS; live HQ unity (selected by the rule) -81.1, drive 4 -60.4; live 4x at drive 0.353 -74.7. ADAA2 over ADAA1 at FIR 8x, drive 4: HardClip 15.9, Tanh 13.4, Cubic 25.8, Overdrive 22.1 dB.
- After `Oversampler::process` took its own ScopedNoDenormals (clang Release, median of 5, reference machine, 2026-12-03): NonlinearStage tanh live 4x / HQ 8x / reference 10.0 / 21.2 / 30.5 us, against 11.0 / 22.8 / 34.0 us just before on the same build (noise; no regression); bare round trips unchanged (they call upsample/downsample directly).
