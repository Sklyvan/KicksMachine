"""No two processes share a numba cache, and a damaged one does not reach the analysis (D-558).

numba stores a compiled gufunc as two files, the function and its wrapper. The wrapper finds the
function by a name that holds a per-process counter. A pair from two processes whose counters differ
crashes every process that loads it. Two processes that fill one empty cache together can leave such
a pair; here it is put together on purpose, so that the tests do not depend on timing.
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

import numpy as np
import pytest
import soundfile as sf

from kicklab.analyze import _start_pool

SR = 48000
TOOLS = Path(__file__).resolve().parents[2]

# loads or compiles librosa's local minimum after ``argv[1]`` other functions were compiled
LOCALMIN = """
import sys
import numba, numpy as np
for k in range(int(sys.argv[1])):
    numba.njit(eval(f"lambda x: x + {k}"))(1.0)
from librosa.util import localmin
assert localmin(np.array([2.0, 1.0, 2.0, 3.0])).tolist() == [False, True, False, False]
"""

ANALYSE = """
import sys
from pathlib import Path
from kicklab.analyze import Job, run_pool

if __name__ == "__main__":
    root, out = Path(sys.argv[1]), Path(sys.argv[2])
    jobs = [Job(f"ref_{i:06d}", f"k{i}.wav", str(i), "full_kick", None, None) for i in range(2)]
    stats = run_pool(jobs, root, out, workers=2, use_pesto=False)
    assert (stats["files"], stats["failed"]) == (2, 0), stats
"""


def run_python(code: Path, cache: Path, *args: object) -> subprocess.CompletedProcess[str]:
    """Run a script in a fresh process whose environment names ``cache``."""
    env = os.environ | {"NUMBA_CACHE_DIR": str(cache), "PYTHONPATH": str(TOOLS)}
    cmd = [sys.executable, str(code), *map(str, args)]
    return subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=300, check=False)


@pytest.fixture(scope="module")
def damaged_cache(tmp_path_factory: pytest.TempPathFactory) -> Path:
    """A cache with the function of one process and the wrapper of another."""
    base = tmp_path_factory.mktemp("numba")
    script = base / "localmin.py"
    script.write_text(LOCALMIN, encoding="utf-8")
    ours, theirs = base / "ours", base / "theirs"
    for cache, others in ((ours, 0), (theirs, 5)):
        cache.mkdir()
        done = run_python(script, cache, others)
        assert done.returncode == 0, done.stderr
    wrappers = sorted(theirs.rglob("guf-*_localmin*"))
    assert len(wrappers) == 2  # the index and the code
    for path in wrappers:
        target = ours / path.relative_to(theirs)
        assert target.is_file()
        shutil.copyfile(path, target)
    # the premise: without a protection this cache kills the process, no Python exception
    broken = run_python(script, ours, 0)
    assert broken.returncode not in (0, 1), "numba copes with a mixed cache now: read D-558 again"
    return ours


def test_a_run_does_not_read_a_damaged_cache(damaged_cache: Path, tmp_path: Path) -> None:
    """``run_pool`` analyses its files although the cache of the environment is damaged."""
    t = np.arange(int(0.5 * SR)) / SR
    for i in range(2):
        x = 0.8 * np.sin(2 * np.pi * ((50 + 5 * i) * t + 6 * (1 - np.exp(-30 * t)))) * np.exp(-3 * t)
        sf.write(tmp_path / f"k{i}.wav", x, SR)
    script = tmp_path / "analyse.py"
    script.write_text(ANALYSE, encoding="utf-8")
    before = {p: p.stat().st_mtime_ns for p in damaged_cache.rglob("*")}
    done = run_python(script, damaged_cache, tmp_path, tmp_path / "out")
    assert done.returncode == 0, done.stderr
    assert {p: p.stat().st_mtime_ns for p in damaged_cache.rglob("*")} == before


def cache_in_use(meeting: str) -> tuple[int, str, list[str]]:
    """Process id, numba's cache folder, and the folders with compiled code, seen from a pool worker.

    Waits until a second worker has arrived in ``meeting``, so that one worker cannot take both jobs.
    """
    Path(meeting, str(os.getpid())).touch()
    deadline = time.monotonic() + 120
    while len(list(Path(meeting).iterdir())) < 2:
        assert time.monotonic() < deadline, "the second worker never came"
        time.sleep(0.01)
    import numba
    from librosa.util import localmin

    localmin(np.array([2.0, 1.0, 2.0]))
    folder = Path(numba.config.CACHE_DIR)
    return os.getpid(), str(folder), [p.name for p in folder.rglob("*_localmin*.nbc")]


def test_every_worker_of_the_pool_has_its_own_cache(tmp_path: Path) -> None:
    """Two workers at once: two folders inside the scratch folder, each with code of its own.

    This process has loaded numba before the pool starts: a forked worker would keep our folder.
    """
    from librosa.util import localmin

    localmin(np.array([2.0, 1.0, 2.0]))
    scratch, meeting = tmp_path / "scratch", tmp_path / "meeting"
    scratch.mkdir()
    meeting.mkdir()
    with _start_pool(2, tmp_path, False, str(scratch)) as pool:
        seen = [f.result() for f in [pool.submit(cache_in_use, str(meeting)) for _ in range(2)]]
    assert len({pid for pid, _, _ in seen}) == 2
    folders = {Path(folder) for _, folder, _ in seen}
    assert len(folders) == 2 and {f.parent for f in folders} == {scratch}
    assert all(len(code) == 2 for _, _, code in seen)  # function and wrapper


def test_this_pytest_process_has_its_own_cache() -> None:
    """The folder of the conftest is the one that numba uses, in every pytest-xdist worker."""
    import numba

    # not at the top: a pool worker imports this module, and the conftest would set another folder
    from kicklab.tests.conftest import NUMBA_CACHE

    assert numba.config.CACHE_DIR == NUMBA_CACHE == os.environ["NUMBA_CACHE_DIR"]
    assert Path(NUMBA_CACHE).is_dir()
