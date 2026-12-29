"""How differently two kicks move (D-705): the mean difference of their half-octave levels over time, in dB.

Each band is read around its own mean, so a fixed difference in level or tone does not count, only what happens in time.
Chosen from nine measures because it separated the pairs Joan called the same from those that are different kicks.
"""

import itertools

import numpy as np

SR, SPAN, HOP, FFT = 48000, 0.4, 480, 4096


def bands(x: np.ndarray) -> np.ndarray:
    """Levels in dB, 10 ms steps by 18 half octaves from 40 Hz, 45 dB deep, mono at 48 kHz."""
    n = round(SPAN * SR)
    y = np.concatenate([np.zeros(512), x[:n], np.zeros(max(0, n - len(x)) + 1024)])
    power = np.array(
        [abs(np.fft.rfft(np.hanning(1024) * y[i : i + 1024], FFT)) ** 2 for i in range(0, n, HOP)]
    )
    f, edges = np.fft.rfftfreq(FFT, 1 / SR), 40 * 2 ** (np.arange(19) / 2)
    levels = np.stack(
        [power[:, (f >= a) & (f < b)].sum(1) for a, b in itertools.pairwise(edges)],
        1,
    )
    db = 10 * np.log10(levels + 1e-12)
    return np.maximum(db, db.max() - 45)


def movement(x: np.ndarray, y: np.ndarray) -> float:
    a, b = bands(x), bands(y)
    return float(abs((a - a.mean(0)) - (b - b.mean(0))).mean())
