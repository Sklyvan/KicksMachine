"""Synthetic kicks with known parameters for feature-extractor tests (no real audio)."""

from __future__ import annotations

from dataclasses import dataclass

import numpy as np

SR = 48000


@dataclass
class KickSpec:
    """Parameters of a synthetic kick (pitch in Hz, times in ms)."""

    f_start: float = 400.0
    f_end: float = 50.0
    tau_ms: float = 20.0
    curvature: float = 1.0
    wave: str = "sine"  # sine, saw, square, tanh
    drive: float = 4.0
    length_ms: float = 600.0
    hold_ms: float = 300.0
    release_ms: float = 150.0
    lead_ms: float = 10.0
    am_rate: float = 0.0
    am_depth_db: float = 0.0
    fm_rate: float = 0.0
    fm_depth_cents: float = 0.0
    retrigger_ms: float = 0.0
    retrigger_level: float = 0.0
    click: bool = True
    seed: int = 0


def pitch_curve(spec: KickSpec, t: np.ndarray) -> np.ndarray:
    """Pitch in Hz at times ``t`` (s) after the onset: stretched exponential in semitones."""
    m_end = 12 * np.log2(spec.f_end / 440.0)
    drop = 12 * np.log2(spec.f_start / spec.f_end)
    semis = m_end + drop * np.exp(-((np.maximum(t, 0) * 1000 / spec.tau_ms) ** spec.curvature))
    if spec.fm_rate > 0:
        semis = semis + spec.fm_depth_cents / 100.0 * np.sin(2 * np.pi * spec.fm_rate * t)
    return 440.0 * 2 ** (semis / 12)


def amp_env(spec: KickSpec, t: np.ndarray) -> np.ndarray:
    """Attack 0.5 ms, hold, then a linear-in-dB release of 60 dB over ``release_ms``."""
    ms = t * 1000
    att = np.clip(ms / 0.5, 0, 1)
    rel = np.where(ms <= spec.hold_ms, 0.0, -60.0 * (ms - spec.hold_ms) / max(spec.release_ms, 1e-3))
    env = att * 10 ** (rel / 20)
    env[ms > spec.hold_ms + spec.release_ms] = 0.0
    if spec.am_rate > 0:
        env = env * 10 ** (spec.am_depth_db / 2 * np.sin(2 * np.pi * spec.am_rate * t) / 20)
    return env


def bandlimited(phase: np.ndarray, freq: np.ndarray, odd_only: bool, nyquist: float = 20000.0) -> np.ndarray:
    """Additive saw (all harmonics, 1/h) or square (odd harmonics, 1/h) without aliasing."""
    out = np.zeros_like(phase)
    for h in range(1, int(nyquist / max(freq.min(), 1.0)) + 1):
        if odd_only and h % 2 == 0:
            continue
        out += np.where(h * freq < nyquist, np.sin(h * phase) / h, 0.0)
    return out / np.abs(out).max()


def make_kick(spec: KickSpec) -> np.ndarray:
    """Render a mono kick at 48 kHz with ``lead_ms`` of silence before the onset."""
    n = int(spec.length_ms * SR / 1000)
    t = np.arange(n) / SR
    phase = 2 * np.pi * np.cumsum(pitch_curve(spec, t)) / SR
    if spec.wave in {"saw", "square"}:
        osc = bandlimited(phase, pitch_curve(spec, t), odd_only=spec.wave == "square")
    elif spec.wave == "tanh":
        osc = np.tanh(spec.drive * np.sin(phase)) / np.tanh(spec.drive)
    else:
        osc = np.sin(phase)
    y = 0.8 * osc * amp_env(spec, t)
    if spec.click:
        rng = np.random.default_rng(spec.seed)
        y[: int(0.003 * SR)] += 0.3 * rng.standard_normal(int(0.003 * SR)) * np.hanning(int(0.003 * SR))
    if spec.retrigger_ms > 0:
        k = int(spec.retrigger_ms * SR / 1000)
        burst = make_kick(
            KickSpec(
                f_start=spec.f_start,
                f_end=spec.f_end,
                tau_ms=spec.tau_ms,
                hold_ms=40,
                release_ms=40,
                length_ms=100,
                lead_ms=0,
                click=True,
                seed=spec.seed + 1,
            )
        )
        y[k : k + len(burst)] += spec.retrigger_level * burst[: max(0, n - k)]
    return np.concatenate([np.zeros(int(spec.lead_ms * SR / 1000)), y])
