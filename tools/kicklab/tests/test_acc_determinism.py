"""The per-file analysis is deterministic: same input, same features, across processes and threads.

A resumable cache is only correct if a file analysed in a pool worker (one thread per process) gives the
same row as the same file analysed in another process or after a restart. During the PR #19 fix round one
combined run saw a feature differ between runs; every later run was identical, and the cause was code
edited while a test pool was starting. These tests pin the property so a real nondeterminism fails here.
"""

from __future__ import annotations

import os
import pickle
import subprocess
import sys
from pathlib import Path
from typing import Any

import numpy as np

from kicklab.analyze import analyze_signal
from kicklab.tests.synth import SR, KickSpec, make_kick

PACKAGE_PARENT = Path(__file__).resolve().parents[2]
SPECS = [
    KickSpec(wave="tanh", f_start=300.0, f_end=50.0, tau_ms=30.0),
    KickSpec(wave="saw", f_start=400.0, f_end=55.0, tau_ms=20.0, seed=3, hold_ms=350.0),
    KickSpec(wave="sine", f_start=250.0, f_end=45.0, tau_ms=60.0, retrigger_ms=93.75, retrigger_level=0.6),
]
DRIVER = (
    "import pickle, sys\n"
    "import numpy as np\n"
    "from kicklab.analyze import analyze_signal\n"
    "from kicklab.tests.synth import SR, KickSpec, make_kick\n"
    "specs = pickle.load(open(sys.argv[1], 'rb'))\n"
    "out = []\n"
    "for s in specs:\n"
    "    x = make_kick(s)\n"
    "    out.append(analyze_signal(np.column_stack([x, x]), SR, 'full_kick', 160.0, 'F', use_pesto=False))\n"
    "pickle.dump(out, open(sys.argv[2], 'wb'))\n"
)


def _analyse_here() -> list[dict[str, Any]]:
    out = []
    for spec in SPECS:
        x = make_kick(spec)
        out.append(analyze_signal(np.column_stack([x, x]), SR, "full_kick", 160.0, "F", use_pesto=False))
    return out


def _same(a: Any, b: Any) -> bool:
    if a is None or b is None or isinstance(a, bytes | str):
        return bool(a == b)
    return bool(np.array_equal(np.asarray(a, dtype=float), np.asarray(b, dtype=float), equal_nan=True))


def _assert_identical(first: list[dict[str, Any]], second: list[dict[str, Any]]) -> None:
    assert len(first) == len(second)
    for i, (a, b) in enumerate(zip(first, second, strict=True)):
        assert a.keys() == b.keys()
        differing = [k for k in a if not _same(a[k], b[k])]
        assert not differing, f"fixture {i}: {differing}"


def test_two_analyses_in_one_process_are_identical() -> None:
    _assert_identical(_analyse_here(), _analyse_here())


def test_a_fresh_process_with_one_thread_gives_the_same_features(tmp_path: Path) -> None:
    """Pool workers run with one BLAS/OpenMP thread; the parent may not. The rows must not differ."""
    spec_file, out_file = tmp_path / "specs.pkl", tmp_path / "out.pkl"
    spec_file.write_bytes(pickle.dumps(SPECS))
    env = os.environ | {"PYTHONPATH": str(PACKAGE_PARENT)}
    for var in ("OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS", "MKL_NUM_THREADS", "NUMBA_NUM_THREADS"):
        env[var] = "1"
    subprocess.run(
        [sys.executable, "-c", DRIVER, str(spec_file), str(out_file)], env=env, check=True, timeout=300
    )
    _assert_identical(_analyse_here(), pickle.loads(out_file.read_bytes()))
