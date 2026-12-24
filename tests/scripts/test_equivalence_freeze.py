"""P4-ENG-002 rows 1 and 3, P4-HAR-001 row 10: no threshold moves without its decision entry.

Red until the freeze of D-475: then the evaluator writes the section and the entry gets its readings.
"""

from __future__ import annotations

import json
import re
from decimal import ROUND_CEILING, Decimal
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]


def section() -> dict[str, object]:
    path = ROOT / "tests" / "golden" / "tolerances.json"
    data = json.loads(path.read_text(encoding="utf-8"))
    assert "equivalence" in data, "not frozen yet (D-475)"
    return dict(data["equivalence"])


def entry(decision: str) -> str:
    text = (ROOT / "docs" / "DECISIONS.md").read_text(encoding="utf-8")
    found = re.search(
        rf"^## {re.escape(decision)} .*?(?=^## |\Z)", text, re.DOTALL | re.MULTILINE
    )
    assert found, f"{decision} is not a heading of DECISIONS.md"
    return found.group(0)


def frozen_for(readings: list[float]) -> float:
    """The margin rule of D-475, rounded up to 0.01 dB."""
    worst = max(Decimal(str(x)) for x in readings)
    raised = max(worst * Decimal("1.25"), worst + Decimal("0.05"))
    return float(raised.quantize(Decimal("0.01"), rounding=ROUND_CEILING))


def test_the_margin_rule() -> None:
    assert frozen_for([0.1, 0.5]) == 0.63
    assert frozen_for([0.1]) == 0.15
    assert frozen_for([0.8]) == 1.0


def test_the_entry_records_the_calibration() -> None:
    """Fixed phrases, so that a run id or "not measured on ..." cannot stand in for a record."""
    frozen = section()
    text = entry(str(frozen["decision"]))
    assert re.search(r"\bon 20\d\d-\d\d-\d\d\b", text), "no date"
    assert re.search(r"commit `[0-9a-f]{8,64}`", text), "no commit"
    assert re.search(rf"`KM_DSP_VERSION` {frozen['dsp_version']}\b", text)
    platforms = re.search(r"\bRead on ([^.\n]+)", text)
    assert platforms, "no platforms"
    for tag in ("windows-x64-clang", "windows-x64-msvc"):
        assert f"`{tag}`" in platforms.group(1)
    assert "1.25" in text and "0.05" in text, "no margin rule"
    readings = []
    for preset in sorted((ROOT / "plugin" / "presets").glob("*.json")):
        found = re.search(rf"`{preset.stem}` worst ([0-9]+\.[0-9]+) dB", text)
        assert found, f"no reading for {preset.stem}"
        readings.append(float(found.group(1)))
    assert max(readings) <= 0.8, "over the stop rule"
    assert frozen["lsd_db"] == frozen_for(readings)


@pytest.mark.parametrize("key", ["lsd_db", "peak_abs"])
def test_the_values_are_those_of_the_entry(key: str) -> None:
    frozen = section()
    found = re.findall(rf"`{key}` = ([0-9.]+[0-9])", entry(str(frozen["decision"])))
    assert [float(x) for x in found] == [frozen[key]]


def test_the_gate_holds_no_threshold() -> None:
    source = (ROOT / "tests" / "unit" / "test_equivalence.cpp").read_text(
        encoding="utf-8"
    )
    code = re.sub(r"//[^\n]*", "", source)
    allowed = {
        "t.lsdDb",
        "t.peakAbs",
        "kLsdCapDb",
        "kPeakCap",
        "32.0f",
    }  # 32 stages: D-474
    limits = [x.strip(" )") for x in re.findall(r"CHECK\([^;]*<= ([^;]+)\);", code)]
    assert set(limits) <= allowed, limits
    assert limits.count("32.0f") == 1 and re.search(
        r"disperser\.stages[^;]*<= 32\.0f", code
    )
    assert len(re.findall(r"<= t\.lsdDb", code)) >= 2
    assert len(re.findall(r"<= t\.peakAbs", code)) >= 3


def test_the_windows_job_runs_the_label() -> None:
    text = (ROOT / ".github" / "workflows" / "ci.yml").read_text(encoding="utf-8")
    assert re.search(r"ctest [^\n]*-L equivalence[^\n]*--no-tests=error", text)
