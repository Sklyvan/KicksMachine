# Progress

## Now
- **Phase:** P0 wrapping up (harness PR #1), then P1 reference renderer core in parallel with P2 analysis toolchain.

## Done
- Library path confirmed (read-only). Brief in `docs/BRIEF.md`, AGPLv3 licence, README and repo hygiene.
- Privacy guard: `scripts/privacy_scan.py` (tracked, staged, stdin modes), private library root and denylist in git-ignored `data/private/`.
- DSP seed: band-limited oscillator (PolyBLEP/BLAMP, phase reset), multi-stage envelope with tension, DC blocker, ADAA1 shapers (hard, tanh, cubic, sine fold), fast tanh/exp2/log2 with tested error bounds, deterministic block-size independent kick renderer, render_cli, JUCE placeholder plugin.
- P1 anti-aliasing core (branch `feat/dsp-oversampling`, awaiting review and evaluator): `Oversampler` (live IIR and reference FIR half-band cascades, 2x to 16x, exact FIR delay trimming), `Adaa2` with second antiderivatives for hard clip, tanh, cubic and sine fold, `NonlinearStage` (one up/down pair per shaper group, `RenderQuality` presets), coefficient design script `tools/dsp_design/`. Aliasing sweep gate in ctest label `aliasing`. Live 4x at high drive is logged in `docs/BLOCKERS.md`.
- P3 parameters and presets (branch `feat/p3-params-presets`, PR #5, review fixes pushed, awaiting re-review and evaluator): parameter registry (569 parameters, 208 automatable, stable sectioned IDs, D-060), schema frozen at v1 with a protected ID snapshot (D-063), canonical preset JSON loader/saver with a lock-free handoff (D-064), macro mechanism with 4 to 8 starter macros for all 37 styles (D-068, data-driven mappings in P6), registry-driven `KickVoice` with key tracking, beat-length holds and bucketed velocity timbre, exact render cache key (D-065 to D-069), `render_cli --preset/--voice/--bpm/--velocity/--quality/--param-schema/--param-attrs`. Review fixes: one tempo quantiser for key and voice, oversampled bus clipper (live 4x, 8x above +3 dB, reference FIR 8x + ADAA2), voice idles at `voice.length` or when its envelopes end, declick crossfade on retrigger from a second render core (no note-on spike), fractional clipper latency compensated, beat-held tails not cut by `voice.length`, a +24 dBFS runaway guard, schema v2 with effect positions (580 parameters) and a v1 attribute pin, drawn curves in presets, serialised preset publishers.
- P3 voice repitch and retrigger (branch `feat/p3-voice-repitch-retrigger`, from PR #5): render and repitch with a streamed windowed-sinc varispeed (live 32 taps, reference 64 taps, D-080), punch retrigger hits at tempo-synced offsets with level and pitch (D-081), and a generic reprocess-passes block inside one oversampled group (D-082). 151 ctest tests pass locally. PR #9 review fixes: polyphase Repitcher (5x to 8x faster), third note-on crossfade keeps the louder kick and fades the dropped one (residual fade), worst-case benchmark `BM_KickVoiceWorstCase` reporting p99 per-block thread time (D-083). Live varispeed goes up to +12 st (reference +-24). Worst case (5 layers +24 st, 8 retriggers) within budget without changing a sample (D-084: shared retrigger hits, repitch work ahead of need): p99 per-block thread time 2.8 to 4.7% of the block at 48 kHz (was 5.05 to 7.2%, gate 5%), 13 to 21% at 192 kHz (gate 50%). 152 ctest tests pass locally (145 fast, 7 aliasing). PR #9 re-review fixes (D-110): the render grid is exact again, so the output is bit-identical to ccb5c3b also when kicks ring out to idle (448 of 448 harness configurations); hits beyond the shared-hit history render themselves per hit; the denormal guard covers every render path; km_bench exits 1 on a failed gate, which now also covers hits 1/2 and 1 beat apart (48 kHz p99 2.3 to 3.7%, quiet machine); `-ffp-contract=off` on clang and gcc. Second re-review: Reprocess detects optional stage members with named concepts, so MSVC 19.44 declares the same latency as clang (D-111); the case where no retrigger hit can share is gated too (clang p99 3.0 to 3.9%, MSVC 4.1 to 4.9%); km_bench honours `KM_BENCH_REPORT_ONLY=1`. 154 ctest tests pass locally on clang and MSVC (147 fast, 7 aliasing).
- Tests: 53 Catch2 (47 fast, 6 aliasing; local clang), 38 pytest (privacy scan, policy hooks, kicklab config).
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
