"""Read-only audio loading for analysis (BRIEF 5): decode in memory, resample to 48 kHz.

Files are opened with ``open(path, "rb")`` only. Nothing is ever written next to the source,
no temporary copies are made, and resampling happens in memory.
"""

from __future__ import annotations

from pathlib import Path

import numpy as np
import soundfile as sf
import soxr

from kicklab.scan import fs_path

SR = 48000


def load_audio(path: Path | str, max_seconds: float | None = None, target_sr: int = SR) -> np.ndarray:
    """Decode an audio file read-only and resample it in memory.

    Parameters
    ----------
    path : Path or str
        Audio file (inside the read-only library).
    max_seconds : float, optional
        Read at most this many seconds from the start (limits I/O on long files).
    target_sr : int
        Output sample rate (48 kHz for every analysis).

    Returns
    -------
    numpy.ndarray
        Float32 array of shape ``(frames, channels)`` at ``target_sr``.
    """
    with open(fs_path(path), "rb") as fh, sf.SoundFile(fh) as snd:
        sr = int(snd.samplerate)
        frames = snd.frames if max_seconds is None else min(snd.frames, int(max_seconds * sr))
        data = snd.read(frames, dtype="float32", always_2d=True)
    return resample(data, sr, target_sr)


def resample(data: np.ndarray, sr: int, target_sr: int = SR) -> np.ndarray:
    """High-quality in-memory resampling (soxr); returns float32 ``(frames, channels)``."""
    data = np.ascontiguousarray(data, dtype=np.float32)
    if sr == target_sr or len(data) == 0:
        return data
    out = soxr.resample(data, sr, target_sr, quality="HQ")
    return np.ascontiguousarray(out.reshape(len(out), -1), dtype=np.float32)


def to_mono(data: np.ndarray) -> np.ndarray:
    """Average channels of a ``(frames, channels)`` array into float64 mono."""
    return data.astype(np.float64).mean(axis=1) if data.ndim == 2 else data.astype(np.float64)
