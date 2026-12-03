---
name: benchmark-and-profile
description: How to measure CPU and memory against the BRIEF 9b budgets (Google Benchmark, host simulator, thread cycle time, Cachegrind). Use before claiming any optimisation or closing a perf feature.
---
# Benchmark and profile

## Budgets (BRIEF 9b)
| Metric | Budget |
|---|---|
| Cached playback, 48 kHz / 128 | < 0.3% of one core per instance |
| Idle | < 0.05% |
| Live renderer, 4x | < 5% of one core |
| Background render of a 2 s kick | < 60 ms standard, < 150 ms reference |
| UI idle | < 0.5% CPU |
| Memory per instance | < 64 MB incl. cache |
| Load + state restore | < 200 ms |
| 20 instances | no dropouts at 64 samples |

Percent of one core for a block of N samples at rate R: p99 block time / (N / R).

## Tools
- `.\scripts\bench.ps1` or `build-clang\bench\km_bench.exe --benchmark_repetitions=5`.
- Host simulator (bench/, P4): drives the processor with realistic MIDI and automation, records per-block thread time (`QueryThreadCycleTime` on Windows, `CLOCK_THREAD_CPUTIME_ID` elsewhere) and reports p50/p99/max, never the mean.
- Cachegrind gate in CI: `bench/cachegrind_gate.py`, fails above +10% instructions versus `bench/instructions_baseline.json`.
- Profile with the Visual Studio profiler or Tracy before claiming an optimisation. Record before and after numbers in `docs/PROGRESS.md` with the reference machine.

Reference machine: Intel Core i5-12400F, 32 GB, Windows 11 (docs/PROGRESS.md).
