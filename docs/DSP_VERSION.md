# DSP version: when and how to bump it

`KM_DSP_VERSION` names the sound of the DSP code. It is word 0 of every render cache key, so a cache
entry made by another DSP never plays, and it is recorded in the golden record. P1-ENG-011, D-368 to
D-370, D-009 (golden files are evaluator-only once they exist).

## Where it lives
- One source: `set(KM_DSP_VERSION N)` in the root `CMakeLists.txt`. `cmake/CompilerOptions.cmake`
  passes it to every target that links `km::options`, and `km_engine` passes it on (PUBLIC) to every
  target that links `km::engine`, the plugin included.
- `plugin/Source/engine/RenderKey.h` turns it into `kDspVersion`. A translation unit without the
  definition stops at `#error "KM_DSP_VERSION is not defined ..."`; there is no fallback number.
- `render_cli --dsp-version` prints the number of that binary (CI smoke step).
- `tests/golden/dsp_version.json` is the golden record (protected). It holds:
  - `dsp_version`, equal to the CMake number;
  - `golden_files`: every other `tests/golden/*.json` with render hashes and the FNV-1a hash of its bytes (CRLF read as LF);
  - `tables`: the hash of every generated coefficient table (`HalfbandCoeffs.h`, `BlepTables.h`,
    `TanhTables.h`, `WaveshaperTables.h`, `BandLimitCoeffs.h`, `BusBandLimitCoeffs.h`); exact everywhere;
  - `renders`: 15 renders of 0.5 s kicks, a hash per platform tag (exact) and every 64th sample
    (within 5e-4 on a tag without a hash). The all-blocks kick (every rendered block on) at Live and
    Reference, 48 and 44.1 kHz, and at Eco and LiveHq; two variants with the other seven shaper types
    in the four groups (Live: ADAA1, Reference: ADAA2) and the other choice values (length mode in
    beats, negative flanger polarity, resonator scales); three variants for the remaining scales; a
    low-drive variant at Live and Eco for the 4x and 2x tiers. At the other drives every Live and Eco
    group switches to 8x (Eco follows Live, D-350), so "all blocks, eco" equals Live and LiveHq and
    only "low drive, eco" renders 2x. The case "the fingerprint cases render every shaper type and
    waveform and quality and choice value" fails when a shaper type, waveform, quality or choice value
    of a rendered block is rendered by no case, or a shaper is not driven outside its linear range.

## When to bump
Bump when output changes for identical parameters: a coefficient, a constant, a formula, a table, the order of
operations, a new default inside a block, a fix that moves samples. A bump without a sound change is allowed; it
only invalidates caches. Not a bump: the parameter schema version (its own constant, also in the key), comments,
tests, docs, kicklab's `FEATURE_VERSION`. A fix that moves only renders with values between display steps, which
no key or golden file can hold, does not raise the version (D-495).

A default value in the parameter registry counts too: the fingerprint kicks leave most parameters at
their defaults, so changing one fails the fingerprint case although output for identical parameters
is unchanged. That fails closed: bump (it only invalidates caches).

`tests/unit/test_dsp_version.cpp` (`km_tests "[p1-eng-011]"`) helps, one way only: when the case "the
DSP fingerprint matches the golden record" fails, the sound changed and you must bump. When it
passes, the change may still move sound the fingerprint does not render (see "Residual gap" below):
a change to any of those needs a bump by hand. A passing case is never a reason to skip a bump.

## Procedure (in the same PR as the change)
1. Raise `set(KM_DSP_VERSION N)` in `CMakeLists.txt` by one. If `main` took your number meanwhile,
   take the next one after merging `origin/main`.
2. Log a decision in `docs/DECISIONS.md`: "KM_DSP_VERSION N to N+1", what moved and why.
3. Leave `tests/golden/` alone. The evaluator regenerates the record and any golden render file:
   ```powershell
   $env:KM_REGEN_DSP_VERSION_GOLDEN = "$PWD\tests\golden\dsp_version.json"
   build-clang\tests\km_tests.exe "regenerate the DSP version record (only with KM_REGEN_DSP_VERSION_GOLDEN set)"
   build\tests\Release\km_tests.exe "regenerate the DSP version record (only with KM_REGEN_DSP_VERSION_GOLDEN set)"
   Remove-Item Env:KM_REGEN_DSP_VERSION_GOLDEN
   ```
   Run both builds on the same file: tags `windows-x64-clang` and `windows-x64-msvc` are required. A tag
   is kept when nothing else moved; a new version, table or render drops the old ones, so run both after
   a bump. Without a Windows machine, `.github/workflows/dsp-record.yml` builds the record as an artifact.
4. Note the bump in `docs/PROGRESS.md`.

## The gate
`scripts/check_dsp_version.py --repo . --base origin/main` (standard library only) compares the
working tree with the merge base. It runs in `scripts/test.ps1` and in CI with the full history.

- Exit 1 when, without a higher `KM_DSP_VERSION`, a golden file with render hashes, `tolerances.json`
  or the record changed a value, or was removed or renamed.
- Exit 1 when the version went down, when the record and `CMakeLists.txt` disagree, when the record is
  not JSON or its `dsp_version` is not an integer.
- Exit 0 for docs, tests, comments, a new golden file, and a record that only adds a platform tag or an
  entry for a new golden file (D-370). Line endings and JSON formatting do not count.
- Exit 2 when the base cannot be read.

The C++ cases fail with a message that names the file and this page: a record of another version, a
golden file whose hash is not in the record (or a listed file that is gone), a moved table, a render
that moved past 5e-4, or changed bits on a recorded platform tag.

## Platform tags
Exact render hashes exist per compiler and C library (D-152, D-255). The record carries
`windows-x64-clang` and `windows-x64-msvc` from the start (both build locally). On any other tag
(`linux-x64-gcc`, `macos-arm64-clang`, ...) the case prints a warning with its own hashes and compares
the samples within 5e-4. The evaluator may copy those hashes from the CI log into the record without a
bump (an additive change, D-370).

**Residual gap.** A runtime-computed coefficient that moves output by less than 5e-4 is caught on the
recorded tags only, until the other tags are recorded. Tables are exact everywhere. The fingerprint
does not render, so a change confined to one of these passes it and needs a bump by hand:
- Blocks not rendered yet (asserted): vocoder, formant, multiband, transient, widener, mono below. Automation
  lanes on levels and output gains (D-563, `engine/LevelLanes.h`): rendered, but no fingerprint kick has one.
- A second run of shapers in one route (split by an effect or a gain-only group): every fingerprint kick has one run
  per route, so version 10 (D-670) moved none of the 15 renders.
- Reverb Damping under 8 kHz (D-674): every fingerprint kick with a reverb holds the default, so version 11 moved none
  of the 15 renders. `test_engine_wiring.cpp` holds the decay times.
- Reverb modulation away from 0.2 (D-675) and phaser spread away from 0.5 (D-677): the kicks hold the defaults.
  `test_engine_wiring.cpp` compares both with the bare blocks.
- Reserved choice values: the `wavetable` and `slice` waveforms (fall back to sine). Asserted equal to it.
- Shaper parameters: Character (`shpX.shape`) reaches the diode, the inflator, the wavefolder (D-645) and the
  waveshaper (D-676); the kicks hold it at 0.25, away from the default, so the waveshaper renders its algebraic
  curve. Its atan curve is not rendered (the table is hashed); tanh, cubic and hard clip are, as types of their
  own. The other types run their defaults whatever Character says: the bitcrusher at 8 bits, the inflator at full
  effect. Bias (0.2 in the
  kicks) reaches every type (D-646). The coverage case renders all eleven types at Character 0.95 and at
  Bias -0.7 and names a type that starts or stops reading one.
- `kPhrygian`, `kMajorPentatonic` and `kWholeTone` (`dsp/ResonatorBank.cpp`): no registry scale maps
  to them (`engine/LayerGraph.cpp`), so a change there moves no render.
- Continuous parameters at one value per kick variant: code reached only in other ranges is not
  seen, notably the 16x tier above +24.1 dB drive (D-019), rates other than 44.1 and 48 kHz, other
  notes and velocities (note 45, velocity 60, 150 BPM), ADAA near-region fallbacks the signal misses.
- Anything outside `KickVoice` and `ReferenceRenderer`: the plugin's processBlock and playback
  gain, the render cache.

## Proving the gate: mutants
`scripts/dsp_version_mutants.py` applies one-line changes in different blocks (oscillator table,
envelope tension, a half-band coefficient, the RBJ peak formula, a tanh table entry, an FDN delay, the
limiter release, the repitch kernel beta, one per shaper type, one per rendered waveform, the Eco 2x
stage, the shaper DC blocker and more), one at a time, in a copy of the tree; each must fail the
fingerprint case. `EQUIVALENT` lists changes no parameter reaches yet (a setter without a caller,
checked by `tests/scripts/test_dsp_version_mutants.py`); they move no render and need no bump.
```powershell
tools\.venv\Scripts\python.exe scripts\dsp_version_mutants.py --verify   # patterns match once
tools\.venv\Scripts\python.exe scripts\dsp_version_mutants.py            # portable clang
```
From an MSVC developer shell add `--cmake-arg=-DCMAKE_CXX_COMPILER=cl --cmake-arg=-DCMAKE_C_COMPILER=cl`
to cover `windows-x64-msvc`; `.github/workflows/dsp-mutants.yml` runs both Windows tags (D-451). A survivor
means the fingerprint misses a block: extend the all-blocks kick in `tests/unit/test_dsp_version.cpp`.
