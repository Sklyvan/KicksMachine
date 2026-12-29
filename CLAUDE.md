# KicksMachine

VST3 instrument that **synthesizes** hard dance kicks (hardstyle, rawstyle, hardcore, uptempo). Plus `kicklab`, an offline Python toolchain that measures a private reference library so style presets match real kicks. Full requirements: `docs/BRIEF.md` (source of truth).

## Rules (condensed from BRIEF section 0; all are hard)
1. Synth only. No library audio in the repo, the plugin, or at runtime. Presets are parameter JSON. Resampling the plugin's *own* output is allowed.
2. The reference library is read-only. Its root lives only in `KICKLAB_LIBRARY_ROOT` or `data/private/library_root.txt` (git-ignored). Never write there.
3. Public repo: no library paths, pack names, file names or audio in committed files. Use anonymised IDs (`ref_000123`). Real paths go to `docs/private/` or `renders/` (git-ignored). `scripts/privacy_scan.py` enforces this.
4. Decide, log in `docs/DECISIONS.md`, continue. Ask Joan only for: missing library path, admin rights or credentials (write the command into `docs/FOR_JOAN.md`), or a rule conflict.
5. Never write the em dash character (U+2014). Use commas, colons or "to".
6. Performance budgets in BRIEF 9b are requirements. No allocations, locks, I/O or logging on the audio thread.
7. No AI attribution in commits, PRs, release notes, headers or metadata. No co-author trailers.
8. Tests are the source of truth. Never weaken, skip or delete a test, golden file or tolerance.
9. Take notes (Joan, 2026-12-29): whatever you learn about how a kick is made, from Joan's ears, a measurement or a failed try, goes into `docs/KICK_KNOWLEDGE.md` in the same PR, written so that another LLM can build kicks from it.

## Commands (PowerShell, from the repo root)
```powershell
.\scripts\init.ps1                      # venv + configure + build + fast tests (< 90 s)
.\scripts\build.ps1 -Config Release     # build everything (needs MSVC, see docs/FOR_JOAN.md)
.\scripts\build.ps1 -DspOnly            # DSP core, tests and render_cli only (no JUCE)
.\scripts\test.ps1                      # fast suite: ctest -L fast + pytest + privacy scan
.\scripts\test.ps1 -Full                # everything incl. golden, aliasing, equivalence
.\scripts\bench.ps1                     # Google Benchmark, writes build/bench.json
tools\.venv\Scripts\python.exe -m kicklab --help
tools\.venv\Scripts\python.exe scripts\privacy_scan.py --all
build\render_cli\render_cli.exe --preset plugin\presets\zaag_01.json --note F#1 --bpm 160 --quality reference --out renders\zaag_01_F#1.wav
```
MSVC (Build Tools 2022, cl 19.44) is installed: `build.ps1` builds the plugin locally. The portable clang in `.toolchains/` stays for quick DSP-only builds and benchmarks (skill `juce-cmake-build`):
```powershell
$tc = (Get-ChildItem .toolchains -Directory | Select-Object -First 1).FullName
$env:Path = "$tc\bin;" + (Resolve-Path tools/.venv/Scripts).Path + ";" + $env:Path
cmake -S . -B build-clang -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DKM_BUILD_PLUGIN=OFF -DKM_BUILD_BENCH=ON
cmake --build build-clang --parallel; ctest --test-dir build-clang -L fast --output-on-failure
```
Push a branch, open a PR, watch with `gh pr checks --watch`. The repo uses SHA-256 objects (D-008).

## Map
- `plugin/Source/dsp/` pure C++20 DSP, no JUCE. Each block: `prepare(sr, maxBlock)`, `reset()`, `process()`.
- `plugin/Source/engine/` voice, layer graph, params, presets, reference + live renderers, cache.
- `plugin/Source/plugin/` JUCE AudioProcessor/Editor glue only.
- `plugin/presets/` style presets (JSON). `render_cli/` offline renderer. `bench/` benchmarks.
- `tests/` Catch2 (`unit/`, `golden/` protected, `fixtures/` synthetic only). `tests/scripts/` pytest for scripts.
- `tools/kicklab/` Python: scan, classify, analyze, targets, fit, report. `tools/config/style_keywords.yaml`.
- `data/targets/` committed per-style stats (anonymised). `data/private/` git-ignored.
- `docs/KICK_KNOWLEDGE.md` how the accepted kicks are made; read before touching a preset.
- `docs/` PROGRESS, DECISIONS, BLOCKERS, FOR_JOAN, LICENSES, LISTENING_TODO, reports. `docs/private/` git-ignored.
- `.claude/` agents, skills, hooks, settings. `.github/workflows/` CI.

## Definition of done (per feature in `feature_list.json`)
- Acceptance tests from the feature exist, were written first, and pass locally or in CI.
- DSP or audio-thread change: `dsp-architect-reviewer` approved; RT checklist clean; benchmarks within budget.
- Plugin change: pluginval strictness 10 passes in CI.
- Privacy scan passes. No em dash. No attribution.
- `evaluator` (fresh context) ran the contract and flipped `passes: true`. Nobody else flips it (hook enforced).
- `docs/PROGRESS.md` updated; conventional commit; PR merged with green CI.

## Picking up work (every session)
1. `pwd` is the repo root. Read `docs/PROGRESS.md`, then `git log --oneline -20`.
2. Run `.\scripts\init.ps1`.
3. Pick the next feature with `passes: false` whose dependencies pass, in the order of `docs/PLAN_USABLE_PLUGIN.md` (Windows first, usable plugin first, D-405, D-406); after that milestone, phase order P0 to P8. macOS-only work waits for the milestone.
4. One feature per iteration: planner contract (`docs/contracts/<id>.md`), failing tests, implement, review, evaluate, commit, update progress (D-226):
   - test-engineer writes the acceptance tests first, with adversarial fixtures not shaped like the design.
   - Implementer runs a break-it pass with reviewer-style probes before requesting review.
   - 1 to 3 features per PR, merged as soon as they pass.
   - At most 3 review rounds, then the conservative fallback plus a BLOCKERS entry. Code that never runs on the audio thread (tools, scripts, docs, CI) gets one review round; the evaluator may run in parallel with that review (D-407).
5. Max 6 parallel worktrees, at most one of them touching the parameter schema at a time (D-322). Worktrees branch from `main`. Orchestrator merges explicitly after evaluator pass + green CI.

## Skills (`.claude/skills/`)
`juce-cmake-build`, `dsp-block-template`, `realtime-safety-checklist`, `kick-style-knowledge`, `render-and-compare`, `benchmark-and-profile`, `release-checklist`, `adaa-and-oversampling-rules`, `cache-equivalence-testing`, `feature-contract-template`, `ableton-host-quirks`. Organisation policy: keep `athagoras-active-customer-check` enabled when installed.

## Escalation (BRIEF 13.6)
- Failed because steps were skipped: retry same model, higher effort.
- Failed with tests run and a wrong diagnosis: next model up (Sonnet 5.5, Opus 5.5, Fable 5.2).
- Still failing: `docs/BLOCKERS.md` entry, put the feature behind a flag, move on.
