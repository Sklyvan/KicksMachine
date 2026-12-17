"""The scan and classify commands end to end on synthetic libraries (P0-ANA-001, P2-ANA-001, P2-ANA-010)."""

from __future__ import annotations

import json
import logging
from pathlib import Path

import pandas as pd
import pytest

from kicklab.cli import main
from kicklab.tests.conftest import Layout


def _tree(base: Path) -> set[str]:
    return {str(p.relative_to(base)) for p in base.rglob("*")}


def test_scan_without_library_root_exits_2(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path, caplog: pytest.LogCaptureFixture
) -> None:
    monkeypatch.delenv("KICKLAB_LIBRARY_ROOT", raising=False)
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(tmp_path / "checkout" / "data" / "private"))
    with caplog.at_level(logging.ERROR, logger="kicklab"):
        assert main(["scan"]) == 2
    assert "not configured" in caplog.text
    assert _tree(tmp_path) == set()  # nothing was written


def test_scan_with_missing_library_directory_exits_2(layout: Layout, monkeypatch: pytest.MonkeyPatch) -> None:
    monkeypatch.setenv("KICKLAB_LIBRARY_ROOT", str(layout.root / "does_not_exist"))
    assert main(["scan"]) == 2
    assert not layout.private.exists()


def test_scan_uses_the_library_root_file_fallback(
    layout: Layout, monkeypatch: pytest.MonkeyPatch, small_library: Layout
) -> None:
    monkeypatch.delenv("KICKLAB_LIBRARY_ROOT")
    layout.private.mkdir(parents=True)
    (layout.private / "library_root.txt").write_text(str(layout.root) + "\n", encoding="utf-8")
    assert main(["scan"]) == 0
    assert len(pd.read_parquet(layout.private / "scan.parquet")) == 6


def test_classify_without_scan_exits_2(layout: Layout, caplog: pytest.LogCaptureFixture) -> None:
    with caplog.at_level(logging.ERROR, logger="kicklab"):
        assert main(["classify"]) == 2
    assert "run `kicklab scan` first" in caplog.text
    assert not layout.docs.exists()


def test_scan_then_classify_smoke(small_library: Layout) -> None:
    assert main(["scan"]) == 0
    assert main(["classify"]) == 0
    private = small_library.private
    for name in (
        "scan.parquet",
        "id_map.parquet",
        "id_salt.txt",
        "privacy_denylist.txt",
        "scan_other_files.json",
        "classified.parquet",
    ):
        assert (private / name).is_file(), name
    assert json.loads((private / "scan_other_files.json").read_text(encoding="utf-8")) == {".txt": 1}
    classified = pd.read_parquet(private / "classified.parquet")
    assert len(classified) == 6
    assert int(classified["is_kick"].sum()) == 2  # the two kicks; zaag alone is only a weak candidate
    assert int(classified["error"].ne("").sum()) == 1


def test_classify_writes_only_private_outputs(small_library: Layout) -> None:
    base = small_library.private.parent.parent  # the tmp "checkout"
    assert main(["scan"]) == 0
    library_before = _tree(small_library.root)
    before = _tree(base)
    assert main(["classify"]) == 0
    added = _tree(base) - before
    expected = {
        str(Path("data/private/classified.parquet")),
        str(Path("docs")),
        str(Path("docs/private")),
        str(Path("docs/private/01_library_report.md")),
    }
    assert added == expected
    assert _tree(small_library.root) == library_before


def test_private_report_lives_under_the_docs_private_dir(small_library: Layout) -> None:
    assert main(["scan"]) == 0
    assert main(["classify"]) == 0
    report = small_library.docs / "01_library_report.md"
    assert report.is_file() and report.parent.name == "private" and report.parent.parent.name == "docs"
    text = report.read_text(encoding="utf-8")
    assert text.startswith("# Library report (private)")
    assert "Other files" in text and "Other/Zaag 03.wav" in text  # real names are allowed here only
