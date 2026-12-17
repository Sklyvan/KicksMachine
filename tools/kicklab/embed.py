"""``kicklab embed``: PANN (Cnn14) embeddings of analysed kicks, for clustering only (BRIEF 5.10).

Embeddings are never used as a fitting loss. Files are read again read-only, aligned to their
onset, mixed to mono, resampled in memory to 32 kHz and cut or zero-padded to 2 s. Results go
to ``embeddings.parquet`` in the private directory (resumable).
"""

from __future__ import annotations

import logging
import os
import time
from pathlib import Path
from typing import Any

import numpy as np
import pandas as pd

from kicklab.analyze import load_cache, select_jobs
from kicklab.config import library_root, private_dir

LOG = logging.getLogger("kicklab.embed")

PANN_SR = 32000
CLIP_S = 2.0
BATCH = 32
CHECKPOINT_EVERY = 1024
CHECKPOINT = Path.home() / "panns_data" / "Cnn14_mAP=0.431.pth"


def clip_for_embedding(data: np.ndarray, sr: int) -> np.ndarray:
    """Onset-aligned mono clip of ``CLIP_S`` seconds at 32 kHz (float32)."""
    from kicklab.audio import resample, to_mono
    from kicklab.features.segment import find_onset

    mono = to_mono(data)
    start = find_onset(mono)
    clip = resample(mono[start:, None].astype(np.float32), sr, PANN_SR)[:, 0]
    n = int(CLIP_S * PANN_SR)
    return np.pad(clip[:n], (0, max(0, n - len(clip)))).astype(np.float32)


def _load_model(threads: int) -> Any:
    import torch
    from panns_inference.models import Cnn14

    torch.set_num_threads(threads)
    model = Cnn14(
        sample_rate=PANN_SR, window_size=1024, hop_size=320, mel_bins=64, fmin=50, fmax=14000, classes_num=527
    )
    state = torch.load(CHECKPOINT, map_location="cpu", weights_only=False)
    model.load_state_dict(state["model"])
    model.eval()
    return model


def run_embed(threads: int | None = None) -> int:
    """Embed every analysed full kick not yet in the cache (the clustering uses full kicks only)."""
    import torch

    from kicklab.audio import SR, load_audio

    private = private_dir()
    root = library_root()
    if root is None or not CHECKPOINT.is_file():
        LOG.error("library root or PANN checkpoint missing (expected in ~/panns_data)")
        return 2
    feats = load_cache(private, columns=["id", "error", "category"])
    ok_ids = set(feats.loc[feats["error"].eq("") & feats["category"].eq("full_kick"), "id"])
    jobs = select_jobs(pd.read_parquet(private / "classified.parquet"))
    jobs = jobs[jobs["id"].isin(ok_ids)]
    out_path = private / "embeddings.parquet"
    done = pd.read_parquet(out_path) if out_path.is_file() else pd.DataFrame(columns=["id", "embedding"])
    jobs = jobs[~jobs["id"].isin(set(done["id"]))]
    LOG.info("%d files to embed (%d cached)", len(jobs), len(done))
    model = _load_model(threads or max(1, (os.cpu_count() or 2) - 1))
    rows: list[dict] = []
    start = time.perf_counter()
    batch_ids: list[str] = []
    batch: list[np.ndarray] = []

    def flush() -> None:
        if not batch:
            return
        with torch.inference_mode():
            emb = model(torch.from_numpy(np.stack(batch)))["embedding"].numpy()
        rows.extend(
            {"id": i, "embedding": e.astype(np.float32).tolist()} for i, e in zip(batch_ids, emb, strict=True)
        )
        batch.clear()
        batch_ids.clear()

    def save() -> None:
        frame = pd.concat([done, pd.DataFrame(rows)], ignore_index=True)
        tmp = out_path.with_suffix(".tmp")
        frame.to_parquet(tmp, index=False)
        os.replace(tmp, out_path)

    for k, job in enumerate(jobs.itertuples(index=False), start=1):
        try:
            batch.append(clip_for_embedding(load_audio(root / job.relpath, max_seconds=3.0), SR))
            batch_ids.append(job.id)
        except Exception as exc:  # skip unreadable files (they were analysed before)
            LOG.debug("embedding skipped: %s", type(exc).__name__)
        if len(batch) >= BATCH:
            flush()
        if k % CHECKPOINT_EVERY == 0:
            flush()
            save()
            LOG.info("embedded %d / %d (%.1f files/s)", k, len(jobs), k / (time.perf_counter() - start))
    flush()
    save()
    LOG.info("embed done: %d files in %.0f s", len(rows), time.perf_counter() - start)
    return 0
