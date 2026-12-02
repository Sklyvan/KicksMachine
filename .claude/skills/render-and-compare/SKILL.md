---
name: render-and-compare
description: How to render presets with render_cli and compare them with style targets (loudness normalisation, multi-resolution STFT, pitch curve). Use for golden tests, fitting, A/B packs and render-vs-target checks.
---
# Render and compare

## Render
```powershell
build-clang\render_cli\render_cli.exe --preset plugin\presets\zaag_01.json --note F#1 --bpm 160 --quality reference --out renders\zaag_01_F#1.wav
```
Batch mode and the pybind11 module (`-DKM_BUILD_PYTHON=ON`, `import km_render`) arrive with P1/P6. Renders go to `renders/` (git-ignored). Never commit audio.

## Compare (kicklab)
Always normalise both signals to the same short-term LUFS first. Then use:
- time-weighted multi-resolution log-magnitude STFT distance (FFT 256, 1024, 4096; tok region weighted up)
- multi-resolution mel L1
- pitch-curve L1 in cents on confident frames
- RMS-envelope L1 in dB
- small centroid and MFCC-statistics terms

Compare against the style's medoid references and target ranges (`data/targets/<style>.json`), never a single file. Real reference paths only ever appear in git-ignored `renders/ab/<style>/listen.md`.

## Golden tests
Golden hashes per preset live in `tests/golden/` (protected). On hash mismatch the test falls back to the tolerance comparison in `tests/golden/tolerances.json`; only the evaluator may update either file, and only with a `KM_DSP_VERSION` bump and a logged decision.
