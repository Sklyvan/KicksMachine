# Plan: usable plugin first, Windows first

Planner output, 2026-12-22, for D-405 and D-406. Sources: `docs/BRIEF.md`, `docs/PROGRESS.md`, `docs/BLOCKERS.md`, `feature_list.json` (278 features), and the code on main at 9ba9ea7. This file orders work; it changes no acceptance text.

## 1. Milestone: what Joan can do

The milestone is reached when all of these hold on one commit of `main`:

| # | Check | Proven by |
|---|---|---|
| M1 | Install the Windows VST3 (CI artifact or local build) with `scripts\install_vst3.ps1`, rescan, and Live lists KicksMachine as an instrument | P0-REL-001 (passes), P5-PLG-001 |
| M2 | A MIDI clip plays kicks: the tail sits on the played note within 5 cents, velocity changes loudness, Live's tempo changes beat-relative lengths, retriggers do not click | P5-PLG-002 |
| M3 | Pick one of at least 6 style presets from a drop-down; 4 to 8 named macro knobs per preset; every automatable parameter can be moved in the editor and automated from Live | P5-PRE-001, P5-PAR-001, P5-PAR-004 |
| M4 | Correct sound: the same note and settings give the same kick on every hit (first hit rendered live, later hits from the cache, inside the frozen tolerance); never a render of an older state; aliasing gates pass (live -60 dBFS, cached reference -80 dBFS) | P4-ENG-001, P4-ENG-002, P4-CCH-003, P4-CCH-004, P3-DSP-026, P3-ENG-AA01 |
| M5 | Save the Live set, reopen it: same preset, values and macros, same render hash; a sample-rate or buffer-size change loses nothing | P5-PLG-004, P5-PLG-005, P5-PAR-005 |
| M6 | pluginval strictness 10 is green on Windows in CI | P5-PLG-010 (Windows half) |
| M7 | Audio thread: no allocation, lock or I/O (RTSan and allocation guard); cached playback under 0.3 percent, live under 5 percent, idle under 0.05 percent of one core at 48 kHz / 128 for every milestone preset | P4-CI-001, P5-PLG-009, P4-PRF-001 to 004 |
| M8 | Presets are parameter JSON only, privacy scan clean, the plugin has no network code | P1-PRE-001, P5-PRV-001 |

Not in the milestone: the designed UI (P7), stereo width, export and drag, Roll, fitted presets, installer, macOS.

## 2. Ordered feature list

### What main already has (read in the code)
- `plugin/Source/plugin/PluginProcessor.cpp` is still the P0 skeleton: it plays the seed `KickRenderer`, ignores velocity, tempo and parameters, and its state functions are stubs. pluginval strictness 10 already passes on it in CI, so M6 is a gate to keep green, not a new hurdle.
- The engine is far ahead of the glue: `ParamRegistry` (580 parameters, schema v2), preset load and save with a lock-free handoff (`Preset.h`), starter macros for 37 styles (`Macros.h`), the cache key (`RenderKey.h`), `ReferenceRenderer`, and `KickVoice`, which already runs at Eco, Live, LiveHq and Reference with key tracking, velocity buckets, tempo, repitch, retrigger and the layer graph. `KickVoice` at Live quality is the live renderer in all but name.
- Missing entirely: cache storage, render queue, background worker, an engine facade for the processor, host parameters, state, preset manager. `plugin/presets/` holds only a README.
- Engine gaps with no feature id: automation lanes are not run by the voice (`KickVoice.h`: "Lanes are not processed here yet"); `LayerGraph.cpp` does not reference the gated or the distorted reverb; drawn curves are saved but not rendered; multiband, transient, vocoder and formant are pass-through. The voice and the reference render are mono (the plugin copies mono to both channels).

### Rules for the waves
- At most 5 implementer lanes, at most 3 of them with a C++ build, at most one touching `ParamRegistry` or `ParamIds`.
- Order follows real code dependencies. Where `feature_list.json` lists a dependency that is still false, the feature is built and merged PASS on merit and flips later (D-153; see decision PD-1 in section 8). Without PD-1 the strict order puts P3-DSP-012 and P3-DSP-013 (formant shifters, priority 3, used by no milestone preset) at the head of one serial chain: P4-ENG-001 depends on P3-DSP-013, P4-CCH-003 on P4-ENG-001, P5-PLG-001 on P4-CCH-003.
- Size: S under half a wave, M one wave, L one wave with a likely second review round. "Contract" means a file in `docs/contracts/` on main.

### Wave 0: in flight, finish first (not re-planned)
| ID | Why needed | Depends on | State | Contract | PR |
|---|---|---|---|---|---|
| P1-PRE-001 | preset schema and validator; gates the P3-PAR flips and every preset file | P1-ENG-003 ok | in flight | not on main | #49 |
| P1-ENG-009 | `render_cli` batch; presets are rendered and checked with it | P1-ENG-004 ok | in flight | not on main | #49 |
| P1-HAR-001 | golden harness and `tolerances.json`; base of P4-ENG-002 | P1-ENG-004 ok | in flight | not on main | #49 |
| P1-ENG-011 | DSP version in keys; gates P4-CCH-001 | P1-ENG-004 ok | in flight | yes | #56 |
| P3-DSP-026 | aliasing gate for every block and the full chain: the alias-free proof | all ok | in flight | not on main | #51 |
| P3-ENG-AA01 | live 4x / 8x policy and one constant latency; base of P5-PLG-003 | P1-DSP-019 ok | in flight | not on main | #51 |

Evaluator only, right after #49 merges (built on main, PASS on merit at fe75792): **P3-PAR-001, P3-PAR-002, P3-PRE-001** (S each) and **P3-PAR-003** (built, never evaluated, S). No contract files. This batch is the schema lane of wave 1 (it carries the `phaser.resonance` 0.98 re-pin, D-233).

### Wave 1 (starts now, beside wave 0)
| Lane | ID | Why needed | Depends on | State | Contract | Size | PR |
|---|---|---|---|---|---|---|---|
| A, build | P4-ENG-001 | live renderer: what plays on a cache miss | P1-ENG-004, P3-DSP-021, P1-DSP-016 ok; P3-DSP-013 open (flip only) | partly built (`KickVoice` Live); open: live DC case, bell bound cost | no | L | alone |
| B, build | P4-CCH-001 | cache key | P3-ENG-001 ok; P1-ENG-011, P3-PAR-001 in wave 0 | mostly built (`RenderKey`); acceptance tests under its id to check or add | no | S | with CCH-002 |
| B | P4-CCH-002 | LRU store, 32 MB cap | P4-CCH-001 | not built | no | M | with CCH-001 |
| B | P4-CCH-007 | lock-free handoff and deferred free: the only legal way to give buffers to the audio thread | P4-CCH-002 | not built (`TripleBuffer` exists) | no | M | alone |
| C, build | P5-PLG-001 | real processor on an engine facade (`engine/`, JUCE-free), live voice first | P0-BLD-003 ok; P3-PAR-002 wave 0; P4-CCH-003 wave 2 (flip only) | skeleton | no | M | first sound PR |
| C | P5-PAR-001 | host parameters from the registry (reads it, does not change it) | P5-PLG-001, P3-PAR-001 | not built | no | M | first sound PR |
| C | P5-PLG-002 | MIDI note, velocity, host tempo, note-off rule | P5-PLG-001; P1-ENG-002, P3-DSP-025 ok | engine side built | no | S | first sound PR |
| D, no build | 6 hand-written presets | M3 (section 4) | P1-PRE-001 | none exist | no | M | 2 PRs of 3 |
| E, no build | P5-DOC-001 | the checklist Joan runs at the checkpoint and at the milestone | P5-PLG-001 | not built | no | S | with wave 2 contracts |

Lane E also writes the contracts and failing tests of wave 2.

### Wave 2
| Lane | ID | Why needed | Depends on | State | Contract | Size | PR |
|---|---|---|---|---|---|---|---|
| A, build | P4-CCH-003 | hit plays the cached reference render, miss plays live and queues a render | P4-CCH-002, P4-ENG-001 (and CCH-007 in practice) | not built | no | L | with CCH-004 |
| A | P4-CCH-004 | never a stale render | P4-CCH-003 | not built | no | S | with CCH-003 |
| B, build | P4-ENG-002 | live and cached hits sound the same, per preset | P4-ENG-001, P1-HAR-001 | not built | no | M | with P4-HAR-001 |
| B | P4-HAR-001 | tolerance calibrated once, then frozen | P4-ENG-002 | not built | no | S | with ENG-002 |
| B | P1-DSP-008 | the pitch-envelope forms the presets are written with, measured | P1-DSP-007 ok | envelope built, no tests under its id | no | S | with P1-HAR-002 |
| B | P1-HAR-002 | golden hashes for the 6 presets (macOS line flips later) | P1-HAR-001, P1-ENG-009 | not built | no | S | with DSP-008 |
| C, build | P5-PRE-001 | preset manager, presets bundled as binary resources | P3-PRE-001, P5-PLG-001 | not built | no | M | with PAR-004, PRV-001 |
| C | P5-PAR-004 | macro knobs as host parameters | P3-PAR-003, P5-PAR-001 | engine side built (`applyMacros`) | no | M | same PR, with the interim editor (PD-2) |
| C | P5-PRV-001 | no network in the binary | P5-PLG-001 | compile flags set, no check | no | S | same PR |

**Checkpoint A (end of wave 2):** Joan installs the CI artifact and plays the presets in Live. No saved state yet.

### Wave 3
| Lane | ID | Why needed | Depends on | State | Contract | Size | PR |
|---|---|---|---|---|---|---|---|
| A, build | P4-CI-001 | RTSan and allocation guard on host-simulator `process()` | P4-ENG-001, P4-CCH-003 | `KM_REALTIME` marks and `tests/HostSim.h` exist | no | M | with PLG-009 |
| A | P5-PLG-009 | no lock, allocation or repaint from `processBlock` | P5-PLG-001, P4-CI-001 | not built | no | M | with CI-001 |
| B, build | P3-PRF-001 | per-block benchmarks; gates P4-PRF-001 | all ok | benchmarks exist in `bench/bench_dsp.cpp`; needs contract and evaluator | no | S | with PRF-001 |
| B | P4-PRF-001 | host simulator with p99 thread time | P4-CCH-003, P3-PRF-001 | `bench/ThreadCpuTime.h` exists | no | M | with P3-PRF-001 |
| B | P4-PRF-002, 003, 004 | cached, idle and live budgets per milestone preset (adds the per-preset gate asked for in BLOCKERS) | P4-PRF-001, P4-ENG-001 | not built | no | S each | one PR of 3 |
| C, build | P5-PLG-004 | versioned state save and restore | P5-PAR-001, P3-PRE-001 | stub | no | M | with PLG-005, PAR-005 |
| C | P5-PLG-005 | state survives rate change and editor-less use | P5-PLG-004 | not built | no | S | same PR |
| C | P5-PAR-005 | sets saved with this build keep loading later | P5-PAR-001, P5-PLG-004 | schema snapshot exists | no | S | same PR |
| C | P5-PLG-003 | one constant reported latency (pick one rounding rule first, PROGRESS open issue) | P5-PLG-001, P1-DSP-016 ok | not built | no | S | with PLG-010 |
| C | P5-PLG-010 | pluginval 10, Windows half; macOS half flips later | P5-PLG-001, 003, 004 | passes on the skeleton today | no | S | with PLG-003 |

**Milestone (end of wave 3)**, judged by M1 to M8.

### Wave 4: flip chain and Joan's findings
| ID | Why | Depends on | Size |
|---|---|---|---|
| P3-DSP-012 | flip gate only: P3-DSP-013 depends on it | P1-DSP-009 ok | L |
| P3-DSP-013 | flip gate only: P4-ENG-001 depends on it | P3-DSP-012 | M |

Then one evaluator pass flips the chain (P4-ENG-001, P4-CCH-003, P5-PLG-001 and their dependants). P3-DSP-012 may start in wave 3 if a build slot is free; it never displaces milestone work. Fixes from Joan's Ableton checklist come first in this wave.

Total: 39 features to the milestone (6 in flight, 4 evaluator only, 29 to build) in 3 waves after wave 0, plus 2 flip-chain features in wave 4.

## 3. In flight and contracts already written
- **PR #49** (P1-ENG-009, P1-HAR-001, P1-PRE-001): needed, all three. P1-PRE-001 is the most urgent: four built features wait for it.
- **PR #51** (P3-DSP-026, P3-ENG-AA01): needed. It is the proof behind "alias-free" and it fixes the latency P5-PLG-003 reports.
- **PR #56** (P1-ENG-011): needed, gates P4-CCH-001.
- **P2-ANA-014, P2-ANA-015** (pitch estimators, in progress): not needed for the milestone. They feed preset fitting only. Finish the current round, then park them.
- **P1-ENG-007** (rate invariance, contract written): not a dependency of any milestone feature. Recommended in a free DSP lane from wave 2, because nothing proves the sound is the same at 44.1 kHz. Until it passes Joan runs Live at 48 kHz (section 6).
- **P3-DSP-018** (multiband): not needed. No milestone preset uses it and it has no place in the graph yet. Deferred.
- **P3-DSP-019** (transient, widener, mono-below): not needed. The voice is mono, so everything below 200 Hz is mono by construction. Deferred.
- **P1-DSP-014** (LUT ADAA evidence): not needed. Drawn curves are not rendered by the graph. Deferred.

## 4. Minimal preset set
Six hand-written presets, one per feature, built from the BRIEF 4 construction and the version 9 numbers in `data/targets/` (the `kick-style-knowledge` skill still quotes version 7, D-341):

| Preset | P6 feature | Why it is in the first set | Built from |
|---|---|---|---|
| Euphoric | P6-PRE-001 | hardstyle reference sound | sine punch with pitch envelope, bell boost before one saturator, tail repitched per note |
| Raw | P6-PRE-008 | rawstyle reference sound | triangle tail, 400 to 500 Hz boost, diode, static flanger; Growl macro moves a peak bell 300 to 900 Hz |
| Zaag | P6-PRE-012 | the brief's own example (`zaag_01.json`) | saw tail, hard distortion, 15 to 20 static bells, punch as its own layer |
| Gabber | P6-PRE-017 | hardcore, single layer | long 909-style sine, overdrive to near square |
| Frenchcore | P6-PRE-020 | about 200 BPM, tail length in beats | distorted mono tail, resonant sub bell (static for now) |
| Uptempo | P6-PRE-021 | 190 to 260 BPM | sub sine, layer envelopes as punch and tail, bass boost, distortion, soft clip last |

- Stretch, if lane D has time: Klaplong (P6-PRE-015, retrigger already passes) and Mid-intro (P6-PRE-003).
- Authoring rules (PD-3): no lanes, no pass-through blocks, no parameter listed in BLOCKERS "NOTE P6"; at most one distorting shaper group per layer plus the bus clipper; shaper argument at or below 16 (+24 dB), so the Live 16x question never arises; `"verified": false`.
- The six P6-PRE features stay `passes: false`: each also asks for 3 fitted variations and a render-vs-target test. The milestone delivers their hand-written half.
- Every file in `plugin/presets/` joins the engine corpus automatically (`tests/PresetCorpus.h`), so determinism, block-size and render-invariant tests cover it from the first commit.
- Fitted presets (CMA-ES): later. They need P1-ENG-010, P6-FIT-001 to 005 and the P2 pitch chain that is blocked today.

## 5. Deferred until after the milestone
**macOS**
- P8-REL-002, P8-REL-004, P8-REL-006, P0-CI-006: packaging, notarization, release. No effect on Windows use.
- macOS half of P5-PLG-010, P5-PLG-001, P1-HAR-002, P4-CCH-008 (thread QoS): the macOS build runs on `main` and nightly only (D-405).

**Analysis and fitting**
- P2-ANA-014 to 018, 020, 022, 023, 025 to 029, P2-DOC-002, P2-DOC-003: inputs of fitting only.
- P1-ENG-010, P6-FIT-001 to 010, P6-PRV-001, P6-DOC-001, P6-DOC-002: fitting.
- The other 31 preset families and the fitted half of the first six.

**DSP and engine**
- P3-DSP-011 (vocoder), P3-DSP-018, P3-DSP-019, P3-DSP-005, P1-DSP-014, P1-DSP-006: used by no milestone preset.
- P3-DSP-026B, 026C, 026D, P3-DSP-027: known aliasing and numerics notes; mitigated by the authoring rules and by 48 kHz (section 6).
- Engine wiring gaps (lanes, gated and distorted reverb, reserved blocks): needed by gated, krach, bounce, color and industrial presets; they need an owner first (PD-5).

**Cache and performance**
- P4-CCH-005 (debounce), P4-CCH-006 (crossfade to live on a change inside a kick): a tweak is heard on the next hit, which is enough to use the plugin.
- P4-CCH-008 (shared pool): one worker per instance until then (PD-4). P4-CCH-010 (pre-warm), P4-CCH-011 (fuzz, first after the milestone), P5-PLG-008 (P4-CCH-009, the offline flag, is built: D-595).
- P4-CI-002, P4-PRF-005, P5-PRF-002: wait for the shared pool. P4-PRF-006, P4-PRF-007, P5-PRF-001: not needed to use the plugin.

**Plugin and UI**
- P5-PAR-002 (sample-accurate automation), P5-PAR-003 (smoothing): changes apply per block and per note; master gain may step while dragged.
- P5-PLG-006, P5-PLG-007, P5-PRE-002 (Roll), P5-EXP-001: comfort features.
- All of P7 and P8.

**Harness leftovers:** P0-HAR-001, 003, 008, 009, 010, P0-CI-002, 007, 008, P0-DOC-006. None blocks the plugin.

## 6. Risks, and what only Joan can do
| Item | Who | What we do meanwhile |
|---|---|---|
| Flip chain: formant features sit under the whole P4 and P5 chain | orchestrator (PD-1) | build on merit, formants in wave 4 |
| BLOCKED P4-ENG-001: live voice DC after the bus clipper (0.03 worst) | orchestrator | P4-ENG-001 starts with a measured try of option B (causal 15 Hz high-pass plus headroom) and the phaser fix; after 3 rounds keep the flag. Cached hits are clean since D-265 |
| Live and reference differ by the D-265 subsonic pass (up to 1.8e-2, above -40 dBFS) | planner of P4-ENG-002 | the contract applies an equivalent stage before comparing, or states the exclusion |
| D-019 against BRIEF 6.2: Live 16x or 8x above a shaper argument of 16 | Joan | Live stays 8x with a warning flag; milestone presets stay at or below 16 |
| 44.1 kHz: measured within 1.5 dB of 48 kHz up to 16 kHz, darker above; not passed (P1-ENG-007, D-630, P3-DSP-026C) | Joan: run Live at 48 kHz | P1-ENG-007 in a free lane |
| Two shaper groups in series alias on bright content (P3-DSP-026B) | lane D | authoring rule, and an aliasing reading per preset in its PR |
| Worst legal graph is over the live budget; `describeGraph` plus `configure` reads 31 to 34 us against 30 | lanes A and B | `setParams` only on change or at note-on; per-bell bound cache; per-preset gate in P4-PRF-004 |
| No designed UI | orchestrator (PD-2) | plain editor: preset drop-down, macro sliders, generic parameter list |
| Controls without effect look like normal ones in the list | editor work | grey the row out with "no effect yet"; Character depends on the type of its group (D-649) |
| Extra passes of a shaper often do nothing, and nothing says so | editor work | show at Passes how many the layout rule lets sound. Measured on the tail of a plain kick: hard clip from +2 dB, tanh and cubic from +12 dB, the diode from +6 dB and the overdrive at any drive play one pass whatever the knob says; below that at most two of them sound, for the hard clip at +0 dB more. The engine stays as it is (D-254) |
| Phaser Spread does nothing below its middle | editor work | show the knob from its centre (0.5) upwards, as 0 to 100 %. The notches can not get closer than with equal stages, which is 0.5. Schema, ID and saved range (0 to 1) stay; a value below 0.5 shows as 0 % (D-677) |
| Lanes on many bells inside a shaper run cost more than the budget (D-696) | lane editor, later | warn or limit when several bells move between two running shapers (behind the last one they cost 12 us): eight take 41.5 us at 4x and 73.5 us at 8x per 128 samples, the budget is 16 (BLOCKERS). No bundled preset with eight moving bells until then |
| A shaper can be refused, and nothing says so | editor work | show at a shaper group when the layout rule leaves it out (`kIssueLayoutRejected`). A high phaser Spread can cause it for a shaper after the phaser that sounds at 0.5: 320 of 40000 random chains (D-677) |
| `feature_list.json` holds 278 of at most 280 features | orchestrator (PD-5) | two ids left for the wiring gaps |
| Install with admin rights, rescan in Live | Joan | `docs/FOR_JOAN.md` item 2 |
| Ableton checklist at checkpoint A and at the milestone | Joan | P5-DOC-001; findings open wave 4 |
| Listening to the six presets | Joan | `docs/LISTENING_TODO.md`; tuning continues by measurement |
| P0-HAR-001: `init.ps1` cannot finish in 90 s from a clean clone | Joan (accept or change the number) | nothing depends on it |

## 7. Estimate
- 3 waves from now to the milestone, checkpoint A after wave 2, wave 4 for flips and findings. No hours promised.
- Assumptions: PRs #49, #51 and #56 merge during wave 1; PR rounds no longer wait for the macOS job (about 24 minutes, D-405); audio-thread PRs take up to 3 review rounds, everything else 1 (D-407); 3 C++ builds at once; no new blocker in the live DC work.
- Most likely slips: P4-ENG-001 (DC) and P4-CCH-003 (first audio-thread code that touches other threads). Each can cost one extra wave; lane C keeps moving on the live voice meanwhile.

## 8. Decisions (logged as D-410 to D-414)
- **PD-1** Milestone features are built in the order of this file and merge PASS on merit when only a listed dependency is false (D-153 applied to P4 and P5). Revert: strict dependency order, formants first.
- **PD-2** An interim editor from stock JUCE widgets in the palette colours ships with P5-PRE-001 and P5-PAR-004. It claims no P7 feature. Revert: delete it when P7-UI-004 lands.
- **PD-3** Milestone presets are hand-written under the authoring rules of section 4 and marked `"verified": false`.
- **PD-4** Until P4-CCH-008, each instance owns one background render thread at below-normal priority behind the interface the shared pool will implement.
- **PD-5** Add one feature for the engine wiring gaps (lanes, gated and distorted reverb, reserved blocks) with the two ids still free under the 280 cap, or raise the cap in `scripts/check_feature_list.py`.
