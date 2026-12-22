"""Regression tests from the real-library run: trackers must never raise on legal input.

The first re-analysis of the library after the pitch rewrite (D-178) failed 15 percent of the files:
``ParameterError`` from librosa (pYIN frame shorter than its minimum for a high steady pitch) and
``IndexError`` in the SHS STFT (a clamped last frame reaching past the padded signal on a short
input). The fixtures here are synthetic and reproduce both classes.
"""

from __future__ import annotations

import warnings

import numpy as np
import pytest

from kicklab.features import pitch as pt
from kicklab.tests.synth import SR, KickSpec, make_kick

warnings.filterwarnings("ignore", category=RuntimeWarning)


def _signal(spec: KickSpec) -> np.ndarray:
    return make_kick(spec)[int(spec.lead_ms * SR / 1000) :]


@pytest.mark.parametrize("f_end", [150.0, 250.0, 400.0, 700.0])
@pytest.mark.parametrize("wave", ["sine", "tanh", "saw"])
def test_a_high_steady_pitch_never_breaks_pyin(f_end: float, wave: str) -> None:
    """A tonal kick that settles at 150 to 700 Hz needs a pYIN frame above librosa's minimum."""
    spec = KickSpec(wave=wave, f_start=max(2.0 * f_end, 400.0), f_end=f_end, tau_ms=30.0)
    x = _signal(spec)
    n = int(len(x) / SR * 1000 / pt.HOP_MS)
    f0, prob = pt.track_pyin(x, SR, n)
    assert f0.shape == prob.shape == (n,)
    assert np.isfinite(prob).all() and prob.min() >= 0.0 and prob.max() <= 1.0
    res = pt.track_pitch(x, SR, 0, len(x), 10.0, 100.0, use_pesto=False)
    assert res.midi.shape == (n,) or len(res.midi) > 0
    assert 8000 / pt.FMIN < pt.PYIN_MIN_FRAME


@pytest.mark.parametrize("n_samples", [600, 1500, 2047, 2048, 2049, 3000, 3351, 4096, 4097, 6000, 9000])
@pytest.mark.parametrize("tracker", ["pyin", "shs"])
def test_short_inputs_never_raise_in_any_tracker(n_samples: int, tracker: str) -> None:
    """Every input length around the SHS windows (2048 to 4096) and frame counts up to the signal length."""
    fn = {"pyin": pt.track_pyin, "shs": pt.track_shs}[tracker]
    x = _signal(KickSpec(wave="tanh", f_start=300.0, f_end=50.0, tau_ms=30.0))[:n_samples]
    for frames in (1, 3, int(len(x) / SR * 1000 / pt.HOP_MS) + 1, 40):
        f0, conf = fn(x, SR, frames)
        assert f0.shape == conf.shape == (frames,)
        assert np.isfinite(conf).all() and conf.min() >= 0.0 and conf.max() <= 1.0


@pytest.mark.parametrize("n_samples", [1200, 2500, 3300, 3351, 5000, 12000])
def test_track_pitch_never_raises_on_short_or_odd_lengths(n_samples: int) -> None:
    rng = np.random.default_rng(n_samples)
    for sig in (
        _signal(KickSpec(wave="saw", f_start=500.0, f_end=60.0, tau_ms=20.0))[:n_samples],
        0.3 * rng.standard_normal(n_samples),
    ):
        res = pt.track_pitch(sig, SR, 0, len(sig), 8.0, 60.0, use_pesto=False)
        assert np.isfinite(res.confidence).all()


@pytest.mark.parametrize("f_end", [60.0, 120.0, 250.0, 400.0, 700.0])
@pytest.mark.parametrize("wave", ["sine", "tanh", "saw"])
def test_pyin_never_warns_about_a_frame_shorter_than_two_periods_of_fmin(f_end: float, wave: str) -> None:
    """librosa warns (UserWarning) when fewer than two periods of fmin fit into the frame: an error here.

    The real run of the private song sources logged it for kicks that settle at a high pitch (frame of
    272 samples at 8 kHz against 2 * 8000 / 30 = 533 needed); the lowest pitch pYIN may report then
    rises with the frame length instead of letting the estimate degrade silently.
    """
    spec = KickSpec(wave=wave, f_start=max(2.0 * f_end, 400.0), f_end=f_end, tau_ms=30.0)
    x = _signal(spec)
    n = int(len(x) / SR * 1000 / pt.HOP_MS)
    with warnings.catch_warnings():
        warnings.simplefilter("error", UserWarning)
        f0, prob = pt.track_pyin(x, SR, n)
        res = pt.track_pitch(x, SR, 0, len(x), 10.0, 100.0, use_pesto=False)
    assert f0.shape == prob.shape == (n,)
    assert np.isfinite(res.confidence).all()


def test_pyin_raw_lifts_fmin_so_that_two_periods_fit_the_frame() -> None:
    y = np.sin(2 * np.pi * 300.0 * np.arange(4000) / pt.PYIN_SR)
    for frame in (pt.PYIN_MIN_FRAME, 300, 536, 1024):
        with warnings.catch_warnings():
            warnings.simplefilter("error", UserWarning)
            f0, prob = pt._pyin_raw(y, frame, pt.FMIN)
        assert f0.shape == prob.shape
        voiced = f0[np.isfinite(f0)]
        assert len(voiced) > 0
        assert np.all(np.abs(1200 * np.log2(voiced / 300.0)) < 50)


@pytest.mark.parametrize(("f0", "start_ms"), [(400.0, 17.3), (400.0, 22.4), (500.0, 18.0), (700.0, 16.1)])
def test_a_high_pitch_with_an_off_grid_analysis_start_does_not_raise(f0: float, start_ms: float) -> None:
    """A tok of 17.3 ms puts the track nodes off the frame grid; some frames then see only the
    negative side lobes of the line filter, which made the refinement solve a singular system."""
    t = np.arange(int(0.3 * SR)) / SR
    x = 0.6 * np.sin(2 * np.pi * f0 * t)
    res = pt.track_pitch(x, SR, 0, len(x), start_ms, 120.0, use_pesto=False)
    got = res.raw["pyin"][np.isfinite(res.raw["pyin"])]
    assert len(got) > 20 and np.abs(1200 * np.log2(got / f0)).max() < 20.0
