"""Kick extraction from synthetic mixes: a known kick on every beat under random leads and noise."""

from __future__ import annotations

import numpy as np
import pytest

from kicklab import mixextract as mx
from kicklab.features import segment
from kicklab.features.pitch import hz_to_midi, track_pitch
from kicklab.tests.synth import SR, KickSpec, make_kick

BPM = 150.0
KICK = KickSpec(
    wave="tanh", f_start=400, f_end=55, tau_ms=25, hold_ms=230, release_ms=120, length_ms=390, lead_ms=0
)


def _lead(rng: np.random.Generator, n: int) -> np.ndarray:
    """A detuned saw-like lead note at a random pitch (not locked to the kick)."""
    t = np.arange(n) / SR
    f = rng.uniform(220, 880)
    tone = sum(np.sin(2 * np.pi * f * h * t + rng.uniform(0, 6.3)) / h for h in range(1, 9))
    env = np.minimum(1.0, np.minimum(t / 0.01, (t[-1] - t) / 0.02 + 1e-9))
    return tone * env


def _fall_ms(env_db: np.ndarray, hi: float = -6.0, lo: float = -18.0) -> float:
    """Time (5 ms frames) for the envelope to fall from ``hi`` to ``lo`` dB after its peak."""
    k = int(np.argmax(env_db))
    after = env_db[k:]
    a = k + int(np.argmax(after < hi))
    b = k + int(np.argmax(after < lo))
    return (b - a) * 5.0


def synthetic_mix(
    seed: int = 0, drop_beats: int = 64, intro_beats: int = 16, lead_db: float = -6.0, notes: tuple = (55.0,)
) -> np.ndarray:
    """Intro (leads only), then a drop with the kick on every beat, leads and noise throughout."""
    rng = np.random.default_rng(seed)
    beat = round(60.0 / BPM * SR)
    n = (intro_beats + drop_beats + 2) * beat
    x = np.zeros(n)
    for k in range(drop_beats):
        f_end = notes[(k // 8) % len(notes)]
        kick = make_kick(KickSpec(**{**KICK.__dict__, "f_end": f_end}))
        start = (intro_beats + k) * beat
        x[start : start + len(kick)] += kick[: n - start]
    peak = np.abs(x).max()
    pos = 0
    while pos < n:  # leads at random times and lengths
        dur = int(rng.uniform(0.15, 0.6) * SR)
        note = _lead(rng, min(dur, n - pos))
        x[pos : pos + len(note)] += note / np.abs(note).max() * peak * 10 ** (lead_db / 20)
        pos += int(rng.uniform(0.1, 0.5) * SR)
    x += rng.normal(0, peak * 10 ** (-30 / 20), n)
    return x


def test_tempo_and_drop_found() -> None:
    x = synthetic_mix()
    drops, period = mx.find_drops(x, (130, 175))
    assert 60 * SR / period == pytest.approx(BPM, abs=0.5)
    assert len(drops) == 1 and len(drops[0]) >= 56  # no hits in the intro


def test_average_recovers_tail_pitch_and_decay() -> None:
    x = synthetic_mix()
    ests = mx.extract_track(x, (130, 175))
    assert len(ests) == 1
    est = ests[0]
    assert est.n_hits >= 56
    clean = make_kick(KICK)
    # tail pitch within 20 cents of the known 55 Hz
    seg = segment.segment(est.average.astype(np.float64), SR)
    pitch = track_pitch(est.average.astype(np.float64), SR, seg.onset, len(est.average), seg.tok_ms, 120.0)
    assert abs(pitch.features["pitch_tail_midi"] - hz_to_midi(55.0)) < 0.2
    # decay: hold within 15 ms, level within 1.5 dB during the hold, and the -6 to -18 dB release
    # time within 15 percent (the window ends at the next beat, so the segmenter's release slope
    # is not comparable: the residual floor keeps the end above -60 dB)
    ref = segment.segment(clean, SR)
    assert abs(seg.hold_ms - ref.hold_ms) < 15
    w = SR // 200
    e_avg = segment.frame_rms_db(est.average[seg.onset :].astype(np.float64), w, w)
    e_ref = segment.frame_rms_db(clean[ref.onset :], w, w)
    n = min(len(e_avg), len(e_ref))
    e_avg, e_ref = e_avg[:n] - e_avg.max(), e_ref[:n] - e_ref.max()
    hold = (np.arange(n) > 0) & (np.arange(n) * 5.0 < ref.hold_ms - 10)
    assert np.max(np.abs(e_avg[hold] - e_ref[hold])) < 1.5
    assert _fall_ms(e_avg) == pytest.approx(_fall_ms(e_ref), rel=0.15)
    # leads and noise are attenuated by averaging: single hits are much dirtier than the average
    assert est.residual_db > -15 and est.average_residual_db < est.residual_db - 15


def test_hits_are_grouped_by_tail_note() -> None:
    x = synthetic_mix(notes=(55.0, 65.4), drop_beats=96)
    ests = mx.extract_track(x, (130, 175))
    found = sorted({round(e.note_midi) for e in ests})
    assert found == [round(float(hz_to_midi(55.0))), round(float(hz_to_midi(65.4)))]
    assert sum(e.n_hits for e in ests) >= 80


def test_finish_fades_previous_tail() -> None:
    win = np.ones(2000)
    out = mx.finish(win, onset=600, length=1000)
    assert out[0] == 0.0  # the part before the onset (minus the fade) is removed
    assert out[int(mx.PRE_MS * SR / 1000) + 5] == pytest.approx(1.0) and out[-1] < 0.01
