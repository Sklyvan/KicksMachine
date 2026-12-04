"""P2-PRV-002: anonymised ids, the private id map and the salt (synthetic names only)."""

from __future__ import annotations

import random
import re
from pathlib import Path

import pandas as pd
import pytest

from kicklab import anon
from kicklab.cli import main
from kicklab.tests.conftest import Layout, write_wav


def test_load_or_create_salt_creates_once(tmp_path: Path) -> None:
    first = anon.load_or_create_salt(tmp_path)
    assert re.fullmatch(r"[0-9a-f]{32}", first)
    assert (tmp_path / "id_salt.txt").read_text(encoding="utf-8") == first
    assert anon.load_or_create_salt(tmp_path) == first  # second call reads, never rewrites
    other = tmp_path / "other"
    other.mkdir()
    assert anon.load_or_create_salt(other) != first


def test_id_map_columns_and_content() -> None:
    rels = ["a/Kick 1.wav", "b/Kick 2.wav", "b/Kick 3.wav"]
    frame = anon.id_map(pd.Series(rels), "salt")
    assert list(frame.columns) == ["id", "relpath"]
    assert list(frame["relpath"]) == rels
    assert list(frame["id"]) == anon.assign_ids(rels, "salt")
    assert frame["id"].is_unique and frame["id"].str.fullmatch(r"ref_[0-9a-f]{10}").all()
    assert not any(rel in text for rel in rels for text in frame["id"])  # ids never embed names


def test_write_denylist_format(tmp_path: Path) -> None:
    path = tmp_path / "privacy_denylist.txt"
    anon.write_denylist(["Zorbo Beats Kicks", "DarkWolfBeats"], path)
    lines = path.read_text(encoding="utf-8").splitlines()
    assert lines[0].startswith("#") and lines[1:] == ["Zorbo Beats Kicks", "DarkWolfBeats"]
    anon.write_denylist([], path)
    assert path.read_text(encoding="utf-8").strip().startswith("#")


def test_ids_are_the_same_for_any_order_even_with_collisions(monkeypatch: pytest.MonkeyPatch) -> None:
    monkeypatch.setattr(anon, "ID_HEX_LEN", 1)  # 16 possible ids: 200 paths must collide
    rels = [f"pack/Kick {i:03d}.wav" for i in range(200)]
    forward = dict(zip(rels, anon.assign_ids(rels, "salt"), strict=True))
    shuffled = rels[:]
    random.Random(7).shuffle(shuffled)
    again = dict(zip(shuffled, anon.assign_ids(shuffled, "salt"), strict=True))
    assert forward == again  # same path, same id, whatever the iteration order
    assert len(set(forward.values())) == 200
    assert max(len(i) for i in forward.values()) > len("ref_") + 1  # collisions really happened


def test_duplicate_paths_get_the_same_id() -> None:
    ids = anon.assign_ids(["a.wav", "b.wav", "a.wav"], "salt")
    assert ids[0] == ids[2] != ids[1]


def _ids(layout: Layout) -> pd.DataFrame:
    return pd.read_parquet(layout.private / "id_map.parquet")


def test_ids_stable_across_two_scans(small_library: Layout) -> None:
    assert main(["scan"]) == 0
    salt_file = small_library.private / "id_salt.txt"
    salt, first = salt_file.read_text(encoding="utf-8"), _ids(small_library)
    assert main(["scan"]) == 0
    assert salt_file.read_text(encoding="utf-8") == salt  # created once
    pd.testing.assert_frame_equal(first, _ids(small_library))
    salt_file.write_text("a different salt", encoding="utf-8")
    assert main(["scan"]) == 0
    third = _ids(small_library)
    assert set(first["id"]).isdisjoint(third["id"])
    assert list(first["relpath"]) == list(third["relpath"])


def test_id_map_and_classified_table_agree_even_with_collisions(
    layout: Layout, monkeypatch: pytest.MonkeyPatch
) -> None:
    monkeypatch.setattr(anon, "ID_HEX_LEN", 1)
    for i in range(24):  # more files than ids of one hex digit
        write_wav(layout.root / f"Pack{i % 4}" / f"Kick {i:02d}.wav", seconds=0.01, seed=i)
    layout.private.mkdir(parents=True)
    (layout.private / "id_salt.txt").write_text("fixed salt", encoding="utf-8")
    assert main(["scan"]) == 0
    assert main(["classify"]) == 0
    mapping = _ids(layout).set_index("relpath")["id"]
    classified = pd.read_parquet(layout.private / "classified.parquet").set_index("relpath")["id"]
    assert len(mapping) == 24 and mapping.is_unique
    pd.testing.assert_series_equal(mapping.sort_index(), classified.sort_index(), check_names=False)
