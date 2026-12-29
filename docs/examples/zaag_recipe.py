"""The Zaag kick of docs/KICK_KNOWLEDGE.md in plain Python: no samples, none of the plugin's code.

python docs/examples/zaag_recipe.py OUT.wav [MIDI_NOTE]

Compared with the plugin's own Zaag 02 on note 32 (six bands, steps of 30 ms) it is 2.2 dB off on
average, where Zaag 01 is 7.0 dB off. It is made to be read and changed, not to replace the plugin.
"""

import sys

import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, lfilter, resample_poly, sosfilt

RATE = 48000
OVERSAMPLING = 8  # hard clipping makes overtones far above the audible range
FS = RATE * OVERSAMPLING
LENGTH_S = 0.4
T = np.arange(int(LENGTH_S * FS)) / FS
MS = T * 1e3


def db(value):
    return 10 ** (value / 20)


def bell(x, freq, gain, q):
    amp, w = db(gain / 2), 2 * np.pi * freq / FS
    alpha, cos = np.sin(w) / (2 * q), np.cos(w)
    b = np.array([1 + alpha * amp, -2 * cos, 1 - alpha * amp])
    a = np.array([1 + alpha / amp, -2 * cos, 1 - alpha / amp])
    return lfilter(b / a[0], a / a[0], x)


def high_shelf(x, freq, gain):
    amp, w = db(gain / 2), 2 * np.pi * freq / FS
    cos, slope = np.cos(w), np.sqrt(2 * amp) * np.sin(w)
    up, down = amp + 1, amp - 1
    b = amp * np.array(
        [up + down * cos + slope, -2 * (down + up * cos), up + down * cos - slope]
    )
    a = np.array(
        [up - down * cos + slope, 2 * (down - up * cos), up - down * cos - slope]
    )
    return lfilter(b / a[0], a / a[0], x)


def low_cut(x, freq):
    return sosfilt(butter(2, freq, "high", fs=FS, output="sos"), x)


def hard_clip(x, drive, out):
    return np.clip(x * db(drive), -1, 1) * db(out)


def phase(base, semitones, drop, drop_ms, start, bend=5.0):
    """Phase in cycles of a tone that falls by `drop` semitones, quickly at first."""
    u = np.clip(MS / drop_ms, 0, 1)
    fall = (np.exp(-bend * u) - np.exp(-bend)) / (1 - np.exp(-bend))
    return start + np.cumsum(base * 2 ** ((semitones + drop * fall) / 12)) / FS


def saw(cycles):
    return 2 * (cycles % 1) - 1


def fade_in(ms):
    return np.minimum(1, MS / ms)


def curve(*points):
    """A level curve from (milliseconds, dB) points."""
    times, levels = zip(*points, strict=True)
    return db(np.interp(MS, times, levels))


def echo(x, periods, base, feedback, mix):
    """The flanger: so many periods long that it works as an echo in tune with the note."""
    delay = int(periods / base * FS)
    wet = np.zeros_like(x)
    for i in range(delay, len(x), delay):
        n = min(delay, len(x) - i)
        wet[i : i + n] = (
            x[i - delay : i - delay + n] + feedback * wet[i - delay : i - delay + n]
        )
    return x + mix * wet


def zaag(note=32):
    base = 440 * 2 ** ((note - 69) / 12)

    sub = np.sin(2 * np.pi * phase(base, 0, 6, 10, 0.36)) * fade_in(2) * db(7)

    crunch = saw(phase(base, 0, 0.55, 234, 0.36)) * fade_in(41) * db(-5)
    crunch = hard_clip(bell(crunch, 420, 24, 4.9), drive=34, out=6)
    crunch = low_cut(crunch, 870)  # the bass belongs to the sub
    crunch = bell(bell(crunch, 1060, 24, 1.5), 5700, -24, 0.9)
    crunch = hard_clip(high_shelf(crunch, 8150, 16), drive=29, out=4.3)
    crunch = bell(echo(crunch, 15.6, base, 0.29, 0.33), 162, -16.5, 0.55)
    crunch *= curve(
        (0, -2), (115, 0), (118, -6), (239, -7), (380, 0)
    )  # hit, gap, return

    second = saw(phase(base, 12.23, 0.1, 506, 0.81)) * fade_in(63) * db(-15.6)
    second = low_cut(hard_clip(bell(second, 3050, 21, 0.55), drive=36, out=-12.4), 400)
    second *= curve((0, -2), (74, -1), (86, -5), (229, -10), (380, 0))

    punch = np.sign(np.sin(2 * np.pi * phase(base, 0, 48, 353, 0.7, bend=8))) * db(-4.2)
    punch *= fade_in(1.75) * np.exp(-np.maximum(0, MS - 15) / 16)
    punch = low_cut(hard_clip(bell(punch, 234, 19, 0.7), drive=23, out=5.9), 713)
    punch = bell(punch, 1055, 19, 6) * curve((0, -6), (104, -1), (380, -5))

    ceiling = db(-1)
    kick = np.clip(sub + crunch + second + punch, -ceiling, ceiling)
    return resample_poly(kick * np.minimum(1, (LENGTH_S - T) / 0.02), 1, OVERSAMPLING)


if __name__ == "__main__":
    kick = zaag(int(sys.argv[2]) if len(sys.argv) > 2 else 32)
    wavfile.write(
        sys.argv[1], RATE, (0.9 * kick / np.abs(kick).max()).astype(np.float32)
    )
