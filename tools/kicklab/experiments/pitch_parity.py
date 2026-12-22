"""Parity of the pitch code on real kicks: a git ref (old) against the working tree (new), D-361.

Run by hand, never in CI::

    python -m kicklab.experiments.pitch_parity --classified data/private/classified.parquet

A seeded sample of full kicks, taken in turn from every style that has some, is segmented once and
tracked by both versions of ``kicklab.features.pitch``. The library is only read. Per-file readings
are cached under the private data directory (a re-run continues where it stopped) and written to
``docs/private/`` with anonymised ids; the summary logged at the end holds only counts, ratios and
criterion names, which is all that may be committed.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import logging
import os
import subprocess
import sys
import warnings
from collections.abc import Mapping, Sequence
from concurrent.futures import ProcessPoolExecutor, as_completed
from pathlib import Path
from types import ModuleType
from typing import Any

import numpy as np
import pandas as pd

from kicklab import config
from kicklab.features.pitch import consensus, hz_to_midi

LOG = logging.getLogger("kicklab.pitch_parity")

SAMPLE = 300
SEED = 361
WORKERS = 4
MOVE_CENTS = 50.0
OCTAVE_CENTS = 50.0  # SHS within this of whole octaves from the reference: an octave error
# criteria of D-361
MAX_TAIL_LOSS = 0.01
MIN_ACCEPTED_MEDIAN = 0.97
LOW_RATIO = 0.8
MAX_LOW_SHARE = 0.05
MAX_MOVED_SHARE = 0.03
MAX_ARBITER_GROWTH_CENTS = 2.0
MIN_VOICED_MEDIAN = 0.97
EPS = 1e-9


# --------------------------------------------------------------------------- arithmetic


def _cents(a: float, b: float) -> float:
    if not (np.isfinite(a) and np.isfinite(b) and a > 0 and b > 0):
        return float("nan")
    return float(1200.0 * np.log2(a / b))


def _octave_free(cents: float) -> float:
    """Distance in cents ignoring octaves (the strongest partial may be a harmonic of the note)."""
    return abs((cents + 600.0) % 1200.0 - 600.0)


def moved_files(files: Sequence[Mapping[str, Any]]) -> list[int]:
    """Indices of the files whose tail note moved by more than ``MOVE_CENTS``."""
    out = []
    for i, f in enumerate(files):
        move = _cents(f["new"]["tail_hz"], f["old"]["tail_hz"])
        if np.isfinite(move) and abs(move) > MOVE_CENTS:
            out.append(i)
    return out


def _ratios(files: Sequence[Mapping[str, Any]], key: str) -> np.ndarray:
    return np.array([f["new"][key] / f["old"][key] for f in files if f["old"][key] > 0], dtype=np.float64)


def compare(files: Sequence[Mapping[str, Any]]) -> dict[str, Any]:
    """Summarise per-file readings against the criteria of D-361.

    Parameters
    ----------
    files : sequence of mapping
        One ``{"old": reading, "new": reading, "arbiter_hz": float}`` per file, a reading being
        ``{"tail_hz", "accepted", "shs_voiced", "shs_judged", "shs_octave", "shs_octave_below"}``
        (``tail_hz`` NaN: no tail pitch; see :func:`reading`).

    Returns
    -------
    dict
        Counts and ratios, the names of the failed criteria (``failed``) and ``passed``. Holds
        no file name or id.
    """
    n = len(files)
    tail_old = sum(bool(np.isfinite(f["old"]["tail_hz"])) for f in files)
    tail_new = sum(bool(np.isfinite(f["new"]["tail_hz"])) for f in files)
    accepted = _ratios(files, "accepted")
    voiced = _ratios(files, "shs_voiced")
    moved = len(moved_files(files))
    pairs = []
    for f in files:
        old = _cents(f["old"]["tail_hz"], f["arbiter_hz"])
        new = _cents(f["new"]["tail_hz"], f["arbiter_hz"])
        if np.isfinite(old) and np.isfinite(new):
            pairs.append((_octave_free(old), _octave_free(new)))
    out: dict[str, Any] = {
        "files": n,
        "tail_files_old": tail_old,
        "tail_files_new": tail_new,
        "accepted_ratio_median": float(np.median(accepted)) if len(accepted) else 1.0,
        "accepted_ratio_below_08": float(np.mean(accepted < LOW_RATIO)) if len(accepted) else 0.0,
        "tail_moved_share": moved / n if n else 0.0,
        "arbiter_files": len(pairs),
        "arbiter_cents_old": float(np.median([p[0] for p in pairs])) if pairs else float("nan"),
        "arbiter_cents_new": float(np.median([p[1] for p in pairs])) if pairs else float("nan"),
        **{
            f"{key}_{side}": int(sum(f[side][key] for f in files))
            for key in ("shs_judged", "shs_octave", "shs_octave_below")
            for side in ("old", "new")
        },
        "shs_voiced_ratio_median": float(np.median(voiced)) if len(voiced) else 1.0,
    }
    checks = {
        "tail_files": tail_old - tail_new <= MAX_TAIL_LOSS * n + EPS,
        "accepted_median": out["accepted_ratio_median"] >= MIN_ACCEPTED_MEDIAN - EPS,
        "accepted_low": out["accepted_ratio_below_08"] <= MAX_LOW_SHARE + EPS,
        "tail_moved": out["tail_moved_share"] <= MAX_MOVED_SHARE + EPS,
        "arbiter": not pairs
        or out["arbiter_cents_new"] <= out["arbiter_cents_old"] + MAX_ARBITER_GROWTH_CENTS + EPS,
        # not measured (no frame where SHS and the reference both exist) is not passed
        "shs_octave": n == 0
        or (out["shs_judged_new"] > 0 and out["shs_octave_new"] <= out["shs_octave_old"]),
        "shs_voiced": out["shs_voiced_ratio_median"] >= MIN_VOICED_MEDIAN - EPS,
    }
    out["failed"] = [name for name, ok in checks.items() if not ok]
    out["passed"] = not out["failed"]
    return out


# --------------------------------------------------------------------------- readings


def arbiter_hz(x: np.ndarray, sr: int, fmin: float = 30.0, fmax: float = 1000.0) -> float:
    """Frequency of the strongest partial of ``x`` from its phase slope (no pitch tracker involved).

    The partial is the highest spectral peak between ``fmin`` and ``fmax``; its frequency is then
    the level-weighted slope of the phase of ``x`` demodulated there and low-passed over three of
    its periods. NaN when ``x`` is too short or silent.
    """
    if len(x) < int(0.06 * sr) or not np.any(x):
        return float("nan")
    nfft = max(1 << 17, 1 << int(np.ceil(np.log2(len(x)))))
    spec = np.abs(np.fft.rfft(x * np.hanning(len(x)), nfft))
    freqs = np.arange(len(spec)) * sr / nfft
    band = np.flatnonzero((freqs >= fmin) & (freqs <= fmax))
    f0 = float(freqs[band[np.argmax(spec[band])]])
    width = max(1, round(3 * sr / f0))
    if len(x) < 2 * width:
        return f0
    t = np.arange(len(x)) / sr
    z = np.convolve(x * np.exp(-2j * np.pi * f0 * t), np.ones(width) / width, mode="valid")
    weight = np.abs(z)
    if not weight.max() > 0:
        return f0
    slope = np.polyfit(t[: len(z)], np.unwrap(np.angle(z)), 1, w=weight)[0]
    return f0 + float(slope) / (2 * np.pi)


def reference_midi(result: Any) -> np.ndarray:
    """What the trackers other than SHS agree on, per frame (MIDI; NaN where they do not).

    ``result.midi`` cannot judge SHS: it only exists where every voiced tracker, SHS included,
    is within 50 cents. With pYIN and PESTO both have to be voiced and within 50 cents (the
    value is pYIN's, as in the consensus); without PESTO the reference is pYIN alone.
    """
    others = [f for name, f in result.raw.items() if name != "shs"]
    if len(others) == 1:
        return hz_to_midi(others[0])
    return consensus(others, strict_two=False, precise=0)[0]


def reading(result: Any) -> dict[str, float]:
    """The numbers D-361 compares, from a ``PitchResult``.

    ``shs_judged`` counts the frames where SHS is voiced and :func:`reference_midi` exists,
    ``shs_octave`` those where SHS is one or more octaves from it, ``shs_octave_below`` the part
    of these where SHS is the lower of the two.
    """
    shs = result.raw["shs"]
    off = 100.0 * (hz_to_midi(shs) - reference_midi(result))  # signed cents
    judged = np.isfinite(off)
    octaves = np.round(np.where(judged, off, 0.0) / 1200.0)
    octave = (octaves != 0) & (np.abs(np.where(judged, off, 0.0) - 1200.0 * octaves) <= OCTAVE_CENTS)
    return {
        "tail_hz": float(result.features["pitch_tail_hz"]),
        "accepted": int(np.isfinite(result.midi).sum()),
        "shs_voiced": int(np.isfinite(shs).sum()),
        "shs_judged": int(judged.sum()),
        "shs_octave": int(octave.sum()),
        "shs_octave_below": int((octave & (octaves < 0)).sum()),
    }


def load_old(ref: str, folder: Path, root: Path | None = None) -> ModuleType:
    """Import ``kicklab.features.pitch`` as it is at git ``ref`` (written to ``folder``).

    ``folder`` must be outside the library (``root``, default :func:`config.library_root`).
    """
    path = config.ensure_writable(folder / "pitch_old.py", root)
    source = subprocess.run(
        ["git", "show", f"{ref}:tools/kicklab/features/pitch.py"],
        cwd=config.REPO_ROOT,
        capture_output=True,
        check=True,
    ).stdout
    folder.mkdir(parents=True, exist_ok=True)
    path.write_bytes(source)
    return _import_file(path)


def _import_file(path: Path) -> ModuleType:
    spec = importlib.util.spec_from_file_location("kicklab_pitch_old", path)
    if spec is None or spec.loader is None:
        raise ImportError("old pitch module could not be loaded")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module  # dataclasses look their module up here
    spec.loader.exec_module(module)
    return module


_STATE: dict[str, Any] = {}


def _init_worker(root: str, old_path: str, use_pesto: bool) -> None:
    from kicklab.features import pitch

    _STATE["root"] = Path(root)
    _STATE["old"] = _import_file(Path(old_path))
    _STATE["new"] = pitch
    _STATE["use_pesto"] = use_pesto


def _measure(job: tuple[str, str]) -> dict[str, Any]:
    """Both readings and the arbiter of one file (read-only); errors become a type name."""
    from kicklab.analyze import KICK_MAX_S, PITCH_MAX_MS
    from kicklab.audio import SR, load_audio, to_mono
    from kicklab.features import segment

    file_id, relpath = job
    try:
        with warnings.catch_warnings():
            warnings.simplefilter("ignore")
            mono = to_mono(load_audio(_STATE["root"] / relpath, max_seconds=KICK_MAX_S))
            seg = segment.segment(mono, SR)
            end = seg.onset + int(min(seg.useful_ms, PITCH_MAX_MS) * SR / 1000)
            args = (mono, SR, seg.onset, end, seg.tok_region_ms, seg.boundary_ms)
            out: dict[str, Any] = {"id": file_id, "error": ""}
            for side in ("old", "new"):
                out[side] = reading(_STATE[side].track_pitch(*args, use_pesto=_STATE["use_pesto"]))
            tail = mono[seg.onset + int(max(seg.boundary_ms, 30.0) * SR / 1000) : end]
            out["arbiter_hz"] = arbiter_hz(np.nan_to_num(tail), SR)
    except Exception as exc:  # type only: messages carry the library path (D-182)
        return {"id": file_id, "error": type(exc).__name__}
    return out


# --------------------------------------------------------------------------- run


def sample_files(classified: pd.DataFrame, size: int, seed: int) -> pd.DataFrame:
    """``size`` full kicks, taken in turn from every primary style (seeded)."""
    kicks = classified[
        classified["is_kick"]
        & classified["category"].eq("full_kick")
        & classified["error"].eq("")
        & (classified["weight"] > 0)
    ].sort_values("id")
    rng = np.random.default_rng(seed)
    order = kicks.iloc[rng.permutation(len(kicks))].copy()
    order["turn"] = order.groupby(order["primary_style"].fillna(""), sort=False).cumcount()
    return order.sort_values("turn", kind="stable").head(size).sort_values("id")


def _code_key(old_path: Path, use_pesto: bool) -> str:
    """Name of the reading cache: everything a cached reading depends on, but the files themselves."""
    from kicklab import analyze, audio
    from kicklab.features import pitch, segment

    digest = hashlib.sha256(old_path.read_bytes())
    for source in (pitch.__file__, segment.__file__, audio.__file__, __file__):
        digest.update(Path(source).read_bytes())
    digest.update(f"{use_pesto} {analyze.KICK_MAX_S} {analyze.PITCH_MAX_MS}".encode())
    return digest.hexdigest()[:12]


def run(classified_path: Path, ref: str, size: int, workers: int, use_pesto: bool = True) -> dict[str, Any]:
    """Measure the sample (resumable), write the private listing and return the summary."""
    private = config.private_dir()
    work = private / "pitch_parity"
    # a scratch private dir has no library_root.txt: take the one the classified table was made with
    root = config.library_root() or config.library_root(classified_path.parent)
    if root is None:
        raise SystemExit("library root not configured (KICKLAB_LIBRARY_ROOT or library_root.txt)")
    for folder in (private, work, config.private_docs_dir()):  # before anything is created
        config.ensure_writable(folder, root)
    if use_pesto:  # decided once: the cache key and every worker must agree
        from kicklab.features import pitch

        use_pesto = pitch.pesto_available()
    load_old(ref, work, root)
    old_path = work / "pitch_old.py"
    chosen = sample_files(pd.read_parquet(classified_path), size, SEED)
    cache = work / f"readings_{_code_key(old_path, use_pesto)}.jsonl"
    done: dict[str, dict[str, Any]] = {}
    if cache.exists():
        for line in cache.read_text(encoding="utf-8").splitlines():
            row = json.loads(line)
            done[row["id"]] = row
    jobs = [(r.id, r.relpath) for r in chosen.itertuples(index=False) if r.id not in done]
    LOG.info("%d files sampled, %d already measured", len(chosen), len(chosen) - len(jobs))
    if jobs:
        from kicklab.analyze import THREAD_VARS

        os.environ.update(dict.fromkeys(THREAD_VARS, "1"))  # before the workers import numpy
        with (
            ProcessPoolExecutor(
                max_workers=workers, initializer=_init_worker, initargs=(str(root), str(old_path), use_pesto)
            ) as pool,
            config.ensure_writable(cache, root).open("a", encoding="utf-8") as handle,
        ):
            futures = [pool.submit(_measure, job) for job in jobs]
            for count, future in enumerate(as_completed(futures), 1):
                row = future.result()
                done[row["id"]] = row
                handle.write(json.dumps(row) + "\n")
                handle.flush()
                if count % 25 == 0:
                    LOG.info("%d of %d measured", count, len(jobs))
    rows = [done[i] for i in chosen["id"] if i in done]
    files = [r for r in rows if not r["error"]]
    summary = compare(files)
    summary["sampled"] = len(chosen)
    summary["unreadable"] = len(rows) - len(files)
    summary["pesto"] = use_pesto
    _write_private(files, summary, root)
    return summary


def _write_private(files: list[dict[str, Any]], summary: dict[str, Any], root: Path) -> None:
    """Per-file table (ids only) and the moved files with their arbiter readings."""
    folder = config.ensure_writable(config.private_docs_dir(), root)
    folder.mkdir(parents=True, exist_ok=True)
    moved = set(moved_files(files))
    table = [
        {
            "id": f["id"],
            "moved": i in moved,
            "arbiter_hz": f["arbiter_hz"],
            **{f"{side}_{key}": value for side in ("old", "new") for key, value in f[side].items()},
        }
        for i, f in enumerate(files)
    ]
    pd.DataFrame(table).to_csv(config.ensure_writable(folder / "pitch_parity.csv", root), index=False)
    target = config.ensure_writable(folder / "pitch_parity_summary.json", root)
    target.write_text(json.dumps(summary, indent=2), encoding="utf-8")


def main(argv: list[str] | None = None) -> int:
    """Command line entry point; exit code 1 when a criterion fails."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--classified", type=Path, default=None, help="classified.parquet (read only)")
    parser.add_argument("--old-ref", default="origin/main", help="git ref of the old pitch module")
    parser.add_argument("--sample", type=int, default=SAMPLE)
    parser.add_argument("--workers", type=int, default=WORKERS)
    parser.add_argument("--no-pesto", action="store_true")
    args = parser.parse_args(argv)
    logging.basicConfig(level=logging.INFO, format="%(message)s")
    classified = args.classified or config.private_dir() / "classified.parquet"
    summary = run(classified, args.old_ref, args.sample, args.workers, not args.no_pesto)
    LOG.info("%s", json.dumps(summary, indent=2))
    return 0 if summary["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
