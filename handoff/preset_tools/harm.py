"""Scratch: harmonic levels (dB re strongest) of a render between t0 and t1 seconds at f0. usage: harm.py wav t0 t1 f0"""
import sys
import numpy as np
import soundfile as sf
x, sr = sf.read(sys.argv[1], always_2d=True, dtype="float64")
x = x[:, 0]
t0, t1, f0 = float(sys.argv[2]), float(sys.argv[3]), float(sys.argv[4])
seg = x[int(t0 * sr):int(t1 * sr)]
w = np.hanning(len(seg))
X = np.abs(np.fft.rfft(seg * w, 1 << 18))
fr = np.fft.rfftfreq(1 << 18, 1 / sr)
amps = []
for n in range(1, 40):
    m = (fr > n * f0 * 0.97) & (fr < n * f0 * 1.03)
    amps.append(X[m].max() if m.any() else 0)
a = 20 * np.log10(np.array(amps) / max(amps) + 1e-12)
print("peak %.3f rms %.3f crest %.1f dB" % (np.abs(seg).max(), np.sqrt(np.mean(seg ** 2)), 20 * np.log10(np.abs(seg).max() / np.sqrt(np.mean(seg ** 2)))))
print(" ".join("%d:%.0f" % (i + 1, v) for i, v in enumerate(a)))
