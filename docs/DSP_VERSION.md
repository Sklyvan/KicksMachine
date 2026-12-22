# DSP version: when and how to bump it

`KM_DSP_VERSION` names the sound of the DSP code. It is word 0 of every render cache key, so a cache
entry made by another DSP never plays, and it is recorded in the golden record. P1-ENG-011, D-368 to
D-370, D-009 (golden files are evaluator-only once they exist).

## Where it lives
- One source: `set(KM_DSP_VERSION N)` in the root `CMakeLists.txt`. `cmake/CompilerOptions.cmake`
  passes it to every target that links `km::options`.
- `plugin/Source/engine/RenderKey.h` turns it into `kDspVersion`. A translation unit without the
  definition stops at `#error "KM_DSP_VERSION is not defined ..."`; there is no fallback number.
- `render_cli --dsp-version` prints the number of that binary (CI smoke step).
- `tests/golden/dsp_version.json` is the golden record (protected). It holds:
  - `dsp_version`, equal to the CMake number;
  - `golden_files`: every other `tests/golden/*.json` with render hashes and the FNV-1a hash of its
    bytes (CRLF read as LF);
  - `tables`: the hash of every generated coefficient table (`HalfbandCoeffs.h`, `BlepTables.h`,
    `TanhTables.h`, `WaveshaperTables.h`, `BandLimitCoeffs.h`); exact on every platform;
  - `renders`: one 0.5 s kick with every block on, Live and Reference at 48 and 44.1 kHz: a hash per
    platform tag (exact) and every 64th sample (within 5e-4 on a tag without a hash).

## When to bump
Bump when output changes for identical parameters: a coefficient, a constant, a formula, a table, the
order of operations, a new default inside a block, a fix that moves samples. A bump without a sound
change is allowed; it only invalidates caches. Not a bump: the parameter schema version (its own
constant, also in the key), comments, tests, docs, kicklab's `FEATURE_VERSION`.

If unsure, run `tests/unit/test_dsp_version.cpp` (`km_tests "[p1-eng-011]"`): when the case "the DSP
fingerprint matches the golden record" fails, the sound changed.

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
recorded tags only, until the other tags are recorded. Tables are exact everywhere.

## Proving the gate: mutants
`scripts/dsp_version_mutants.py` applies one-line changes in different blocks (oscillator table,
envelope tension, a half-band coefficient, the RBJ peak formula, a tanh table entry, an FDN delay, the
limiter release, the repitch kernel beta and more), one at a time, in a copy of the tree; each
must fail the fingerprint case.
```powershell
tools\.venv\Scripts\python.exe scripts\dsp_version_mutants.py --verify   # patterns match once
tools\.venv\Scripts\python.exe scripts\dsp_version_mutants.py            # portable clang
```
From an MSVC developer shell add `--cmake-arg=-DCMAKE_CXX_COMPILER=cl --cmake-arg=-DCMAKE_C_COMPILER=cl`
to cover `windows-x64-msvc`. A mutant that survives means the fingerprint misses that block: extend the
all-blocks kick in `tests/unit/test_dsp_version.cpp` before relying on the gate.
