# HANDOFF: KicksMachine, continue in a cloud session (written 2026-12-22, late evening)

The local Windows machine is shut down. This file holds everything the next session needs.
Read it fully, then CLAUDE.md, then `docs/PLAN_USABLE_PLUGIN.md`. Do not ask Joan anything that is answered here.

## 1. Goal

**Joan's standing request for this run:**
- Continue the plan autonomously and at maximum speed, without lowering code quality.
- Merge PRs as soon as review, evaluator and CI are green.
- Do not wait for Joan's decisions; decide, log in `docs/DECISIONS.md`, continue (CLAUDE.md rule 4).
- Extra token budget: up to 5 heavy agents in parallel plus Sonnet evaluators; max 6 worktrees; at most one touching the parameter schema.

**Joan's decision 2026-12-22:** Windows first and a usable plugin first (D-405, D-406). macOS is out of the PR gate and runs on pushes to main and nightly. macOS-only features wait until after the milestone.

**What "done" looks like:**
- *Milestone (current target):* every feature listed in `docs/PLAN_USABLE_PLUGIN.md` has `passes: true` in `feature_list.json`, flipped by an evaluator. That means Joan can load the VST3 on Windows in Ableton Live, play kicks with the six milestone presets, and use the macro knobs. pluginval strictness 10 passes in the Windows CI job. Joan then runs `docs/03_ableton_checklist.md` (P5-DOC-001).
- *Whole project:* all 279 features in `feature_list.json` pass (BRIEF phases P0 to P8; `docs/BRIEF.md` is the source of truth).
- *Count now:* 101 of 279 pass on main (`c6bbcce`). PR #69 adds 4 (105).

## 2. Status

### Finished and verified (on main, all merged with green CI)
- **#49** (`1b02743`): render_cli batch mode, golden harness, preset validator (P1-ENG-009, P1-HAR-001, P1-PRE-001). pluginval green.
- **#51** (`c6bbcce`): band-limit filter before the clippers, fixed reported latency of 6 samples live and 52 in Reference (P3-DSP-026, P3-ENG-AA01). `KM_DSP_VERSION` is now **6**.
- **Earlier today:**
  - #60: plan, D-405 to D-414.
  - #62: nine wave 1 contracts, D-415 to D-427.
  - #53: CI speed.
  - #57: no Windows error dialogs.
  - #59: privacy scanner, about 5 s.
  - #63: Ableton checklist.
  - #64: kicklab xdist.
  - #65: render-key test timeout.
  - #66: stop hook finds ctest in the venv.
  - #67: six milestone presets.
  - #68: sccache fallback.

### Open PRs
| PR | Branch | Head | State | What is left |
|---|---|---|---|---|
| #69 | `eval/schema-batch` | `ed8812a` | CLEAN, 26 of 26 checks pass | Evaluator flipped P3-PAR-001, P3-PAR-002, P3-PAR-003, P3-PRE-001 and added `tests/unit/test_preset_corpus_contract.cpp`. **Merge it first** (step 1). |
| #56 | `feat/p1-eng-011` | `25a680d` | BLOCKED, 10 checks fail | Round 3 step 3 is half done. The WIP is on branch `handoff/wip-p1-eng-011-step3` (step 2). |
| #58 | `feat/p2-ana-014-015` | `dc45409` | CLEAN, CI green | Pitch round 2 is partly done; most of the rest needs the private library (step 5). Not on the milestone path. |

### Partly done, no PR yet
- **Lane C, "first sound"** (P5-PLG-001, P5-PAR-001, P5-PLG-002): the acceptance tests are written and pushed on branch `feat/first-sound` (head `ad20907`, 4 commits over main): `tests/EngineHost.h`, `tests/unit/test_kick_engine.cpp`, `test_engine_midi.cpp`, `test_host_params.cpp`, and glue, listener, probe and wiring checks. The test-engineer was cut off before its report and before opening the draft PR (step 3).
- **Lane A, P4-ENG-001** (live renderer, `KM_DSP_VERSION` 6 to 7): just started. WIP on branch `handoff/wip-p4-eng-001` (head `8413648`):
  - `tests/scripts/test_no_shouldfail.py`, new;
  - one line in `tests/CMakeLists.txt`;
  - `tests/unit/exp_p4_hp.cpp`, a throwaway experiment that compares high-pass candidates after the bus clipper. Delete it before any PR.

### Not started (from `docs/PLAN_USABLE_PLUGIN.md`; follow its wave order)
- **Lane B:** P4-CCH-001 and P4-CCH-002, then P4-CCH-007. Starts after #56 merges.
- **Lane C rest:**
  - P5-PRE-001: preset manager, presets bundled as binary resources. Its contract must give a preset drop-down at the top of the editor and use the wording "macro knobs", to match the checklist.
  - P5-PAR-004: macros as host parameters.
  - P5-PLG-004: state save and restore; also fixes the minor loader issues listed in section 6.
  - The other rows in the plan.
- **Lane D:** re-author the presets after P4-ENG-001 lands. Use saw tails for Zaag and Frenchcore and positive flanger feedback for Raw. Zaag is about 4 LU under its target.
- **Process change:** split `docs/PROGRESS.md` and `docs/DECISIONS.md` into one file per entry with a generated index and a check (planned as D-390 to D-394 in the CI speed plan). Every merge to main currently makes the other open PRs conflict on these two files.

### Old WIP branches pushed only for safekeeping (not needed for the milestone)
Each holds one commit that existed only on the local machine:
- `handoff/wip-repitch`: PR #9 review fixes.
- `handoff/wip-p3-fix-budget`: PR #7 reference cost fix, paused and unreviewed.
- `handoff/wip-vocoder`: P3 vocoder and formant tests.
- `handoff/wip-site`: product website draft.
- `handoff/wip-dynamics-bus`: P3-DSP-018 and P3-DSP-019.

## 3. Next steps (in order)

### Step 1. Merge #69
Merge only if `gh pr view 69 --json mergeStateStatus,headRefOid` still says CLEAN and the head is `ed8812a`:
```
gh pr merge 69 --squash --subject "chore(eval): P3-PAR-001, P3-PAR-002, P3-PAR-003, P3-PRE-001 pass (#69)" --body "Fresh-context evaluation of the parameter registry (580 parameters, 208 automatable), the schema freeze, the preset loader and saver, and the style macros. New test: every corpus preset round-trips byte-identical and every shipped preset declares 4 to 8 valid monotonic macros."
```

### Step 2. Finish #56 (P1-ENG-011, DSP version in the golden record and render key)
1. Start from `handoff/wip-p1-eng-011-step3`; it is `feat/p1-eng-011` plus one WIP commit.
2. Round 3 step 3 has five parts:
   - (a) merge `origin/main` (already done in `4a2e07f`);
   - (b) fingerprint the band-limit coefficient table from #51 (`BusBandLimitCoeffs.h:kSections`), with a test that a changed coefficient changes the hash (already done in `25a680d`, `tests/unit/test_dsp_version.cpp`);
   - (c) regenerate `tests/golden/dsp_version.json` once at version 6 for both compiler tags (clang and MSVC);
   - (d) update `docs/DSP_VERSION.md` (keep it within its 120-line cap);
   - (e) add the band-limit mutant to `scripts/dsp_version_mutants.py` and rerun all mutants on both compilers.
3. The WIP commit `11d648e` touches (c), (d) and (e), but none of it is verified. Check which compiler tags the regenerated record holds. These files exist only on this branch, not on main yet: `scripts/check_dsp_version.py`, `scripts/dsp_version_mutants.py`, `docs/DSP_VERSION.md`.
4. **Cloud blocker:** the MSVC hashes need a Windows build.
   - Read `docs/DSP_VERSION.md` and `scripts/check_dsp_version.py` to see how the record is regenerated and checked per compiler.
   - Get the Windows values from the Windows CI job (its log or an artifact). If that cannot work, ask ci-release-engineer for a workflow step that writes the regenerated record as an artifact (D-numbered decision).
   - Never hand-edit the golden file.
5. No further review round (D-226 limit reached). Check the step 3 diff yourself, then run a fresh evaluator for P1-ENG-011, then merge once CI is green.
6. After #56 merges, lane B starts.

### Step 3. Lane C, first sound
1. Open a draft PR from `feat/first-sound`: `feat: first sound (P5-PLG-001, P5-PAR-001, P5-PLG-002)`, body written to a file. Confirm the new tests fail for the right reason, and that every contract row in `docs/contracts/P5-PLG-001.md`, `P5-PAR-001.md` and `P5-PLG-002.md` has a test. The test-engineer did not get to report this.
2. Implementation goes to plugin-engineer on the same branch:
   - an engine facade, JUCE-free, in `plugin/Source/engine/` (`KickEngine.h`, `HostParams.h`, as the contracts fix);
   - host parameters from the registry (208 automatable);
   - MIDI note, velocity and tempo;
   - the limiter as the last stage at -0.1 dBTP; latency 75 samples at 48 kHz (D-421).
3. Review by dsp-architect-reviewer (audio thread, up to 3 rounds), then the evaluator flips the three features plus P5-DOC-001 (which waits on P5-PLG-001).
4. Contradiction to watch: pluginval's state-restore check with stub state may fail once host parameters exist.

### Step 4. Lane A, P4-ENG-001
1. Restart from `handoff/wip-p4-eng-001` (rename it to `feat/p4-eng-001`). Contract: `docs/contracts/P4-ENG-001.md`. Decision IDs D-440 to D-449 are reserved for it.
2. `KM_DSP_VERSION` goes from 6 to 7. The evaluator recalibrates the goldens that move with it.
3. **Known defect to fix and test:** the bus clipper sits after the voice DC blocker. So a clipped signal with even harmonics (saw tails, positive flanger feedback) makes DC, and saw tails fail the strict live DC check by up to 68x.
   - The contract's option B (a high-pass after the clipper) must cover it.
   - Add a test with a saw-tail layer and a positive-feedback flanger driven into the clipper that fails on main.
4. `[!shouldfail]` tags hide partial fixes; that is what `test_no_shouldfail.py` is for.

### Step 5. #58 pitch (P2-ANA-014, P2-ANA-015)
- **Round 2 done:** D-360 now replaces the pitch formula only where the audio repeats better under the measured track; no singular system on side-lobe frames; two performance commits.
- **Still to confirm:**
  - tests that the switch does not fire on -40 dBFS noise or on steady tones;
  - throughput of at least 4 files/s at 11 workers (needs the library);
  - D-363 corrected to "20 of 24";
  - a parity re-run on the real library (needs the library).
- Then a fresh evaluator. It is not on the milestone path: park the library-dependent parts for Joan's machine.

### Step 6. After the milestone
Continue the phase order P0 to P8 from `feature_list.json`; macOS work goes last.

### Follow-ups (small, do when a slot is free)
- **BLOCKERS notes:**
  - the golden-file shell rule cannot see writes made by other programs (`KM_REGEN_*` env, script `--out`);
  - render_cli takes the last value for repeated flags;
  - the "OPEN render_cli path hardening" items.
- **Tests:**
  - split the render-key coverage test (Linux Debug close to its timeout);
  - the ring modulator has no aliasing gate case.
- **P0 gaps:** HAR-003, HAR-008, HAR-009, HAR-010; CI-002 needs a Linux cachegrind baseline at `bench/instructions_baseline.json`.
- **Docs and data:**
  - refresh `.claude/skills/kick-style-knowledge` from the v9 targets in `data/targets`;
  - D-313 needs a sentence on the 0.487 priming gap;
  - D-350 is filed before D-310.
- **Engine:** overdrive margin 0.4 dB at +12 dB.
- **Loader (from #69), none blocking:**
  - a duplicate key in a preset's `params` is taken last-wins with no warning;
  - a macro with an empty targets array loads with no warning;
  - `validateMacros` lets a NaN from, to or curve through.

## 4. Decisions, preferences, and what failed

### Joan's preferences
- Work autonomously; merge without asking once review, evaluator and CI are green. Ask only for a missing library path, admin rights, credentials or a rule conflict (CLAUDE.md rule 4; write commands Joan must run into `docs/FOR_JOAN.md`).
- Explain in software terms: Joan is a software engineer, not an audio engineer.
- Use they/them for Joan.
- No em dash character anywhere (U+2014). No AI attribution, no co-author trailers.

### Process
- **D-226:**
  - contract, then failing tests (test-engineer, adversarial fixtures), then implementation with a break-it pass, then review, then evaluator, then CI, then squash merge with explicit `--subject` and `--body`;
  - at most 3 review rounds, then the conservative fallback plus a `docs/BLOCKERS.md` entry.
- **D-407:** code that never runs on the audio thread gets one review round, and the evaluator may run in parallel.
- **Ownership:**
  - only the evaluator flips `passes` and writes goldens;
  - only ci-release-engineer edits `.github/workflows`;
  - only one worktree may touch the parameter schema at a time (D-322).
- **Merge watcher pattern:**
  - watch ALL checks (`gh pr checks N --watch`; the required aggregates appear late, so `--required` alone returns too early);
  - then require `mergeStateStatus` CLEAN and an unchanged head SHA;
  - for plugin PRs, also confirm the Windows build job's pluginval step concluded `success`.
- **Decision IDs:** D-440 to D-449 are reserved for P4-ENG-001. The next free orchestrator ID is **D-450**. Give each parallel implementer its own block.

### Lessons and approaches that failed
- **CI latency is the GitHub runner queue:** jobs wait 20 to 30 min when several PRs are open. Keep about 3 PRs in CI at once, batch fixups, and do not push to a PR while its CI runs (cancel-in-progress).
- **Self-hosted runner:** do not propose one without Joan (public repo, security risk).
- **PROGRESS and DECISIONS conflicts:** every merge makes the other PRs conflict. Resolve by keeping both sides; never drop another PR's entry or `passes` flip. Placing a PR's Done line before main's last Done line avoids some conflicts. The real fix is per-entry files (section 2).
- **Agent turn caps:** agents hit their 50-turn cap. Brief them narrowly; tell them to batch commands and to commit and push after every step.
- **Privacy scan without the denylist proves nothing:** a fresh worktree has no `data/private`, so the copy failed silently and the scan passed. In the cloud there is no denylist at all (section 7).
- **Denylist false positives:** names of 6 or more characters match as substrings (D-402), so ordinary phrases can trip it. Reword the phrase; never echo the matched term into a committed file or a log.
- **Local machine crashes:** the local machine (12 threads) lost power 4 times on 2026-12-22 under sustained full load (3 C++ builds plus 11 analysis workers). Windows logged "The system has rebooted without cleanly shutting down first.", with bugcheck 0 and no dump. That is a hardware fault Joan will check. When work returns to that machine: at most 2 C++ builds with `-j 2`, and 4 analysis workers.
- **Even harmonics turn into DC after the bus clipper:** found while writing the presets (#67). Fixed by P4-ENG-001 (step 4).
- **Presets are generated, never hand-edited:**
  - the source is `handoff/preset_tools/designs.py`;
  - generate with `run.sh gen`, check with `check_args.py` (bus clipper and shaper argument at most 16, macros within +24 dB);
  - these tools sit outside the normal tree; move them to `tools/` with a review if they are kept.

## 5. Key files

**Project rules, plan and records**
- `CLAUDE.md`: hard rules, commands, process, definition of done.
- `docs/BRIEF.md`: requirements, source of truth.
- `docs/PLAN_USABLE_PLUGIN.md`: milestone plan, lanes and waves.
- `docs/contracts/<id>.md`: per-feature contracts (acceptance rows).
- `feature_list.json`: all 279 features with `passes`; check it with `scripts/check_feature_list.py`.
- `docs/PROGRESS.md`, `docs/DECISIONS.md`, `docs/BLOCKERS.md`, `docs/FOR_JOAN.md`, `docs/LICENSES.md`: running records.
- `docs/03_ableton_checklist.md`: Joan's manual test in Ableton (P5-DOC-001).

**Code**
- `plugin/Source/dsp/`: pure C++20 DSP blocks.
- `plugin/Source/engine/`: voice, layer graph, params registry, presets, renderers.
- `plugin/Source/plugin/`: JUCE glue only.
- `plugin/presets/`: style presets (JSON); six milestone presets from #67.
- `render_cli/`: offline renderer (batch mode, strict path checks).

**Tests and goldens**
- `tests/`: Catch2 (`unit/`, `golden/` protected, `fixtures/` synthetic) and `tests/scripts/` (pytest).
- `tests/golden/tolerances.json`: golden tolerances.
- `tests/golden/dsp_version.json`: DSP version record (on the #56 branch only until it merges).

**Tools and scripts**
- `tools/kicklab/`: Python analysis of the private library.
- `data/targets/`: committed anonymised per-style targets (v9).
- `scripts/privacy_scan.py`: privacy and hygiene gate (run with `--all`).
- `scripts/dsp_version_mutants.py`, `scripts/check_dsp_version.py`, `docs/DSP_VERSION.md`: DSP version checks (on the #56 branch only until it merges).
- `handoff/preset_tools/`: the preset generator and checkers (see section 4).

**Claude configuration and CI**
- `.claude/agents/`, `.claude/skills/`: agent definitions and skills (read the skills named in each contract).
- `.claude/hooks/policy.py` (via `run.sh`): pre-edit, pre-bash, post-edit and stop hooks (details below).
- `.github/workflows/`: `ci.yml` (Windows build with pluginval, reference gate), `linux-quality.yml` (Debug, asan, rtsan, tsan, memcheck, cachegrind), `python.yml`, `privacy.yml`, `codeql.yml`, `bench.yml`, `release.yml`.

**What the hooks enforce**
- They block shell writes into `tests/golden/` except by the evaluator. This also triggers on any command that merely mentions `tests/golden/` together with a redirect such as `2>&1`, so keep such commands redirect-free.
- They block `ctest -E`, pytest `-k`, `-p no:` and `--deselect`, any command text containing the em dash, and commands with absolute home paths.
- A push must be a command on its own.

## 6. Setup

### Local machine (for reference; no longer available)
- Windows 11 Pro, Intel i5-12400F (12 threads), 32 GB.
- MSVC Build Tools 2022 (cl 19.44) for the plugin; portable llvm-mingw clang 23.1.7 in `.toolchains/` (git-ignored) for DSP-only builds.
- CMake and CTest 4.5.1 and Ninja 1.13 from the venv; Python 3.12.10 in `tools/.venv`.
- git 2.56.1, gh 2.106.0.

### Cloud (Linux) setup
The repo uses SHA-256 objects (`git rev-parse --show-object-format` prints `sha256`), so use a recent git.

Install:
```
python3 -m venv tools/.venv && . tools/.venv/bin/activate
pip install -r tools/requirements-build.txt     # cmake, ninja, pytest, jsonschema ...
pip install -r tools/requirements.txt && pip install -e tools   # kicklab
sudo apt-get install -y clang llvm               # as in CI
```

Build (DSP core, engine, tests, render_cli; no JUCE):
```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DKM_BUILD_PLUGIN=OFF
cmake --build build --parallel
```

Test:
```
ctest --test-dir build -L fast --output-on-failure --timeout 600 --no-tests=error -j "$(nproc)"
python -m pytest -q -n auto tests/scripts tools/kicklab/tests   # -n needs pytest-xdist from tools/requirements.txt
python scripts/privacy_scan.py --all
python scripts/check_feature_list.py
```

Benchmarks: `cmake ... -DKM_BUILD_BENCH=ON`, then the bench binary. Budget verdicts come from CI only.

Notes:
- `scripts/init.ps1`, `build.ps1`, `test.ps1` and `bench.ps1` are PowerShell wrappers for Windows. On Linux use the commands above (the same ones `.github/workflows/linux-quality.yml` and `python.yml` use).
- **Plugin, pluginval, MSVC:** Windows only. The `ci.yml` Windows build job builds the VST3 and runs pluginval at strictness 10; rely on it.

### Latest test results
- **main at `1b02743`** (local clang Release, run by the #69 evaluator): ctest fast 754 of 754; pytest `tests/scripts` 843 of 843; privacy scan with the denylist passed.
- **main at `c6bbcce`:** not run locally after #51 merged. #51's CI was green on its head `d563ca4` (29 of 29 checks) and #69's CI on `ed8812a`, which is main plus the evaluator commit, is green (26 of 26).

## 7. Open problems (exact messages)

### #56 at `25a680d`
These fail because the record still holds version 5 while main is at 6; step 2 fixes them.
- `check_dsp_version` job: `check_dsp_version: FAIL against HEAD^1`
- Linux Debug and sanitizer ctest: `676 - the golden record carries the DSP version of this build (Failed)`, at `tests/unit/test_dsp_version.cpp:705: FAILED: CHECK( errors.empty() )`.
- Also failing: Windows build, asan 1/3 and 3/3, rtsan 1/2 and 2/2, and the aggregates `ci result` and `linux quality result`.

### #58
- Evaluator on `3225aaa`: P2-ANA-014 FAIL. The D-360 switch fired on -40 dBFS noise and on steady tones. Throughput was 3.62 to 3.66 files/s against the required 4 at 11 workers.
- Round 2 addresses this; not re-evaluated yet.

### Privacy scanner findings in older public branch history
- The scanner, with the local denylist, reports `[private-name] contains a name from the private library scan` in the diffs of commits that were already on GitHub, on the branches behind `handoff/wip-repitch`, `handoff/wip-vocoder` and `handoff/wip-dynamics-bus`.
- Most likely denylist substring false positives (D-402), but not verified.
- Checking needs the denylist, which exists only on Joan's machine: leave this for Joan's machine.
- The one-commit WIP heads pushed today passed the scan.

### Hook false positive
`POLICY BLOCK: shell writes into tests/golden/ are blocked; only the evaluator may change golden files (D-286).` appears for read-only commands that mention `tests/golden/` together with a redirect.

## 8. Cloud blockers (exist only on Joan's machine)

### The reference library
- Joan's private collection of third-party kick samples: read-only, never in the repo, never at runtime.
- Its root is in `KICKLAB_LIBRARY_ROOT` or `data/private/library_root.txt`.
- Needs it: every `kicklab` scan, classify, analyze or targets run; the #58 parity and throughput runs; the planned re-analysis at kicklab `FEATURE_VERSION` 10 after #58 merges.
- Do not try to reproduce or download it. Committed per-style targets in `data/targets/` are enough for preset work.

### `data/private/` (about 1 GB, git-ignored, never commit)
- **Privacy denylist and id map:** `privacy_denylist*.txt`, `id_map.parquet`. Without them `privacy_scan.py` runs only its generic checks, exactly as in CI.
- **Secret salt:** `id_salt.txt` (behind the anonymised `ref_` ids).
- **Analysis outputs:** analysis caches and parquet tables.
- **Orchestrator notes:** `session_handoff.md` and `agent_common_brief.md`. This file replaces them.

### Other machine-only items
- **`docs/private/`** (18 MB, git-ignored): pitch parity output, label stability report.
- **Windows-only toolchain and testing:** MSVC, the JUCE plugin build, pluginval, VST3 install (`scripts/install_vst3.ps1`), Ableton Live testing by Joan. In the cloud, rely on the Windows CI job.
- **Local-only git:** the worktree `integration-trial` (detached, 4 merge commits) was not pushed. One merge diff contains a private-name finding, and it is an obsolete trial; nothing needs it.
- **Things Joan deletes by hand:** a stray folder `.claude/worktrees/agent-a0ebe84c1d4432d59` and an empty stray file `eval_tmp.py` one level above the repo.
- **Claude configuration:** the org policy skill `athagoras-active-customer-check` is a plugin in Joan's Claude account, not in the repo (no customer is in scope, see section 10). Claude memory notes on Joan's machine are summarised in section 4.

### External hosts the work must reach
- `github.com`: repo, Actions, PRs, and CMake FetchContent downloads (JUCE, Catch2, xsimd, xxHash, Google Benchmark).
- PyPI, for pip.
- The Ubuntu apt mirrors, for clang.
- CI also uses GitHub's cache service for sccache.

## 9. Environment variables and secrets (names only)

**Local and private**
- `KICKLAB_LIBRARY_ROOT`: library root; local only, not available in the cloud.
- `KICKLAB_PRIVATE_DIR`: private data folder for kicklab in a worktree.
- `KICKLAB_RUN_SLOW`: enables slow kicklab tests.
- `PYTHONPATH=<worktree>/tools`: makes kicklab import from the worktree.

**Build, test and CI**
- `KM_BUILD_PLUGIN`, `KM_BUILD_BENCH`, `KM_SANITIZE`: CMake options.
- `KM_REGEN_*`: golden regeneration (evaluator only).
- `KM_AA_SUMMARY_DIR`: aliasing figures for the CI job summary.
- `SCCACHE_GHA_ENABLED`, `SCCACHE_IGNORE_SERVER_IO_ERROR`: CI compile cache.

**Credentials**
- `GH_TOKEN`: the cloud session needs GitHub auth for `gh` (PRs, checks, merges).
- GitHub Actions secrets: `GITHUB_TOKEN`; release signing `AZURE_CLIENT_ID` and `APPLE_NOTARY_APPLE_ID`, not needed before a release.

## 10. Customers

None. No customer data is involved in this project. The reference library is Joan's own third-party sample collection; it stays on Joan's machine and only anonymised statistics are committed.
