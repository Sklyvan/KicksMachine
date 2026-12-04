"""Offline design of the oversampling half-band filters (BRIEF 6.2, DECISIONS D-015).

Generates plugin/Source/dsp/HalfbandCoeffs.h. Run from the repo root:

    tools\\.venv\\Scripts\\python.exe tools\\dsp_design\\design_halfbands.py

Both families use a cascade of 2x stages. Stage s converts between rate 2^(s-1)*fs and 2^s*fs.
Rule for every stage: nothing may fold into the audio band 0 to 20 kHz at its low rate, so the
passband edge is 20 kHz and the stopband starts at (low rate - 20 kHz): 28 kHz for stage 1,
76 kHz for stage 2, 172 kHz for stage 3, 364 kHz for stage 4 (fs = 48 kHz design rate; the specs
scale with the sample rate). Content that a later stage folds into 20 to 28 kHz leaves stage 1 at
20 to 24 kHz, outside the audio band.

Reference family (linear-phase FIR):
  Equiripple half-band via the Vaidyanathan-Nguyen trick: design a single-band type II FIR g of
  length 2M with scipy.signal.remez (passband [0, 2*fp], the type II zero at Nyquist does the
  rest), then h[2t] = g[t]/2 and h[centre] = 1/2. h has 4M-1 taps, exact zeros at even offsets
  from the centre, centre delay 2M-1 samples, and equal pass and stop ripple. M is the smallest
  value whose stopband (measured with float32-rounded taps) reaches 110 dB: the requirement is
  100 dB, the margin covers cascading and float32 arithmetic.

Live family (polyphase IIR half-band, allpass based):
  H(z) = 1/2 [A0(z^2) + z^-1 A1(z^2)], Ai = cascades of first-order allpasses (a + z^-1)/(1 + a z^-1)
  run at the low rate. Coefficients from the closed-form elliptic half-band design of
  Valenzuela and Constantinides (1983) as written by L. de Soras in HIIR (WTFPL): selectivity
  k = tan^2(wp/2), nome q from the series for the elliptic modulus, coefficients from the theta
  function sums. All zeros lie on the unit circle and all poles inside it, so the filter is
  minimum phase with no pre-ringing. The number of coefficients per stage is chosen per factor
  (IIR_PLAN): 2x and 4x maximise the stopband under the BRIEF latency target of 3 base-rate
  samples for the round trip; 8x (HQ) buys an 80 dB first stage for hard drive at 4.2 samples;
  16x is offline only.

The script prints stopband attenuation, passband ripple and DC group delay per stage; the numbers
are copied into the header comments and DECISIONS.md.
"""

from __future__ import annotations

import math
import pathlib

import numpy as np
from scipy import signal

FS = 48000.0
F_PASS = 20000.0
N_STAGES = 4
FIR_TARGET_DB = 110.0
# Coefficients per stage for each live factor (see module docstring and D-015).
IIR_PLAN = {2: (5,), 4: (4, 2), 8: (5, 3, 2), 16: (6, 4, 3, 2)}

REPO = pathlib.Path(__file__).resolve().parents[2]
OUT = REPO / "plugin" / "Source" / "dsp" / "HalfbandCoeffs.h"


def stage_edges(stage: int) -> tuple[float, float, float]:
    """(fs_high, f_pass, f_stop) in Hz for stage s (1-based)."""
    fs_high = FS * 2**stage
    f_stop = fs_high / 2 - F_PASS
    f_pass = fs_high / 2 - f_stop
    return fs_high, f_pass, f_stop


def measure(b: np.ndarray, a: np.ndarray | None, fs: float, fp: float, fst: float) -> tuple[float, float]:
    """(stopband attenuation dB, passband ripple dB peak to peak) on a dense grid."""
    a = np.array([1.0]) if a is None else a
    _, hp = signal.freqz(b, a, worN=np.linspace(0, fp, 4000), fs=fs)
    _, hs = signal.freqz(b, a, worN=np.linspace(fst, fs / 2, 20000), fs=fs)
    stop_db = -20 * np.log10(np.max(np.abs(hs)) + 1e-300)
    ripple_db = 20 * np.log10(np.max(np.abs(hp)) / np.min(np.abs(hp)))
    return float(stop_db), float(ripple_db)


# ----------------------------------------------------------------------------------------- FIR
def design_fir(fs: float, fp: float, m: int) -> np.ndarray:
    # g runs at half the rate of h, so its band edge in cycles per g-sample is 2 * fp / fs.
    g = signal.remez(2 * m, [0.0, 2.0 * fp / fs], [1.0], fs=1.0, maxiter=200)
    h = np.zeros(4 * m - 1)
    h[0::2] = g / 2.0
    h[2 * m - 1] = 0.5
    return h


def best_fir(stage: int) -> tuple[np.ndarray, float, float]:
    fs, fp, fst = stage_edges(stage)
    for m in range(2, 80):
        h = design_fir(fs, fp, m)
        stop_db, ripple_db = measure(h.astype(np.float32).astype(np.float64), None, fs, fp, fst)
        if stop_db >= FIR_TARGET_DB:
            return h, stop_db, ripple_db
    raise RuntimeError("FIR design did not converge")


# ----------------------------------------------------------------------------------------- IIR
def _transition_param(tbw: float) -> tuple[float, float]:
    k = math.tan((1.0 - tbw * 2.0) * math.pi / 4.0) ** 2
    kksqrt = (1.0 - k * k) ** 0.25
    e = 0.5 * (1.0 - kksqrt) / (1.0 + kksqrt)
    e4 = e**4
    q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)))
    return k, q


def _acc_num(q: float, order: int, c: int) -> float:
    res, i, j = 0.0, 0, 1
    while True:
        cur = q ** (i * (i + 1)) * math.sin((i * 2 + 1) * c * math.pi / order) * j
        res += cur
        j, i = -j, i + 1
        if abs(cur) <= 1e-30:
            return res


def _acc_den(q: float, order: int, c: int) -> float:
    res, i, j = 0.0, 1, -1
    while True:
        cur = q ** (i * i) * math.cos(i * 2 * c * math.pi / order) * j
        res += cur
        j, i = -j, i + 1
        if abs(cur) <= 1e-30:
            return res


def design_iir(tbw: float, n_coefs: int) -> np.ndarray:
    """Allpass coefficients of an elliptic polyphase half-band; tbw = (fs/2 - 2 fp) / fs."""
    k, q = _transition_param(tbw)
    order = n_coefs * 2 + 1
    coefs = []
    for idx in range(n_coefs):
        c = idx + 1
        ww = _acc_num(q, order, c) * q**0.25 / (_acc_den(q, order, c) + 0.5)
        wwsq = ww * ww
        x = math.sqrt((1.0 - wwsq * k) * (1.0 - wwsq / k)) / (1.0 + wwsq)
        coefs.append((1.0 - x) / (1.0 + x))
    return np.array(coefs)


def iir_halfband_tf(coefs: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """Transfer function of H(z) = 1/2 [A0(z^2) + z^-1 A1(z^2)] at the high rate."""

    def path(cs: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
        b, a = np.array([1.0]), np.array([1.0])
        for c in cs:
            b = np.convolve(b, [c, 0.0, 1.0])
            a = np.convolve(a, [1.0, 0.0, c])
        return b, a

    b0, a0 = path(coefs[0::2])
    b1, a1 = path(coefs[1::2])
    b1 = np.concatenate([[0.0], b1])  # z^-1
    n0 = np.convolve(b0, a1)
    n1 = np.convolve(b1, a0)
    n = max(len(n0), len(n1))
    num = 0.5 * (np.pad(n0, (0, n - len(n0))) + np.pad(n1, (0, n - len(n1))))
    return num, np.convolve(a0, a1)


def iir_dc_group_delay_high(coefs: np.ndarray) -> float:
    """DC group delay of H in high-rate samples (mean of the two paths, in phase at DC)."""

    def tau(c: float) -> float:
        return 2.0 * (1.0 - c) / (1.0 + c)  # first-order allpass in z^2

    return 0.5 * (sum(tau(c) for c in coefs[0::2]) + 1.0 + sum(tau(c) for c in coefs[1::2]))


def iir_stage(stage: int, n: int) -> tuple[np.ndarray, float, float, float]:
    fs, fp, fst = stage_edges(stage)
    c = design_iir((fs / 2 - 2 * fp) / fs, n)
    c32 = c.astype(np.float32).astype(np.float64)
    stop_db, ripple_db = measure(*iir_halfband_tf(c32), fs, fp, fst)
    return c, stop_db, ripple_db, iir_dc_group_delay_high(c32)


# --------------------------------------------------------------------------------------- output
def fmt(values: np.ndarray) -> str:
    vals = values.astype(np.float32).astype(np.float64)
    rows = [", ".join(f"{v:.9g}f" for v in vals[i : i + 4]) for i in range(0, len(vals), 4)]
    return ",\n    ".join(rows)


def main() -> None:
    lines = [
        "#pragma once",
        "// GENERATED by tools/dsp_design/design_halfbands.py. Do not edit by hand; rerun the script.",
        "// Half-band filters for the cascaded 2x oversampling stages (BRIEF 6.2, DECISIONS D-015).",
        "// Stage s runs between 2^(s-1)*fs and 2^s*fs. Figures below are for fs = 48 kHz and scale",
        "// with the sample rate: passband 20 kHz, stopband from (low rate - 20 kHz).",
        "//",
        "// FIR (reference): equiripple half-band, Vaidyanathan-Nguyen trick on scipy.signal.remez.",
        "//   Stored: the 2M side taps h[0], h[2], ..., h[4M-2] (symmetric); centre tap 1/2 at 2M-1.",
        "// IIR (live): Valenzuela-Constantinides elliptic polyphase half-band (HIIR closed form).",
        "//   Stored: allpass coefficients; even indices go to path 0, odd to path 1.",
        "",
        "#include <array>",
        "",
        "namespace km::dsp::halfband {",
        "",
    ]
    report = []
    fir_m = []
    for s in range(1, N_STAGES + 1):
        fs, _fp, fst = stage_edges(s)
        h, stop_db, ripple_db = best_fir(s)
        m = (len(h) + 1) // 4
        fir_m.append(m)
        report.append(
            f"FIR stage {s}: {len(h)} taps (M={m}), stop {stop_db:.1f} dB from {fst / 1000:.0f} kHz, "
            f"ripple {ripple_db:.2e} dB, delay {2 * m - 1} samples at {fs / 1000:.0f} kHz"
        )
        lines += [
            f"// FIR stage {s}: {len(h)} taps at {fs / 1000:.0f} kHz, stop from {fst / 1000:.0f} kHz; "
            f"measured stopband {stop_db:.1f} dB, passband ripple {ripple_db:.1e} dB (float32 taps).",
            f"inline constexpr std::array<float, {2 * m}> kFirStage{s} = {{",
            f"    {fmt(h[0::2])}}};",
            "",
        ]
    for factor, plan in IIR_PLAN.items():
        latency = 0.0
        for s, n in enumerate(plan, start=1):
            fs, _fp, fst = stage_edges(s)
            c, stop_db, ripple_db, gd = iir_stage(s, n)
            latency += gd / 2 ** (s - 1)
            report.append(
                f"IIR {factor}x stage {s}: {n} coefs, stop {stop_db:.1f} dB from {fst / 1000:.0f} kHz, "
                f"ripple {ripple_db:.1e} dB, DC group delay {gd:.3f} samples at {fs / 1000:.0f} kHz"
            )
            lines += [
                f"// IIR {factor}x stage {s}: {n} allpass coefs (order {2 * n + 1}) "
                f"at {fs / 1000:.0f} kHz, stop from {fst / 1000:.0f} kHz; "
                f"measured stopband {stop_db:.1f} dB, DC group delay {gd:.3f} samples.",
                f"inline constexpr std::array<float, {n}> kIir{factor}xStage{s} = {{",
                f"    {fmt(c)}}};",
                "",
            ]
        report.append(f"IIR {factor}x round trip DC group delay {latency:.4f} base samples")
    lines += ["} // namespace km::dsp::halfband", ""]
    OUT.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    for n in range(1, N_STAGES + 1):
        fir = sum((2 * fir_m[s] - 1) / 2**s for s in range(n))
        report.append(f"FIR {2**n}x round trip {fir:.4f} base samples before padding")
    print("\n".join(report))
    print(f"wrote {OUT.relative_to(REPO)}")


if __name__ == "__main__":
    main()
