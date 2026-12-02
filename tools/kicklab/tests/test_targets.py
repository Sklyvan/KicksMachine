"""Tests for kicklab.targets on synthetic feature tables (no real data)."""

from __future__ import annotations

import json
from pathlib import Path

import numpy as np
import pandas as pd
import pytest

from kicklab import targets


def test_weighted_quantiles_match_unweighted_and_respect_weights() -> None:
    v = np.arange(1.0, 102.0)
    w = np.ones_like(v)
    assert targets.weighted_quantiles(v, w, [0.5])[0] == pytest.approx(51.0)
    w2 = np.where(v > 90, 100.0, 1.0)  # heavy tail weights pull the median up
    assert targets.weighted_quantiles(v, w2, [0.5])[0] > 90


def test_robust_stats_ignores_nan_and_zero_weight() -> None:
    v = np.array([1.0, 2.0, 3.0, np.nan, 1000.0])
    w = np.array([1.0, 1.0, 1.0, 1.0, 0.0])
    st = targets.robust_stats(v, w)
    assert st["median"] == pytest.approx(2.0)
    assert st["n"] == 3 and st["weighted_n"] == 3.0


def _frame(n: int, rng: np.random.Generator, style: str = "zaag") -> pd.DataFrame:
    rows = []
    for i in range(n):
        end = 31 + rng.normal(0, 0.3)
        rows.append(
            {
                "id": f"ref_{i:010x}",
                "category": "full_kick" if i % 5 else "kick_part:punch",
                "primary_style": style,
                "analysis_weight": 1.0 if i % 7 else 1 / 12,
                "pitch_start_midi": 60 + rng.normal(0, 2),
                "pitch_end_midi": end,
                "pitch_tail_midi": end,
                "pitch_fit_ok": 1.0,
                "pitch_tau_ms": 50 * np.exp(rng.normal(0, 0.2)),
                "seg_useful_ms": 400 + rng.normal(0, 20),
                "seg_gate_type": "hard_cut" if i % 3 else "gated_fade",
                "harm_odd_even_db": rng.normal(-2, 1),
                "pitch_midi_arr": list(end + 30 * np.exp(-np.arange(100) * 5 / 50)),
                "env_db_arr": list(-np.linspace(0, 40, 440)),
                "harm_profile_arr": list(-6 * np.log2(np.arange(1, 17))),
            }
        )
    outlier = dict(rows[1])
    outlier.update(id="ref_outlier001", pitch_start_midi=100.0, pitch_tau_ms=2000.0, seg_useful_ms=3000.0)
    rows.append(outlier)
    return pd.DataFrame(rows)


def test_write_targets_creates_every_style_and_anonymised_content(tmp_path: Path) -> None:
    rng = np.random.default_rng(0)
    frame = _frame(60, rng)
    counts = targets.write_targets(frame, tmp_path)
    assert (tmp_path / "zaag.json").is_file() and (tmp_path / "barrel.json").is_file()
    zaag = json.loads((tmp_path / "zaag.json").read_text(encoding="utf-8"))
    assert counts["zaag"] == zaag["files"] == 49
    assert zaag["features"]["pitch_end_midi"]["median"] == pytest.approx(31, abs=0.3)
    assert len(zaag["medoids"]) == targets.N_MEDOIDS and all(m.startswith("ref_") for m in zaag["medoids"])
    assert zaag["outliers"][0] == "ref_outlier001"
    assert zaag["layers"]["punch"]["files"] == 12
    assert set(zaag["gate_type_share"]) == {"hard_cut", "gated_fade"}
    assert zaag["pitch_drop_tracked_share"] == pytest.approx(1.0)
    assert zaag["pitch_drop_when_tracked"]["pitch_first_above_tail_st"]["median"] == pytest.approx(
        30, abs=0.5
    )
    curve = zaag["pitch_curve_semitones_above_end"]
    assert (
        curve["median"][0] == pytest.approx(30, abs=0.5)
        and curve["median"][90] < 0.1
        and curve["median"][-1] is None
    )  # beyond 500 ms: no data
    barrel = json.loads((tmp_path / "barrel.json").read_text(encoding="utf-8"))
    assert barrel["samples"] == 0 and barrel["hypothesis"].startswith("Deep barrel")
    assert "features" not in barrel


def test_every_yaml_style_has_a_hypothesis() -> None:
    import yaml

    from kicklab.classify import STYLE_FILE

    styles = yaml.safe_load(STYLE_FILE.read_text(encoding="utf-8"))["styles"]
    assert set(styles) <= set(targets.HYPOTHESES)
    assert all("\u2014" not in h for h in targets.HYPOTHESES.values())
