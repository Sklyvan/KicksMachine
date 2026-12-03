# Progress

## Now
- **Phase:** P0 wrapping up (harness PR #1), then P1 reference renderer core in parallel with P2 analysis toolchain.

## Done
- P2 mainstream: the private override folder maps every kick to mainstream (D-039 update): 210 library kicks (BPM tokens 190 to 240, above the brief's 165 to 180, kept and flagged); uptempo drops from 801 to 591. analyze re-runs rows whose BPM or feature version changed; the whole library was re-analysed under feature version 4 (35 min, 8 workers).
- P2 gap styles: `kicklab fetch-external` and `kicklab extract-mix` (D-036, D-037) turn private song sources into kick estimates by beat-synchronous averaging: 23 accepted estimates from 13 of 15 tracks (657 hits) give partial targets for barrel, klaplong, krach, downtempo and hardtek (hardtekk reads hardtek). Speedcore, terrorcore and industrial hardcore are derived from hardcore (D-039); mainstream override found only uptempo-marked kicks (D-038); screech stays brief-only by request.
- P2 Milestone 2: `kicklab analyze`, `embed`, `targets` and `report` built and run on the real library: 21692 unique kick contents (7543 full kicks) in 30 min at 11.95 files/s (11 workers), 4 failures (silent files). Three-way pitch consensus agrees on a median 88 percent of tail frames; 79 percent of full kicks have a tail pitch, 71 percent of those F1 to C2. 39 style targets in `data/targets/` (27 with samples), report in `docs/02_analysis_report.md`, DSP blocks per style in D-035. Main finding: layered kicks start the tail on its note; the sweep lives in the punch layer. Next: P4 preset fitting (BRIEF 7) uses these targets.
- P2 Milestone 1: `kicklab scan` and `kicklab classify` built and run on the real library: 60232 audio files (89.6 GB, scan 17 min cold, 3 s warm), 25162 kicks by name (8837 full, 7 kick-part and loop/roll/fx categories), 0.1 percent unclassified kick candidates, 3496 duplicate files, 170 pitched-copy groups, 337 unreadable (resource-fork stubs and truncated files). 13 of 41 styles have under 10 samples (listed in the private report). Next: P2 analysis (BRIEF 5).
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

## Open issues
- MSVC not installed locally (`docs/FOR_JOAN.md` item 1): plugin builds only in CI. DSP core builds locally with the portable clang.
- Dependabot pip update failed once with a GitHub-side image error; recheck next week.

## Numbers
- Reference machine: Intel Core i5-12400F (6P cores, 12 threads), 32 GB RAM, Windows 11 Pro.
