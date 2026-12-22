# Claude Code brief: KicksMachine, a Hard Dance Kick Synthesizer (VST3)

> Source of truth for the project. Copied verbatim from the initial brief. Do not edit the requirements; record deviations in `docs/DECISIONS.md`.

You are building **KicksMachine**, a VST3 instrument plugin that **synthesizes** hard dance kick drums (hardstyle, rawstyle, hardcore, uptempo and related styles) for Ableton Live. You will also build an offline analysis toolchain that studies a large library of reference kicks, so that the synth's style presets match real-world sounds.

Read this whole brief before doing anything. Then work **fully autonomously, from Phase 0 to a released v0.1.0, without waiting for me.** There are no approval checkpoints. Where this brief says "MILESTONE", write the summary to `docs/PROGRESS.md`, commit, and continue immediately.

**Autonomy rules**
- When something is unclear, pick the most reasonable option, record it in `docs/DECISIONS.md` (decision, alternatives, why, how to revert), and keep going.
- When something fails, debug it yourself: read the error, reproduce, fix, add a test. If the same failure blocks you twice, escalate (section 13.6). If it is still blocked, write a BLOCKED entry in `docs/BLOCKERS.md`, put the feature behind a flag, and move to the next independent feature.
- Keep `docs/PROGRESS.md` and `feature_list.json` current after every completed feature, so work can resume after a session or context reset (section 13.1).
- Commit small, logical steps with conventional commits. Work on short-lived branches and merge via pull request once CI is green.
- The only reasons to stop and ask me, listed exhaustively: (1) the library path is missing at the very start, (2) an action needs administrator rights or a credential you do not have, (3) an action would break a rule in section 0. For (2), write the exact command into `docs/FOR_JOAN.md` and continue with everything that does not depend on it.

---

## 0. Non-negotiable rules

1. **This is a synthesizer, not a sample player or sample selector.**
   - Every sound comes from the plugin's own DSP (oscillators, envelopes, filters, distortion, reverb, and resampling of its *own* output).
   - No audio from the reference library may be embedded, bundled, shipped, copied into the repo, or loaded by the plugin at runtime.
   - Reference samples are used **only offline** by the analysis tools, to derive numbers (pitch curves, spectra, envelopes, modulation rates, target ranges). Presets are parameter sets, never audio.
   - The internal render-and-repitch stage resamples the plugin's own output. That is allowed and required.
   - If a design choice seems to require third-party audio, choose one that does not and log it in `docs/DECISIONS.md`.
2. **The reference library is read-only.** Never move, rename, delete, convert in place, or write anything inside it.
3. **The repo is public: the library must leave no trace in it.** No audio, file names, folder names or pack names from my library in any committed file (details in section 2b).
4. **Decide, log, continue.** Never wait for me except in the three cases above. Never take an irreversible action outside the repo.
5. **Never use the em dash character** (U+2014) in any file, comment, commit message or message you write.
6. **Performance is a feature, not a cleanup task.** Many AI-generated plugins burn CPU for no reason. This one must not. Section 9b sets hard budgets; CI enforces them.
7. **No AI attribution anywhere.** No `Co-Authored-By` trailers, no "Generated with Claude Code" or similar lines, no AI or Claude mentions as author in commits, pull requests, release notes, file headers, README or package metadata. Disable attribution in `.claude/settings.json` (section 13.4) and strip it from any message before committing.
8. **Tests are the source of truth.** Never weaken, skip or delete a test, golden file or tolerance to make something pass. Hooks enforce this (section 13.4).

---

## 1. Environment

- **Host machine: Windows 11.** Use PowerShell syntax in commands and docs. Quote all paths (sample pack paths contain spaces, brackets and accents).
- **Toolchain to verify or install.** Install user-level tools yourself (e.g. `winget` without admin where possible). If a system-wide install needs admin rights, put the command in `docs/FOR_JOAN.md` and continue with what you can do.
  - Visual Studio 2022 (MSVC v143, "Desktop development with C++") or Build Tools 2022
  - CMake >= 3.25, Ninja, Git, GitHub CLI (`gh`)
  - Python 3.12 (`py -3.12`), virtual env in `tools/.venv`, dependencies via `pip` with a pinned `requirements.txt`
- **Ableton Live** is installed on this machine. Ableton tests are manual: write them as a checklist for me and never block on them. VST3 install path: `C:\Program Files\Common Files\VST3\` (needs admin, so provide `scripts/install_vst3.ps1` for me to run). Live needs a plugin rescan after each install.
- **macOS builds come from CI** (universal arm64 + x86_64). Windows builds run locally and in CI.
- Windows edge cases in every Python tool:
  - Paths longer than 260 characters: use `pathlib`; report files you cannot open instead of crashing.
  - Non-ASCII file names: always Unicode paths, never shell strings.
  - Antivirus slowing mass reads: read files once, cache features, make every analysis step resumable.

---

## 2. Repository layout

```
KicksMachine/
  CMakeLists.txt                 # JUCE pinned by commit hash via FetchContent, C++20
  CLAUDE.md                      # short, see 13.1
  feature_list.json              # see 13.1
  plugin/
    Source/
      dsp/                       # pure C++ DSP, NO JUCE dependency, unit-testable
      engine/                    # voice, layer graph, parameter model, presets, renderers, cache
      plugin/                    # JUCE AudioProcessor / Editor glue
    presets/                     # style presets as JSON parameter sets (no audio)
  render_cli/                    # offline renderer: preset + MIDI note + BPM -> WAV
  bench/                         # Google Benchmark + host simulator
  tests/                         # Catch2: unit, golden, tolerance, fuzz, aliasing
    golden/                      # protected golden hashes and tolerances
  tools/
    kicklab/                     # Python: scan, classify, analyze, targets, fit, report
    requirements.txt
    config/style_keywords.yaml
  scripts/                       # init.ps1, build.ps1, test.ps1, install_vst3.ps1, privacy_scan.py
  data/
    targets/                     # per-style statistics, anonymised IDs only
    private/                     # git-ignored: id_map, scan cache
  docs/
    private/                     # git-ignored: reports with real paths
  renders/                       # git-ignored
  .claude/                       # agents, skills, settings, hooks (section 13)
  .github/workflows/
```

Python conventions: PEP 8, Black (or Ruff format), type hints, NumPy-style docstrings, `logging` instead of `print`, small single-responsibility functions, explicit `__init__.py`, pytest (normal and edge cases). Conventional commits.

---

## 2b. Phase 0: Repository and GitHub setup

- **Repository:** `https://github.com/Sklyvan/KicksMachine`, **public**, default branch `main`. If it does not exist and `gh` is authenticated, create it with `gh repo create Sklyvan/KicksMachine --public`. If `gh` is not authenticated, put the command in `docs/FOR_JOAN.md`, keep working locally, and push once it exists.
- **Licence:** AGPLv3 (compatible with JUCE's AGPLv3 option; the VST3 SDK is MIT since 3.8). Add `LICENSE` in Phase 0 and summarise the obligations in the README (anyone distributing a build must offer the source). Using the VST name or logo is optional and, if used, must follow Steinberg's trademark guidelines.
- **Privacy of the library in a public repo:**
  - Every analysed file gets an anonymised ID (e.g. `ref_000123`, a stable salted hash of the path). The ID-to-path map lives in `data/private/id_map.parquet` (git-ignored).
  - Committed reports and target files use anonymised IDs and statistics only.
  - Anything showing real paths goes to `docs/private/` or `renders/`, both git-ignored.
  - `scripts/privacy_scan.py` fails if any committed text, preset JSON or binary resource contains the library root, an absolute drive path, a pack/file name from the scan, or an audio file outside `tests/fixtures/` (tiny synthetic fixtures generated by the code itself). It runs in hooks, pre-commit and CI.
- **`.gitignore`:** `build/`, `out/`, `renders/`, `data/private/`, `docs/private/`, `tools/.venv/`, `*.wav *.aif *.aiff *.flac *.mp3 *.ogg` (except `tests/fixtures/`), IDE folders, `.env`.
- **Repo hygiene:** README (what it is, build steps, licence, "no samples included"), short `CONTRIBUTING.md`, issue templates, `CODEOWNERS`, `SECURITY.md`.
- **Branch ruleset on `main`:** pull request required, required status checks (Windows build, macOS build, Linux sanitizers, tests, pluginval, privacy scan), no force push, no required reviewer count.

## 2c. GitHub Actions design

| Workflow | Trigger | Does |
|---|---|---|
| `ci.yml` | push, pull_request | matrix `windows-latest` (x64 MSVC) + `macos-latest` (universal): build Release, unit + golden + tolerance + aliasing tests, pluginval strictness 10, upload VST3 artifacts (7-day retention), results in the job summary |
| `linux-quality.yml` | push, pull_request | `ubuntu-latest`: DSP core + render tests with ASan/UBSan, cache/threading tests with TSan, RealtimeSanitizer (RTSan, Clang 20+) on the audio path, Cachegrind instruction counts for the benchmark regression gate (fail above +10%) |
| `python.yml` | changes under `tools/` | Ruff/Black check, pytest for `kicklab` on Windows + Ubuntu |
| `bench.yml` | push to `main`, weekly, `workflow_dispatch` | Google Benchmark + host simulator; history via `benchmark-action/github-action-benchmark` on `gh-pages` |
| `privacy.yml` | every push and PR | `scripts/privacy_scan.py` |
| `release.yml` | tag `v*` | build both platforms, pluginval, package (Windows: Inno Setup installer to `%CommonProgramFiles%\VST3` plus a zip; macOS: universal `.vst3` in a `.pkg` via pkgbuild/productbuild plus a zip), checksums, GitHub Release with notes from conventional commits. Unsigned releases publish automatically; signing/notarization steps are present but skipped until secrets exist |

Rules for all workflows: `concurrency` with `cancel-in-progress` (not for releases); `paths` filters so docs-only changes skip C++ builds; cache JUCE sources, `sccache` and pip; `permissions: contents: read` by default (release: `contents: write`); pin every third-party action to a full commit SHA; `timeout-minutes` on every job; no self-hosted runners. Enable Dependabot (Actions + pip) and CodeQL (C++, Python). Signing options to prepare (credentials only in GitHub encrypted secrets, list them in `docs/FOR_JOAN.md`): Apple Developer ID + notarization; Windows via Azure Artifact Signing or SignPath's free OSS programme (verify current eligibility before relying on it).

---

## 3. Phase 1: Library scan and classification

Use the library root path I give you when starting the session. If none was given, ask once at the very start.

The path is my general **sample packs folder**, not a clean kick folder: it also contains snares, leads, screeches, loops, MIDI, presets, project files and PDFs. Kicks and their styles can be identified by **file and folder names**.

Build `kicklab scan` and `kicklab classify`:
1. **Scan** recursively for audio (`.wav .aif .aiff .flac .mp3 .ogg`). Record path, size, mtime, content hash (dedupe identical files across packs), sample rate, bit depth, channels, duration. Cache to `data/private/scan.parquet`; re-read only changed files.
2. **Kick detection by name:** kick keywords (`kick`, `kik`, `bd`, `bassdrum`, `tail`, `punch`, `tok`, `tick`, `crunch`, `rumble`, plus style names) in the name or parent folders. Exclude non-kicks (`snare`, `clap`, `hat`, `cymbal`, `lead`, `screech` unless it says kick, `vocal`, `fx` unless kick fx, `riser`, `sweep`).
3. **Categories** (kept separate):
   - `full_kick` (complete one-shot)
   - `kick_part:tick|tok|punch|tail|crunch|rumble` (kick-builder layers; per-layer references)
   - `kick_loop` / `kick_roll` (multi-hit; time structure and gating only)
   - `kick_fx` (screech kicks, FX hits)
4. **Style from names** via `tools/config/style_keywords.yaml`, seeded with section 4 and common spellings (`zaag`, `zaagkick`, `saw kick`; `kloenk`, `pvc`; `color`, `colour`, `rainbow`; `uptempo`, `up-tempo`; `krach`, `deutscher krach`; `downtempo`, `slowtempo`, `traagkore`; `millenium`, `millennium`; `piep`, `peep`; `klaplong`, `pingpong`; `barrel`; `microwave`; `tonal`). Rules:
   - A file can match several styles ("Color Zaag", "Rawphoric"): keep all, mark the most specific as primary.
   - Pack names often carry the style ("Uptempo Kick Vault/Zaag 03.wav" gives uptempo + zaag).
   - Parse **key** and **BPM** tokens from names when present.
   - **Pitched copies** (same kick in 12 keys): group by stem, analyse one representative, keep the group link, weight the group as one sample.
5. **Report** `docs/private/01_library_report.md`: totals, counts per category and style, unclassified candidates, ambiguous matches, duplicates, unreadable files, and styles with few or no samples.

**MILESTONE 1.** Review the report yourself: inspect unclassified and ambiguous files and refine the keyword mapping until unclassified kick candidates are below 5% or clearly not kicks. Log mapping decisions, then continue.

---

## 4. Style catalogue (what the plugin must support)

All styles below get a preset family **even if the library has no samples for them**. Presets without sample evidence are built from the documented construction and marked `"verified": false` in their metadata (shown as a small badge) until I review them by ear.

Confidence: H = several sources or concrete tutorial steps, M = one detailed source, L = name/tags only or inferred (must be measured). "Gap" = no public numbers exist; derive them from the analysis.

### Universal anatomy
- Layer order: **tick, tok, punch (909-style), tail, bass/rumble**. Map to layers Tok (with optional Tick sub-layer), Punch, Tail, Rumble, Bus.
- Tok/click 5 to 15 ms, often a separate layer around 100 to 200 Hz, kept clean, lows cut.
- Punch: sine (or saw) with a fast pitch envelope (e.g. 0.5 ms attack, ~290 ms decay to coarse pitch). Longer decay sounds laser-like, shorter sounds tonal. Rawstyle punches: low cut ~60 Hz, boost 350 to 700 Hz.
- Tail pitch envelope: starts around C4 to C5, falls to F1 to C2 within 100 to 200 ms, then holds on the track key. The tail is the bassline.
- Pre-distortion EQ: low cut ~30 to 50 Hz, broad resonant boost (+8 to +15 dB) between 400 Hz and 1 kHz, so the distortion has a harmonic to amplify. Re-add bass after distortion (e.g. notch/bell work around 150 Hz).
- Repeated "EQ, distortion, EQ, distortion" passes (often 3 to 5) until a tonal tail emerges. Make **reprocess passes** a first-class block.
- Reverb often before distortion. Everything below ~200 Hz forced mono.
- Render, normalise, reprocess and repitch loops.
- **No randomness in the voice**: oscillator phase reset to a stored phase on every note-on, otherwise the kick sounds different on every hit.

### Hardstyle family
| Style | Defining traits | Known construction | Conf |
|---|---|---|---|
| Euphoric / climax | ~150 BPM, cleaner, warmer, softer front, tail pitched per note | sine/909 source, EQ before distortion, resample, pitch the tail only | H |
| Reverse bass | kick on beat, woofy bass on offbeat, punch often a plain EDM kick | saw/square, LPF 250 to 400 Hz, distort before filter, mono, follows chord roots | H |
| Mid-intro | punch only, sine through very fast pitch env | some artists use a saw tail | H |
| Laser | like mid-intro with a more linear pitch env ("pew") | open pitch decay; allpass dispersion around 380 Hz adds bounce | H |
| Hardpsy | hardstyle tail in a psytrance 1/16 or triplet pattern, short notes | same tail, gated short notes | M |
| Screech / FX kick | kick pushed into a tonal scream | peak EQ 400 to 1000 Hz, heavy distortion or resonant band-pass + tube, reverb | M |
| Early hardstyle | ~140 BPM, bouncier, minimal | less distortion | M |

### Rawstyle family (155 to 160+ BPM)
| Style | Defining traits | Known construction | Conf |
|---|---|---|---|
| Raw (general) | heavier distortion, long dissonant tails, growl | triangle or sine tail, big boost ~400 to 500 Hz before distortion, band-pass sweep for growl (macro "Growl" = automated band-pass centre 300 to 900 Hz). Punch: sine + pitch env, diode distortion, static flanger as filter, multiband comp. Bus: side-mono, transient shaper, inflator, soft clip | H |
| Gated | no pitched tail; rumble under a wide atonal punch, abrupt cut | distorted punch; 100% wet reverb with gain automated (low during punch, open after), second reverb with formant lowered; punch + reverb + bass summed, then hard clip; static flanger as filter | H |
| Industrial / hollow | mechanical, noisy, blunt punch, late rumble | sine click (osc A) + club-kick rumble (osc B); hard clipper; multiband with downward compression removed and upward compression open; hollowing: static phaser first, EQ cut ~12 dB at ~300 Hz, then two distortions; wavefolder on punch with low pre-gain; rumble blended only toward the end | M-H |
| Kloenk / PVC | monotone bassy "plastic pipe" punch + gated rumble tail, pitched to key | static saw punch; compressor + EQ before diode distortion; bass flanger as filter; ring mod blended with dry where harmonics reinforce. Tail: mid-intro kick into 100% wet reverb (~3 s, high cut ~1.7 kHz), inflator, soft clip, distortion, render and repeat | H |
| Zaag | saturated saw tail, often no transient, "cutting metal" | tiny looped slice of own render or saw osc; EQ mids/high mids, hard distortion, EQ, waveshaper, boost the bass the distortion created; mono <200 Hz; 15 to 20 narrow bells hunting harmonics; automate one bell to make the punch | H |
| Color / rainbow (+ color zaag) | gated kick with chord-like resonance | high-resonance allpass hollowing; formant shift on punch; tuned resonator bank locked to a scale on the punch root, long release; or channel vocoder (~15 bands); punch feeds reverb so reverb follows harmonics | H |
| Tonal | tonality, less noise, rumblier bass | static phaser for tonal character; sine shapers and half-sine waveshaping; resonator bank tuned to the note | M |
| Klaplong / pingpong | loud punchy design with a "1-2" bouncy rhythm, bass answers kick | Gap. Implement as a **retrigger of the Punch layer** (second hit) at a tempo-synced offset (start with 1/16 and 1/8) with independent level and pitch offset; fit the offset and level from the data (secondary-onset analysis) | L |
| Barrel | deep barrel-like hits to metallic punches, very high frequency content at the end | Gap. Hypothesis: tube-like resonance (comb or resonator) plus a bright tail end; let clustering and comb-notch/resonance analysis decide | L |

### Hardcore / uptempo family
| Style | BPM | Defining traits | Known construction | Conf |
|---|---|---|---|---|
| Gabber | 150 to 200 | 909 overdriven to near square, mono, bouncy | long-decay 909-style source pitched down, gain overdrive, shaping; single layer | H |
| Millennium | 160 to 180 | distorted with heavy reverb, harder, more defined | EQ boosts then distortion, reverb as part of the kick | M |
| Mainstream | 165 to 180 | very wide, intense, buzzy | mostly separated from uptempo/frenchcore by BPM | M |
| Frenchcore | ~200 | half punch half bass, fully distorted, buzzy monotone tail | mono synth 2 to 3 oct down; EQ mids, distortion, EQ resonant sub + low mids, distortion, cut ~300 Hz by 6 dB, soft clip, mono sub, soft clip; automate resonant sub band gain | H |
| Uptempo (general) | 190 to 260 | minimal, aggressive, rough | notes around D2 to A#2; osc randomisation zero; sine sub on osc A; LFO/envelope on osc B level = punch, on osc C level = tail; EQ with max bass boost at the kick frequency, distortion, soft clipper last; stereo widener with low bypass; repeat the first EQ step 3 to 4 times; final EQ removes low end from the sides | M |
| Uptempo: bounce | 190 to 260 | tail bounces on the offbeat | 2 oscs 2 oct down, detune B for width; 2x hard square distortion, 2x soft clip; LFO on second EQ gain (about -9 to +24 dB) so mids take over as bass drops; 1/4 LFO on sub | H |
| Uptempo: zaag | 190 to 260 | saw-like, little sub, very fast attack | as bounce with shorter, lower LFO; hunt peaks in the second distortion stage | H |
| Piep / peep | uptempo | high-pitched resonant punch bleeding through | static phaser as filter, open HPF to bring bass back, 3rd osc octaves up with LFO on level; less sub = more resonance | H |
| Helicopter | uptempo/raw | transient-less zaag whose punch retriggers several times per beat | retriggered punch inside the tail | M |
| Krach (Deutscher Krach) | sources conflict (130 to 220) | saw-based, very short hard "knock" attack, extremely long tail | **Sub-knock lane**: automated bell cut on the sub at kick start (depth 6 to 24 dB, 5 to 40 ms) or automated sub osc level, then the bass rolls in; saw tail with long hold | M (method), L (tempo) |
| Microwave ("Deutsche") | ~160 | buzzy, digital, robotic, pulsating | taught together with krach; small distortion/EQ tweaks plus oscillator movement; fast distortion, EQ boosts on bass, highs and 2 to 3 kHz. Hypothesis to measure: fast wavetable-position or FM movement on the tail, 2 to 3 kHz presence bell, very hard clipping | M-L |
| **Downtempo / Slowtempo** | **100 to 140** | new uptempo variant: bigger, more distorted, heavier kicks | Gap. Hypothesis: uptempo chain with longer tail hold filling the beat. **Tail length must be tempo-relative (in beats), not absolute (ms)** | L |
| Terrorcore / speedcore | >230 / ~300 | near-square overdrive, rolls become buzz, often bitcrushed | overdrive chain at extreme tempo | M |
| Crossbreed | ~175 | hard distorted 4/4 kick over DnB, strict sub ownership | industrial hardcore kick design | L |
| Industrial hardcore | 150 to 200 | gabber kick + industrial noise textures | see industrial / hollow | M |

### Adjacent (lower priority, support if cheap)
Hard techno main + rumble (kick send into 3 to 5 s reverb, heavy distortion after, LPF, sidechain, mono), reverse bass techno kick, schranz (attack/body/rumble), hardtek (FR), hardtekk (DE), jumpstyle (bouncy 909 + clap).

**Positioning:** Ableton Live 13 ships a generic Drum Synth with 909/808-style kicks, so KicksMachine must win on hard-dance tail design, distortion chains, render-and-repitch and style presets, not on basic kicks. UX ideas worth copying from competitors: multi-stage envelopes, recordable macro motion, automatic key/tempo following, and a **"Roll" button** that samples a new preset from the fitted per-style parameter distributions.

---

## 5. Phase 2: Feature analysis and style targets

Build `kicklab analyze` and `kicklab targets` (numpy, scipy, soundfile, librosa, pandas, pyarrow, plus a neural pitch tracker; pin versions). Use **all** usable kicks per style (pitched-copy groups weighted as one). Kick parts are references for the matching layer.

Per file (resample internally to 48 kHz; originals untouched):
1. Loudness (integrated and short-term LUFS, true peak), RMS envelope (1 ms hop for the first 50 ms, then 5 ms).
2. Segmentation: onset, tok length, punch/tail boundary (spectral flux + envelope knee), useful length, gate shape (hold time, release slope, natural decay vs hard cut).
3. **Pitch curve, three-way consensus** (pYIN alone fails on clipped, inharmonic or ring-modulated tails):
   1. pYIN on a low-passed copy (cutoff ~1 kHz for tails ending at F1 to C2);
   2. harmonic-comb / subharmonic-summation peak tracking on the STFT (most robust for distorted tonal tails);
   3. a neural tracker (CREPE or PESTO).
   Store per-frame confidence; reject frames where the estimators disagree by more than 50 cents. Do not track pitch in the first 5 to 30 ms (tok/punch). Fit the envelope parametrically (start, end, curvature, time constant) on confident tail frames and extrapolate backwards; report the fit error.
4. Spectrum over time: centroid, rolloff, flatness; harmonic vs inharmonic energy; odd/even ratio (saw-like vs square-like); strongest resonant peaks over time (the "hunted" bells).
5. **Resonance features:** peak list of the long-term average spectrum after harmonic removal (barrel, tonal); comb-notch spacing via cepstrum (kloenk, flanger).
6. **Time-structure features:** onset envelope with secondary-onset detection (klaplong 1-2 hits, helicopter retriggers), tail-length-to-beat ratio when BPM is known from the name.
7. Modulation in the tail: AM and FM rates and depths (buzz of microwave, krach, frenchcore), offbeat bounce. Optionally one experiment with joint time-frequency scattering for AM/FM-rate features; keep it out of the fitting loop.
8. Stereo: per-band side/mid ratio, mono crossover frequency.
9. Key consistency: detected tail fundamental vs key token in the name.
10. Embeddings for clustering only (CLAP, OpenL3 or PANN) plus the features above. Cluster within and across styles; list outliers and likely mislabeled files. Do not use embeddings or ViSQOL as the fitting loss.

`kicklab targets` writes `data/targets/<style>.json`: robust ranges (median, IQR, 5th to 95th percentile) per feature, plus anonymised IDs of the 5 most representative files (medoid) and the outliers.

Write `docs/02_analysis_report.md` (public; anonymised IDs only; plots in `docs/img/` with no file or pack names): per style, overlaid pitch curves, average spectrogram, feature table, and whether the section 4 hypotheses are confirmed, refuted or refined. Cover microwave, downtempo, klaplong/pingpong, barrel and tonal explicitly when samples exist.

**MILESTONE 2.** Write the per-style findings and chosen DSP blocks per style into the report and `docs/DECISIONS.md`, then continue.

---

## 6. Phase 3: DSP core and renderers

Pure C++20 in `plugin/Source/dsp/`, no JUCE dependency, unit-tested, benchmarked. Each block: `prepare(sampleRate, maxBlock)`, `reset()`, `process()`.

### 6.1 Blocks
| Block | Algorithm | Used by |
|---|---|---|
| Oscillators: sine, triangle, saw, square, wavetable, looped slice of own render | band-limited (PolyBLEP or mip-mapped wavetables); phase reset to stored phase on note-on | all |
| Pitch and amp envelopes, multi-stage, curve control | per-sample, curve via tension parameter | all |
| **Automation lanes** | each lane = 3 to 5 breakpoints with tension (few-segment curves, fit-friendly), any parameter, over 0 to 4 beats or 0 to 2 s | krach knock, bounce, zaag punch, gated reverb, osc levels |
| Parametric EQ, up to 20 bells | TPT/ZDF state-variable filters for any bell automated within a kick (per-sample coefficients only while its lane is active, per-block otherwise); RBJ biquads for static EQ | all |
| Clippers and shapers: hard, soft, square-ish overdrive, diode, waveshaper (selectable and drawn curves), inflator curve, sine fold, half-sine shaper, wavefolder, bitcrusher | memoryless, ADAA rules below | all |
| Static flanger / comb | fractional delay, key-tracked delay = k/f0; Thiran allpass interpolation for static delays, 3rd-order Lagrange for modulated ones; feedback polarity switch | kloenk, gated, raw punch |
| Ring modulator | dry/wet, carrier ratio to note | kloenk |
| Allpass disperser | cascade of 2nd-order allpasses (group-delay bump), SIMD over 4 to 8 sections; up to 32 stages live, 128 in the reference render | color base, laser |
| Static phaser | high-resonance allpass chain | piep, tonal, industrial hollowing |
| Resonator bank | 16 to 32 two-pole resonators (or TPT band-passes) tuned to note harmonics and a chosen scale, SIMD 8-wide | color, tonal |
| Channel vocoder | 16 to 24 bands with envelope followers (no FFT vocoder in live mode) | color |
| Formant shifter | reference render: LPC or cepstral envelope warping; live renderer: 2 to 3 moving resonant band-passes | color punch, gated reverb |
| Reverb | 8x8 FDN (Householder/Hadamard), modulated delays, per-line damping, dense first 50 ms (short prime delays 7 to 40 ms), 100% wet capable, gain-automated gate, feeds distortion; Dattorro plate as an alternative colour | gated, kloenk, industrial, millennium, rumble |
| Multiband dynamics | OTT-style with **upward-only mode** (downward off) | raw, gated, industrial, uptempo |
| Transient shaper, stereo widener with low bypass, mono-below-crossover | | bus |
| **Reprocess passes** | repeat an EQ/clip/distortion sub-chain N times | all |
| **Render and repitch** | render a layer at its base note into a buffer, then varispeed per MIDI note with windowed-sinc polyphase interpolation (32 taps live, 64 to 128 taps in the reference render, Kaiser beta ~8.5, 256 to 512 phases with linear interpolation between phases; scale the cutoff by the ratio when pitching up) | all |
| **Retrigger** | second (or Nth) punch hit at a tempo-synced offset with its own level and pitch offset | klaplong, helicopter |
| DC blocker, true-peak safety clipper, loudness normaliser | 1-pole HPF 5 to 10 Hz; 4x true-peak; common short-term LUFS target | everywhere |

### 6.2 Anti-aliasing rules
- **1st-order ADAA on memoryless shapers outside feedback loops** (clippers, folders, inflator, bitcrusher pre-quantiser). 2nd-order ADAA only in the HQ reference render.
- **Never ADAA inside feedback paths** (saturating resonators, drive inside filters, distortion inside the reverb loop): standard ADAA there alters the frequency response and can go unstable. Those get oversampling only.
- **LUT-integrated ADAA** for drawn or fitted curves: pre-integrate the table when the curve changes, on a non-audio thread, never on the audio thread.
- Ill-conditioning: when consecutive inputs are closer than a **relative** epsilon, evaluate the function at the midpoint. Unit-test it.
- **Oversampling:** default 4x, eco 2x, HQ 8x, 16x only offline. Group consecutive nonlinear stages of a layer inside **one** up/down pair (EQs between them run at the high rate).
  - Live renderer: polyphase IIR half-band cascades (minimum phase, no pre-ringing before the tok, 1 to 3 samples latency).
  - Reference render: linear-phase FIR half-bands (stopband >= 100 dB); trim the leading delay exactly.
- **Aliasing test per nonlinear block:** sine sweep 1 kHz to 20 kHz at 0 dBFS; aliased (non-harmonic) energy below -80 dBFS in the reference render and below -60 dBFS live. CI gate.

### 6.3 Numerics and performance rules
- FTZ/DAZ via a scoped guard at the top of every process call and on render threads; tiny DC or noise (~1e-20) only inside feedback lines that need it.
- DC blockers after every asymmetric stage and before the final clipper.
- SIMD across parallel structures (resonators, allpass sections, FDN lines, polyphase branches), not across time on one serial shaper. Use xsimd or a thin wrapper: SSE2 baseline on x64, NEON on arm64, AVX2 only behind runtime dispatch (never the compile baseline).
- Fast math: tanh via Padé [7/6] or clamped rational (max error < 1e-4 on [-5, 5]); exp2/log2 via polynomial + bit tricks. Unit-test error bounds; keep a selectable `std::` reference path for tests.
- Block processing; no per-sample virtual dispatch or `std::function`; float32 in the audio path.
- **Block-size independence:** the engine processes internally in fixed 32-sample sub-blocks regardless of host buffer size, so host buffer changes never change the sound. Sample rates 44.1 to 192 kHz supported; tests prove both.
- **Determinism:** same state + note + sample rate + quality gives the same output on every run (seeded noise, no uninitialised state).

### 6.4 Two renderers
1. **Reference renderer:** deterministic, block-size independent, HQ settings (FIR oversampling, 2nd-order ADAA, 128-stage dispersers, LPC formants, 64 to 128-tap repitch). It defines "the sound": used for cache fills, `render_cli`, export-quality golden tests and preset fitting.
2. **Live renderer:** the same algorithms with cheaper settings (IIR oversampling, 1st-order ADAA, fewer stages, band-pass formants, 32-tap repitch). Used only on a cache miss during real-time playback.
3. **Equivalence tolerance** (test, protected file `tests/golden/tolerances.json`): for every preset and a set of notes, live vs reference must have multi-resolution log-spectral distance below a threshold you calibrate once and then freeze, and peak sample difference below -40 dBFS on the clean layers. Bit-identity is not expected (different oversampling filters), but the tolerance is.

`render_cli`: `render_cli --preset presets/zaag_01.json --note F#1 --bpm 160 --quality reference --out renders/zaag_01_F#1.wav`, plus a batch mode. Also expose the reference renderer as a pybind11 module for fitting.

Tests (Catch2): unit tests (impulse/sine responses, no NaN/Inf, no DC drift, bounded output), golden render hashes per preset (with tolerance comparison on mismatch), equivalence tolerance, aliasing sweeps, sample-rate and block-size invariance, and render-vs-target tests against `data/targets/<style>.json`.

---

## 7. Phase 4: Preset fitting (matching without samples)

For each style:
1. Start from the hand-written preset (section 4) and choose a **small active parameter subset** (about 15 to 40 parameters per style). More parameters do not reliably improve matching.
2. **CMA-ES with IPOP restarts** (Python `cma`; population 4 + 3 ln(n), doubled per restart), calling the reference renderer via pybind11 or `render_cli` batch, parallel across cores. Initialise from the analysis (start/end note, drop time, harmonic profile, resonance peaks, retrigger offset), not randomly. Bayesian optimisation is allowed only for a final polish of 5 to 10 continuous parameters. DDSP / neural parameter estimation is out of scope for v0.1.0; a neural warm-start regressor trained on random renders is a logged future option.
3. **Loss** (normalise both signals to the same short-term LUFS first, otherwise the optimiser chases gain):
   - time-weighted multi-resolution log-magnitude STFT distance (FFT 256/1024/4096, tok region weighted up);
   - multi-resolution mel L1;
   - pitch-curve L1 in cents on confident frames;
   - RMS-envelope L1 in dB;
   - small centroid and MFCC-statistics terms.
   Compare against the style's medoid references and target ranges, not a single file.
4. **Loss validation (CI gate):** the loss is synthesizer-dependent, so per style it must rank the true target in the top 5 among 100 same-style distractors at >= 90%. Report per-style retrieval accuracy before trusting a fit.
5. Constrain parameters to musically sensible ranges and penalise CPU-expensive settings so the fit does not cheat with costly options.
6. Keep several diverse good solutions per style as preset variations, and store the fitted per-style parameter distributions for the "Roll" button.
7. Output only parameter JSON. Never store audio, paths or file names in presets.

A/B listening packs for me (git-ignored): `renders/ab/<style>/` with plugin renders, plus a `listen.md` listing per render the paths of the 3 to 5 closest reference files (paths only, no copies) and an HTML page with side-by-side spectrograms generated at view time. **You cannot hear; I will, after you finish.** Do not wait for notes: tune by the loss, and list in `docs/LISTENING_TODO.md` the presets furthest from their targets so I review those first.

**MILESTONE 3.** All style presets fitted; distances and retrieval accuracy per style in `docs/PROGRESS.md`; continue.

---

## 8. Phase 5: Plugin

- **Framework:** JUCE, pinned by **commit hash** via CMake FetchContent. Use the latest stable JUCE 9.0.x release (check the official GitHub releases; reportedly the 8.x line is security-only). If JUCE 9 turns out unavailable or problematic, use the latest JUCE 8 and log it. Do not rely on framework sample-accurate automation; implement it yourself by splitting blocks at parameter-change offsets (VST3 provides point queues).
- **Formats:** VST3 (Windows, macOS) and Standalone. AU optional later. Ableton Live has no CLAP support, so no CLAP in v0.1.0 (logged as future option). Test against Ableton Live 12 and the Live 13 public beta.
- **Voice:** monophonic kick voice; retrigger restarts the kick with a 2 to 5 ms declick crossfade; MIDI note sets tail pitch (key tracking); velocity to gain at playback, velocity to timbre quantised into a few buckets.
- **Layers:** Tok (+ optional Tick), Punch, Tail, Rumble (+ optional extra layers), each with its block chain, then a Bus chain. Chains are configurable per preset.
- **Parameters:** at most 128 to 256 automatable parameters; internal ones non-automatable. Stable, versioned parameter IDs, never renumbered, so old sessions keep loading. APVTS is fine, but DSP reads parameters through cached `std::atomic<float>*` once per block; no parameter listeners in DSP code.
- **Latency:** report the IIR oversampling latency (whole samples) via `setLatencySamples`, constant across quality modes (pad lower-latency modes to the maximum).
- **Presets:** browser by family and style, search, favourites, "unverified" badge, "Roll" button. 4 to 8 macros per style mapped to the parameters the analysis showed matter most.
- **State:** full save/restore, versioned; survives sample-rate changes, re-`prepareToPlay`, and instances created only for rendering with the editor never opened.
- No telemetry, no network access.

---

## 9. Phase 6: CI, validation, packaging

- GitHub Actions as designed in section 2c.
- Local scripts: `scripts/init.ps1`, `scripts/build.ps1`, `scripts/test.ps1`, `scripts/install_vst3.ps1` (tells me to run it as admin and rescan in Live).
- Manual checklist `docs/03_ableton_checklist.md`: load in Live 12 and Live 13 beta, MIDI clip in key, tempo changes, freeze/flatten, export, save/reload set, macro automation, CPU at 48 kHz / 128 and 64 samples.

---

## 9b. Performance architecture and budgets (hard requirements)

### Render on change, play from cache
A kick is deterministic for a given (state, note, settings), so the full chain should not run on every hit.
- **Cache key:** 64-bit xxHash3 of a canonical parameter snapshot (floats quantised to display resolution, sorted by stable ID) + note + velocity bucket (only if velocity affects timbre) + sample rate + quality mode + DSP version + tempo (only if a lane is tempo-synced). Store the full key next to the entry to rule out collisions.
- **Note-on:** cache hit on the exact key plays the buffer. Cache miss processes the kick through the **live renderer** (always correct) and queues a background reference render. **Never play a stale render** for a different state: it would print wrong audio into bounces and freezes.
- **Automation storms:** when a sound-affecting parameter changes during playback, use the live renderer and debounce background renders (render only once parameters are stable for 150 to 250 ms). At most one pending render per instance; cancel stale ones.
- **Automation inside a kick:** a cache hit requires that no sound-affecting change arrives before the voice ends; otherwise crossfade (5 ms) from the cached buffer to the live renderer at the change point.
- **Handoff:** lock-free SPSC queue (render thread produces, audio thread consumes); a deferred-free queue so buffers are released off the audio thread.
- **Threads:** one shared, process-wide render pool for all instances (size max(1, cores/4)), normal or below-normal priority on Windows (never MMCSS), QoS utility on macOS. Identical renders are shared across instances by key.
- **Offline rendering:** hosts do not report it reliably (Ableton's VST3 hosting reportedly reports realtime while rendering to disk, and VST3 `prepareToPlay` cannot see the flag). Correctness must never depend on `isNonRealtime()`. Read it every `processBlock`; when true, skip the queue and render the reference quality synchronously.
- **State restore / sample-rate change:** invalidate the cache; pre-warm up to 12 most recently used notes of the current preset in the background.
- **Memory:** about 768 KB per 2 s stereo float kick at 48 kHz; cap the cache at 32 MB per instance (LRU), shared pool deduplicates.
- **Fuzz test:** 1000 random parameter/automation sequences; output must equal a fresh live render within tolerance.

### Budgets (reference machine recorded in the repo)
| Metric | Budget |
|---|---|
| Cached playback, 48 kHz / 128 | < 0.3% of one core per instance |
| Idle (no note) | < 0.05% |
| Live renderer, 4x | < 5% of one core per instance |
| Background render of a 2 s kick | < 60 ms standard, < 150 ms reference/HQ |
| UI idle | < 0.5% CPU |
| Memory per instance | < 64 MB including cache |
| Load + state restore | < 200 ms to playable |
| 20 instances in one Live set | no dropouts at 64 samples |

Measure CPU with thread time (`QueryThreadCycleTime` on Windows), report p99 per-block time, not the mean. Profile with the Visual Studio profiler or Tracy before claiming an optimisation; record numbers in `docs/PROGRESS.md`.

### Real-time rules
No locks, allocations, logging, I/O or syscalls on the audio thread. Enforce with RTSan in CI and a debug-build allocation guard that asserts on audio-thread allocation. No repaint triggered from the audio thread.

---

## 10. Licensing

AGPLv3 repo with JUCE under its AGPLv3 option; VST3 SDK under MIT. Add `LICENSE` in Phase 0 and summarise obligations in the README. Do not add third-party code, fonts or data without recording its licence in `docs/LICENSES.md`.

---

## 11. Progress reporting

- `docs/PROGRESS.md`: phase, done, next, open issues, numbers. Short.
- When everything is done: tag `v0.1.0`, let `release.yml` publish it, and write a final summary in `docs/PROGRESS.md` (what works, known limitations, `docs/LISTENING_TODO.md`, `docs/FOR_JOAN.md`).

---

## 12. UI visual style

**Direction: modern minimal pro tool (FabFilter / Kilohearts clarity) with the Primal Impulse palette and outline style.** Readability and performance win over decoration.

### Palette (only these; tints and opacity allowed)
| Colour | Role |
|---|---|
| `#000000` and near-black tints | backgrounds, panels (white at 4 to 8% over black for panels) |
| `#ffffff` | text (~90% primary, ~60% secondary), inactive outlines |
| `#ff6e00` orange | primary accent: active controls, knob arcs, pitch curve, selected layer |
| `#ffe135` yellow | secondary accent: hover, selection, hit flash, important values. Only on black (fails contrast on white) |
| `#01b308` green | state only: block enabled, render ready, verified preset |

Text contrast >= 4.5:1. Never colour alone for state.

### Look
- Flat, dark, high contrast. Cards and knob rims with a **2 to 3 px outline** (comic-book nod); no gradients; subtle glow only on the active accent.
- Fonts bundled via BinaryData (SIL OFL or similar, recorded in `docs/LICENSES.md`): a bold display face for headers and style names, Inter (or similar) for the rest, tabular figures for values.
- **Mascot** (Primal Impulse pineapple-banana character) only in the header and the preset browser. Until I provide artwork, draw a vector placeholder in the palette loaded from one replaceable asset (SVG preferred); note in `docs/FOR_JOAN.md` that real artwork is needed. One short reaction per hit (~120 ms), toggleable, never animating while idle or hidden.

### Layout (default 960 x 620, resizable 75% to 200%, crisp at 100 to 200% Windows DPI)
1. **Header:** mascot, preset browser, Roll, A/B compare, undo/redo, quality, render status, CPU meter.
2. **Centre display:** waveform of the current kick with the pitch curve overlaid in orange; editable pitch-curve nodes; automation lanes over the kick's time axis; tok/punch/tail boundaries marked.
3. **Layer strip:** cards for Tok, Punch, Tail, Rumble, Bus, each listing its blocks as compact toggles (on = green dot); clicking a block opens its parameters in a side panel.
4. **Macro row:** 4 to 8 large knobs, labels and mappings per style.
5. Double-click resets, Ctrl-drag fine control, mouse wheel, right-click for MIDI learn and reset, typeable values, keyboard focus traversal, accessibility titles and value text on every control.

### UI performance
Native JUCE components only (no WebView: it adds a browser process, tens of MB and startup time). Direct2D renderer on Windows (JUCE default), CoreGraphics on macOS. Static layers cached as images, invalidated on resize/scale change only; waveform redrawn only when a new render lands; playhead and mascot through a single `VBlankAttachment`, stopped when nothing animates. UI reads an atomic dirty flag; no timers running when nothing changes.

### Mockups before the real UI
Render static PNG mockups (100% and 200%; states: kick playing, block panel open, preset browser open) with the real theme object into `docs/img/ui/`, check them yourself (contrast, alignment, nothing clipped), then wire everything up.

---

## 13. How to organise the work in Claude Code

### 13.1 Harness (Phase 0, the initializer session, sets this up first)
Each session starts without memory, so state lives in files:
- Copy this brief to `docs/BRIEF.md` (source of truth). Keep **`CLAUDE.md` under ~150 lines**: (1) mission and section 0 rules condensed; (2) exact PowerShell build/test/bench commands; (3) directory map; (4) definition of done (contract tests, pluginval, benchmarks, evaluator pass); (5) how to pick up work; (6) skills list; (7) escalation rule. Detail goes into skills, not CLAUDE.md.
- **`feature_list.json`** (JSON, not Markdown): expand this brief into 150 to 300 small, verifiable features `{id, phase, area, description, acceptance_tests, passes: false}`. Only the evaluator flips `passes` (enforced by hook). Never delete features or weaken acceptance text; add new ones instead.
- **`scripts/init.ps1`**: venv, configure, build, run the fast test suite (< 90 s).
- **Session start routine:** confirm the working directory, read `docs/PROGRESS.md`, `feature_list.json`, `git log --oneline -20`, run `scripts/init.ps1`, then pick the highest-priority failing feature. One feature per iteration.
- **Per feature (sprint contract):** the planner writes a short contract (scope, acceptance tests, budgets); the test-engineer writes failing tests first; the implementer builds; the evaluator (fresh context) runs the contract, renders, measures and tries to break it; only then `passes: true`, commit, update progress.

### 13.2 Phase plan and parallelism
- P0 skeleton, build, CI, hooks, privacy guard.
- P1 reference renderer core (oscillators, envelopes, shapers, oversampling) + golden tests. **In parallel:** P2 analysis toolchain and style targets.
- P3 remaining DSP blocks.
- P4 cache, live renderer, equivalence tolerance, fuzz test.
- P5 plugin wrapper, state, parameters, pluginval.
- P6 preset fitting per style family.
- P7 UI (only after the parameter schema is frozen).
- P8 packaging and v0.1.0 release.

At most **6 parallel worktrees**, and at most one of them may touch the shared parameter schema at a time (it causes merge conflicts; raised from 3 by Joan on 2026-12-22, D-322). Worktrees branch from the default branch, not the session's HEAD, and never auto-merge: the orchestrator merges explicitly, only after the evaluator passes and CI is green.

### 13.3 Subagents (`.claude/agents/*.md`)
The main session is the **orchestrator**: dispatches, merges, updates progress. Set `effort` explicitly on every subagent (a subagent on a different model does not inherit the session's effort).

| Agent | Role | Tools | Model / effort | Isolation |
|---|---|---|---|---|
| `planner` | sprint contracts, feature ordering; never writes code | Read, Grep, Glob, Write (`docs/` only) | Fable 5.2 / high | none |
| `dsp-architect-reviewer` | reviews every DSP and audio-thread diff: RT checklist, ADAA/oversampling rules, numerics, budgets; can block | Read, Grep, Glob, Bash (tests/benchmarks only) | Fable 5.2 / high | none |
| `dsp-engineer` | DSP blocks and reference/live renderers | all | Opus 5.5 / high | worktree |
| `plugin-engineer` | JUCE wrapper, parameters, state, cache, threads | all | Opus 5.5 / high | worktree |
| `test-engineer` | failing tests and golden fixtures first; owns tolerance metrics; no edits to `plugin/Source/` | all | Sonnet 5.5 / high | worktree |
| `analysis-scientist` | `kicklab` scan, analysis, targets (library read-only) | all | Sonnet 5.5 / high (Opus 5.5 for pitch-tracking design) | worktree |
| `preset-fitter` | CMA-ES runs, loss validation, listening TODO | Bash, Read, Write (`plugin/presets/`, `tools/kicklab/fit/`) | Sonnet 5.5 / medium, `background: true` | worktree |
| `ui-engineer` | editor, theme, mockups | all | Sonnet 5.5 / high | worktree |
| `ci-release-engineer` | workflows, installers, signing scaffolding | all | Sonnet 5.5 / medium | worktree |
| `evaluator` | fresh-context adversarial acceptance; read-only on source; the only agent that flips `passes` | Read, Grep, Glob, Bash | Opus 5.5 / high | none |
| `privacy-auditor` | scans diffs and artifacts for paths, audio, secrets, attribution, em dashes | Read, Grep, Glob, Bash | Haiku 5.5 / low | none |

Cap Fable usage with `maxTurns` on Fable subagents. Preload only the relevant skills per subagent via `skills:`.

### 13.4 Skills (`.claude/skills/<name>/SKILL.md`)
`juce-cmake-build`, `dsp-block-template`, `realtime-safety-checklist`, `kick-style-knowledge` (section 4 + analysis findings), `render-and-compare`, `benchmark-and-profile`, `release-checklist`, `adaa-and-oversampling-rules` (section 6.2 as a decision table), `cache-equivalence-testing`, `feature-contract-template`, `ableton-host-quirks` (no reliable offline flag, constant latency, parameter count). Organisation policy: if the `athagoras-active-customer-check` skill is installed in this environment, keep it enabled in every session.

### 13.5 Hooks and settings (`.claude/settings.json`)
Policy hooks must exit with **code 2** to block (exit 1 does not block).
- **PreToolUse (Edit|Write):** block edits to `tests/golden/**` and to `passes` fields in `feature_list.json` unless the agent is the evaluator; block `.github/workflows/**` edits outside `ci-release-engineer`; block content containing the library path, U+2014, or AI attribution lines.
- **PreToolUse (Bash):** block `git push --force`, `git commit --no-verify`, test-skip flags, pushes to `main`, and any write-semantics command touching the library path. On `git commit` / `git push`: run the privacy scan, em dash check and attribution check.
- **PostToolUse (Edit|Write):** clang-format for C++, Ruff/Black for Python.
- **Stop and SubagentStop:** run the fast test suite; on failure exit 2 so the agent keeps working (cap consecutive blocks to avoid loops).
- **Settings:** `"includeCoAuthoredBy": false` (and any newer attribution setting disabled); permissions allowlist for `cmake`, `ninja`, `ctest`, `py`/`python`, `pip`, `git` (no push to `main`), `gh`, `pluginval`, scripts in `scripts/`; deny writes under the library root and outside the repo; network limited to package registries and docs; auto-compact on.

### 13.6 Escalation rule
- Failed because steps were skipped (tests not run, files not read): retry the same model at higher effort.
- Failed with tests run and a wrong diagnosis: retry on the next model up (Sonnet 5.5, then Opus 5.5, then Fable 5.2).
- Still failing: BLOCKED entry, feature flag, move on.

### 13.7 Known failure modes of AI-built plugins (check explicitly)
Allocation or locking in `processBlock`; denormal CPU spikes on decaying tails; aliasing from un-oversampled shapers or ADAA inside feedback; zipper noise from unsmoothed parameters; data races between UI, render and audio threads; repaint storms from timers; state that does not survive save/reload; different sound in realtime vs offline rendering; stale cache playback; sound that changes with host buffer size; oscillator phase randomness; tests or tolerances weakened to make things pass.
