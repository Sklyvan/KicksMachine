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
    # D-182: the marker replaces "samples": 0 (superseded D-034 assertion)
    assert barrel["no_samples"] is True and "samples" not in barrel
    assert barrel["hypothesis"].startswith("Deep barrel")
    assert "features" not in barrel


def test_every_yaml_style_has_a_hypothesis() -> None:
    import yaml

    from kicklab.classify import STYLE_FILE

    styles = yaml.safe_load(STYLE_FILE.read_text(encoding="utf-8"))["styles"]
    assert set(styles) <= set(targets.HYPOTHESES)
    assert all("\u2014" not in h for h in targets.HYPOTHESES.values())


def _mix_rows(n: int, rng: np.random.Generator, style: str) -> pd.DataFrame:
    """Synthetic mix estimates: plausible tail and pitch, junk level and stereo values."""
    return pd.DataFrame(
        {
            "id": [f"mix_{style}_1_d{i}_g1" for i in range(n)],
            "track": [f"ext_{style}_{1 + i % 2}" for i in range(n)],
            "drop": [i // 2 for i in range(n)],
            "n_hits": [20] * n,
            "average_residual_db": rng.uniform(-25, -13, n),
            "accepted": [True] * n,
            "bpm": [160.0] * n,
            "category": "full_kick",
            "primary_style": style,
            "source": "mix",
            "analysis_weight": 0.5,
            "pitch_end_midi": 30 + rng.normal(0, 0.2, n),
            "pitch_tail_midi": 30 + rng.normal(0, 0.2, n),
            "lufs_integrated": rng.normal(-3, 1, n),
            "stereo_sm_db": rng.normal(-5, 1, n),
            "seg_useful_ms": 375.0,
            "spec_centroid_tail_hz": rng.uniform(800, 1200, n),
            "seg_gate_type": "hard_cut",
        }
    )


def test_mix_rows_are_flagged_and_unreliable_features_excluded(tmp_path: Path) -> None:
    rng = np.random.default_rng(1)
    frame = pd.concat([_frame(30, rng), _mix_rows(6, rng, "hardtek")], ignore_index=True)
    targets.write_targets(frame, tmp_path)
    doc = json.loads((tmp_path / "hardtek.json").read_text(encoding="utf-8"))
    assert doc["source"] == "mix_extracted" and doc["verified_by_data"] == "partial"
    assert doc["features"]["pitch_end_midi"]["median"] == pytest.approx(30, abs=0.3)
    for col in ("lufs_integrated", "stereo_sm_db", "seg_useful_ms"):
        assert col not in doc["features"] and col in doc["mix"]["excluded_features"]
    assert "spec_centroid_tail_hz" in doc["features"]
    assert "spec_centroid_tail_hz" in doc["mix"]["down_weighted_features"]
    assert doc["gate_type_share"] == {}
    mix = doc["mix"]
    assert mix["tracks"] == 2 and mix["estimates"] == 6 and mix["hits_averaged"] == 120
    assert mix["bpm"]["median"] == pytest.approx(160)
    # hardtekk reads the hardtek data
    alias = json.loads((tmp_path / "hardtekk.json").read_text(encoding="utf-8"))
    assert alias["data_from"] == "hardtek" and alias["files"] == 6


def test_mix_rows_count_less_than_library_rows() -> None:
    rng = np.random.default_rng(2)
    lib = _frame(30, rng).assign(source="library")
    lib = lib[lib["category"].eq("full_kick")]
    mix = _mix_rows(len(lib), rng, "zaag")
    frame = pd.concat([lib, mix], ignore_index=True)
    w = frame["analysis_weight"].to_numpy(dtype=float)
    cw = targets.column_weights(frame, w, "spec_centroid_tail_hz")
    assert cw[targets.is_mix(frame)].max() == pytest.approx(0.25)
    assert targets.column_weights(frame, w, "stereo_sm_db")[targets.is_mix(frame)].max() == 0.0
    doc = targets.style_target("zaag", "rawstyle", frame, targets.scalar_columns(frame))
    assert doc["source"] == "library+mix_extracted" and doc["verified_by_data"] is True
    assert doc["features"]["seg_useful_ms"]["median"] == pytest.approx(400, abs=20)  # library only


def test_tempo_derived_style_scales_time_features(tmp_path: Path) -> None:
    rng = np.random.default_rng(3)
    frame = _frame(40, rng, style="hardcore").assign(bpm=150.0)
    targets.write_targets(frame, tmp_path)
    base = json.loads((tmp_path / "hardcore.json").read_text(encoding="utf-8"))
    speed = json.loads((tmp_path / "speedcore.json").read_text(encoding="utf-8"))
    # D-182: derived styles carry the marker instead of "samples": 0 (superseded D-039 assertion)
    assert speed["derived_from"] == "hardcore" and speed["no_samples"] is True and "samples" not in speed
    assert speed["verified_by_data"] is False and speed["reason"] == "derived"
    assert speed["tempo_scale"] == pytest.approx(0.5)  # 150 BPM base, 300 BPM centre
    tau, base_tau = speed["features"]["pitch_tau_ms"]["median"], base["features"]["pitch_tau_ms"]["median"]
    assert tau == pytest.approx(0.5 * base_tau, rel=1e-3)
    assert speed["features"]["seg_useful_ms"]["p05_p95"][1] <= 200.0  # one beat at 300 BPM
    assert speed["features"]["pitch_end_midi"] == base["features"]["pitch_end_midi"]
    assert speed["pitch_curve_semitones_above_end"]["t_ms"][2] == pytest.approx(5.0)
    assert "medoids" not in speed and "layers" not in speed
    terror = json.loads((tmp_path / "terrorcore.json").read_text(encoding="utf-8"))
    assert terror["bpm_range"][0] >= 230 and terror["tempo_scale"] == pytest.approx(150 / 245, rel=1e-3)


def test_blend_derived_and_brief_only_styles(tmp_path: Path) -> None:
    rng = np.random.default_rng(4)
    frame = pd.concat(
        [_frame(30, rng, style="hardcore"), _frame(30, rng, style="industrial")], ignore_index=True
    )
    frame.loc[frame["primary_style"].eq("industrial"), "harm_odd_even_db"] += 10
    targets.write_targets(frame, tmp_path)
    blend = json.loads((tmp_path / "industrial_hardcore.json").read_text(encoding="utf-8"))
    assert blend["derived_from"] == ["hardcore", "industrial"] and blend["source"] == "derived"
    assert blend["features"]["harm_odd_even_db"]["median"] == pytest.approx(8, abs=1)  # from industrial
    assert blend["features"]["pitch_end_midi"]["median"] == pytest.approx(31, abs=0.3)
    screech = json.loads((tmp_path / "screech.json").read_text(encoding="utf-8"))
    assert screech["source"] == "brief" and "by request" in screech["notes"]


def test_measured_bpm_kept_with_a_note_when_outside_the_brief(tmp_path: Path) -> None:
    rng = np.random.default_rng(5)
    frame = pd.concat(
        [
            _frame(20, rng, style="mainstream").assign(bpm=rng.choice([190.0, 200.0, 240.0], 21)),
            _frame(20, rng, style="gabber").assign(bpm=np.nan),
        ],
        ignore_index=True,
    )
    targets.write_targets(frame, tmp_path)
    doc = json.loads((tmp_path / "mainstream.json").read_text(encoding="utf-8"))
    assert 190 <= doc["bpm"]["median"] <= 240 and doc["bpm"]["n"] == doc["files"]
    assert "outside the BRIEF 4 range of 165 to 180" in doc["bpm_note"]
    gabber = json.loads((tmp_path / "gabber.json").read_text(encoding="utf-8"))
    assert "bpm" not in gabber and "bpm_note" not in gabber
    inside = targets.bpm_block("mainstream", pd.DataFrame({"bpm": [170.0, 175.0]}), np.ones(2))
    assert inside["bpm"]["median"] == pytest.approx(172.5) and "bpm_note" not in inside


def test_pitch_refit_follows_a_changed_curve(tmp_path: Path) -> None:
    t = np.arange(100) * 5.0

    def feats(drop: float) -> pd.DataFrame:
        curve = list(31 + drop * np.exp(-t / 40.0))
        return pd.DataFrame({"id": ["ref_a", "ref_b"], "pitch_midi_arr": [curve, None]})

    first = targets.refit_pitch(feats(24.0), tmp_path)
    assert first["pitch_drop_st"].iloc[0] == pytest.approx(24, abs=1) and np.isnan(
        first["pitch_drop_st"].iloc[1]
    )
    again = targets.refit_pitch(feats(24.0), tmp_path)  # cached
    assert again["pitch_drop_st"].iloc[0] == first["pitch_drop_st"].iloc[0]
    changed = targets.refit_pitch(feats(12.0), tmp_path)  # re-analysed file: new curve, new fit
    assert changed["pitch_drop_st"].iloc[0] == pytest.approx(12, abs=1)
    assert len(pd.read_parquet(tmp_path / "pitch_refit.parquet")) == 1


TWELVE_KEYS = ["C1", "C#1", "D1", "Eb1", "E1", "F1", "F#1", "G1", "Ab1", "A1", "Bb1", "B1"]


def test_targets_use_group_weights_end_to_end(tmp_path: Path) -> None:
    """P2-ANA-009 targets line: 12 pitched copies and 3 singles give statistics over 4 samples.

    Runs the real chain on synthetic names: classify (grouping and weights), select_jobs (one
    representative per group, carrying the group weight), join with a feature table, write_targets.
    """
    from kicklab.analyze import select_jobs
    from kicklab.classify import classify_library, load_rules

    paths = [f"Pack/Kicks/Kick Zaag 01 {k}.wav" for k in TWELVE_KEYS]
    paths += [f"Pack/Singles/Zaag Kick {n}.wav" for n in ("Alpha", "Bravo", "Charlie")]
    scan = pd.DataFrame(
        {
            "relpath": paths,
            "size": 1,
            "duration": 0.5,
            "hash": [f"h{i}" for i in range(len(paths))],
            "error": "",
        }
    )
    classified = classify_library(scan, load_rules(), "salt")
    assert classified["primary_style"].eq("zaag").all()
    selected = select_jobs(classified)
    # one representative for the group, each single on its own, every one weighted 1
    assert len(selected) == 4 and selected["analysis_weight"].tolist() == [1.0] * 4
    in_group = selected["group_id"].ne("")
    assert int(in_group.sum()) == 1 and selected.loc[in_group, "group_size"].iloc[0] == 12

    # the group's representative measures 1000, the singles 10, 20 and 30
    singles = iter([10.0, 20.0, 30.0])
    rows = []
    for row in selected.itertuples(index=False):
        rows.append(
            {
                "id": row.id,
                "category": row.category,
                "primary_style": row.primary_style,
                "analysis_weight": row.analysis_weight,
                "seg_useful_ms": 1000.0 if row.group_id else next(singles),
            }
        )
    frame = pd.DataFrame(rows)
    assert set(frame["category"]) == {"full_kick"}
    targets.write_targets(frame, tmp_path)
    zaag = json.loads((tmp_path / "zaag.json").read_text(encoding="utf-8"))
    assert zaag["samples"] == pytest.approx(4.0) and zaag["files"] == 4
    stat = zaag["features"]["seg_useful_ms"]
    assert stat["n"] == 4 and stat["weighted_n"] == pytest.approx(4.0)
    # four equal weights: the median is the mid-point of the two middle samples (counting the 12
    # copies would give 1000)
    assert stat["median"] == pytest.approx(25.0)
    assert stat["iqr"][0] < stat["median"] < stat["iqr"][1]
    assert stat["p05_p95"][1] <= 1000.0
