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
| numpy | 2.5.5 | BSD-3-Clause (wheel also bundles 0BSD, MIT, Zlib, CC0-1.0 parts) | analysis | no |
| scipy | 1.18.1 | BSD-3-Clause | analysis | no |
| soundfile | 0.14.0 | BSD-3-Clause | audio file I/O | no |
| librosa | 1.0.1 | ISC | analysis | no |
| pandas | 3.1.2 | BSD-3-Clause | analysis | no |
| pyarrow | 26.0.1 | Apache-2.0 | parquet I/O | no |
| PyYAML | 6.0.5 | MIT | config | no |
| matplotlib | 3.11.2 | Matplotlib licence (PSF-based, OSI) | reports | no |
| pyloudnorm | 0.2.0 | MIT | loudness | no |
| cma | 4.6.0 | BSD-3-Clause | preset fitting | no |
| pytest | 9.2.0 | MIT | tests (also in requirements-build.txt for the ctest preset checks) | no |
| pytest-xdist | 3.9.0 | MIT | tests (parallel run) | no |
| ruff | 0.17.8 | MIT | lint and format | no |
| soxr | 1.2.0 | LGPL-2.1-or-later | resampling (offline analysis only, not linked into the plugin) | no |
| scikit-learn | 1.10.0 | BSD-3-Clause | clustering | no |
| jsonschema | 4.26.0 | MIT | preset validator (scripts/validate_presets.py) and tests; also in requirements-build.txt | no |
| torch | 2.15.0 | BSD-3-Clause (wheel metadata lists the combined expression Apache-2.0, BSD-2-Clause, BSD-3-Clause and others) | neural analysis, CPU | no |
| torchaudio | 2.11.1 | BSD (wheel classifier "BSD License") | neural analysis, CPU | no |
| pesto-pitch | 2.0.1 | LGPL-3.0 | pitch tracking | no |
| panns-inference | 0.1.1 | MIT | clustering embeddings | no |
| torchlibrosa | 0.1.0 | MIT | clustering embeddings | no |
| Archivo Black | 1.006 (npm `@expo-google-fonts/archivo-black` 0.4.1) | SIL OFL 1.1 | display font, subset: `ArchivoBlack-Regular.ttf` | yes |
| Inter | 4.001 (npm `@expo-google-fonts/inter` 0.4.3) | SIL OFL 1.1 | text and value font, subsets: `Inter-Regular.ttf`, `Inter-SemiBold.ttf` | yes |

Any other font or data must be added to this table first. The licence text of each font is next to it in `plugin/Resources/fonts/`, and how the subsets are made is in the README there. "Shipped" holds from the first release whose window uses them; the plugin does not link the fonts yet.

JUCE is built with one change: `cmake/JuceWithoutNetwork.cmake` compiles a copy of `juce_core.cpp` whose network source files are replaced by `cmake/juce/NoNetwork.cpp` (D-522). The fetched JUCE sources stay as they are.

## Model weights (kicklab offline analysis only)

No model weights are committed to this repository, shipped in the plugin or used at plugin runtime. kicklab
obtains them on the analysis machine only, outside the tracked tree: either inside a pinned pip package
installed into the git-ignored `tools/.venv/` (or the CI runner's site-packages), or downloaded at first use
into a private per-user folder outside the repository. `tools/kicklab/tests/test_acc_pitch.py` checks that no
weight file is tracked by git and that the loaders resolve outside the tracked tree.

| Weights | Source | Version / pin | Licence | Fetched by, stored in | Use |
|---|---|---|---|---|---|
| PESTO `mir-1k_g7.ckpt` (pitch tracker, P2-ANA-016) | github.com/SonyCSLParis/pesto, PyPI `pesto-pitch` | `pesto-pitch==2.0.1` (`tools/requirements.txt`) | LGPL-3.0 (the wheel and its `LICENSE.md`; the checkpoint ships inside the wheel under `pesto/weights/` and no separate weights licence is stated: unverified for redistribution of the weights alone, check before redistribution) | `pip install` into the git-ignored venv; loaded from the installed package | frame-wise pitch, analysis only |
| PANN Cnn14 `Cnn14_mAP=0.431.pth` (embeddings, D-033) | zenodo.org/record/3987831 (PANNs pretrained models, record v3), code github.com/qiuqiangkong/audioset_tagging_cnn | file `Cnn14_mAP=0.431.pth` of the record; loader `panns-inference==0.1.1`, `torchlibrosa==0.1.0` | weights: CC BY 4.0 (Zenodo record licence; attribution: Kong et al., "PANNs: Large-Scale Pretrained Audio Neural Networks for Audio Pattern Recognition"); code: MIT | downloaded at runtime by the user into `~/panns_data/` (outside the repository) | clustering embeddings for the private report, never in a target or loss |

The PESTO and PANN Python packages themselves have their own rows in the table above
(`pesto-pitch` LGPL-3.0, `panns-inference` and `torchlibrosa` MIT, `torch` BSD-3-Clause and `torchaudio` BSD).
`kicklab fetch-external` (`tools/requirements-external.txt`) downloads private audio, not model weights.
