"""Acceptance tests P2-ANA-014 to 018 and 025: pitch trackers, consensus, envelope fit, key check.

Synthetic fixtures only (``kicklab.tests.synth``); no library audio. Each tracker is tested alone
(``track_pyin``, ``track_shs``, ``track_pesto`` called directly) and through ``track_pitch``.

Definitions used by the assertions (see ``kicklab.features.pitch``):

* pYIN *confident* frame: finite f0 and voiced probability at least ``PYIN_CONFIDENT`` (0.5).
* SHS *voiced/confident* frame: finite f0 (confidence at least 0.5).
* PESTO *confident* frame: finite f0 and confidence at least ``PESTO_CONF`` (0.5).
"""

from __future__ import annotations

import subprocess
import warnings
from pathlib import Path

import numpy as np
import pytest

from kicklab.features import keycheck, segment
from kicklab.features import pitch as pt
from kicklab.tests.synth import SR, KickSpec, make_kick, pitch_curve

warnings.filterwarnings("ignore", category=RuntimeWarning)

TOL_PYIN, TOL_SHS, TOL_PESTO = 20.0, 30.0, 50.0
ACCEPTANCE = KickSpec(wave="sine", f_start=300.0, f_end=55.0)  # P2-ANA-014: falling sine 300 Hz to 55 Hz


def _onset_signal(spec: KickSpec) -> tuple[np.ndarray, int, np.ndarray, np.ndarray]:
    """Signal from the true onset, frame count, frame times (ms) and true pitch per frame."""
    x = make_kick(spec)[int(spec.lead_ms * SR / 1000) :]
    n = int(len(x) / SR * 1000 / pt.HOP_MS)
    t = pt.grid(n)
    return x, n, t, pitch_curve(spec, t / 1000)


def _live(spec: KickSpec, t: np.ndarray) -> np.ndarray:
    """Frames where the synthetic kick still sounds (hold plus half the release)."""
    return t < spec.hold_ms + 0.5 * spec.release_ms


def _cents(f: np.ndarray, ref: np.ndarray) -> np.ndarray:
    with np.errstate(divide="ignore", invalid="ignore"):
        return 1200.0 * np.log2(f / ref)


def _clipped_tail(f0: float, octave_mix: float = 0.2, drive: float = 8.0) -> np.ndarray:
    """Heavily clipped tonal tail: an octave layer plus a weak fundamental, hard clipped (onset at 0)."""
    t = np.arange(int(0.6 * SR)) / SR
    phase = 2 * np.pi * f0 * t
    tone = np.clip(drive * (np.sin(2 * phase) + octave_mix * np.sin(phase + 0.3)), -1.0, 1.0)
    env = np.clip(t / 0.001, 0, 1) * np.where(t < 0.45, 1.0, 10 ** (-60 * (t - 0.45) / 0.15 / 20))
    return 0.8 * tone * env


def _pesto() -> None:
    pytest.importorskip("pesto")  # installed in CI (tools/requirements.txt)
    if not pt.pesto_available():
        pytest.skip("PESTO model did not load")


# --------------------------------------------------------------------------- P2-ANA-014 pYIN


@pytest.mark.parametrize(
    ("tau", "f_end"),
    [(20, 55), (30, 55), (60, 55), (20, 45), (30, 45), (60, 70), (30, 70), (20, 70)],
)
def test_pyin_alone_recovers_falling_sine_within_20_cents_on_confident_frames(
    tau: float, f_end: float
) -> None:
    """Acceptance: synthetic falling sine 300 Hz to 55 Hz recovered within 20 cents on confident frames."""
    spec = KickSpec(wave="sine", f_start=300.0, f_end=f_end, tau_ms=tau)
    x, n, t, true = _onset_signal(spec)
    f0, prob = pt.track_pyin(x, SR, n)
    confident = np.isfinite(f0) & (prob >= pt.PYIN_CONFIDENT) & _live(spec, t)
    assert confident.sum() >= 55  # not vacuous: most of the 30 to 375 ms span (70 frames)
    assert np.abs(_cents(f0, true))[confident].max() < TOL_PYIN
    # Stricter than the acceptance: every voiced frame, including the early falling frames whose
    # voiced probability stays below 0.5 because their window reaches back to the analysis start.
    voiced = np.isfinite(f0) & _live(spec, t)
    falling = voiced & (pt.hz_to_midi(true) - pt.hz_to_midi(f_end) >= 1.0)
    assert falling.sum() >= 2  # frames still more than a semitone above the end note are tracked
    err = np.abs(_cents(f0, true))[voiced]
    assert err.max() < TOL_PYIN, f"max {err.max():.1f} cents"


def test_pyin_acceptance_fixture_is_exactly_300_to_55() -> None:
    assert (ACCEPTANCE.wave, ACCEPTANCE.f_start, ACCEPTANCE.f_end, ACCEPTANCE.curvature) == (
        "sine",
        300.0,
        55.0,
        1.0,
    )
    x, n, t, true = _onset_signal(ACCEPTANCE)
    assert true[0] == pytest.approx(300.0) and true[-1] == pytest.approx(55.0, abs=0.01)
    f0, prob = pt.track_pyin(x, SR, n)
    confident = np.isfinite(f0) & (prob >= pt.PYIN_CONFIDENT) & _live(ACCEPTANCE, t)
    assert confident.sum() >= 55
    assert np.abs(_cents(f0, true))[confident].max() < TOL_PYIN


def test_pyin_uses_a_1khz_low_passed_copy() -> None:
    """A loud 3 kHz partial above the 1 kHz cutoff does not move pYIN by more than a cent."""
    x, n, _, _ = _onset_signal(ACCEPTANCE)
    hiss = 0.3 * np.sin(2 * np.pi * 3000.0 * np.arange(len(x)) / SR)
    a, pa = pt.track_pyin(x, SR, n)
    b, _ = pt.track_pyin(x + hiss, SR, n)
    both = np.isfinite(a) & np.isfinite(b) & (pa >= pt.PYIN_CONFIDENT)
    assert pt.PYIN_LOWPASS_HZ == pytest.approx(1000.0)
    assert both.sum() >= 60 and np.abs(_cents(a, b))[both].max() < 1.0


def _first_frame_index() -> int:
    return int(np.ceil(pt.TRACK_START_MS / pt.HOP_MS))


@pytest.mark.parametrize("tok_ms", [5.0, 10.0, 15.0, 20.0, 25.0, 30.0])
def test_frames_before_30ms_are_never_tracked(tok_ms: float, monkeypatch: pytest.MonkeyPatch) -> None:
    """Acceptance: frames before 30 ms are never tracked (every tracker, consensus and fitted curve)."""
    spec = KickSpec(wave="tanh", f_start=400.0, f_end=50.0, tau_ms=20.0)
    x = make_kick(spec)
    onset = int(spec.lead_ms * SR / 1000)
    fitted: list[tuple[np.ndarray, np.ndarray]] = []
    real_fit = pt.fit_envelope

    def spy(t: np.ndarray, m: np.ndarray) -> dict[str, float]:
        fitted.append((np.asarray(t).copy(), np.asarray(m).copy()))
        return real_fit(t, m)

    monkeypatch.setattr(pt, "fit_envelope", spy)
    res = pt.track_pitch(x, SR, onset, onset + int(0.5 * SR), tok_ms, 120.0, use_pesto=True)
    early = res.t_ms < pt.TRACK_START_MS
    assert early.sum() == _first_frame_index() and early.any()
    for name, f in res.raw.items():
        assert np.isnan(f[early]).all(), name
        assert np.isfinite(f[~early]).sum() > 50, name  # tracking does run from 30 ms
    assert np.isnan(res.midi[early]).all()
    assert (res.confidence[early] == 0).all() and not res.rejected[early].any()
    assert len(fitted) == 1
    t_fit, m_fit = fitted[0]
    assert np.isnan(m_fit[t_fit < pt.TRACK_START_MS]).all()
    assert pt.TRACK_START_MS <= res.features["pitch_first_ms"] <= 45.0
    assert np.isfinite(res.features["pitch_midi_50ms"])


@pytest.mark.parametrize("tracker", ["pyin", "shs", "pesto"])
def test_each_tracker_alone_outputs_nothing_before_30ms(tracker: str) -> None:
    if tracker == "pesto":
        _pesto()
    fn = {"pyin": pt.track_pyin, "shs": pt.track_shs, "pesto": pt.track_pesto}[tracker]
    x, n, t, _ = _onset_signal(KickSpec(wave="sine", f_start=300.0, f_end=55.0))
    f0, conf = fn(x, SR, n)
    early = t < pt.TRACK_START_MS
    assert len(f0) == len(conf) == n
    assert np.isnan(f0[early]).all() and (conf[early] == 0).all()
    assert np.isfinite(f0[~early]).sum() > 50


def test_audio_before_the_analysis_start_is_never_used() -> None:
    """Replacing everything before the analysis start (15 ms, or the tok end) changes no output."""
    spec = KickSpec(wave="tanh", f_start=300.0, f_end=55.0, tau_ms=30.0)
    x = make_kick(spec)
    onset = int(spec.lead_ms * SR / 1000)
    garbage = x.copy()
    cut = onset + round(pt.context_start(5.0) * SR / 1000)
    garbage[onset:cut] = np.random.default_rng(1).uniform(-1, 1, cut - onset)
    a = pt.track_pitch(x, SR, onset, onset + int(0.5 * SR), 5.0, 120.0, use_pesto=False)
    b = pt.track_pitch(garbage, SR, onset, onset + int(0.5 * SR), 5.0, 120.0, use_pesto=False)
    np.testing.assert_array_equal(a.midi, b.midi)
    assert pt.context_start(5.0) == pt.CONTEXT_MS and pt.context_start(25.0) == 25.0
    assert pt.context_start(40.0) == pt.TRACK_START_MS and pt.context_start(float("nan")) == pt.CONTEXT_MS


def test_fit_envelope_ignores_frames_before_30ms() -> None:
    t = np.arange(0, 400, 5.0)
    m = 31 + 25 * np.exp(-t / 40)
    garbage = m.copy()
    garbage[t < 30] = 90.0
    clean = m.copy()
    clean[t < 30] = np.nan
    a, b = pt.fit_envelope(t, garbage), pt.fit_envelope(t, clean)
    assert a == b
    assert a["pitch_first_ms"] == 30.0 and a["pitch_start_midi"] == pytest.approx(56, abs=0.05)


@pytest.mark.parametrize("tracker", ["pyin", "shs", "pesto"])
def test_trackers_survive_empty_silent_short_and_nan_input(tracker: str) -> None:
    if tracker == "pesto":
        _pesto()
    fn = {"pyin": pt.track_pyin, "shs": pt.track_shs, "pesto": pt.track_pesto}[tracker]
    x, n, _, _ = _onset_signal(ACCEPTANCE)
    nan_in = x.copy()
    nan_in[5000:5100] = np.nan
    for sig, frames in ((np.zeros(0), 4), (np.zeros(SR // 2), 100), (x[: SR // 50], 4), (nan_in, n)):
        f0, conf = fn(sig, SR, frames)
        assert f0.shape == conf.shape == (frames,)
        assert np.isfinite(conf).all() and conf.min() >= 0.0 and conf.max() <= 1.0
        if not np.any(sig):
            assert np.isnan(f0).all()


def test_track_pitch_on_silence_and_very_short_input() -> None:
    for sig in (np.zeros(SR // 2), np.zeros(SR // 100)):
        res = pt.track_pitch(sig, SR, 0, len(sig), 5.0, 100.0, use_pesto=False)
        assert np.isnan(res.midi).all() and res.features["pitch_fit_ok"] == 0.0
        assert np.isnan(res.features["pitch_rejected_ratio"])


# --------------------------------------------------------------------------- P2-ANA-015 SHS


@pytest.mark.parametrize("f0", [45.0, 50.0, 55.0])
def test_shs_recovers_heavily_clipped_tail_where_pyin_fails(f0: float) -> None:
    """Acceptance: heavily clipped synthetic tonal tail fundamental recovered within 30 cents
    where pYIN fails."""
    x = _clipped_tail(f0)
    n = int(len(x) / SR * 1000 / pt.HOP_MS)
    t = pt.grid(n)
    tail = (t >= 60) & (t <= 400)
    fp, pp = pt.track_pyin(x, SR, n)
    pyin_ok = np.isfinite(fp) & (pp >= pt.PYIN_CONFIDENT) & (np.abs(_cents(fp, f0)) <= TOL_SHS)
    assert not pyin_ok[tail].any()  # pYIN fails on every tail frame (octave error or not confident)
    assert np.nanmedian(np.abs(_cents(fp, f0))[tail]) > 1000  # it reads the octave above
    fs_, cs = pt.track_shs(x, SR, n)
    voiced = np.isfinite(fs_) & tail
    assert voiced.sum() >= 0.9 * tail.sum()
    assert np.abs(_cents(fs_, f0))[voiced].max() < TOL_SHS
    assert cs.min() >= 0.0 and cs.max() <= 1.0


def test_clipped_tail_is_heavily_clipped() -> None:
    x = _clipped_tail(50.0)
    body = np.abs(x[int(0.05 * SR) : int(0.4 * SR)])
    assert np.mean(body >= 0.8 - 1e-9) > 0.5  # more than half of the samples sit on the clip level


def _noise(seconds: float = 0.5) -> np.ndarray:
    return np.random.default_rng(7).standard_normal(int(seconds * SR)) * 0.3


@pytest.mark.parametrize(
    "signal",
    ["falling_sine", "clipped_tail", "tanh_kick", "silence", "noise", "short", "nan"],
)
def test_shs_confidence_lies_in_0_to_1(signal: str) -> None:
    """Acceptance: per-frame confidence output in 0 to 1 (min and max over all frames)."""
    sigs = {
        "falling_sine": lambda: _onset_signal(ACCEPTANCE)[0],
        "clipped_tail": lambda: _clipped_tail(50.0),
        "tanh_kick": lambda: _onset_signal(KickSpec(wave="tanh", drive=10.0))[0],
        "silence": lambda: np.zeros(SR // 2),
        "noise": _noise,
        "short": lambda: _noise(0.02),
        "nan": lambda: np.where(np.arange(SR // 2) % 97 == 0, np.nan, _noise()),
    }
    x = sigs[signal]()
    n = max(1, int(len(x) / SR * 1000 / pt.HOP_MS))
    f0, conf = pt.track_shs(x, SR, n)
    assert conf.shape == (n,) and np.isfinite(conf).all()
    assert conf.min() >= 0.0 and conf.max() <= 1.0
    assert np.isnan(f0[conf < 0.5]).all()  # voiced exactly where the confidence reaches 0.5
    if signal in {"falling_sine", "clipped_tail", "tanh_kick"}:
        assert conf.max() > 0.9
    if signal == "silence":
        assert conf.max() == 0.0


def test_shs_confidence_mapping() -> None:
    c = pt.shs_confidence(np.array([-np.inf, np.nan, -100.0, 0.0, 12.0, 24.0, 36.0, 100.0, np.inf]))
    assert c.min() >= 0 and c.max() <= 1 and np.all(np.diff(c[2:]) >= 0)
    assert c[0] == 0 and c[1] == 0 and c[4] == pytest.approx(0.5) and c[-1] == 1


# --------------------------------------------------------------------------- P2-ANA-016 PESTO


PESTO_FIXTURES = [
    ACCEPTANCE,
    KickSpec(wave="sine", f_start=300.0, f_end=55.0, tau_ms=30.0),
    KickSpec(wave="sine", f_start=300.0, f_end=55.0, tau_ms=60.0),
    KickSpec(wave="sine", f_start=300.0, f_end=45.0, tau_ms=30.0),
    KickSpec(wave="sine", f_start=300.0, f_end=70.0, tau_ms=30.0),
    KickSpec(wave="tanh", f_start=300.0, f_end=50.0, tau_ms=60.0, hold_ms=350, release_ms=200, length_ms=700),
    KickSpec(wave="saw", f_start=500.0, f_end=45.0, tau_ms=20.0),
]


@pytest.mark.parametrize(
    "spec", PESTO_FIXTURES, ids=lambda s: f"{s.wave}-{s.f_start:.0f}-{s.f_end:.0f}-{s.tau_ms:.0f}"
)
def test_pesto_alone_returns_framewise_pitch_and_confidence_within_50_cents(spec: KickSpec) -> None:
    """Acceptance: estimator returns frame-wise pitch and confidence for the synthetic fixture
    within 50 cents."""
    _pesto()
    x, n, t, true = _onset_signal(spec)
    f0, conf = pt.track_pesto(x, SR, n)
    assert f0.shape == conf.shape == (n,)
    assert conf.min() >= 0.0 and conf.max() <= 1.0
    confident = np.isfinite(f0) & (conf >= pt.PESTO_CONF) & _live(spec, t)
    assert confident.sum() >= 55  # not vacuous: most frames from 30 ms to the release
    err = np.abs(_cents(f0, true))[confident]
    assert err.max() < TOL_PESTO, f"max {err.max():.1f} cents"


WEIGHT_SUFFIXES = (".pt", ".pth", ".ckpt", ".onnx", ".npz", ".safetensors", ".h5", ".tflite", ".pb")


def _git(*args: str) -> str:
    root = Path(__file__).resolve().parents[3]
    return subprocess.run(["git", *args], cwd=root, capture_output=True, text=True, check=True).stdout


def _repo_root() -> Path:
    return Path(_git("rev-parse", "--show-toplevel").strip()).resolve()


def test_no_model_weights_are_committed() -> None:
    """Acceptance: model weights are downloaded at runtime only, never committed."""
    tracked = _git("ls-files").splitlines()
    assert len(tracked) > 100  # really listed the repository
    weights = [p for p in tracked if p.lower().endswith(WEIGHT_SUFFIXES)]
    assert weights == []


def _inside_tracked_tree(path: Path) -> bool:
    """True if ``path`` lies in the repository and is not git-ignored."""
    path, root = Path(path).resolve(), _repo_root()
    try:
        rel = path.relative_to(root)
    except ValueError:
        return False
    ignored = (
        subprocess.run(["git", "check-ignore", "-q", str(rel)], cwd=root, capture_output=True).returncode == 0
    )
    return not ignored


def test_model_loaders_and_weights_live_outside_the_tracked_tree() -> None:
    from kicklab import embed

    assert not _inside_tracked_tree(embed.CHECKPOINT)  # PANN Cnn14, downloaded into ~/panns_data
    pesto = pytest.importorskip("pesto")
    pkg = Path(pesto.__file__).parent
    assert not _inside_tracked_tree(pkg / "loader.py")
    ckpt = pkg / "weights" / "mir-1k_g7.ckpt"
    assert ckpt.is_file() and not _inside_tracked_tree(ckpt)


def test_model_weight_licences_are_listed() -> None:
    text = (_repo_root() / "docs" / "LICENSES.md").read_text(encoding="utf-8")
    for needle in (
        "pesto-pitch==2.0.1",
        "mir-1k_g7",
        "LGPL-3.0",
        "Cnn14_mAP=0.431.pth",
        "zenodo.org/record/3987831",
    ):
        assert needle in text, needle
    assert "CC BY 4.0" in text and "never" in text.lower()
    reqs = (_repo_root() / "tools" / "requirements.txt").read_text(encoding="utf-8")
    assert "pesto-pitch==2.0.1" in reqs and "panns-inference==0.1.1" in reqs


# --------------------------------------------------------------------------- P2-ANA-017 consensus


def _forced(monkeypatch: pytest.MonkeyPatch, cents: float, window: tuple[float, float]) -> None:
    """Make PESTO read ``cents`` off between ``window`` ms (onset grid)."""
    real = pt.track_pesto

    def off(x: np.ndarray, sr: int, n: int, warp: pt.Warp | None = None) -> tuple[np.ndarray, np.ndarray]:
        f, c = real(x, sr, n, warp)
        t = pt.grid(n)
        sel = (t >= window[0]) & (t < window[1])
        return np.where(sel, f * 2 ** (cents / 1200), f), c

    monkeypatch.setattr(pt, "track_pesto", off)


def test_one_estimator_forced_100_cents_off_has_those_frames_rejected(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    """Acceptance: fixture with one estimator forced 100 cents off has those frames rejected;
    rejected frame ratio reported in output."""
    _pesto()
    spec = KickSpec(wave="tanh", f_start=300.0, f_end=55.0, tau_ms=30.0)
    x = make_kick(spec)
    onset = int(spec.lead_ms * SR / 1000)
    clean = pt.track_pitch(x, SR, onset, onset + int(0.45 * SR), 5.0, 100.0)
    _forced(monkeypatch, 100.0, (150.0, 300.0))
    res = pt.track_pitch(x, SR, onset, onset + int(0.45 * SR), 5.0, 100.0)
    t = res.t_ms
    forced = (t >= 150) & (t < 300) & np.isfinite(res.raw["pesto"])
    assert forced.sum() >= 25
    assert np.isnan(res.midi[forced]).all() and res.rejected[forced].all()
    assert (res.confidence[forced] == 0).all()
    outside = (t >= pt.TRACK_START_MS) & ~((t >= 150) & (t < 300))
    np.testing.assert_array_equal(res.midi[outside], clean.midi[outside])
    cand = res.rejected | np.isfinite(res.midi)
    assert res.features["pitch_rejected_frames"] == res.rejected.sum()
    assert res.features["pitch_rejected_ratio"] == pytest.approx(res.rejected.sum() / cand.sum())
    assert res.features["pitch_rejected_ratio"] > clean.features["pitch_rejected_ratio"] + 0.3


def test_estimator_forced_30_cents_off_is_not_rejected(monkeypatch: pytest.MonkeyPatch) -> None:
    _pesto()
    spec = KickSpec(wave="tanh", f_start=300.0, f_end=55.0, tau_ms=30.0)
    x = make_kick(spec)
    onset = int(spec.lead_ms * SR / 1000)
    _forced(monkeypatch, 30.0, (150.0, 300.0))
    res = pt.track_pitch(x, SR, onset, onset + int(0.45 * SR), 5.0, 100.0)
    t = res.t_ms
    forced = (t >= 150) & (t < 300) & np.isfinite(res.raw["pesto"])
    assert forced.sum() >= 25 and np.isfinite(res.midi[forced]).all()


def test_consensus_stores_per_frame_confidence_and_low_rejection_on_clean_kick() -> None:
    spec = KickSpec(wave="tanh", f_start=300.0, f_end=55.0, tau_ms=30.0)
    x = make_kick(spec)
    onset = int(spec.lead_ms * SR / 1000)
    res = pt.track_pitch(x, SR, onset, onset + int(0.45 * SR), 5.0, 100.0, use_pesto=False)
    assert res.confidence.shape == res.midi.shape
    assert res.confidence.min() >= 0 and res.confidence.max() <= 1
    assert (res.confidence[np.isnan(res.midi)] == 0).all() and (
        res.confidence[np.isfinite(res.midi)] > 0
    ).all()
    assert 0.0 <= res.features["pitch_rejected_ratio"] < 0.05


def test_analyze_signal_reports_rejected_ratio_and_confidence() -> None:
    from kicklab.analyze import analyze_signal

    x = make_kick(KickSpec(wave="tanh", f_end=43.65))
    out = analyze_signal(x[:, None], SR, "kick", 150.0, "F", use_pesto=False)
    assert 0.0 <= out["pitch_rejected_ratio"] <= 1.0
    conf = out["pitch_conf_arr"]
    assert conf.min() >= 0 and conf.max() <= 1


# --------------------------------------------------------------------------- P2-ANA-018 envelope fit

FIT_TABLE = [
    (wave, tau, fs, fe)
    for wave in ("sine", "tanh", "saw")
    for tau in (20.0, 30.0, 50.0, 100.0)
    for fs, fe in ((200.0, 70.0), (300.0, 55.0), (500.0, 45.0))
]


@pytest.mark.parametrize(("wave", "tau", "f_start", "f_end"), FIT_TABLE)
def test_exponential_fall_recovers_start_end_tau_within_5_percent(
    wave: str, tau: float, f_start: float, f_end: float
) -> None:
    """Acceptance: synthetic exponential pitch fall recovers start, end and time constant within 5%;
    fit error present and below 10 cents RMS on clean fixtures."""
    spec = KickSpec(wave=wave, f_start=f_start, f_end=f_end, tau_ms=tau, hold_ms=350, length_ms=600)
    x = make_kick(spec)
    seg = segment.segment(x, SR)
    res = pt.track_pitch(
        x, SR, seg.onset, seg.onset + int(seg.useful_ms * SR / 1000), seg.tok_ms, seg.boundary_ms
    )
    f = res.features
    assert f["pitch_fit_ok"] == 1.0
    assert f["pitch_start_hz"] == pytest.approx(f_start, rel=0.05)
    assert f["pitch_end_hz"] == pytest.approx(f_end, rel=0.05)
    assert f["pitch_tau_ms"] == pytest.approx(tau, rel=0.05)
    assert "pitch_fit_rmse_cents" in f and 0.0 <= f["pitch_fit_rmse_cents"] < 10.0
    assert pt.TRACK_START_MS <= f["pitch_first_ms"] <= 40.0  # extrapolated back from 30 to 40 ms


@pytest.mark.parametrize("wave", ["sine", "tanh", "saw", "square"])
def test_previous_envelope_fixture_meets_the_acceptance(wave: str) -> None:
    """The fixture of ``test_features.test_pitch_envelope_recovered`` at the acceptance tolerances."""
    spec = KickSpec(wave=wave, f_start=300, f_end=50, tau_ms=60, hold_ms=350, release_ms=200, length_ms=700)
    x = make_kick(spec)
    seg = segment.segment(x, SR)
    f = pt.track_pitch(
        x, SR, seg.onset, seg.onset + int(seg.useful_ms * SR / 1000), seg.tok_ms, seg.boundary_ms
    ).features
    assert f["pitch_fit_ok"] == 1.0
    for key, true in (("pitch_start_hz", 300.0), ("pitch_end_hz", 50.0), ("pitch_tau_ms", 60.0)):
        assert f[key] == pytest.approx(true, rel=0.05), key
    assert f["pitch_fit_rmse_cents"] < 10.0


def test_default_sine_kick_at_tau_100_fits() -> None:
    spec = KickSpec(wave="sine", tau_ms=100.0)  # 400 Hz to 50 Hz, 600 ms, 300 ms hold
    x = make_kick(spec)
    seg = segment.segment(x, SR)
    f = pt.track_pitch(
        x, SR, seg.onset, seg.onset + int(seg.useful_ms * SR / 1000), seg.tok_ms, seg.boundary_ms
    ).features
    assert f["pitch_fit_ok"] == 1.0
    for key, true in (("pitch_start_hz", 400.0), ("pitch_end_hz", 50.0), ("pitch_tau_ms", 100.0)):
        assert f[key] == pytest.approx(true, rel=0.05), key
    assert f["pitch_fit_rmse_cents"] < 10.0


def _fit_kick(spec: KickSpec) -> dict[str, float]:
    x = make_kick(spec)
    seg = segment.segment(x, SR)
    end = seg.onset + int(seg.useful_ms * SR / 1000)
    return pt.track_pitch(x, SR, seg.onset, end, seg.tok_ms, seg.boundary_ms).features


@pytest.mark.parametrize("wave", ["sine", "tanh", "saw"])
@pytest.mark.parametrize("tau", [30.0, 50.0, 100.0])
@pytest.mark.parametrize(("f_start", "f_end"), [(300.0, 55.0), (200.0, 70.0)])
def test_curvature_1_5_fall_is_reported_when_observable(
    wave: str, tau: float, f_start: float, f_end: float
) -> None:
    """Separate from the acceptance (curvature 1): a stretched fall with curvature 1.5 (D-179)."""
    spec = KickSpec(
        wave=wave, f_start=f_start, f_end=f_end, tau_ms=tau, curvature=1.5, hold_ms=350, length_ms=600
    )
    f = _fit_kick(spec)
    assert f["pitch_fit_ok"] == 1.0
    for key, true in (("pitch_start_hz", f_start), ("pitch_end_hz", f_end), ("pitch_tau_ms", tau)):
        assert f[key] == pytest.approx(true, rel=0.05), key
    assert f["pitch_curvature"] == pytest.approx(1.5, abs=0.1)
    assert f["pitch_fit_rmse_cents"] < 10.0


@pytest.mark.parametrize("wave", ["sine", "tanh", "saw"])
def test_curvature_1_5_with_tau_20_start_is_not_observable_after_30ms(wave: str) -> None:
    """D-179: with tau 20 ms and curvature 1.5 only 16 % of the drop is left at 30 ms; the fitted
    envelope matches the true one on every observable frame but its start is an extrapolation."""
    spec = KickSpec(
        wave=wave, f_start=300.0, f_end=55.0, tau_ms=20.0, curvature=1.5, hold_ms=350, length_ms=600
    )
    f = _fit_kick(spec)
    assert f["pitch_fit_ok"] == 1.0 and f["pitch_fit_rmse_cents"] < 10.0
    assert f["pitch_end_hz"] == pytest.approx(55.0, rel=0.05)
    t = np.arange(pt.TRACK_START_MS, spec.hold_ms, pt.HOP_MS)
    fitted = pt.envelope_model(
        t, f["pitch_end_midi"], f["pitch_drop_st"], f["pitch_tau_ms"], f["pitch_curvature"]
    )
    true = pt.hz_to_midi(pitch_curve(spec, t / 1000))
    assert np.sqrt(np.mean((fitted - true) ** 2)) * 100 < 10.0  # same curve where it can be measured
    assert np.exp(-((pt.TRACK_START_MS / spec.tau_ms) ** spec.curvature)) < 0.17


def test_fit_on_exact_exponential_frames_from_30ms() -> None:
    t = np.arange(0, 450, 5.0)
    m = np.where(
        t >= 30, 31 + 28 * np.exp(-t / 20), np.nan
    )  # tau 20 ms: only 22 % of the drop is left at 30 ms
    f = pt.fit_envelope(t, m)
    assert f["pitch_start_midi"] == pytest.approx(59, abs=0.02)
    assert f["pitch_tau_ms"] == pytest.approx(20, rel=0.005) and f["pitch_curvature"] == 1.0
    assert f["pitch_fit_rmse_cents"] < 0.1


# --------------------------------------------------------------------------- P2-ANA-025 key check


@pytest.mark.parametrize(
    ("key", "consistent"), [("F", 1.0), ("G", 0.0), ("F1", 1.0), ("Fm", 1.0), ("G#", 0.0)]
)
def test_key_consistency_of_a_43_65_hz_tail(key: str, consistent: float) -> None:
    """Acceptance: tail at 43.65 Hz named in F is consistent, named in G inconsistent; cents offset output."""
    out = keycheck.key_features(float(pt.hz_to_midi(43.65)), key)
    assert out["key_match"] == consistent
    assert np.isfinite(out["key_dev_cents"])
    expected = 0.0 if key.startswith("F") else (-200.0 if key == "G" else -300.0)
    assert out["key_dev_cents"] == pytest.approx(expected, abs=1.0)


@pytest.mark.parametrize(("key", "consistent", "offset"), [("F", 1.0, 0.0), ("G", 0.0, -200.0)])
def test_key_consistency_through_analyze_signal(key: str, consistent: float, offset: float) -> None:
    from kicklab.analyze import analyze_signal

    x = make_kick(KickSpec(wave="tanh", f_start=350.0, f_end=43.65, tau_ms=30.0, hold_ms=350, length_ms=600))
    out = analyze_signal(x[:, None], SR, "kick", 150.0, key, use_pesto=False)
    assert out["pitch_tail_hz"] == pytest.approx(43.65, rel=0.003)
    assert out["key_match"] == consistent
    assert out["key_dev_cents"] == pytest.approx(offset, abs=10.0)
