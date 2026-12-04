"""P2-ANA-003: content-hash dedupe through the real scan and classify steps (synthetic files)."""

from __future__ import annotations

from pathlib import Path

import pandas as pd
import pytest

from kicklab import scan
from kicklab.classify import classify_library, load_rules
from kicklab.tests.conftest import write_wav


def _fixture(tmp_path: Path) -> Path:
    """A trio of identical files plus a same-size pair that differs only in the middle of the data."""
    root = tmp_path / "lib"
    for folder in ("A", "B", "C"):
        write_wav(root / folder / "Kick 1.wav", seconds=0.1, seed=1)
    # Larger than head plus tail (2 x 64 KiB): the edge hashes of the pair are equal, the contents are not.
    write_wav(root / "D" / "Kick 2.wav", seconds=2.0, seed=2)
    original = (root / "D" / "Kick 2.wav").read_bytes()
    middle = len(original) // 2
    twin = original[:middle] + bytes([original[middle] ^ 0xFF]) + original[middle + 1 :]
    (root / "E").mkdir()
    (root / "E" / "Kick 2.wav").write_bytes(twin)
    return root


@pytest.fixture
def classified(tmp_path: Path) -> pd.DataFrame:
    table = scan.scan_library(_fixture(tmp_path), tmp_path / "scan.parquet", workers=2).table
    return classify_library(table, load_rules(), "salt").set_index("relpath")


def test_three_identical_files_one_canonical_three_links(classified: pd.DataFrame) -> None:
    trio = classified.loc[["A/Kick 1.wav", "B/Kick 1.wav", "C/Kick 1.wav"]]
    assert trio["hash"].nunique() == 1 and (trio["hash_kind"] == "full").all()
    canonical = classified.loc["A/Kick 1.wav"]  # first by relpath
    assert canonical["dup_of"] == ""
    assert list(trio["dup_of"]) == ["", canonical["id"], canonical["id"]]
    members = classified[(classified["id"] == canonical["id"]) | (classified["dup_of"] == canonical["id"])]
    assert len(members) == 3  # D-023 item 2: the canonical row plus two links
    assert trio["weight"].sum() == pytest.approx(1.0)


def test_same_size_different_content_pair_is_not_linked(classified: pd.DataFrame) -> None:
    pair = classified.loc[["D/Kick 2.wav", "E/Kick 2.wav"]]
    assert pair["size"].nunique() == 1  # the reason for the full-hash upgrade
    assert (pair["hash_kind"] == "full").all() and pair["hash"].nunique() == 2
    assert (pair["dup_of"] == "").all()
    assert (pair["weight"] == 1.0).all()


def test_edge_hash_alone_cannot_tell_the_pair_apart(tmp_path: Path) -> None:
    root = _fixture(tmp_path)
    a, b = root / "D" / "Kick 2.wav", root / "E" / "Kick 2.wav"
    size = a.stat().st_size
    assert size > 2 * scan.EDGE_BYTES
    assert scan.edge_hash(str(a), size) == scan.edge_hash(str(b), size)
    assert scan.full_hash(str(a)) != scan.full_hash(str(b))


def test_total_weight_counts_each_distinct_content_once(classified: pd.DataFrame) -> None:
    assert classified["weight"].sum() == pytest.approx(3.0)  # trio, plus the two distinct twins
    assert int(classified["dup_of"].ne("").sum()) == 2
