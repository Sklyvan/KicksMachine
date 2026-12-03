# Progress

## Now
- **Phase:** P0 wrapping up (harness PR #1), then P1 reference renderer core in parallel with P2 analysis toolchain.

## Done
- Local MSVC (Build Tools 2022, cl 19.44): `scripts\build.ps1 -Config Release` builds the VST3 locally and the fast suite passes (D-002).
- Library path confirmed (read-only). Brief in `docs/BRIEF.md`, AGPLv3 licence, README and repo hygiene.
- Privacy guard: `scripts/privacy_scan.py` (tracked, staged, stdin modes), private library root and denylist in git-ignored `data/private/`.
- DSP seed: band-limited oscillator (PolyBLEP/BLAMP, phase reset), multi-stage envelope with tension, DC blocker, ADAA1 shapers (hard, tanh, cubic, sine fold), fast tanh/exp2/log2 with tested error bounds, deterministic block-size independent kick renderer, render_cli, JUCE placeholder plugin.
- Tests: 20 Catch2 (local clang), 38 pytest (privacy scan, policy hooks, kicklab config).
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

## Numbers
- Reference machine: Intel Core i5-12400F (6P cores, 12 threads), 32 GB RAM, Windows 11 Pro.
