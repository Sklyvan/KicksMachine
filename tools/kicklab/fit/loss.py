"""How far a render sounds from one reference kick, in dB.

Both signals start at their onset and get the same K-weighted energy. Then four things are compared:
log spectra at three resolutions, in bands of a twelfth of an octave (single bins in the bass), mel
bands at two, the level envelope, and the level of the mids in steps of 20 ms (a hollow after the
punch). Every term is a weighted
sum of absolute differences in dB, divided by the weight of the cells that are audible in the
reference. So kicks with much and with little content are on one scale, and what a render adds where
the reference is silent counts in full.

A fifth term compares how alike the mids of the tail are after 1, 2, 3, 5 and 7 sub cycles (D-561).
A crunch that slides against the sub sounds dirty, one that repeats exactly sounds like a simple
wave, and the spectra show little of either. So the whole curve of the reference is matched, from
both sides.

The shortest window only counts in the attack. It is shorter than a cycle of the sub, so in the tail it
follows the waveform inside each cycle, whose phase nobody hears (D-562).

The signals are mono: stereo width is not compared.
"""

from __future__ import annotations

import functools

import numpy as np
import pyloudnorm as pyln
from scipy.signal import butter, lfilter, sosfilt

from kicklab.audio import SR

WORST = 1000.0  # a render that is silent, too short or not finite
FFTS = (256, 1024, 4096)
MEL = {1024: 40, 4096: 80}  # FFT size to number of bands
FLOOR_DB = 50.0  # below the loudest cell of the reference
ENVELOPE_FLOOR_DB = 50.0
MAX_SECONDS = 2.5
TAIL_SECONDS = 0.1  # compared silence after the reference, so a render that is too long is heard
ATTACK_SECONDS = 0.03
SHORT_WINDOW_SECONDS = 0.04  # the 256 point window is compared up to here
PRE_ROLL = 96  # samples kept before the onset, 2 ms
WEIGHTS = {"stft": 0.5, "mel": 0.35, "envelope": 0.15, "mids": 0.3}
# focus: (weight of the first 30 ms, weight above BODY_HZ)
FOCUS = {"all": (3.0, 1.0), "attack": (8.0, 1.0), "body": (1.0, 0.1)}
BODY_HZ = 250.0

MIDS_SECONDS = 0.02  # one cycle of the sub, so the level does not follow its waveform
_LEVELS = {"envelope": 0.0025, "mids": MIDS_SECONDS}  # terms that are one level per step of time
CYCLE_WEIGHT = 8.0  # dB for a mean difference of 1 between the two curves
CYCLE_BAND = (250.0, 8000.0)
CYCLE_STEPS = (1, 2, 3, 5, 7)
CYCLE_SPAN = (0.13, 0.385)  # seconds after the onset
CYCLE_LAG = 0.015  # the best lag is searched within this share of the period

# The attack on other notes (D-588): the level of three bands in two windows after the onset.
ATTACK_BANDS = ((150.0, 1000.0), (1000.0, 5000.0), (5000.0, 16000.0))
ATTACK_WINDOWS = ((0.0, 0.01), (0.01, 0.05))
ATTACK_FLOOR_DB = -50.0  # of the energy of the whole kick

PARTS = {"attack": (0.0, 0.03), "punch": (0.03, 0.12), "tail": (0.12, np.inf)}
BANDS = {"low": (0.0, 150.0), "mid": (150.0, 2000.0), "high": (2000.0, np.inf)}


@functools.lru_cache(maxsize=1)
def _k_filters() -> list[tuple[np.ndarray, np.ndarray]]:
    return [(f.b, f.a) for f in pyln.Meter(SR)._filters.values()]


@functools.lru_cache(maxsize=1)
def _attack_filters() -> list[np.ndarray]:
    return [butter(2, band, "bandpass", fs=SR, output="sos") for band in ATTACK_BANDS]


def attack_levels(x: np.ndarray) -> np.ndarray:
    """Energy per band and window of the attack, in dB of the energy of the whole kick."""
    x = np.asarray(x, dtype=np.float64)
    start = onset(x)
    x = np.concatenate([np.zeros(max(0, -start)), x[max(0, start) :]])
    levels = []
    for sos in _attack_filters():
        band = np.square(sosfilt(sos, x))
        levels += [np.sum(band[round(a * SR) : round(b * SR)]) for a, b in ATTACK_WINDOWS]
    return np.maximum(10 * np.log10(np.array(levels) / np.sum(x * x) + 1e-30), ATTACK_FLOOR_DB)


@functools.lru_cache(maxsize=1)
def _cycle_filter() -> np.ndarray:
    return butter(2, CYCLE_BAND, "bandpass", fs=SR, output="sos")


def _k_energy(x: np.ndarray) -> float:
    for b, a in _k_filters():
        x = lfilter(b, a, x)
    return float(np.sqrt(np.sum(x * x)))


def onset(x: np.ndarray) -> int:
    """First sample whose next millisecond reaches a tenth of the loudest millisecond (RMS).

    Energy and not peak, so a quiet click or noise before the kick does not move the alignment. The
    result is negative when the kick starts at once: the silence before it is counted as if it were there.
    """
    n = SR // 1000
    energy = np.cumsum(np.concatenate([np.zeros(n + 1), np.square(x, dtype=np.float64), np.zeros(n)]))
    ms = energy[n:] - energy[:-n]
    return int(np.argmax(ms > 0.01 * ms.max())) - n


@functools.lru_cache(maxsize=8)
def _window(n: int) -> np.ndarray:
    return np.hanning(n + 1)[:-1].astype(np.float32)


def _spectrum(x: np.ndarray, n: int, hop: int) -> np.ndarray:
    """Magnitudes ``(frames, bins)``; frame ``i`` is centred on sample ``i * hop``."""
    padded = np.concatenate([np.zeros(n // 2, np.float32), x, np.zeros(n // 2, np.float32)])
    frames = np.lib.stride_tricks.sliding_window_view(padded, n)[::hop]
    return np.abs(np.fft.rfft(frames * _window(n), axis=1)).astype(np.float32)


def _triangles(n: int, edges: np.ndarray) -> np.ndarray:
    """Triangular filters ``(bins, bands)``; one narrower than a bin takes the nearest bin."""
    f = np.fft.rfftfreq(n, 1 / SR)[:, None]
    up = (f - edges[:-2]) / (edges[1:-1] - edges[:-2])
    down = (edges[2:] - f) / (edges[2:] - edges[1:-1])
    bank = np.maximum(0, np.minimum(up, down))
    for band in np.flatnonzero(bank.sum(axis=0) == 0):
        bank[np.argmin(np.abs(f[:, 0] - edges[band + 1])), band] = 1
    return (bank / bank.sum(axis=0)).astype(np.float32)


@functools.lru_cache(maxsize=8)
def _mel(n: int, bands: int) -> np.ndarray:
    return _triangles(
        n, 700 * (10 ** (np.linspace(0, 2595 * np.log10(1 + 20000 / 700), bands + 2) / 2595) - 1)
    )


@functools.lru_cache(maxsize=8)
def _fine(n: int) -> tuple[np.ndarray, np.ndarray]:
    """Bands of a twelfth of an octave from 25 Hz to 20 kHz, never narrower than a bin, and their centres."""
    edges = [25.0]
    while edges[-1] < 20000:
        edges.append(max(edges[-1] * 2 ** (1 / 12), edges[-1] + SR / n))
    return _triangles(n, np.array(edges)), np.array(edges[1:-1])


def _mel_centres(bands: int) -> np.ndarray:
    return 700 * (10 ** (np.linspace(0, 2595 * np.log10(1 + 20000 / 700), bands + 2)[1:-1] / 2595) - 1)


def _db(x: np.ndarray) -> np.ndarray:
    return 20 * np.log10(np.maximum(x, 1e-9))


def _envelope(x: np.ndarray) -> np.ndarray:
    """RMS in 5 ms windows every 2.5 ms."""
    half = int(0.0025 * SR)
    energy = np.add.reduceat(x * x, np.arange(0, len(x), half))
    return np.sqrt((energy[:-1] + energy[1:]) / (2 * half))


class ReferenceLoss:
    """The distance of renders from one reference; call it with a mono render at 48 kHz."""

    def __init__(self, reference: np.ndarray, note: float | None = None) -> None:
        """``note`` is the MIDI note of the sub, with cents as the fraction; default: estimated."""
        reference = np.asarray(reference, dtype=np.float64)
        if len(reference) == 0 or not np.isfinite(reference).all() or np.max(np.abs(reference)) < 1e-6:
            raise ValueError("the reference is silent or not finite")
        start = onset(reference)
        level = np.abs(reference)
        end = len(reference) - int(np.argmax(level[::-1] > 10 ** (-55 / 20) * level.max()))
        self.seconds = min((end - start) / SR, MAX_SECONDS)
        cut = self.seconds >= MAX_SECONDS - 0.01  # a longer reference has no silence after it
        self.length = int((self.seconds + (0.0 if cut else TAIL_SECONDS)) * SR)
        self.reference = self._prepare(reference)
        if note is None:
            semitones, cents = estimate_note(reference)
            note = semitones + cents / 100
        self._period = SR / (440 * 2 ** ((note - 69) / 12))
        self._cycles_ref = self._cycle_similarity(self.reference)
        cells = self._cells(self.reference)
        self._floors = {
            k: v.max() - (ENVELOPE_FLOOR_DB if k in _LEVELS else FLOOR_DB) for k, v in cells.items()
        }
        self._cells_ref = self._clip(cells)
        self._weights = {focus: self._make_weights(*spec) for focus, spec in FOCUS.items()}
        self._ref_attack = attack_levels(reference)
        self._ref_parts = _db(_spectrum(self.reference, 1024, 128) @ _mel(1024, 40))

    def _prepare(self, x: np.ndarray) -> np.ndarray:
        # Keep a short run-up, silent when the signal has none, so both signals line up the same way.
        start = onset(x)
        x = np.concatenate([np.zeros(max(0, PRE_ROLL - start)), x[max(0, start - PRE_ROLL) :]])[: self.length]
        x = np.concatenate([x, np.zeros(self.length - len(x))])
        return (x / _k_energy(x)).astype(np.float32)

    def _cells(self, x: np.ndarray) -> dict[str, np.ndarray]:
        out: dict[str, np.ndarray] = {}
        for n in FFTS:
            mag = _spectrum(x, n, n // 4 if n < 4096 else n // 8)
            out[f"stft{n}"] = _db(mag @ _fine(n)[0])
            if n in MEL:
                out[f"mel{n}"] = _db(mag @ _mel(n, MEL[n]))
        out["envelope"] = _db(_envelope(x))
        mids = sosfilt(_cycle_filter(), x)
        step = int(MIDS_SECONDS * SR)
        out["mids"] = _db(np.sqrt(np.add.reduceat(mids * mids, np.arange(0, len(x), step)) / step))
        return out

    def _clip(self, cells: dict[str, np.ndarray]) -> dict[str, np.ndarray]:
        return {k: np.maximum(v, self._floors[k]) for k, v in cells.items()}

    def _make_weights(self, attack: float, high: float) -> dict[str, np.ndarray]:
        out = {}
        for name, cells in self._cells_ref.items():
            if name in _LEVELS:
                times = np.arange(len(cells)) * _LEVELS[name]
                freq = np.ones(1)
            else:
                n = int(name.removeprefix("stft").removeprefix("mel"))
                times = np.arange(len(cells)) * (n // 4 if n < 4096 else n // 8) / SR
                if name.startswith("stft"):
                    f = _fine(n)[1]
                    freq = np.gradient(f) / (f + 200)  # about the same weight per octave
                else:
                    f = _mel_centres(cells.shape[1])
                    freq = np.ones(len(f))
                freq = freq * np.where(f > BODY_HZ, high, 1.0)
            time = np.where(times < ATTACK_SECONDS, attack, 1.0)
            weight = time if name in _LEVELS else time[:, None] * freq
            weight = np.broadcast_to(weight, cells.shape)
            if name == f"stft{FFTS[0]}":
                weight = weight * (times < SHORT_WINDOW_SECONDS)[:, None]
            audible = cells > self._floors[name]
            out[name] = (weight / np.sum(weight * audible)).astype(np.float32)
        return out

    def _usable(self, render: np.ndarray) -> bool:
        return len(render) > SR // 100 and bool(np.isfinite(render).all()) and np.max(np.abs(render)) > 1e-6

    def _cycle_similarity(self, x: np.ndarray) -> np.ndarray:
        """Mean correlation of the mids with themselves after each of ``CYCLE_STEPS``; NaN if too short."""
        end = min(CYCLE_SPAN[1], self.seconds - 0.005)
        period, slack = round(self._period), max(1, round(CYCLE_LAG * self._period))
        first, last = int(CYCLE_SPAN[0] * SR), int(end * SR)
        mids = sosfilt(_cycle_filter(), x)
        out = np.full(len(CYCLE_STEPS), np.nan)
        for i, step in enumerate(CYCLE_STEPS):
            found = []
            for start in range(first, last - (step + 1) * period - slack + 1, period):
                one = mids[start : start + period]
                later = start + step * period
                lags = np.lib.stride_tricks.sliding_window_view(
                    mids[later - slack : later + period + slack], period
                )
                power = np.sum(one * one) * np.sum(lags * lags, axis=1)
                found.append(float(np.max(lags @ one / np.sqrt(power + 1e-30))))
            if found:
                out[i] = np.mean(found)
        return out

    def cycle_similarity(self, render: np.ndarray) -> list[float | None]:
        """How alike the mids of a render's tail are after 1, 2, 3, 5 and 7 sub cycles, up to 1."""
        curve = self._cycle_similarity(self._prepare(np.asarray(render, dtype=np.float64)))
        return [None if np.isnan(v) else round(float(v), 3) for v in curve]

    def terms(self, render: np.ndarray, focus: str = "all") -> dict[str, float]:
        """The unweighted terms: ``stft``, ``mel``, ``envelope`` and ``mids`` in dB, ``cycles`` 0 to 2."""
        x = self._prepare(np.asarray(render, dtype=np.float64))
        cells = self._clip(self._cells(x))
        weights = self._weights[focus]
        term = {k: float(np.sum(weights[k] * np.abs(v - self._cells_ref[k]))) for k, v in cells.items()}
        cycles = 0.0
        if not np.isnan(self._cycles_ref[0]):
            cycles = float(np.nanmean(np.abs(self._cycle_similarity(x) - self._cycles_ref)))
        return {
            "stft": float(np.mean([term[f"stft{n}"] for n in FFTS])),
            "mel": float(np.mean([term[f"mel{n}"] for n in MEL])),
            "envelope": term["envelope"],
            "mids": term["mids"],
            "cycles": cycles,
        }

    def __call__(self, render: np.ndarray, focus: str = "all") -> float:
        render = np.asarray(render, dtype=np.float64)
        if not self._usable(render):
            return WORST
        term = self.terms(render, focus)
        return sum(weight * term[name] for name, weight in WEIGHTS.items()) + CYCLE_WEIGHT * term["cycles"]

    def attack(self, render: np.ndarray) -> float:
        """Mean difference of the six :func:`attack_levels` to the reference in dB, for any played note."""
        if not self._usable(np.asarray(render)):
            return -ATTACK_FLOOR_DB
        return float(np.mean(np.abs(attack_levels(render) - self._ref_attack)))

    def parts(self, render: np.ndarray) -> dict[str, dict[str, float]]:
        """Mean difference per part of the kick and band, in dB: absolute, and render minus reference.

        The median difference of all cells is taken out first, or a boost in one band would show as a
        cut in all the others.
        """
        ren = _db(_spectrum(self._prepare(np.asarray(render, dtype=np.float64)), 1024, 128) @ _mel(1024, 40))
        floor = self._ref_parts.max() - FLOOR_DB
        ref, ren = np.maximum(self._ref_parts, floor), np.maximum(ren, floor)
        times = np.arange(len(ref)) * 128 / SR
        centres = _mel_centres(40)
        audible = (ref > floor) | (ren > floor)
        both = (ref > floor) & (ren > floor)
        ren = np.maximum(ren - (np.median((ren - ref)[both]) if both.any() else 0.0), floor)
        out = {}
        for part, (t0, t1) in PARTS.items():
            for band, (f0, f1) in BANDS.items():
                rows = (times >= t0) & (times < t1)
                cols = (centres >= f0) & (centres < f1)
                mask = audible & rows[:, None] & cols
                diff = (ren - ref)[mask]
                out[f"{part}/{band}"] = {
                    "abs_db": round(float(np.mean(np.abs(diff))), 2) if len(diff) else 0.0,
                    "signed_db": round(float(np.mean(diff)), 2) if len(diff) else 0.0,
                }
        return out


def estimate_note(x: np.ndarray) -> tuple[int, float]:
    """MIDI note and cents of the lowest strong partial in the second half of the kick.

    "Strong" is within 14 dB of the strongest partial below 400 Hz. A tail without its fundamental
    reads an octave or more too high: give the note by hand then.
    """
    x = np.asarray(x, dtype=np.float64)
    level = np.abs(x)
    end = len(x) - int(np.argmax(level[::-1] > 0.05 * level.max()))
    start = max(0, onset(x))
    seg = x[start + int(0.45 * (end - start)) : end]
    size = 1 << 18
    mag = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), size))
    f = np.fft.rfftfreq(size, 1 / SR)
    lo, hi = np.searchsorted(f, [28.0, 400.0])
    band = mag[lo:hi]
    peaks = np.flatnonzero((band[1:-1] >= band[:-2]) & (band[1:-1] > band[2:])) + 1
    strong = peaks[band[peaks] > 10 ** (-14 / 20) * band.max()]
    freq = f[lo + (strong[0] if len(strong) else int(np.argmax(band)))]
    exact = 69 + 12 * np.log2(freq / 440)
    note = round(exact)
    return int(note), float(100 * (exact - note))
