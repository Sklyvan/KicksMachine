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
  - `golden_files`: every other `tests/golden/*.json` with render hashes and the FNV-1a hash of its
    bytes (CRLF read as LF);
  - `tables`: the hash of every generated coefficient table (`HalfbandCoeffs.h`, `BlepTables.h`,
    `TanhTables.h`, `WaveshaperTables.h`, `BandLimitCoeffs.h`); exact on every platform;
  - `renders`: 15 renders of 0.5 s kicks, a hash per platform tag (exact) and every 64th sample
    (within 5e-4 on a tag without a hash). The all-blocks kick (every rendered block on) at Live and
    Reference, 48 and 44.1 kHz, and at Eco and LiveHq; two kick variants that put the other seven
    shaper types in the four shaper groups (Live: ADAA1, Reference: ADAA2) and select the other
    choice values (length mode in beats, negative flanger polarity, resonator scales); three
    variants for the remaining resonator scales; a low-drive variant at Live and Eco, so the 4x and
    2x tiers run (at the other variants' drives every live group switches to 8x and Live equals
    LiveHq). The case "the fingerprint cases render every shaper type and waveform and quality and
    choice value" fails when a shaper type, waveform, quality or choice value of a rendered block is
    rendered by no case, or a shaper is not driven outside its linear range.

## When to bump
Bump when output changes for identical parameters: a coefficient, a constant, a formula, a table, the
order of operations, a new default inside a block, a fix that moves samples. A bump without a sound
change is allowed; it only invalidates caches. Not a bump: the parameter schema version (its own
constant, also in the key), comments, tests, docs, kicklab's `FEATURE_VERSION`.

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
   Run it with the portable clang build and with the MSVC build on the same file: both tags
   (`windows-x64-clang`, `windows-x64-msvc`) are required. A tag is kept when nothing else moved; a new
   version, table or render drops the old tags, so run both after a bump.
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
- Blocks the voice does not render yet: vocoder, formant, multiband, transient, widener, mono below
  and the eight automation lanes (the coverage cases assert they leave the render unchanged).
- Reserved choice values: the `wavetable` and `slice` waveforms (they fall back to sine) and the
  `notch` and `bandPass` bell types (an enabled one is a bell that is off). Asserted equal to their
  fallback, so the case fails when one lands.
- Shaper parameters the layer graph does not read yet: Character (`shpX.shape`) and Bias. Every
  shaper runs its defaults: the waveshaper's tanh curve only (its atan, algebraic, cubic and hard
  clip curves are not rendered; the atan and algebraic tables are hashed), the diode at asymmetry 0.5
  (the `setAsymmetry` mapping is not rendered, the reviewer's mutant M3 is equivalent today), the
  inflator at curve 0 and full effect, the wavefolder at softness 0.5, the bitcrusher at 8 bits.
  Every shaper group of every kick variant holds Character 0.25 and Bias 0.2, away from the defaults,
  so a landing with a mapping that keeps today's sound at the default still moves the recorded
  renders. The coverage case also renders each of the three shaper-type variants (all eleven types)
  with Character 0.95 and with Bias -0.7 and asserts both equal the recorded render, so it names the
  slot that landed.
- Resonator scales without a registry name: `kPhrygian`, `kMajorPentatonic` and `kWholeTone` in
  `dsp/ResonatorBank.cpp` (`engine/LayerGraph.cpp` maps the six registry names to five tables). No
  parameter reaches them, so a change there moves no render. A new registry scale fails the choice
  coverage check until a kick variant selects it.
- Continuous parameters are rendered at one value each per kick variant: code reached only in other
  ranges is not seen, notably the 16x tier above +24.1 dB drive (D-019), sample rates other than
  44.1 and 48 kHz, notes and velocities other than the one of the kicks (note 45, velocity 60, 150
  BPM), and the ADAA near-region fallbacks only where the signal happens to reach them.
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
to cover `windows-x64-msvc`. A mutant that survives means the fingerprint misses that block: extend the
all-blocks kick in `tests/unit/test_dsp_version.cpp` before relying on the gate.
