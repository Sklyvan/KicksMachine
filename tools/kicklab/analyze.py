"""``kicklab analyze``: per-file features for every unique kick (BRIEF 5).

Only unique contents are analysed: duplicates (weight 0) are skipped and every pitched-copy group
is represented by one file that carries the weight of the whole group. Loops and rolls get time
structure features only. Work runs in a process pool, results are cached in parquet shards in the
private directory (resumable), and failures are recorded, never fatal. The library is opened
read-only and audio never leaves memory.
"""

from __future__ import annotations

import logging
import multiprocessing
import os
import tempfile
import time
import traceback
from collections.abc import Callable, Iterable
from concurrent.futures import FIRST_COMPLETED, Future, ProcessPoolExecutor, wait
from concurrent.futures.process import BrokenProcessPool
from dataclasses import dataclass
from pathlib import Path
from typing import Any

import numpy as np
import pandas as pd

LOG = logging.getLogger("kicklab.analyze")

FEATURE_VERSION = 9  # bump when per-file rules change: older rows re-run (8: D-270 to D-273; 9: D-277, D-278)
KICK_MAX_S = 3.0
LOOP_MAX_S = 16.0
PITCH_MAX_MS = 1500.0
SHARD_ROWS = 250
LOOP_CATEGORIES = frozenset({"kick_loop", "kick_roll"})
ENV_GRID_MS = np.concatenate([np.arange(0.0, 50.0, 1.0), np.arange(50.0, 2000.0, 5.0)])
LTAS_GRID_HZ = 30.0 * 2 ** (np.arange(0, int(12 * np.log2(16000 / 30)) + 1) / 12)
THREAD_VARS = ("OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS", "MKL_NUM_THREADS", "NUMBA_NUM_THREADS")


@dataclass(frozen=True)
class Job:
    """One file to analyse (all fields picklable)."""

    id: str
    relpath: str
    hash: str
    category: str
    bpm: float | None
    key: str | None


def features_dir(private: Path) -> Path:
    """Directory holding the parquet shards of the feature cache."""
    return private / "features"


def select_jobs(classified: pd.DataFrame) -> pd.DataFrame:
    """Unique kick contents to analyse, with the analysis weight of each.

    Duplicates (weight 0) are dropped. For a pitched-copy group the representative is the
    classifier's representative if it is unique, else the first unique member; its weight is
    the summed weight of the group (1.0).
    """
    kicks = classified[classified["is_kick"] & classified["error"].eq("") & (classified["weight"] > 0)].copy()
    grouped = kicks["group_id"].ne("")
    singles = kicks[~grouped]
    rows = [singles]
    groups = kicks[grouped]
    if len(groups):
        order = groups.sort_values(["group_id", "is_group_rep", "relpath"], ascending=[True, False, True])
        reps = order.groupby("group_id", sort=False).head(1).copy()
        reps["weight"] = reps["group_id"].map(groups.groupby("group_id")["weight"].sum())
        rows.append(reps)
    out = pd.concat(rows, ignore_index=True)
    out["analysis_weight"] = out["weight"].astype(float)
    return out.sort_values("id", ignore_index=True)


def to_jobs(frame: pd.DataFrame) -> list[Job]:
    """Turn selected rows into jobs."""
    return [
        Job(
            id=r.id,
            relpath=r.relpath,
            hash=r.hash,
            category=r.category,
            bpm=float(r.bpm) if pd.notna(r.bpm) else None,
            key=r.key if isinstance(r.key, str) and r.key else None,
        )
        for r in frame.itertuples(index=False)
    ]


# --------------------------------------------------------------------------- per-signal analysis


def analyze_signal(
    data: np.ndarray, sr: int, category: str, bpm: float | None, key: str | None, use_pesto: bool = True
) -> dict[str, Any]:
    """Compute every feature of one decoded signal (48 kHz, ``(frames, channels)``).

    Returns a flat dict: scalar features plus array features (``*_arr``) and the mel image.
    """
    from kicklab.audio import to_mono
    from kicklab.features import keycheck, loudness, modulation, segment, spectral, stereo, timing
    from kicklab.features.pitch import track_pitch

    mono = to_mono(data)
    out: dict[str, Any] = {"duration_s": len(mono) / sr, "channels": int(data.shape[1])}
    out |= loudness.loudness_features(data, sr)
    if category in LOOP_CATEGORIES:
        out |= timing.loop_features(mono, sr, bpm)
        return out
    seg = segment.segment(mono, sr)
    out |= seg.as_features()
    onset = seg.onset
    env_t, env_db = loudness.rms_envelope(mono, sr, onset)
    out["env_db_arr"] = (
        np.interp(ENV_GRID_MS, env_t, env_db, right=np.nan).astype(np.float32) if len(env_t) else None
    )
    end_ms = min(seg.useful_ms, PITCH_MAX_MS)
    pitch = track_pitch(
        mono,
        sr,
        onset,
        onset + int(end_ms * sr / 1000),
        seg.tok_region_ms,
        seg.boundary_ms,
        use_pesto=use_pesto,
    )
    out |= pitch.features
    out["pitch_midi_arr"] = pitch.midi.astype(np.float32)
    out["pitch_conf_arr"] = pitch.confidence.astype(np.float32)
    settle = pitch.features.get("pitch_settle_ms", np.nan)
    if np.isfinite(settle) and seg.boundary_source != "settle":
        # final punch/tail boundary: median of flux, envelope knee and pitch settle times. A boundary
        # that segment read as the settle time of the body's phase is kept: it was taken because no
        # envelope corner was clear, so flux and knee read the level, which a tremolo moves (D-271)
        seg.boundary_ms = float(
            np.clip(
                np.median([seg.boundary_flux_ms, seg.boundary_knee_ms, settle]),
                seg.tok_region_ms,
                seg.useful_ms,
            )
        )
        out["seg_boundary_ms"] = seg.boundary_ms
    tail_start = max(seg.boundary_ms, settle if np.isfinite(settle) else 0.0)
    tail_start = min(tail_start, max(seg.useful_ms - 50.0, seg.boundary_ms))
    tail_f0 = pitch.features["pitch_tail_hz"]
    out |= spectral.spectrum_over_time(mono, sr, onset, seg.tok_region_ms, seg.boundary_ms, seg.useful_ms)
    harm, profile = spectral.harmonic_features(mono, sr, onset, pitch.midi, tail_start, seg.useful_ms)
    out |= harm
    out["harm_profile_arr"] = profile.astype(np.float32)
    bells, table = spectral.resonant_peaks_over_time(mono, sr, onset, seg.useful_ms)
    out |= bells
    out["bell_hz_arr"] = table[..., 1].ravel().astype(np.float32)
    out["bell_prom_arr"] = table[..., 2].ravel().astype(np.float32)
    freqs, ltas, removed = spectral.residual_ltas(mono, sr, onset, pitch.midi, tail_start, seg.useful_ms)
    out |= spectral.resonance_features(freqs, ltas, removed)
    # the comb is read from the frames inside the tail: the click and the sweep are not a comb (D-220)
    _, ltas_tail, _ = spectral.residual_ltas(
        mono, sr, onset, pitch.midi, tail_start, seg.useful_ms, tail_only=True
    )
    out |= spectral.comb_features(freqs, ltas_tail, tail_f0)
    out["ltas_resid_arr"] = np.interp(LTAS_GRID_HZ, freqs, ltas).astype(np.float32)
    out["mel_img"] = spectral.mel_image(mono, sr, onset).tobytes()
    out |= timing.secondary_onset_features(mono, sr, onset, seg.useful_ms, bpm)
    mod_end = seg.useful_ms - 10.0
    if seg.hold_ms - tail_start >= modulation.MIN_TAIL_MS:
        mod_end = min(mod_end, seg.hold_ms)  # gated tail: skip the release fade
    out |= modulation.am_features(mono, sr, onset, tail_start, mod_end, tail_f0)
    out |= modulation.fm_features(mono, sr, onset, tail_start, mod_end, tail_f0)
    out |= modulation.rebound_features(env_t, env_db, max(seg.boundary_ms, 20.0), bpm)
    out |= stereo.stereo_features(data, sr, onset, onset + int(seg.useful_ms * sr / 1000))
    out |= keycheck.key_features(pitch.features["pitch_tail_midi"], key)
    return out


# --------------------------------------------------------------------------- workers


_STATE: dict[str, Any] = {}


def _init_worker(root: str, use_pesto: bool, scratch: str) -> None:
    """Process-pool initialiser: one thread and one numba cache per process, load PESTO once.

    librosa keeps its compiled functions in numba's cache on disk, which has no lock: processes that
    fill one cache at the same moment can leave a function of one next to the wrapper of another,
    and then every process that loads the pair crashes (D-558). So nothing is shared. numba reads
    the variable when it is imported, so this must come first; the pool starts fresh processes
    (:func:`_start_pool`), in which numba is not loaded yet.
    """
    os.environ["NUMBA_CACHE_DIR"] = tempfile.mkdtemp(dir=scratch)
    for var in THREAD_VARS:
        os.environ[var] = "1"
    _STATE["root"] = Path(root)
    _STATE["use_pesto"] = use_pesto
    if use_pesto:
        from kicklab.features.pitch import pesto_available

        _STATE["use_pesto"] = pesto_available()
    logging.getLogger("numba").setLevel(logging.WARNING)


class UnusableAudioError(ValueError):
    """The file decoded but holds no usable audio (too short, silent or non-finite)."""


# libsndfile error codes as fixed words (the message of the error carries the file path)
SF_REASONS = {1: "format", 2: "system", 3: "malformed", 4: "encoding"}


def error_label(exc: BaseException) -> str:
    """Path-free description of a failure: the exception type, plus a fixed reason for decoder errors.

    Exception messages are never stored: ``FileNotFoundError`` and the decoder's own errors quote the
    absolute file path, and the cache and the logs must not carry library paths.
    """
    name = type(exc).__name__
    reason = SF_REASONS.get(getattr(exc, "code", None)) if name == "LibsndfileError" else None
    return f"{name}:{reason}" if reason else name


def _where(exc: BaseException) -> str:
    """Module, function and line where an exception was raised (no message, no file path)."""
    tb = traceback.extract_tb(exc.__traceback__)
    if not tb:
        return "?"
    last = tb[-1]
    return f"{Path(last.filename).name}:{last.lineno} in {last.name}"


def analyze_job(job: Job) -> dict[str, Any]:
    """Load (read-only) and analyse one file; never raises (errors go into the row)."""
    import warnings

    from kicklab.audio import SR, load_audio

    start = time.perf_counter()
    row: dict[str, Any] = {"id": job.id, "hash": job.hash, "category": job.category, "error": ""}
    try:
        max_s = LOOP_MAX_S if job.category in LOOP_CATEGORIES else KICK_MAX_S
        data = load_audio(_STATE["root"] / job.relpath, max_seconds=max_s)
        if len(data) < SR // 100 or not np.isfinite(data).all() or np.abs(data).max() == 0:
            raise UnusableAudioError("empty, silent or non-finite audio")
        with warnings.catch_warnings():
            warnings.simplefilter("ignore")
            row |= analyze_signal(data, SR, job.category, job.bpm, job.key, _STATE["use_pesto"])
        row["pitch_trackers_used"] = 3 if _STATE["use_pesto"] else 2
    except Exception as exc:
        row["error"] = error_label(exc)  # type only: messages carry the library path (D-024, D-182)
        LOG.debug("analysis failed (%s) at %s", row["error"], _where(exc))
    row["seconds"] = time.perf_counter() - start
    row["feature_version"] = FEATURE_VERSION
    row["bpm_used"] = job.bpm if job.bpm is not None else np.nan
    return row


# --------------------------------------------------------------------------- cache


def load_cache(private: Path, columns: list[str] | None = None) -> pd.DataFrame:
    """Concatenate every shard (later shards win for the same id)."""
    shards = sorted(features_dir(private).glob("shard_*.parquet"))
    if not shards:
        return pd.DataFrame(columns=["id", "hash", "error"])
    if columns is None:
        frames = [pd.read_parquet(p) for p in shards]
    else:  # older shards may lack a requested column: it comes back as missing values
        import pyarrow.parquet as pq

        frames = [
            pd.read_parquet(p, columns=[c for c in columns if c in pq.read_schema(p).names]) for p in shards
        ]
    frame = pd.concat(frames, ignore_index=True)
    for col in columns or []:
        if col not in frame:
            frame[col] = np.nan
    return frame.drop_duplicates("id", keep="last").reset_index(drop=True)


def _write_shard(rows: list[dict[str, Any]], private: Path) -> Path:
    folder = features_dir(private)
    folder.mkdir(parents=True, exist_ok=True)
    frame = pd.DataFrame(rows)
    for col in frame.columns:
        if col.endswith("_arr"):
            frame[col] = frame[col].map(
                lambda a: None if a is None else np.asarray(a, dtype=np.float32).tolist()
            )
    count = len(list(folder.glob("*.parquet")))
    path = folder / f"shard_{time.strftime('%Y%m%d_%H%M%S')}_{os.getpid()}_{count:05d}.parquet"
    tmp = path.with_suffix(".tmp")
    frame.to_parquet(tmp, index=False)
    os.replace(tmp, path)
    return path


def pending_jobs(jobs: list[Job], private: Path, retry_failed: bool) -> list[Job]:
    """Jobs not in the cache yet (or failed, with ``retry_failed``).

    A cached row is reused when its id, content hash and feature version match and it was analysed
    with the job's BPM (BPM-dependent features change when a later classification finds a BPM).
    Rows from before the BPM was recorded count as analysed without a BPM.
    """
    cache = load_cache(private, columns=["id", "hash", "error", "feature_version", "bpm_used"])
    if cache.empty:
        return jobs
    ok = cache[cache["feature_version"].eq(FEATURE_VERSION)] if "feature_version" in cache else cache
    if retry_failed:
        ok = ok[ok["error"].eq("")]
    done = {
        (i, h): (None if pd.isna(b) else float(b))
        for i, h, b in zip(ok["id"], ok["hash"], ok["bpm_used"], strict=True)
    }
    return [j for j in jobs if (j.id, j.hash) not in done or done[(j.id, j.hash)] != j.bpm]


def _start_pool(workers: int, root: Path, use_pesto: bool, scratch: str) -> ProcessPoolExecutor:
    """Pool of fresh processes (never forked, on any system), each with its own folder in ``scratch``."""
    return ProcessPoolExecutor(
        max_workers=workers,
        mp_context=multiprocessing.get_context("spawn"),
        initializer=_init_worker,
        initargs=(str(root), use_pesto, scratch),
    )


def run_pool(
    jobs: Iterable[Job],
    root: Path,
    private: Path,
    workers: int,
    use_pesto: bool = True,
    on_progress: Callable[[int, int, float], None] | None = None,
) -> dict[str, float]:
    """Analyse ``jobs`` in a process pool, writing a shard every ``SHARD_ROWS`` results.

    The run is resumable: rows reach a shard (an atomic parquet file) as soon as ``SHARD_ROWS`` are
    done and again when the run ends for any reason, including an interrupt or an exception in
    ``on_progress``; ``pending_jobs`` then skips the rows that are cached. Every failed file is
    logged once with its anonymised id and a path-free error label.

    Returns run statistics (files, failures, wall seconds, files per second).
    """
    jobs = list(jobs)
    for var in THREAD_VARS:
        os.environ[var] = "1"
    start = time.perf_counter()
    buffer: list[dict[str, Any]] = []
    done = failed = 0
    try:
        with (
            tempfile.TemporaryDirectory(prefix="kicklab_numba_", ignore_cleanup_errors=True) as scratch,
            _start_pool(workers, root, use_pesto, scratch) as pool,
        ):
            queue = iter(jobs)
            running: dict[Future[dict[str, Any]], Job] = {}
            for job in queue:
                running[pool.submit(analyze_job, job)] = job
                if len(running) >= workers * 4:
                    break
            while running:
                finished, _ = wait(set(running), return_when=FIRST_COMPLETED)
                for fut in finished:
                    job = running.pop(fut)
                    try:
                        row = fut.result()
                    except BrokenProcessPool:
                        raise  # a worker died: the rows done so far are saved below, a rerun resumes
                    except Exception as exc:  # the worker could not even return a row
                        row = _error_row(job, exc)
                    buffer.append(row)
                    done += 1
                    if row["error"]:
                        failed += 1
                        LOG.warning("analysis failed for %s: %s", row["id"], row["error"])
                    nxt = next(queue, None)
                    if nxt is not None:
                        running[pool.submit(analyze_job, nxt)] = nxt
                if len(buffer) >= SHARD_ROWS:
                    _write_shard(buffer, private)
                    buffer = []
                    if on_progress:
                        on_progress(done, len(jobs), time.perf_counter() - start)
    finally:
        if buffer:
            _write_shard(buffer, private)
    wall = time.perf_counter() - start
    return {"files": done, "failed": failed, "wall_s": wall, "files_per_s": done / wall if wall else 0.0}


def _error_row(job: Job, exc: BaseException) -> dict[str, Any]:
    """Row of a job whose worker failed outside :func:`analyze_job` (type only, no message)."""
    return {
        "id": job.id,
        "hash": job.hash,
        "category": job.category,
        "error": error_label(exc),
        "seconds": 0.0,
        "feature_version": FEATURE_VERSION,
        "bpm_used": job.bpm if job.bpm is not None else np.nan,
    }
