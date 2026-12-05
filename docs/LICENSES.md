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

The PESTO and PANN Python packages themselves are covered by the "Python packages" row above
(`pesto-pitch` LGPL-3.0, `panns-inference` and `torchlibrosa` MIT, `torch` and `torchaudio` BSD-3-Clause).
`kicklab fetch-external` (`tools/requirements-external.txt`) downloads private audio, not model weights.
