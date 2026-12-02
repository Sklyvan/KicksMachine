# Third-party licences

KicksMachine is AGPL-3.0-only (see `LICENSE`). Every third-party component is listed here before it is added.

| Component | Version / pin | Licence | Use | Shipped in binary |
|---|---|---|---|---|
| JUCE | 9.0.6 (`654bdbc7a9db0dae90849b44abe91f339e9f0768`) | AGPLv3 option | plugin framework | yes |
| VST3 SDK (bundled with JUCE) | as bundled | MIT | VST3 format | yes |
| xsimd | 14.3.0 (`e88a72831858123924f7118f345dfe5d70d95991`) | BSD-3-Clause | SIMD wrapper | yes |
| xxHash | v0.8.4 (`c87183a77d67f7d37e3d2d1b7eaac5e7c695e4f0`) | BSD-2-Clause | cache keys | yes |
| Catch2 | v3.16.1 (`08092139210881f01a34e60c5f2fd6afa0ea4024`) | BSL-1.0 | tests | no |
| Google Benchmark | v1.10.0 (`a6b4a9f00b36c19af9997d68a1cf6e0b5b3d032c`) | Apache-2.0 | benchmarks | no |
| pybind11 | v3.1.0 (`97bf890db679505a14dfe547a5e77bb2bd05dc90`) | BSD-3-Clause | Python binding for fitting | no |
| Python packages | `tools/requirements.txt` | see file (all OSI) | offline analysis | no |

Fonts (added in P7) and any other data must be added to this table first.
