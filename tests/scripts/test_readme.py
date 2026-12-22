"""README has the sections and the no-samples statement (P0-DOC-002)."""

from __future__ import annotations

import importlib.util
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
README = REPO / "README.md"


def _text() -> str:
    return README.read_text(encoding="utf-8")


def _sections() -> dict[str, str]:
    """Map each second-level heading to its body."""
    parts = re.split(r"^## +(.+?) *$", _text(), flags=re.MULTILINE)
    return dict(zip(parts[1::2], parts[2::2], strict=True))


def test_readme_has_the_required_sections_with_content() -> None:
    sections = _sections()
    for name in ("What it is", "Build", "Licence"):
        assert sections.get(name, "").strip(), (
            f"README section {name!r} missing or empty"
        )


def test_readme_explains_the_plugin_under_what_it_is() -> None:
    body = _sections().get("What it is", "")
    assert "VST3" in body
    assert "synthesizes" in body


def test_readme_states_no_samples_are_included() -> None:
    plain = _text().replace("*", "")
    assert re.search(r"\bno samples are included\b", plain, flags=re.IGNORECASE)


def test_readme_has_no_em_dash_or_absolute_path() -> None:
    spec = importlib.util.spec_from_file_location(
        "privacy_scan_readme", REPO / "scripts" / "privacy_scan.py"
    )
    assert spec and spec.loader
    scanner = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = scanner
    spec.loader.exec_module(scanner)
    assert scanner.scan_file("README.md", README.read_bytes(), None, []) == []
