"""Joint time-frequency scattering experiment for AM and FM rate features (P2-ANA-023).

An optional, offline cross-check of the production AM and FM rates in ``kicklab.features.modulation``.
It is **kept out of the fitting loop**: no analysis, target, fit or CLI module imports it (a static test
enforces this), it never touches the feature cache, and it runs on synthetic fixtures only.

Method (a small numpy/scipy implementation, no ``kymatio`` needed)
------------------------------------------------------------------
1. The tail is resampled to ``FS`` (2 kHz).
2. First order: a bank of analytic Morlet wavelets ``psi_k`` on a log grid of carrier frequencies
   (``CARRIERS_HZ``) gives the envelopes ``U1[k, t] = |x * psi_k|``.
3. Second order, per modulation rate ``m`` of a log grid (``RATES_HZ``): the complex modulation
   coefficients ``W[k, m, t] = U1[k] * psi2_m`` (no modulus yet).
4. Joint step: ``W`` is convolved along the carrier-frequency axis with a Morlet kernel at a fixed
   frequency-modulation scale, then the modulus is taken and averaged over time. The kernel's low-pass
   (spin 0) collects modulations that move all carrier bands together, which is AM. Its two spins
   (up and down) collect modulations whose bands move in anti-phase around the carrier, which is FM.
5. The AM rate is the rate of the strongest spin-0 energy, the FM rate that of the strongest spin
   energy, each refined by a log-parabola.

Run: ``python -m kicklab.experiments.scattering --out <table.csv>``. The default table goes to the
git-ignored ``data/private/experiments/`` folder. Columns: fixture id, kind, true rate, rate from
scattering, rate from the production features, scattering minus production, and the two energies.
"""

from __future__ import annotations

import argparse
import csv
import logging
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from scipy.signal import fftconvolve, resample_poly

from kicklab.config import private_dir

LOG = logging.getLogger(__name__)

SR = 48000
FS = 2000
CARRIERS_HZ = np.geomspace(30.0, 240.0, 20)
CARRIER_Q = 1.0
RATES_HZ = np.geomspace(4.0, 48.0, 33)
RATE_Q = 3.0
FREQ_KERNEL_BANDS = 8.0  # period of the frequency-axis Morlet kernel, in carrier bands
TRIM = 0.12  # fraction of the span dropped at each end (wavelet edge effects)
TABLE_COLUMNS = (
    "fixture_id",
    "kind",
    "true_rate_hz",
    "scattering_rate_hz",
    "production_rate_hz",
    "scattering_minus_production_hz",
    "scattering_error_hz",
    "production_error_hz",
    "am_energy",
    "fm_energy",
)


def morlet_bank(n: int, fs: float, centres_hz: Sequence[float], q: float) -> np.ndarray:
    """Analytic, zero-mean Morlet filters in the frequency domain, ``(len(centres), n)``.

    Gaussian of width ``fc / q`` centred on ``fc`` over positive frequencies only, with the usual
    correction that removes the DC response. Peak gain is 1.
    """
    f = np.fft.fftfreq(n, 1 / fs)
    bank = np.zeros((len(centres_hz), n))
    pos = f >= 0
    for i, fc in enumerate(centres_hz):
        sigma = fc / q
        gauss = np.exp(-((f - fc) ** 2) / (2 * sigma**2))
        dc = np.exp(-(fc**2) / (2 * sigma**2)) * np.exp(-(f**2) / (2 * sigma**2))
        bank[i] = np.where(pos, np.clip(gauss - dc, 0.0, None), 0.0)
    return bank


def _apply(bank: np.ndarray, spec: np.ndarray) -> np.ndarray:
    """Analytic band signals ``ifft(spec * filter)`` for every filter, ``(filters, n)`` complex."""
    return np.fft.ifft(bank * spec[None, :], axis=-1)


def scattering(x: np.ndarray, sr: int = SR) -> dict[str, np.ndarray]:
    """First and second order scattering and the joint AM and FM energies per modulation rate.

    Parameters
    ----------
    x
        Mono tail segment (at least 150 ms).
    sr
        Sampling rate of ``x``.

    Returns
    -------
    dict
        ``s1`` ``(carriers,)``, ``s2`` ``(carriers, rates)`` (time-averaged, normalised by ``s1``),
        ``am`` and ``fm`` ``(rates,)``: joint energies for spin 0 and for the two spins.
    """
    y = np.asarray(x, dtype=np.float64)
    y = y[np.isfinite(y)] if not np.all(np.isfinite(y)) else y
    if len(y) < int(0.15 * sr):
        raise ValueError("segment too short for scattering")
    y = resample_poly(y, FS, sr) if sr != FS else y
    y = y - y.mean()
    n = len(y)
    spec = np.fft.fft(y)
    u1 = np.abs(_apply(morlet_bank(n, FS, CARRIERS_HZ, CARRIER_Q), spec))  # (K, n)
    k_n, m_n = len(CARRIERS_HZ), len(RATES_HZ)
    bank2 = morlet_bank(n, FS, RATES_HZ, RATE_Q)
    lo, hi = int(TRIM * n), int((1 - TRIM) * n)
    s1 = u1[:, lo:hi].mean(axis=1)
    u1n = u1 / (s1[:, None] + 1e-12)
    # W[k, m, t]: modulation coefficients of every carrier band, before the modulus
    w = np.fft.ifft(np.fft.fft(u1n, axis=-1)[:, None, :] * bank2[None, :, :], axis=-1)[..., lo:hi]
    s2 = np.abs(w).mean(axis=-1)  # (K, M)
    # frequency-axis kernels: low-pass (spin 0) and up/down Morlet (spins) over the carrier index
    k = np.arange(-int(2 * FREQ_KERNEL_BANDS), int(2 * FREQ_KERNEL_BANDS) + 1, dtype=np.float64)
    sigma_k = FREQ_KERNEL_BANDS / 2.0
    env = np.exp(-(k**2) / (2 * sigma_k**2))
    low = env / env.sum()
    up = env * np.exp(2j * np.pi * k / FREQ_KERNEL_BANDS)
    up -= up.sum() / env.sum() * env  # zero mean
    up /= np.abs(up).sum() / 2.0
    down = np.conj(up)

    def pooled(kernel: np.ndarray) -> np.ndarray:
        out = fftconvolve(w, kernel[:, None, None], mode="same", axes=0)
        return np.abs(out).mean(axis=-1).max(axis=0)  # time mean, best carrier band: (M,)

    am = pooled(low)
    fm = np.maximum(pooled(up), pooled(down))
    return {"s1": s1, "s2": s2, "am": am, "fm": fm, "carriers": CARRIERS_HZ[:k_n], "rates": RATES_HZ[:m_n]}


def _refine(rates: np.ndarray, energy: np.ndarray, k: int) -> float:
    """Log-rate parabola through the peak of ``energy`` at index ``k``."""
    if 0 < k < len(rates) - 1 and energy[k - 1] > 0 and energy[k + 1] > 0 and energy[k] > 0:
        a, b, c = np.log(energy[k - 1]), np.log(energy[k]), np.log(energy[k + 1])
        den = a - 2 * b + c
        shift = float(np.clip(0.5 * (a - c) / den, -1, 1)) if den < 0 else 0.0
    else:
        shift = 0.0
    step = np.log(rates[1] / rates[0])
    return float(np.exp(np.log(rates[k]) + shift * step))


def estimate_rates(result: dict[str, np.ndarray]) -> dict[str, float]:
    """AM and FM rate (Hz) from the joint scattering energies, plus the two peak energies."""
    rates = result["rates"]
    am, fm = result["am"], result["fm"]
    ka, kf = int(np.argmax(am)), int(np.argmax(fm))
    return {
        "am_rate_hz": _refine(rates, am, ka),
        "fm_rate_hz": _refine(rates, fm, kf),
        "am_energy": float(am[ka]),
        "fm_energy": float(fm[kf]),
    }


@dataclass(frozen=True)
class Fixture:
    """A synthetic kick with a known modulation."""

    fixture_id: str
    kind: str  # "am" or "fm"
    rate_hz: float
    depth: float  # AM index, or FM peak deviation in cents


def fixture_grid(
    am_rates: Sequence[float] = (6.0, 10.0, 15.0, 25.0),
    am_indices: Sequence[float] = (0.2, 0.4),
    fm_rates: Sequence[float] = (6.0, 10.0, 15.0, 25.0),
    fm_cents: Sequence[float] = (100.0, 200.0),
) -> list[Fixture]:
    """The default grid: AM at four rates and two depths, FM at four rates and two deviations."""
    grid = [Fixture(f"am_r{r:g}_m{int(100 * m)}", "am", r, m) for r in am_rates for m in am_indices]
    grid += [Fixture(f"fm_r{r:g}_c{int(c)}", "fm", r, c) for r in fm_rates for c in fm_cents]
    return grid


def render(fixture: Fixture, f_tail: float = 80.0) -> np.ndarray:
    """Render a fixture with ``synth.make_kick`` (tanh tail at ``f_tail``); AM is applied linearly."""
    from kicklab.tests.synth import SR as SYNTH_SR
    from kicklab.tests.synth import KickSpec, make_kick

    assert SYNTH_SR == SR
    if fixture.kind == "fm":
        spec = KickSpec(
            wave="tanh",
            f_end=f_tail,
            hold_ms=500,
            length_ms=700,
            fm_rate=fixture.rate_hz,
            fm_depth_cents=fixture.depth,
        )
        return make_kick(spec)
    x = make_kick(KickSpec(wave="tanh", f_end=f_tail, hold_ms=500, length_ms=700))
    t = np.arange(len(x)) / SR
    return x * (1 + fixture.depth * np.sin(2 * np.pi * fixture.rate_hz * t))


def run_fixture(fixture: Fixture, f_tail: float = 80.0, onset: int = 480) -> dict[str, float | str]:
    """Scattering and production estimates of one fixture, as one table row."""
    from kicklab.features import modulation

    x = render(fixture, f_tail)
    start, end = 120, 490  # ms after the onset: the tail, inside the hold
    seg = x[onset + int(start * SR / 1000) : onset + int(end * SR / 1000)]
    est = estimate_rates(scattering(seg, SR))
    if fixture.kind == "am":
        scat = est["am_rate_hz"]
        prod = modulation.am_features(x, SR, onset, start, end, f_tail)["am_rate_hz"]
    else:
        scat = est["fm_rate_hz"]
        prod = modulation.fm_features(x, SR, onset, start, end, f_tail)["fm_rate_hz"]
    return {
        "fixture_id": fixture.fixture_id,
        "kind": fixture.kind,
        "true_rate_hz": fixture.rate_hz,
        "scattering_rate_hz": scat,
        "production_rate_hz": float(prod),
        "scattering_minus_production_hz": float(scat - prod),
        "scattering_error_hz": float(scat - fixture.rate_hz),
        "production_error_hz": float(prod - fixture.rate_hz),
        "am_energy": est["am_energy"],
        "fm_energy": est["fm_energy"],
    }


def run_experiment(out: Path, fixtures: Sequence[Fixture] | None = None) -> list[dict[str, float | str]]:
    """Run every fixture and write the result table (CSV) to ``out``; returns the rows."""
    rows = [run_fixture(f) for f in (fixtures if fixtures is not None else fixture_grid())]
    out.parent.mkdir(parents=True, exist_ok=True)
    with out.open("w", newline="", encoding="utf-8") as fh:
        writer = csv.DictWriter(fh, fieldnames=TABLE_COLUMNS)
        writer.writeheader()
        for row in rows:
            writer.writerow({k: (f"{v:.4f}" if isinstance(v, float) else v) for k, v in row.items()})
    LOG.info("wrote %d rows to %s", len(rows), out)
    return rows


def default_output() -> Path:
    """Default table path: the git-ignored private data folder, never the repository tree."""
    return private_dir() / "experiments" / "scattering_am_fm.csv"


def main(argv: Sequence[str] | None = None) -> int:
    """Command line entry: ``python -m kicklab.experiments.scattering --out table.csv``."""
    parser = argparse.ArgumentParser(description="AM/FM rates: scattering versus production features.")
    parser.add_argument(
        "--out", type=Path, default=None, help="result table (CSV); default under data/private"
    )
    args = parser.parse_args(argv)
    logging.basicConfig(level=logging.INFO, format="%(message)s")
    out = args.out if args.out is not None else default_output()
    rows = run_experiment(out)
    worst = max(abs(float(r["scattering_error_hz"])) for r in rows)
    LOG.info("fixtures: %d, worst scattering rate error: %.2f Hz, table: %s", len(rows), worst, out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
