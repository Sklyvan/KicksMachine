"""Kicks made in numpy, outside the engine, to see what its signal chain cannot reach.

``plain`` is a distorted sweep. The others are a control with ONE production step added (``CONTROL``
names it), so the loss above the control's belongs to that step. Nothing here imitates a file of the library.
"""

from __future__ import annotations

from collections.abc import Callable

import numpy as np
from scipy.signal import butter, fftconvolve, lfilter, sosfilt, sosfiltfilt

from kicklab.audio import SR

SECONDS = 0.4


def _time(seconds: float = SECONDS) -> np.ndarray:
    return np.arange(int(seconds * SR)) / SR


def _bell(x: np.ndarray, freq: float, gain: float, q: float) -> np.ndarray:
    a = 10 ** (gain / 40)
    w = 2 * np.pi * freq / SR
    alpha = np.sin(w) / (2 * q)
    b = np.array([1 + alpha * a, -2 * np.cos(w), 1 - alpha * a])
    den = np.array([1 + alpha / a, -2 * np.cos(w), 1 - alpha / a])
    return lfilter(b / den[0], den / den[0], x)


def _moving_band(x: np.ndarray, freq: np.ndarray, q: float) -> np.ndarray:
    """State-variable band-pass whose frequency changes per sample."""
    out = np.empty_like(x)
    s1 = s2 = 0.0
    k = 1 / q
    for i, g in enumerate(np.tan(np.pi * freq / SR)):
        v1 = (s1 + g * (x[i] - s2)) / (1 + g * (g + k))
        v2 = s2 + g * v1
        s1, s2 = 2 * v1 - s1, 2 * v2 - s2
        out[i] = k * v1
    return out


def _cut(x: np.ndarray, freq: float, kind: str) -> np.ndarray:
    return sosfilt(butter(2, freq, kind, fs=SR, output="sos"), x)


def _unit(x: np.ndarray) -> np.ndarray:
    return x / np.max(np.abs(x))


def _gate(x: np.ndarray) -> np.ndarray:
    t = np.arange(len(x)) / SR
    return x * np.clip((t[-1] - t) / 0.004, 0, 1)


def _phase(t: np.ndarray, end: float = 49.0, cents: np.ndarray | float = 0.0) -> np.ndarray:
    f = end + 330 * np.exp(-t / 0.018) + 70 * np.exp(-t / 0.07)
    return 2 * np.pi * np.cumsum(f * 2 ** (cents / 1200)) / SR


def _source(cents: np.ndarray | float = 0.0) -> np.ndarray:
    t = _time()
    return np.sin(_phase(t, cents=cents)) * np.exp(-t / 0.45)


def _drive(x: np.ndarray, gain: float = 6.0) -> np.ndarray:
    return np.tanh(gain * _unit(_bell(x, 480, 9, 1.2)))


def _finish(x: np.ndarray) -> np.ndarray:
    return _unit(_gate(np.clip(1.3 * _unit(_bell(_bell(x, 60, 4, 0.8), 2200, 4, 1.0)), -1, 1)))


def plain() -> np.ndarray:
    return _finish(_drive(_source()))


def click_layer(seed: int = 11) -> np.ndarray:
    """A short noisy transient from another source on top of the finished kick."""
    t = _time()
    noise = _cut(np.random.default_rng(seed).standard_normal(len(t)), 2500, "highpass")
    knock = np.sin(2 * np.pi * 1900 * t) * np.exp(-t / 0.003)
    return _unit(plain() + 0.4 * _unit(noise * np.exp(-t / 0.004)) + 0.5 * knock)


def reprocessed() -> np.ndarray:
    """Four more rounds of equaliser and clipper."""
    x = _drive(_source())
    for freq, gain, drive in ((900, 7, 3), (300, -8, 3), (1500, 8, 3), (650, 6, 3)):
        x = np.tanh(drive * _unit(_bell(x, freq, gain, 1.6)))
    return _finish(x)


def asymmetric() -> np.ndarray:
    """A bias before the clipper: strong even harmonics."""
    x = 6 * _unit(_bell(_source(), 480, 9, 1.2)) + 1.0
    return _finish(_cut(np.tanh(x), 20, "highpass"))


def many_bells() -> np.ndarray:
    """Fifteen narrow bells after the distortion."""
    x = _drive(_source())
    rng = np.random.default_rng(12)
    for freq in np.geomspace(180, 9000, 15):
        x = _bell(x, freq * rng.uniform(0.93, 1.07), rng.uniform(6, 13) * rng.choice([1, 1, -1]), 7)
    return _finish(x)


def reverb_gate(seed: int = 13) -> np.ndarray:
    """A noisy room added after the distortion, cut hard with the kick."""
    t = _time(0.6)
    room = np.random.default_rng(seed).standard_normal(len(t)) * np.exp(-t / 0.12)
    dry = _drive(_source())
    wet = _cut(fftconvolve(dry, room)[: len(dry)], 180, "highpass")
    return _finish(_unit(dry) + 0.7 * _unit(wet))


def growl() -> np.ndarray:
    """A resonant band that moves between 300 and 900 Hz, 7 times a second."""
    x = _drive(_source())
    return _finish(x + 2.5 * _moving_band(x, 300 * 3 ** (0.5 - 0.5 * np.cos(2 * np.pi * 7 * _time())), 4))


def falling_filter() -> np.ndarray:
    """A resonant band that falls from 3 kHz to 250 Hz within the kick."""
    x = _drive(_source())
    return _finish(x + 3 * _moving_band(x, 250 + 2750 * np.exp(-_time() / 0.06), 3))


def level_wobble() -> np.ndarray:
    """Level moving by 6 dB, 7 times a second."""
    return _unit(plain() * 10 ** (-0.15 * (1 - np.cos(2 * np.pi * 7 * _time()))))


def pitch_wobble() -> np.ndarray:
    """Rough tail: 13 Hz, plus and minus 130 cents."""
    t = _time()
    return _finish(_drive(_source(130 * np.sin(2 * np.pi * 13 * t) * np.clip(t / 0.1, 0, 1))))


def _saws(*cents: float) -> np.ndarray:
    t = _time()
    saws = sum(2 * ((_phase(t, cents=c) / (2 * np.pi)) % 1) - 1 for c in cents)
    return _finish(_drive(saws * np.exp(-t / 0.45)))


def saw() -> np.ndarray:
    """The plain kick from a saw instead of a sine."""
    return _saws(0)


def detuned() -> np.ndarray:
    """Three saws 18 cents apart into the clipper."""
    return _saws(-18, 0, 18)


def squashed() -> np.ndarray:
    """Three bands, each pushed up towards an even level."""
    x = _drive(_source())
    low, high = _cut(x, 180, "lowpass"), _cut(x, 2500, "highpass")
    smooth = butter(2, 25, "lowpass", fs=SR, output="sos")
    out = np.zeros_like(x)
    for band in (low, x - low - high, high):
        env = np.sqrt(np.maximum(sosfiltfilt(smooth, band * band), 0))
        env = np.maximum(env / np.max(env), 10 ** (-30 / 20))
        out += band * env**-0.7
    return _finish(out)


def sub_knock() -> np.ndarray:
    """The mids are 22 dB down for the first 30 ms and then jump in."""
    x = _drive(_source())
    low = _cut(x, 160, "lowpass")
    return _finish(low + (x - low) * np.clip((_time() - 0.03) / 0.002, 0.08, 1))


def _dense(phase: np.ndarray) -> np.ndarray:
    saw = 2 * ((phase / (2 * np.pi)) % 1) - 1
    return _cut(np.clip(8 * _unit(_bell(saw, 600, 10, 1.2)), -1, 1), 150, "highpass")


def _zaag(crunch: np.ndarray, cents: np.ndarray | float = 0.0) -> np.ndarray:
    """Steady sub, 90 ms of dense punch and a crunch layer with the given level, into one clipper.

    Only the punch sweeps. The crunch is ``cents`` above the note, by default exactly on it.
    """
    t = _time()
    steady = 2 * np.pi * 49 * t
    punch = _bell(_dense(_phase(t)), 1100, 5, 1.5) * np.clip((0.095 - t) / 0.015, 0, 1)
    phase = 2 * np.pi * np.cumsum(49 * 2 ** (np.broadcast_to(cents, t.shape) / 1200)) / SR
    layers = 0.8 * np.sin(steady) + 0.7 * punch + 0.8 * crunch * _bell(_dense(phase), 2000, 6, 1.5)
    return _unit(_gate(np.clip(1.6 * layers, -1, 1)))


def zaag_even() -> np.ndarray:
    """The crunch comes in within 60 ms after the punch, then stays level."""
    return _zaag(np.clip((_time() - 0.05) / 0.06, 0, 1))


def zaag_swell() -> np.ndarray:
    """The same kick, but the crunch swells from the dip to the end."""
    return _zaag(np.clip((_time() - 0.08) / 0.27, 0, 1) ** 1.5)


def zaag_drift() -> np.ndarray:
    """The same kick, but the crunch slides down onto the note, so its pattern keeps moving."""
    return _zaag(np.clip((_time() - 0.05) / 0.06, 0, 1), 60 * np.exp(-_time() / 0.2))


def uptempo() -> np.ndarray:
    """An Uptempo kick on note 29, 390 ms long, built as the private references measure (D-589).

    A saturated sub from start to end, 95 ms of mid-heavy punch, then a hollow with everything above 1 kHz
    38 dB below the punch while the sub stays full, and a crunch that is back from 210 ms to the end.
    """
    t = _time(0.39)
    note = 440 * 2 ** ((29 - 69) / 12)
    punch = _bell(_dense(_phase(t, note)), 700, 6, 1.0) * np.clip((0.105 - t) / 0.02, 0, 1)
    crunch = _bell(_dense(2 * np.pi * note * t), 2000, 6, 1.5)
    level = np.maximum(np.clip((t - 0.19) / 0.02, 0, 1), 0.014)
    sub = np.tanh(2 * np.sin(2 * np.pi * note * t))
    return _unit(_gate(np.clip(1.2 * (0.8 * sub + 0.7 * punch + 1.0 * level * crunch), -1, 1)))


KICKS: dict[str, Callable[[], np.ndarray]] = {
    f.__name__: f
    for f in (
        plain,
        click_layer,
        reprocessed,
        asymmetric,
        many_bells,
        reverb_gate,
        saw,
        detuned,
        squashed,
        level_wobble,
        pitch_wobble,
        growl,
        falling_filter,
        sub_knock,
        zaag_even,
        zaag_swell,
        zaag_drift,
        uptempo,
    )
}


CONTROL = {name: "plain" for name in KICKS if name not in ("plain", "saw", "zaag_even", "uptempo")}
CONTROL.update({"detuned": "saw", "zaag_swell": "zaag_even", "zaag_drift": "zaag_even"})
RANDOM = {"click_layer": click_layer, "reverb_gate": reverb_gate}  # these hold noise and take a seed


def make_all() -> dict[str, np.ndarray]:
    """Every kick by name, the plain one first."""
    return {name: make() for name, make in KICKS.items()}
