"""Tests for report helpers, clustering metrics and embedding clips (synthetic data only)."""

from __future__ import annotations

from pathlib import Path

import numpy as np
import pandas as pd
import pytest

from kicklab import analysis_report as rep
from kicklab.clusters import nearest_centroid_accuracy
from kicklab.embed import CLIP_S, PANN_SR, clip_for_embedding
from kicklab.tests.synth import SR, KickSpec, make_kick


def test_note_names() -> None:
    assert rep.note_name(29.0) == "F1"
    assert rep.note_name(36.4) == "C2"
    assert rep.note_name(float("nan")) == "n/a"


def test_write_report_keeps_hand_written_text(tmp_path: Path) -> None:
    path = tmp_path / "r.md"
    path.write_text(f"# Title\n\nfindings\n\n{rep.BEGIN}\nold\n{rep.END}\n\nclosing\n", encoding="utf-8")
    rep.write_report(f"{rep.BEGIN}\nnew\n{rep.END}\n", path)
    text = path.read_text(encoding="utf-8")
    assert "findings" in text and "closing" in text and "new" in text and "old" not in text


def test_fitted_envelopes_drop_bad_fits() -> None:
    frame = pd.DataFrame(
        {
            "pitch_drop_st": [30.0, 20.0],
            "pitch_tau_ms": [40.0, 50.0],
            "pitch_curvature": [1.0, 1.0],
            "pitch_fit_rmse_cents": [10.0, 400.0],
        }
    )
    env = rep.fitted_envelopes(frame, np.arange(0, 100, 5.0))
    assert env.shape == (1, 20) and env[0, 0] == pytest.approx(30.0)


def test_nearest_centroid_accuracy_on_separated_blobs() -> None:
    rng = np.random.default_rng(0)
    x = np.vstack([rng.normal(0, 0.3, (50, 3)), rng.normal(3, 0.3, (50, 3))])
    labels = np.array(["a"] * 50 + ["b"] * 50)
    labels[0] = "b"  # one mislabelled point
    acc, margin = nearest_centroid_accuracy(x, labels, np.ones(100))
    assert acc == pytest.approx(0.99)
    assert int(np.argmax(margin)) == 0


def test_embedding_clip_is_onset_aligned() -> None:
    x = make_kick(KickSpec(lead_ms=200))
    clip = clip_for_embedding(x[:, None], SR)
    assert clip.shape == (int(CLIP_S * PANN_SR),)
    assert np.abs(clip[:32]).max() > 0.01  # the leading silence was removed


def test_measured_curves_and_first_frame_above_tail() -> None:
    from kicklab.targets import first_above_tail

    arr = [np.nan, np.nan, 40.0, 35.0, 31.0, 31.0, 31.0]
    frame = pd.DataFrame({"pitch_midi_arr": [arr, None], "pitch_tail_midi": [31.0, np.nan]})
    curves = rep.measured_curves(frame, np.arange(0, 50, 5.0))
    assert curves.shape == (1, 10) and curves[0, 2] == pytest.approx(9.0) and np.isnan(curves[0, 0])
    above = first_above_tail(frame)
    assert above[0] == pytest.approx(9.0) and np.isnan(above[1])
