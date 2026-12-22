---
name: juce-cmake-build
description: How to configure, build and test KicksMachine locally and in CI (CMake, Ninja, JUCE via FetchContent, portable clang, MSVC). Use when building, adding targets or debugging build errors.
---
# Building KicksMachine

## Targets
- `km_dsp` (plugin/Source/dsp), `km_engine` (plugin/Source/engine): pure C++20, no JUCE.
- `render_cli`, `km_tests` (Catch2), `km_bench` and `km_instr` (bench, `-DKM_BUILD_BENCH=ON`).
- `KicksMachine` plugin (VST3 + Standalone, `-DKM_BUILD_PLUGIN=ON`, needs JUCE and MSVC or Xcode).
- Python module (`-DKM_BUILD_PYTHON=ON`, pybind11) for fitting.

## Local (Windows, no MSVC yet)
The portable clang lives in the git-ignored `.toolchains/`. DSP and engine only:
```powershell
$tc = (Get-ChildItem .toolchains -Directory | Select-Object -First 1).FullName
$env:Path = "$tc\bin;" + (Resolve-Path tools/.venv/Scripts).Path + ";" + $env:Path
cmake -S . -B build-clang -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DKM_BUILD_PLUGIN=OFF -DKM_BUILD_BENCH=ON
cmake --build build-clang --parallel
ctest --test-dir build-clang -L fast --output-on-failure
```
Once MSVC is installed, `.\scripts\build.ps1` builds everything (see docs/FOR_JOAN.md).

## CI
`ci.yml` builds Windows (MSVC) and macOS (universal) Release with the plugin, runs ctest, pluginval strictness 10, and uploads the VST3. `linux-quality.yml` runs ASan/UBSan, TSan and RTSan with the distro clang (>= 20), plus the Cachegrind gate. ASan, RTSan and the Debug tests run in shards (`ctest -I i,,N`, D-391). Pull requests that change only docs, verdicts or Python skip the C++ jobs (`scripts/ci_changes.py`, D-390); the required aggregate checks still report. Check a branch with `gh pr checks --watch`.

## Rules
- Every dependency is pinned by full commit hash in `cmake/Dependencies.cmake` and listed in `docs/LICENSES.md`.
- Warnings flags come from `km::options`; link it PRIVATE in libraries and directly in executables.
- Never add `-ffast-math` or `/fp:fast` (determinism). GCC and clang build every target with `-ffp-contract=off`, and configure fails when `CMAKE_<LANG>_FLAGS` (or a per-config variant) carries `-ffast-math`, `-Ofast`, `-ffp-contract=fast` or another unsafe-math flag (D-152). Where fusing is wanted, call `xsimd::fma` explicitly.
- Bump `KM_DSP_VERSION` in the root CMakeLists.txt whenever DSP output changes for identical parameters.
