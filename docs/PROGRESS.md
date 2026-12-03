# Progress

## Now
- **Phase:** P0 done (harness merged). P2 Milestone 1 (kicklab scan and classify, PR #2) has the gaps of its retroactive contracts closed (D-023, D-024) and waits for the evaluator and green CI. In parallel and still open: P2 Milestone 2 (PR #4), the P1 oversampling branch (PR #3) and the P3 engine and DSP branches (PRs #5 to #9).

## Done
- P2 Milestone 1: `kicklab scan` and `kicklab classify` built and run on the real library: 60232 audio files (89.6 GB, scan 17 min cold, 3 s warm), 25162 kicks by name (8837 full, 7 kick-part and loop/roll/fx categories), 0.1 percent unclassified kick candidates, 3496 duplicate files, 170 pitched-copy groups, 337 unreadable (resource-fork stubs and truncated files). Also: 357 mixed files (a kick word next to another instrument or a vocal folder, not counted as kicks), 425 kicks without any style, 7211 files with no kick, part or style word in the name (sample listed in the private report, no spot check logged yet). 14 of 40 styles have under 10 samples (listed in the private report; this replaces "13 of 41", which counted the style ids wrongly and predates `color_zaag`). Numbers re-checked after the D-024 changes: unchanged. Next: P2 analysis (BRIEF 5).
- Local MSVC (Build Tools 2022, cl 19.44): `scripts\build.ps1 -Config Release` builds the VST3 locally and the fast suite passes (D-002).
- Library path confirmed (read-only). Brief in `docs/BRIEF.md`, AGPLv3 licence, README and repo hygiene.
- Privacy guard: `scripts/privacy_scan.py` (tracked, staged, stdin modes), private library root and denylist in git-ignored `data/private/`.
- DSP seed: band-limited oscillator (PolyBLEP/BLAMP, phase reset), multi-stage envelope with tension, DC blocker, ADAA1 shapers (hard, tanh, cubic, sine fold), fast tanh/exp2/log2 with tested error bounds, deterministic block-size independent kick renderer, render_cli, JUCE placeholder plugin.
- Tests: 20 Catch2 (local clang), 272 pytest (229 kicklab: scan, cache, dedupe, classify, styles, names, groups, report, anon, read-only guarantee, CLI; 43 scripts: privacy scan, policy hooks, docs checks).
- CI: first Windows MSVC build green end to end (build, ctest, pluginval strictness 10, VST3 artifact). Workflows registered; SHA-256 repository works with checkout.
- Harness: 11 agents, 11 skills, policy hooks with tests, settings with attribution disabled, 271 features in `feature_list.json`.

## Queued for ci-release-engineer (custom agents load at the next session start)
1. `ci.yml` and `release.yml`: quote the macOS matrix value (`"-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"`); bash splits it at `;` (macOS Configure fails with exit 127).
2. `privacy.yml`: commit-message scan must handle a head commit without a parent (failed on the first push and on the gh-pages branch).
3. Exclude the `gh-pages` branch from push-triggered workflows.
4. Branch ruleset on `main` once all required checks are green.

## Open issues
- Dependabot pip update failed once with a GitHub-side image error; recheck next week.

## Numbers
- Reference machine: Intel Core i5-12400F (6P cores, 12 threads), 32 GB RAM, Windows 11 Pro.
