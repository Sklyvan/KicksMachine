"""Tail modulation: AM and FM rate and depth, envelope rebound and offbeat bounce (BRIEF 5.7)."""

from __future__ import annotations

import logging

import numpy as np
from scipy.optimize import least_squares
from scipy.signal import butter, fftconvolve, firwin, hilbert, kaiserord, sosfiltfilt

log = logging.getLogger(__name__)

MIN_TAIL_MS = 80.0
ENV_HOP_MS = 1.0
AM_MIN_HZ = 4.0
AM_MAX_HZ = 120.0
FM_MIN_HZ = 4.0
FM_MAX_HZ = 120.0
FM_BAND_REL = 0.45
FM_MAX_REL = 0.4
AM_MAX_REL = 0.6
MIN_CYCLES = 1.5
TREND_ORDER = 2
RATE_STEP_HZ = 0.05
# Per-harmonic model fit that refines the envelope estimate of the AM (see ``_harmonic_am_fit``)
HARM_FIT_CUTOFF_REL = 5.0  # low-pass cutoff of the model fit, in carrier harmonics
HARM_FIT_WIDTH_REL = 3.0  # transition width of that low-pass, in carrier harmonics
HARM_FIT_ATTEN_DB = 60.0
HARM_FIT_MIN_CYCLES = MIN_CYCLES  # modulation cycles the tail window must hold, as for the envelope
HARM_FIT_MIN_R2 = 0.9  # the model must explain this share of the band-limited tail
HARM_FIT_MIN_GAIN = 1.0  # and its modulation at least the energy the model leaves unexplained
HARM_FIT_TREND_NP = 0.5  # bound of the residual envelope trend fitted with the model, in nepers
HARM_FIT_MIRROR_GAIN = 0.5  # the mirror rate fc - fm wins only below this share of the residual
HARM_FIT_COARSE = 2  # harmonics of the first, coarse pass of the search
HARM_FIT_FOLLOW = 2  # times a search that ends on the edge of its range is continued from there
HARM_FIT_MAX_NFEV = 60  # model evaluations of one search (a fit that is accepted needs under 30)
# shares of the tail window skipped at its start, tried in turn until the model holds: the carrier is
# periodic only once the pitch has settled, and the window may start while it still falls
HARM_FIT_SKIPS = (0.0, 0.25, 0.5)
# a fit whose modulation explains this many times what the model leaves is taken at once; a weaker one
# is kept, but the later parts of the window are still tried and the clearest of them wins
HARM_FIT_SURE_GAIN = 4.0


def _detrend(t: np.ndarray, y: np.ndarray, order: int = 3) -> np.ndarray:
    return y - np.polyval(np.polyfit(t, y, order), t)


def dominant_modulation(
    t_s: np.ndarray, y: np.ndarray, fmin: float, fmax: float, order: int = TREND_ORDER
) -> tuple[float, float]:
    """Rate (Hz) and peak amplitude of the strongest sinusoid in ``y`` between ``fmin`` and ``fmax``.

    The slow trend (a polynomial of degree ``order``) and the sinusoid are fitted jointly by least
    squares on a fine rate grid (``RATE_STEP_HZ``): detrending first would remove part of a sinusoid
    that has only one or two cycles in the span (33 % of the amplitude of a 5 Hz sine in 370 ms).
    The rate is the grid point that explains the most variance, refined by a parabola. Rates need at
    least ``MIN_CYCLES`` cycles inside the span.

    Returns
    -------
    tuple
        ``(rate_hz, peak_amplitude)``; NaN when the span is too short or the range is empty.
    """
    nan = float("nan")
    t = np.asarray(t_s, dtype=np.float64)
    y = np.asarray(y, dtype=np.float64)
    ok = np.isfinite(t) & np.isfinite(y)
    t, y = t[ok], y[ok]
    if len(y) < 16:
        return nan, nan
    span = t[-1] - t[0]
    dt = float(np.median(np.diff(t)))
    fmin = max(fmin, MIN_CYCLES / max(span, 1e-9))
    fmax = min(fmax, 0.45 / dt)
    if fmin >= fmax:
        return nan, nan
    u = 2.0 * (t - t[0]) / span - 1.0
    q, _ = np.linalg.qr(np.vander(u, order + 1, increasing=True))
    y0 = y - q @ (q.T @ y)
    grid = np.arange(fmin, fmax + RATE_STEP_HZ, RATE_STEP_HZ)
    phase = 2 * np.pi * np.outer(t - t[0], grid)
    s, c = np.sin(phase), np.cos(phase)
    s -= q @ (q.T @ s)
    c -= q @ (q.T @ c)
    ss, cc, sc = (s * s).sum(0), (c * c).sum(0), (s * c).sum(0)
    sy, cy = s.T @ y0, c.T @ y0
    det = np.maximum(ss * cc - sc * sc, 1e-18)
    a = (cc * sy - sc * cy) / det
    b = (ss * cy - sc * sy) / det
    gain = a * sy + b * cy  # explained sum of squares at each rate
    k = int(np.argmax(gain))
    shift = 0.0
    if 0 < k < len(grid) - 1:
        den = gain[k - 1] - 2 * gain[k] + gain[k + 1]
        shift = float(np.clip(0.5 * (gain[k - 1] - gain[k + 1]) / den, -1, 1)) if den < 0 else 0.0
    rate = float(grid[k] + shift * RATE_STEP_HZ)
    basis = np.column_stack([np.sin(2 * np.pi * rate * (t - t[0])), np.cos(2 * np.pi * rate * (t - t[0])), q])
    coef, *_ = np.linalg.lstsq(basis, y, rcond=None)
    return rate, float(np.hypot(coef[0], coef[1]))


def _fundamental_analytic(
    x: np.ndarray, sr: int, a: int, b: int, f0_hz: float
) -> tuple[np.ndarray, np.ndarray, np.ndarray] | None:
    """Envelope (dB) and instantaneous frequency (Hz) of the band around f0, 1 ms hop, in ``[a, b)``."""
    lo_hz, hi_hz = f0_hz * (1 - FM_BAND_REL), f0_hz * (1 + FM_BAND_REL)
    sos = butter(4, [lo_hz, hi_hz], btype="band", fs=sr, output="sos")
    pad = int(0.05 * sr)
    first = max(0, a - pad)
    analytic = hilbert(sosfiltfilt(sos, x[first : b + pad]))
    phase = np.unwrap(np.angle(analytic))
    inst = np.diff(phase, append=phase[-1]) * sr / (2 * np.pi)
    amp = np.abs(analytic)
    sl = slice(a - first, a - first + (b - a))
    inst, amp = inst[sl], amp[sl]
    hop = int(sr * ENV_HOP_MS / 1000)
    n = len(inst) // hop
    if n < 16:
        return None
    inst = inst[: n * hop].reshape(n, hop).mean(axis=1)
    env = 20 * np.log10(amp[: n * hop].reshape(n, hop).mean(axis=1) + 1e-12)
    t = (a + np.arange(n) * hop + hop / 2) / sr
    return t, env, inst


def _index_table() -> tuple[np.ndarray, np.ndarray]:
    """Fundamental amplitude (dB) of ``20 log10(1 + m cos)`` for a grid of modulation indices ``m``."""
    m = np.linspace(0.0, 0.98, 197)
    theta = 2 * np.pi * np.arange(256) / 256
    amp = np.array([2 * np.abs(np.fft.rfft(20 * np.log10(1 + mi * np.cos(theta)))[1]) / 256 for mi in m])
    return m, amp


_INDEX_M, _INDEX_DB = _index_table()


def am_index_from_db_amplitude(amp_db: float) -> float:
    """Index ``m`` of ``mean * (1 + m cos)`` whose dB envelope has this fundamental amplitude."""
    return float(np.interp(amp_db, _INDEX_DB, _INDEX_M))


def _carrier_envelope(
    x: np.ndarray, sr: int, a: int, b: int, f0_hz: float
) -> tuple[np.ndarray, np.ndarray, float, float] | None:
    """Envelope (dB) of the tail fundamental by sliding one-period demodulation, 1 ms hop, in ``[a, b)``.

    The complex amplitude at the carrier is the least-squares sinusoid fit over a window of exactly one
    carrier period, ``z(n) = (2 / N) sum x(k) exp(-j 2 pi fc k / sr)``. One period nulls the carrier
    image at ``2 fc`` and every harmonic of the carrier, and, unlike a band-pass around ``f0``, keeps the
    AM sidebands at ``fc +- fm``: a modulation of rate ``fm`` is only attenuated by the window's
    ``sinc(fm / fc)``, which is returned so the depth can be corrected. The carrier ``fc`` is the
    strongest spectral line within 8 % of ``f0_hz``.

    Returns
    -------
    tuple or None
        Times (s), envelope (dB), the carrier ``fc`` (Hz) and the window length (s).
    """
    seg = np.asarray(x[a:b], dtype=np.float64)
    if len(seg) < sr // 50:
        return None
    nfft = 1 << int(np.ceil(np.log2(len(seg) * 8)))
    spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), n=nfft))
    freqs = np.fft.rfftfreq(nfft, 1 / sr)
    near = np.flatnonzero((freqs >= 0.92 * f0_hz) & (freqs <= 1.08 * f0_hz))
    fc = float(freqs[near[int(np.argmax(spec[near]))]]) if len(near) else f0_hz
    n_win = max(8, round(sr / fc))
    half = n_win // 2
    lo_i, hi_i = max(a, half), min(b, len(x) - half)
    hop = int(sr * ENV_HOP_MS / 1000)
    if hi_i - lo_i < 16 * hop:
        return None
    first = lo_i - half
    last = hi_i + half
    k = np.arange(first, last)
    z = np.asarray(x[first:last], dtype=np.float64) * np.exp(-2j * np.pi * fc * k / sr)
    cs = np.concatenate([[0.0], np.cumsum(z)])
    idx = np.arange(lo_i, hi_i, hop) - first
    amp = 2.0 * np.abs(cs[idx - half + n_win] - cs[idx - half]) / n_win
    t = (first + idx) / sr
    return t, 20 * np.log10(amp + 1e-12), fc, n_win / sr


def _sinusoid_and_trend(
    t_s: np.ndarray, y: np.ndarray, rate: float, order: int = TREND_ORDER
) -> tuple[float, np.ndarray, float, float] | None:
    """Least-squares fit of ``r cos(2 pi rate (t - t0) + phase) + polynomial trend`` to ``y``.

    Returns
    -------
    tuple or None
        ``(phase, trend_coefficients, t0, span)``; the trend at time ``t`` is
        ``np.polynomial.polynomial.polyval(2 (t - t0) / span - 1, trend_coefficients)``.
    """
    t = np.asarray(t_s, dtype=np.float64)
    y = np.asarray(y, dtype=np.float64)
    ok = np.isfinite(t) & np.isfinite(y)
    t, y = t[ok], y[ok]
    if len(y) < 16 or not np.isfinite(rate):
        return None
    t0, span = float(t[0]), float(t[-1] - t[0])
    if span <= 0:
        return None
    arg = 2 * np.pi * rate * (t - t0)
    basis = np.column_stack(
        [np.sin(arg), np.cos(arg), np.vander(2.0 * (t - t0) / span - 1.0, order + 1, increasing=True)]
    )
    coef, *_ = np.linalg.lstsq(basis, y, rcond=None)
    # a sin(x) + b cos(x) = r cos(x - atan2(a, b))
    return float(-np.arctan2(coef[0], coef[1])), coef[2:], t0, span


class _AmModel:
    """``(1 + 2 Re(u exp(j 2 pi fm t))) * sum_k C_k exp(j 2 pi k fc t)`` after a low-pass, for a fit.

    The complex harmonic amplitudes ``C_k`` (and a real DC term) are linear and are solved for each
    candidate of the six remaining parameters ``theta = (fc, fm, Re u, Im u, trend 1, trend 2)``
    (variable projection). Every harmonic has one column pair that holds its carrier line and both
    sidebands with the shared ratio ``u`` (upper) and ``conj(u)`` (lower), so two harmonics whose
    sidebands fall on one spectral line stay separate columns. The low-pass is applied to the model
    exactly as to the data, the tail being zero outside its window: the sample at ``t[i]`` sees the
    taps ``first[i]`` to ``last[i]`` only, so the gain of each line is a partial sum of
    ``taps * exp(-j w k)`` (the full frequency response away from the edges). The two trend
    parameters scale the model by ``exp(trend 1 * tau + trend 2 * tau ** 2)``.

    Parameters
    ----------
    t, tau : np.ndarray
        Times (s) of the decimated samples and the same times mapped to -1 to 1 over the window.
    y : np.ndarray
        Low-passed, decimated tail.
    taps : np.ndarray
        Symmetric low-pass, odd length.
    first, last : np.ndarray
        First and last tap index that sees samples inside the window, per decimated sample.
    sr : int
        Sample rate of the taps (Hz).
    """

    def __init__(
        self,
        t: np.ndarray,
        tau: np.ndarray,
        y: np.ndarray,
        taps: np.ndarray,
        first: np.ndarray,
        last: np.ndarray,
        sr: int,
    ) -> None:
        self.t, self.tau, self.y, self.taps, self.first, self.last = t, tau, y, taps, first, last
        self._lag = (np.arange(len(taps)) - len(taps) // 2) / sr
        self._key: bytes | None = None
        self._res = np.empty(0)
        self._jac = np.empty((0, 6))

    def basis(
        self, theta: np.ndarray, n_harm: int, grad: bool = False
    ) -> tuple[np.ndarray, list[np.ndarray]]:
        """Model columns at ``theta`` and, with ``grad``, their derivative for each parameter.

        Column 0 is the DC term of the carrier, then the cosine parts of harmonics 1 to ``n_harm``
        and their sine parts.
        """
        fc, fm = float(theta[0]), float(theta[1])
        u = complex(theta[2], theta[3])
        n = n_harm
        order = np.arange(1, n + 1)
        lines = np.concatenate([fc * order, fc * order + fm, fc * order - fm, [0.0, fm]])
        turn = self.taps[:, None] * np.exp(-2j * np.pi * np.outer(self._lag, lines))
        zero = np.zeros((1, len(lines)))
        partial = np.vstack([zero, np.cumsum(turn, axis=0)])
        osc = np.exp(2j * np.pi * np.outer(self.t, lines))
        waves = osc * (partial[self.last + 1] - partial[self.first])
        env = np.exp(theta[4] * self.tau + theta[5] * self.tau**2)[:, None]

        def columns(dc: np.ndarray, z: np.ndarray) -> np.ndarray:
            return np.column_stack([dc, z.real, z.imag]) * env

        up, low = waves[:, n : 2 * n], waves[:, 2 * n : 3 * n]
        mat = columns(
            waves[:, -2].real + 2.0 * np.real(u * waves[:, -1]), waves[:, :n] + u * up + np.conj(u) * low
        )
        if not grad:
            return mat, []
        # derivative of every filtered line for its own frequency
        partial = np.vstack([zero, np.cumsum(turn * (-2j * np.pi * self._lag)[:, None], axis=0)])
        slope = (2j * np.pi * self.t)[:, None] * waves + osc * (partial[self.last + 1] - partial[self.first])
        d_up, d_low = slope[:, n : 2 * n], slope[:, 2 * n : 3 * n]
        none = np.zeros(len(self.t))
        grads = [
            columns(none, order * (slope[:, :n] + u * d_up + np.conj(u) * d_low)),
            columns(2.0 * np.real(u * slope[:, -1]), u * d_up - np.conj(u) * d_low),
            columns(2.0 * waves[:, -1].real, up + low),
            columns(-2.0 * waves[:, -1].imag, 1j * (up - low)),
            mat * self.tau[:, None],
            mat * (self.tau**2)[:, None],
        ]
        return mat, grads

    def _evaluate(self, theta: np.ndarray, n_harm: int) -> None:
        key = np.asarray(theta, dtype=np.float64).tobytes() + bytes([n_harm % 256])
        if key == self._key:
            return
        mat, grads = self.basis(theta, n_harm, grad=True)
        left, sing, right = np.linalg.svd(mat, full_matrices=False)
        keep = sing > sing[0] * 1e-10
        left = left[:, keep]
        amp = right[keep].T @ ((left.T @ self.y) / sing[keep])
        self._res = self.y - mat @ amp
        # Kaufman's Jacobian of the projected residual: -(I - P) dA/dtheta amp, P onto the columns
        moved = np.column_stack([g @ amp for g in grads])
        self._jac = -(moved - left @ (left.T @ moved))
        self._key = key

    def residual(self, theta: np.ndarray, n_harm: int) -> np.ndarray:
        """Data minus the best model with ``n_harm`` harmonics at ``theta``."""
        self._evaluate(theta, n_harm)
        return self._res

    def jacobian(self, theta: np.ndarray, n_harm: int) -> np.ndarray:
        """Derivative of ``residual`` for the six parameters (the harmonic amplitudes projected out)."""
        self._evaluate(theta, n_harm)
        return self._jac


def _search_am_model(
    model: _AmModel,
    theta0: np.ndarray,
    d_fc: float,
    d_fm: float,
    fm_range: tuple[float, float],
    stages: tuple[int, ...],
) -> tuple[float, np.ndarray]:
    """Bounded least-squares search of ``(fc, fm, Re u, Im u, trend 1, trend 2)`` from ``theta0``.

    One pass per entry of ``stages`` (the number of harmonics in the model), each started at the
    result of the one before. The carrier and the rate may move ``d_fc`` and ``d_fm`` from the
    start; a pass that ends on the edge of that range is repeated from there, up to
    ``HARM_FIT_FOLLOW`` times, so a start that is further off than the range (a short window) is
    followed instead of being clamped. The rate never leaves ``fm_range``.

    Returns
    -------
    tuple
        Half the residual sum of squares of the last pass and its parameters.
    """
    theta = np.asarray(theta0, dtype=np.float64)
    theta[1] = np.clip(theta[1], *fm_range)
    cost = np.inf
    for i, n in enumerate(stages):
        # the residual trend is only free in the last pass: with few harmonics and under two cycles of
        # the modulation in the window, a free trend can stand in for the modulation
        trend = HARM_FIT_TREND_NP if i == len(stages) - 1 else 1e-9
        for _ in range(HARM_FIT_FOLLOW + 1):
            centre = theta.copy()
            fm_lo = max(centre[1] - d_fm, fm_range[0] - 1e-6)
            fm_hi = min(centre[1] + d_fm, fm_range[1] + 1e-6)
            lo = np.array([centre[0] - d_fc, fm_lo, -0.49, -0.49, -trend, -trend])
            hi = np.array([centre[0] + d_fc, fm_hi, 0.49, 0.49, trend, trend])
            sol = least_squares(
                model.residual,
                np.clip(theta, lo, hi),
                jac=model.jacobian,
                args=(n,),
                bounds=(lo, hi),
                x_scale=0.05,
                xtol=1e-7,
                ftol=1e-9,
                max_nfev=HARM_FIT_MAX_NFEV,
            )
            theta, cost = sol.x, float(sol.cost)
            if abs(theta[0] - centre[0]) < 0.95 * d_fc and abs(theta[1] - centre[1]) < 0.95 * d_fm:
                break
    return cost, theta


def _harmonic_am_fit(
    x: np.ndarray,
    sr: int,
    a: int,
    b: int,
    fc: float,
    rate: float,
    index: float,
    trend: tuple[float, np.ndarray, float, float],
) -> tuple[float, float, float] | None:
    """AM rate and index from a least-squares fit of ``(1 + m cos(2 pi fm t + phase)) * periodic``.

    The envelope of one band cannot separate the sidebands of neighbouring carrier harmonics when
    ``fm`` is close to ``fc / 2``: ``k fc + fm`` and ``(k + 1) fc - fm`` are then one spectral line
    (a saw, or any carrier with even harmonics). Here every harmonic ``k`` has its own complex
    amplitude ``C_k`` and all of them share one modulation ``u = (m / 2) exp(j phase)``: the shared
    line holds ``C_k u + C_(k+1) conj(u)``, the carrier lines give the ``C_k``, and with two or more
    lines the two real unknowns of ``u`` are overdetermined. The tail is first divided by the slow
    trend of its envelope and low-passed (zero phase; the same filter is applied to the model,
    including its truncation at the window edges, so harmonics in the transition band and the first
    and last milliseconds are exact, see ``_AmModel``). ``C_k`` are solved linearly for each
    candidate of the carrier, the rate, ``u`` and a residual trend, and those six parameters by a
    bounded least-squares search (``_search_am_model``) started at the envelope estimates, and a
    second time at the mirror rate ``fc - rate``: the envelope of the fundamental reads the mirror
    when the second harmonic is the stronger one.

    Parameters
    ----------
    x : np.ndarray
        Mono signal.
    sr : int
        Sample rate (Hz).
    a, b : int
        Tail window ``[a, b)`` in samples.
    fc, rate, index : float
        Envelope estimates of the carrier (Hz), the AM rate (Hz) and the modulation index.
    trend : tuple
        Result of ``_sinusoid_and_trend`` on the envelope: phase of the modulation and slow trend.

    Returns
    -------
    tuple or None
        ``(rate_hz, index, gain)``, ``gain`` being the energy the modulation explains over the
        energy the model leaves; or None when the caller should keep the envelope estimate: the span
        is too short, the model explains less than ``HARM_FIT_MIN_R2`` of the band-limited tail,
        or its modulation explains less than ``HARM_FIT_MIN_GAIN`` times the energy the model
        leaves unexplained (an unmodulated tail in noise, FM, a gliding pitch: the sidebands the
        fit would report are then below what it cannot explain). Also None for a carrier above
        ``2 * AM_MAX_HZ``: the sideband of another harmonic then shows in the envelope of the
        fundamental at ``fc - fm``, above every rate that is searched, so the envelope has no
        such bias (and the cost of the fit grows with the carrier).
    """
    if fc > 2.0 * AM_MAX_HZ:
        return None
    phase0, coef, t0, span = trend
    seg = np.asarray(x[a:b], dtype=np.float64)
    if not np.all(np.isfinite(seg)):
        return None
    t_full = np.arange(a, b) / sr
    trend_db = np.polynomial.polynomial.polyval(2.0 * (t_full - t0) / span - 1.0, coef)
    flat = seg * 10.0 ** (-(trend_db - trend_db.mean()) / 20.0)
    cutoff, width = HARM_FIT_CUTOFF_REL * fc, HARM_FIT_WIDTH_REL * fc
    f_stop = cutoff + width / 2
    if f_stop >= 0.45 * sr:
        return None
    n_taps, beta = kaiserord(HARM_FIT_ATTEN_DB, width / (sr / 2))
    n_taps |= 1
    half = n_taps // 2
    step = max(1, int(sr / (2.2 * f_stop)))
    if len(flat) < max(step * 16, n_taps) or len(flat) / sr * rate < HARM_FIT_MIN_CYCLES:
        return None
    taps = firwin(n_taps, cutoff, window=("kaiser", beta), fs=sr)
    pos = np.arange(0, len(flat), step)
    y = fftconvolve(flat, taps, mode="same")[pos]
    t = (a + pos) / sr - t0
    # taps (as indices into ``taps``) that see samples inside the window, per decimated sample
    first = np.maximum(pos - (len(flat) - 1), -half) + half
    last = np.minimum(pos, half) + half
    n_harm = max(1, int((f_stop + rate) / fc))
    total = float(y @ y)
    if total <= 0:
        return None

    model = _AmModel(t, 2.0 * pos / len(flat) - 1.0, y, taps, first, last, sr)
    # search ranges around the envelope estimates: their resolution is about 1 / window length
    d_fc, d_fm = max(0.6, 0.25 * sr / len(flat)), max(1.0, 0.35 * sr / len(flat))
    # the rates the envelope search covers, with the slack of its own resolution at the top
    fm_range = (
        max(AM_MIN_HZ, MIN_CYCLES * sr / len(flat)),
        max(min(AM_MAX_HZ, AM_MAX_REL * fc), rate) + 1.0,
    )
    m0 = float(np.clip(index, 0.02, 0.9))
    starts = [(rate, phase0)]
    # the mirror rate, unless it is inside the first search range or outside the rates searched at all
    if abs(fc - 2.0 * rate) > 0.5 * d_fm and AM_MIN_HZ <= fc - rate <= AM_MAX_REL * fc:
        starts.append((fc - rate, -phase0))
    # the first HARM_FIT_COARSE harmonics alone first: their basin in fc is wider than that of the top one
    stages = (HARM_FIT_COARSE, n_harm) if n_harm > HARM_FIT_COARSE else (n_harm,)
    fits: list[tuple[float, np.ndarray]] = []
    for fm0, ph0 in starts:
        u0 = 0.5 * m0 * np.exp(1j * ph0)
        theta0 = np.array([fc, fm0, u0.real, u0.imag, 0.0, 0.0])
        try:
            cost, theta = _search_am_model(model, theta0, d_fc, d_fm, fm_range, stages)
        except (ValueError, np.linalg.LinAlgError):
            log.debug("harmonic AM fit failed at fc %.2f Hz, fm %.2f Hz", fc, fm0)
            fits.append((np.inf, theta0))
            continue
        fits.append((cost, theta))
    # the mirror replaces the envelope's rate only when it fits clearly better: for a carrier whose
    # harmonics have equal levels (a pulse train) both rates describe the same lines
    best = fits[0]
    if len(fits) > 1 and fits[1][0] < HARM_FIT_MIRROR_GAIN * fits[0][0]:
        best = fits[1]
    if not np.isfinite(best[0]):
        return None
    left = 2.0 * best[0]  # residual sum of squares with the modulation
    plain = model.residual(np.concatenate([best[1][:2], [0.0, 0.0], best[1][4:]]), n_harm)
    explained = float(plain @ plain) - left  # what the modulation explains beyond the bare carrier
    log.debug(
        "harmonic AM fit: fc %.2f Hz, fm %.2f Hz, model explains %.4f, modulation %.3g times the rest",
        best[1][0],
        best[1][1],
        1.0 - left / total,
        explained / max(left, 1e-300),
    )
    if 1.0 - left / total < HARM_FIT_MIN_R2 or explained < HARM_FIT_MIN_GAIN * left:
        return None
    gain = explained / max(left, 1e-300)
    return float(best[1][1]), min(float(2.0 * np.hypot(best[1][2], best[1][3])), 0.98), float(gain)


def am_features(
    x: np.ndarray, sr: int, onset: int, start_ms: float, end_ms: float, f0_hz: float
) -> dict[str, float]:
    """AM of the tail: rate and depth of the envelope of the fundamental (a 20 ms RMS without pitch).

    With pitch the envelope comes from one-period demodulation at the carrier (see
    ``_carrier_envelope``), so rates up to ``AM_MAX_REL * f0`` are resolvable (25 Hz on a 50 Hz tail:
    the carrier-period window passes it with a gain of 0.64, which is corrected). The log envelope is
    fitted jointly with a cubic trend (``dominant_modulation``).

    Returns
    -------
    dict
        ``am_rate_hz``; ``am_depth_db`` (peak-to-peak, twice the fitted dB sine amplitude) and
        ``am_depth_pct``: the modulation index in percent, the envelope being ``mean * (1 + m sin)``,
        so "30 % depth" is an envelope between 0.7 and 1.3 of its mean, and ``am_depth_db`` =
        ``20 log10((1 + m) / (1 - m))`` its peak-to-peak in dB (5.4 dB for 30 %). Both are corrected
        for the smoothing of the window.

    Notes
    -----
    The envelope of the fundamental alone is biased when sidebands of other harmonics reach it:
    for a rate close to half the carrier, ``f0 + fm`` and ``2 f0 - fm`` are one spectral line (+7
    points for 25 Hz at 30 % on a 50 Hz saw, up to 16 points on an asymmetric shaper), and a tail
    whose fundamental is weaker than its second harmonic reads the mirror rate ``f0 - fm``. With
    pitch, the envelope estimate is therefore only the start of ``_harmonic_am_fit``, which fits
    every harmonic with its own amplitude and one shared modulation. Its rate and index replace
    the envelope's when the model explains the tail and its modulation stands clear of what the
    model leaves unexplained. The model is a periodic carrier, so a window that starts while the
    pitch still falls is refused or fits weakly: the fit is then repeated on the later parts of
    the window (``HARM_FIT_SKIPS``) and the part whose modulation stands clearest wins, the
    modulation being taken as steady over the tail. When no part is
    accepted (no modulation, FM, a pitch that never settles, a second modulation rate, inharmonic
    partials, noise) the envelope estimate is kept, with the bias described above.
    """
    nan = float("nan")
    out = {"am_rate_hz": nan, "am_depth_db": nan, "am_depth_pct": nan}
    if end_ms - start_ms < MIN_TAIL_MS:
        return out
    a, b = onset + int(start_ms * sr / 1000), onset + int(end_ms * sr / 1000)
    a, b = max(a, 0), min(b, len(x))
    if b - a < 16:
        return out
    fc: float | None = None
    if np.isfinite(f0_hz) and f0_hz > 0:
        res = _carrier_envelope(x, sr, a, b, f0_hz)
        if res is None:
            return out
        t, env, fc, win_s = res
        fmax = min(AM_MAX_HZ, AM_MAX_REL * fc)
    else:
        win, hop = int(0.02 * sr), int(sr * ENV_HOP_MS / 1000)
        csum = np.concatenate([[0.0], np.cumsum(np.asarray(x, dtype=np.float64) ** 2)])
        centres = np.arange(a, b, hop)
        lo, hi = np.clip(centres - win // 2, 0, len(x)), np.clip(centres + win // 2, 0, len(x))
        env = 10 * np.log10((csum[hi] - csum[lo]) / np.maximum(hi - lo, 1) + 1e-20)
        t = centres / sr
        fmax, win_s = AM_MAX_HZ, win / sr
    rate, amp = dominant_modulation(t, env, AM_MIN_HZ, fmax)
    if not np.isfinite(rate):
        return out
    # the window smooths a modulation of rate fm by sinc(fm * W): invert the dB amplitude to the index
    # the window passed, then undo the smoothing
    index = min(am_index_from_db_amplitude(amp) / max(float(np.abs(np.sinc(rate * win_s))), 0.2), 0.98)
    if fc is not None:
        trend = _sinusoid_and_trend(t, env, rate)
        best: tuple[float, float, float] | None = None
        for skip in HARM_FIT_SKIPS if trend is not None else ():
            fit = _harmonic_am_fit(x, sr, a + int(skip * (b - a)), b, fc, rate, index, trend)
            if fit is not None and (best is None or fit[2] > best[2]):
                best = fit
            if best is not None and best[2] >= HARM_FIT_SURE_GAIN:
                break
        if best is not None:
            rate, index = best[:2]
    out.update(
        am_rate_hz=rate,
        am_depth_db=20 * np.log10((1 + index) / (1 - index)),
        am_depth_pct=100.0 * index,
    )
    return out


def fm_features(
    x: np.ndarray, sr: int, onset: int, start_ms: float, end_ms: float, f0_hz: float
) -> dict[str, float]:
    """FM of the tail fundamental from the instantaneous frequency of the band around f0.

    ``fm_depth_cents`` is the fitted sine amplitude (peak deviation) in cents. Rates up to
    ``FM_MAX_REL * f0`` are resolvable (faster FM overlaps the neighbouring harmonics).
    """
    nan = float("nan")
    out = {"fm_rate_hz": nan, "fm_depth_cents": nan}
    if end_ms - start_ms < MIN_TAIL_MS or not np.isfinite(f0_hz) or f0_hz <= 0:
        return out
    res = _fundamental_analytic(
        x, sr, onset + int(start_ms * sr / 1000), onset + int(end_ms * sr / 1000), f0_hz
    )
    if res is None:
        return out
    t, _, inst = res
    cents = 1200 * np.log2(np.clip(inst, 1.0, None) / f0_hz)
    rate, amp = dominant_modulation(t, cents, FM_MIN_HZ, min(FM_MAX_HZ, FM_MAX_REL * f0_hz))
    out.update(fm_rate_hz=rate, fm_depth_cents=amp)
    return out


def rebound_features(
    env_t_ms: np.ndarray, env_db: np.ndarray, start_ms: float, bpm: float | None
) -> dict[str, float]:
    """Envelope rebound after the first dip of the tail, and the offbeat bounce when BPM is known.

    ``env_rebound_db`` is the rise from the first local minimum after ``start_ms`` to the following
    maximum. ``offbeat_bounce_db`` is the mean level around half a beat minus around 0.3 beat.
    """
    nan = float("nan")
    out = {"env_rebound_db": nan, "env_rebound_ms": nan, "offbeat_bounce_db": nan}
    sel = env_t_ms >= start_ms
    t, e = env_t_ms[sel], env_db[sel]
    if len(e) >= 5:
        smooth = np.convolve(e, np.ones(3) / 3, mode="same")
        i_min = int(np.argmin(smooth[: max(2, len(smooth) * 2 // 3)]))
        i_max = i_min + int(np.argmax(smooth[i_min:]))
        out["env_rebound_db"] = float(smooth[i_max] - smooth[i_min])
        out["env_rebound_ms"] = float(t[i_max]) if out["env_rebound_db"] > 1.0 else nan
    if bpm:
        beat = 60000.0 / bpm
        around = lambda c: (env_t_ms >= (c - 0.05) * beat) & (env_t_ms <= (c + 0.05) * beat)  # noqa: E731
        off, mid = around(0.5), around(0.3)
        if off.any() and mid.any() and env_t_ms[-1] >= 0.55 * beat:
            out["offbeat_bounce_db"] = float(env_db[off].mean() - env_db[mid].mean())
    return out
