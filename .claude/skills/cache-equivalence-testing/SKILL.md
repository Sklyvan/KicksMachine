---
name: cache-equivalence-testing
description: How the render cache, live vs reference equivalence tolerance and the fuzz test are specified and tested (BRIEF 6.4, 9b). Use when touching the cache, renderers or their tests.
---
# Cache and equivalence testing

## Cache key
64-bit xxHash3 over: canonical parameter snapshot (floats quantised to display resolution, sorted by stable ID) + note + velocity bucket (only if velocity affects timbre) + sample rate + quality mode + `KM_DSP_VERSION` + tempo (only if a lane is tempo-synced). Store the full key next to the entry and compare it on hit (collision safety).

## Required tests
- Exact-key hit plays the cached buffer bit-identically.
- Any sound-affecting parameter change yields a different key; display-resolution jitter does not.
- Stale render is never played: change a parameter, trigger immediately, assert the live renderer output.
- Automation inside a kick: crossfade (5 ms) from cache to live at the change point.
- Debounce: background render only after 150 to 250 ms of stable parameters; at most one pending render per instance.
- State restore and sample-rate change invalidate the cache and pre-warm up to 12 recent notes.
- LRU cap 22 MiB per instance (D-536); shared pool deduplicates identical keys across instances.
- TSan job covers render thread, audio thread and UI reader.

## Equivalence (tests/golden/tolerances.json, protected)
For every preset and a note set: live vs reference multi-resolution log-spectral distance below the frozen threshold, and peak sample difference below -40 dBFS on the clean layers. Calibrate once, write the threshold with a decision entry, then freeze it.

## Fuzz
1000 random parameter and automation sequences; the instance output must equal a fresh live render within the tolerance. Seeded and reproducible; print the seed on failure.
