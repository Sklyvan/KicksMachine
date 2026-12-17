"""Key consistency: tail fundamental versus the key token in the name (BRIEF 5.9)."""

from __future__ import annotations

import re

import numpy as np

_NOTE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
_KEY = re.compile(r"^([A-G])([#b]?)(m|M)?(-?\d)?$")
MATCH_CENTS = 50.0


def key_pitch_class(key: str | None) -> tuple[int | None, int | None]:
    """Pitch class (0 = C) and optional octave of a key token such as ``F#``, ``Am`` or ``G#2``."""
    if not key:
        return None, None
    m = _KEY.match(key.strip())
    if not m:
        return None, None
    pc = (_NOTE[m.group(1)] + {"#": 1, "b": -1, "": 0}[m.group(2)]) % 12
    return pc, int(m.group(4)) if m.group(4) else None


def key_features(tail_midi: float, key: str | None) -> dict[str, float]:
    """Deviation in cents of the tail pitch from the key root (folded to -600..600), match flag.

    A tail on the fifth of the key is also common, so the deviation to the nearest of root and
    fifth is reported as well.
    """
    nan = float("nan")
    out = {
        "key_dev_cents": nan,
        "key_match": nan,
        "key_dev_root_or_fifth_cents": nan,
        "key_octave_match": nan,
    }
    pc, octave = key_pitch_class(key)
    if pc is None or not np.isfinite(tail_midi):
        return out

    def fold(target_pc: int) -> float:
        return float(((tail_midi - target_pc) * 100 + 600) % 1200 - 600)

    dev = fold(pc)
    dev5 = min((fold(pc), fold((pc + 7) % 12)), key=abs)
    out.update(key_dev_cents=dev, key_match=float(abs(dev) <= MATCH_CENTS), key_dev_root_or_fifth_cents=dev5)
    if octave is not None:
        out["key_octave_match"] = float(round((tail_midi - dev / 100) / 12) - 1 == octave)
    return out
