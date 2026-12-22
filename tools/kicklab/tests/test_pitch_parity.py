"""P2-ANA-014 and 015 "real kicks at par": the arithmetic of the parity script on synthetic numbers.

``kicklab.experiments.pitch_parity`` compares the pitch code of main (old) with the new one on the
private library (Proposed D-361). It is not run here: these tests feed its pure summary made-up
readings. Interface:

* ``compare(files)`` with one mapping per sampled file:
  ``{"old": reading, "new": reading, "arbiter_hz": float}``, a reading being
  ``{"tail_hz": float (NaN: no tail pitch), "accepted": int, "shs_voiced": int, "shs_judged": int,
  "shs_octave": int, "shs_octave_below": int}``. ``shs_octave`` counts SHS frames an octave from
  what the other trackers agree on. It returns counts, ratios, the names of the failed criteria
  (``failed``) and ``passed``.
* ``reading(result)``: that reading from a ``PitchResult``.
* ``moved_files(files)``: indices of the files whose tail note moved by more than 50 cents (for the
  private listing).

No library file is read. ``run`` is only called on a fake library in ``tmp_path``, to check that
nothing is written inside it.
"""

from __future__ import annotations

import copy
import importlib
import json
import math
from pathlib import Path
from typing import Any

import numpy as np
import pandas as pd
import pytest
import soundfile as sf

N = 300
NAN = float("nan")
CRITERIA = {
    "tail_files",
    "accepted_median",
    "accepted_low",
    "tail_moved",
    "arbiter",
    "shs_octave",
    "shs_voiced",
}


def _pp() -> Any:
    return importlib.import_module("kicklab.experiments.pitch_parity")


def _files(n: int = N) -> list[dict[str, Any]]:
    """``n`` files on which old and new read the same, on the arbiter."""
    out = []
    for i in range(n):
        hz = 40.0 + i % 30
        reading = {"tail_hz": hz, "accepted": 100, "shs_voiced": 100, "shs_octave": 2}
        reading |= {"shs_judged": 90, "shs_octave_below": 1}
        out.append({"old": dict(reading), "new": dict(reading), "arbiter_hz": hz})
    return out


def _shifted(hz: float, cents: float) -> float:
    return hz * 2.0 ** (cents / 1200.0)


def test_identical_readings_pass() -> None:
    got = _pp().compare(_files())
    assert got["passed"] is True and got["failed"] == []
    assert got["files"] == N and got["tail_files_old"] == N and got["tail_files_new"] == N
    assert got["accepted_ratio_median"] == pytest.approx(1.0)
    assert got["accepted_ratio_below_08"] == 0.0 and got["tail_moved_share"] == 0.0
    assert got["arbiter_cents_old"] == pytest.approx(0.0, abs=1e-9)
    assert got["arbiter_cents_new"] == pytest.approx(0.0, abs=1e-9)
    assert got["shs_octave_old"] == got["shs_octave_new"] == 2 * N
    assert got["shs_judged_old"] == got["shs_judged_new"] == 90 * N
    assert got["shs_octave_below_old"] == got["shs_octave_below_new"] == N
    assert got["shs_voiced_ratio_median"] == pytest.approx(1.0)


def test_the_summary_that_may_be_committed_holds_only_numbers_and_criterion_names() -> None:
    files = _files()
    for f in files[:50]:
        f["new"]["tail_hz"] = NAN
        f["new"]["accepted"] = 1
    got = _pp().compare(files)
    assert set(got["failed"]) <= CRITERIA and got["failed"] and got["passed"] is False
    for key, value in got.items():
        if key != "failed":
            assert isinstance(value, (bool, int, float, np.integer, np.floating)), key
    json.dumps({k: (v.item() if isinstance(v, np.generic) else v) for k, v in got.items()})


@pytest.mark.parametrize(("lost", "ok"), [(3, True), (4, False)])
def test_files_with_a_tail_pitch_may_drop_by_at_most_1_percent(lost: int, ok: bool) -> None:
    files = _files()
    for f in files[:lost]:
        f["new"]["tail_hz"] = NAN
    got = _pp().compare(files)
    assert got["tail_files_old"] == N and got["tail_files_new"] == N - lost
    assert ("tail_files" not in got["failed"]) is ok
    assert got["passed"] is ok


def test_a_file_that_gains_a_tail_pitch_offsets_one_that_loses_it() -> None:
    files = _files()
    for f in files[:10]:
        f["new"]["tail_hz"] = NAN
    for f in files[10:17]:
        f["old"]["tail_hz"] = NAN
    got = _pp().compare(files)
    assert got["tail_files_old"] - got["tail_files_new"] == 3 and "tail_files" not in got["failed"]


@pytest.mark.parametrize(("new", "ok"), [(97, True), (96, False), (130, True)])
def test_median_ratio_of_accepted_frames_is_at_least_097(new: int, ok: bool) -> None:
    files = _files()
    for f in files:
        f["new"]["accepted"] = new
    got = _pp().compare(files)
    assert got["accepted_ratio_median"] == pytest.approx(new / 100)
    assert got["failed"] == ([] if ok else ["accepted_median"])


@pytest.mark.parametrize(("poor", "ok"), [(15, True), (16, False)])
def test_at_most_5_percent_of_files_fall_under_08_of_their_accepted_frames(poor: int, ok: bool) -> None:
    files = _files()
    for f in files[:poor]:
        f["new"]["accepted"] = 79
    got = _pp().compare(files)
    assert got["accepted_ratio_below_08"] == pytest.approx(poor / N)
    assert got["failed"] == ([] if ok else ["accepted_low"])


def test_a_file_with_no_accepted_frame_before_is_left_out_of_the_ratios() -> None:
    files = _files()
    for f in files[:40]:
        f["old"]["accepted"] = 0
        f["new"]["accepted"] = 0
        f["old"]["shs_voiced"] = 0
        f["new"]["shs_voiced"] = 0
    got = _pp().compare(files)
    assert got["passed"] is True
    assert math.isfinite(got["accepted_ratio_median"]) and got["accepted_ratio_below_08"] == 0.0


@pytest.mark.parametrize(("moved", "ok"), [(9, True), (10, False)])
def test_at_most_3_percent_of_tail_notes_move_by_more_than_50_cents(moved: int, ok: bool) -> None:
    pp = _pp()
    files = _files()
    for i, f in enumerate(files[:moved]):
        f["new"]["tail_hz"] = _shifted(f["old"]["tail_hz"], 60.0 if i % 2 else -1200.0)
        f["arbiter_hz"] = NAN  # keep the arbiter criterion out of this test
    for f in files[100:140]:
        f["new"]["tail_hz"] = _shifted(f["old"]["tail_hz"], 40.0)  # not a move
        f["arbiter_hz"] = NAN
    got = pp.compare(files)
    assert got["tail_moved_share"] == pytest.approx(moved / N)
    assert got["failed"] == ([] if ok else ["tail_moved"])
    assert pp.moved_files(files) == list(range(moved))


@pytest.mark.parametrize(("worse_by", "ok"), [(1.9, True), (2.5, False)])
def test_median_distance_to_the_arbiter_may_grow_by_at_most_2_cents(worse_by: float, ok: bool) -> None:
    files = _files()
    for f in files:
        f["old"]["tail_hz"] = _shifted(f["arbiter_hz"], 5.0)
        f["new"]["tail_hz"] = _shifted(f["arbiter_hz"], -(5.0 + worse_by))
    got = _pp().compare(files)
    assert got["arbiter_cents_old"] == pytest.approx(5.0, abs=1e-6)
    assert got["arbiter_cents_new"] == pytest.approx(5.0 + worse_by, abs=1e-6)
    assert got["failed"] == ([] if ok else ["arbiter"])


def test_files_without_an_arbiter_reading_do_not_count_for_the_arbiter() -> None:
    files = _files()
    for f in files[:200]:
        f["arbiter_hz"] = NAN
    for f in files[200:]:
        f["new"]["tail_hz"] = _shifted(f["arbiter_hz"], 10.0)
    got = _pp().compare(files)
    assert got["arbiter_cents_new"] == pytest.approx(10.0, abs=1e-6)
    assert got["failed"] == ["arbiter"]


@pytest.mark.parametrize(("delta", "ok"), [(-1, True), (0, True), (1, False)])
def test_shs_frames_an_octave_from_the_consensus_must_not_increase(delta: int, ok: bool) -> None:
    files = _files()
    files[7]["new"]["shs_octave"] += delta
    got = _pp().compare(files)
    assert got["shs_octave_new"] - got["shs_octave_old"] == delta
    assert got["failed"] == ([] if ok else ["shs_octave"])


@pytest.mark.parametrize(("new", "ok"), [(97, True), (96, False)])
def test_median_ratio_of_voiced_shs_frames_is_at_least_097(new: int, ok: bool) -> None:
    files = _files()
    for f in files:
        f["new"]["shs_voiced"] = new
    got = _pp().compare(files)
    assert got["shs_voiced_ratio_median"] == pytest.approx(new / 100)
    assert got["failed"] == ([] if ok else ["shs_voiced"])


def test_compare_does_not_change_its_input() -> None:
    files = _files(30)
    files[0]["new"]["tail_hz"] = 2 * files[0]["new"]["tail_hz"]
    before = copy.deepcopy(files)
    _pp().compare(files)
    _pp().moved_files(files)
    assert files == before


# --------------------------------------------------------------------------- nothing inside the library


def _tree(folder: Path) -> set[str]:
    return {p.relative_to(folder).as_posix() for p in folder.rglob("*")}


@pytest.mark.parametrize("root_from", ["environment", "classified_folder"])
def test_a_private_dir_inside_the_library_is_refused_before_anything_is_written(
    root_from: str, monkeypatch: pytest.MonkeyPatch, tmp_path: Path
) -> None:
    library = tmp_path / "lib"
    library.mkdir()
    classified = tmp_path / "elsewhere" / "classified.parquet"
    classified.parent.mkdir()
    if root_from == "environment":
        monkeypatch.setenv("KICKLAB_LIBRARY_ROOT", str(library))
    else:  # a private dir without library_root.txt: the root comes from the classified folder
        monkeypatch.delenv("KICKLAB_LIBRARY_ROOT", raising=False)
        (classified.parent / "library_root.txt").write_text(str(library), encoding="utf-8")
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(library / "data" / "private"))
    before = _tree(tmp_path)
    config = importlib.import_module("kicklab.config")
    with pytest.raises(config.LibraryWriteError):
        _pp().run(classified, "HEAD", 1, 1, use_pesto=False)
    assert _tree(tmp_path) == before


def test_private_docs_inside_the_library_are_refused_before_anything_is_written(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path
) -> None:
    # <checkout>/data/private is outside the library, <checkout>/docs/private is inside it
    library = tmp_path / "checkout" / "docs"
    library.mkdir(parents=True)
    monkeypatch.setenv("KICKLAB_LIBRARY_ROOT", str(library))
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(tmp_path / "checkout" / "data" / "private"))
    before = _tree(tmp_path)
    config = importlib.import_module("kicklab.config")
    with pytest.raises(config.LibraryWriteError):
        _pp().run(tmp_path / "classified.parquet", "HEAD", 1, 1, use_pesto=False)
    assert _tree(tmp_path) == before


def test_load_old_refuses_a_folder_inside_the_library(tmp_path: Path) -> None:
    library = tmp_path / "lib"
    library.mkdir()
    config = importlib.import_module("kicklab.config")
    with pytest.raises(config.LibraryWriteError):
        _pp().load_old("HEAD", library / "work", library)
    assert _tree(library) == set()


# --------------------------------------------------------------------------- SHS against the others

SR = 48000


def _result(**raw: list[float]) -> Any:
    """A ``PitchResult`` whose consensus is what ``track_pitch`` would have accepted."""
    pt = importlib.import_module("kicklab.features.pitch")
    values = {name: np.array(f, dtype=np.float64) for name, f in raw.items()}
    midi = pt.consensus(list(values.values()), strict_two=len(values) < 3, precise=0)[0]
    n = len(midi)
    return pt.PitchResult(
        t_ms=pt.grid(n),
        midi=midi,
        confidence=np.ones(n),
        raw=values,
        features={"pitch_tail_hz": 50.0},
    )


def test_reading_counts_shs_frames_that_are_octaves_from_the_other_trackers() -> None:
    #       agree, below, above, two below, 100 cents off, SHS silent, others disagree, pYIN silent
    pyin = [50.0, 50.0, 50.0, 200.0, 50.0, 50.0, 50.0, NAN]
    pesto = [50.0, 50.0, 50.0, 200.0, 50.0, 50.0, 60.0, 50.0]
    shs = [50.0, 25.0, 100.0, 50.0, _shifted(50.0, 100.0), NAN, 25.0, 25.0]
    got = _pp().reading(_result(pyin=pyin, shs=shs, pesto=pesto))
    assert got["shs_voiced"] == 7 and got["shs_judged"] == 5
    assert got["shs_octave"] == 3 and got["shs_octave_below"] == 2
    assert got["accepted"] >= 1 and got["tail_hz"] == 50.0


def test_reading_without_pesto_judges_shs_against_pyin() -> None:
    got = _pp().reading(_result(pyin=[50.0, 50.0, NAN], shs=[50.0, 25.0, 25.0]))
    assert got["shs_judged"] == 2 and got["shs_octave"] == got["shs_octave_below"] == 1


def test_reading_sees_octave_errors_that_the_consensus_hides() -> None:
    result = _result(pyin=[50.0] * 10, shs=[25.0] * 10, pesto=[50.0] * 10)
    assert not np.isfinite(result.midi).any()  # nothing accepted where SHS is an octave off
    assert _pp().reading(result)["shs_octave"] == 10


def test_an_octave_criterion_without_a_judged_frame_fails() -> None:
    files = _files()
    for f in files:
        f["new"]["shs_judged"] = 0
        f["new"]["shs_octave"] = 0
    assert _pp().compare(files)["failed"] == ["shs_octave"]


@pytest.mark.parametrize("factor", [0.5, 2.0])
def test_shs_forced_an_octave_off_fails_the_check(factor: float, monkeypatch: pytest.MonkeyPatch) -> None:
    pt = importlib.import_module("kicklab.features.pitch")
    pp = _pp()
    t = np.arange(int(0.5 * SR)) / SR
    x = 0.8 * np.sin(2 * np.pi * 55.0 * t) * np.clip((0.5 - t) / 0.1, 0, 1)

    def track() -> dict[str, float]:
        return pp.reading(pt.track_pitch(x, SR, 0, len(x), 5.0, 120.0, use_pesto=False))

    good = track()
    assert good["shs_judged"] > 40 and good["shs_octave"] == 0
    real = pt.track_shs

    def octave_off(*args: Any) -> tuple[np.ndarray, np.ndarray]:
        f0, conf = real(*args)
        return factor * f0, conf

    monkeypatch.setattr(pt, "track_shs", octave_off)
    bad = track()
    assert bad["shs_judged"] > 40 and bad["shs_octave"] >= 0.9 * bad["shs_judged"]  # edges aside
    assert bad["shs_octave_below"] == (bad["shs_octave"] if factor < 1 else 0)
    file = {"old": good, "new": bad, "arbiter_hz": NAN}
    got = pp.compare([file])
    assert "shs_octave" in got["failed"] and got["passed"] is False


# --------------------------------------------------------------------------- the cache and a whole run


def test_the_cache_name_depends_on_pesto_and_on_the_segmentation_code(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path
) -> None:
    pp = _pp()
    segment = importlib.import_module("kicklab.features.segment")
    old = tmp_path / "pitch_old.py"
    old.write_text("x = 1", encoding="utf-8")
    key = pp._code_key(old, True)
    assert pp._code_key(old, True) == key and pp._code_key(old, False) != key
    changed = tmp_path / "segment.py"
    changed.write_bytes(Path(segment.__file__).read_bytes() + b"# changed")
    monkeypatch.setattr(segment, "__file__", str(changed))
    assert pp._code_key(old, True) != key


def test_run_on_a_fake_library_writes_outside_it_and_resumes(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path
) -> None:
    library = tmp_path / "lib"
    library.mkdir()
    t = np.arange(int(0.4 * SR)) / SR
    x = 0.8 * np.sin(2 * np.pi * 55.0 * t) * np.clip((0.4 - t) / 0.1, 0, 1)
    sf.write(library / "a.wav", x, SR, subtype="PCM_16")
    private = tmp_path / "checkout" / "data" / "private"
    private.mkdir(parents=True)
    classified = private / "classified.parquet"
    row = {"id": "ref_000001", "relpath": "a.wav", "is_kick": True, "category": "full_kick"}
    row |= {"error": "", "weight": 1.0, "primary_style": "raw"}
    pd.DataFrame([row]).to_parquet(classified)
    monkeypatch.setenv("KICKLAB_LIBRARY_ROOT", str(library))
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(private))
    before = {p.name: p.stat().st_mtime_ns for p in library.iterdir()}
    first = _pp().run(classified, "HEAD", 1, 1, use_pesto=False)
    assert first["files"] == 1 and first["unreadable"] == 0 and first["pesto"] is False
    assert first["shs_judged_new"] > 0
    assert (tmp_path / "checkout" / "docs" / "private" / "pitch_parity.csv").is_file()
    assert {p.name: p.stat().st_mtime_ns for p in library.iterdir()} == before
    assert _pp().run(classified, "HEAD", 1, 1, use_pesto=False) == first  # from the cache
    assert len(next((private / "pitch_parity").glob("readings_*.jsonl")).read_text().splitlines()) == 1
