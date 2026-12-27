"""P5-PRF-001: the judge of the startup times, on made-up reports. The real ones are ctest plugin_startup."""

from __future__ import annotations

import copy
import importlib.util
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
_spec = importlib.util.spec_from_file_location(
    "check_plugin_startup", REPO / "scripts" / "check_plugin_startup.py"
)
assert _spec and _spec.loader
startup = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(startup)

STATES = {"init", "heavy"}


def run(state: str, cold: bool, play: float = 0.3) -> dict:
    parts = {"constructMs": 5.0, "restoreMs": 1.0, "prepareMs": 4.0, "playMs": play}
    return {
        "state": state,
        "cold": cold,
        **parts,
        "totalMs": sum(parts.values()),
        "blocks": 1,
    }


def reports() -> list[dict]:
    return [
        {
            "sampleRate": float(rate),
            "first": order,
            "planted": planted,
            "runs": [
                run(name, cold, 90.0 if planted else 0.3) for cold in (True, False)
            ],
        }
        for rate in startup.RATES
        for order in startup.ORDERS
        for name in sorted(STATES)
        for planted in (False, True)
    ]


def set_time(entry: dict, key: str, value: float) -> None:
    entry["totalMs"] += value - entry[key]
    entry[key] = value


def test_a_quick_start_passes() -> None:
    assert startup.check(reports(), STATES) == []


@pytest.mark.parametrize("key", startup.PARTS)
@pytest.mark.parametrize("cold", [True, False])
def test_one_slow_run_fails(key: str, cold: bool) -> None:
    data = reports()
    set_time(data[0]["runs"][0 if cold else 1], key, 199.0)
    found = startup.check(data, STATES)
    assert len(found) == 1 and "the limit is 200" in found[0], found


@pytest.mark.parametrize("key", startup.PARTS)
@pytest.mark.parametrize("cold", [0, 1])
def test_a_render_in_the_path_fails_under_the_limit_too(key: str, cold: int) -> None:
    # 40 ms: the cheapest preset, while the control's longest is 90.
    data = reports()
    for report in data:
        if not report["planted"] and report["sampleRate"] == 192000:
            entry = report["runs"][cold]
            set_time(entry, key, entry[key] + 40.0)
    found = startup.check(data, STATES)
    assert len(found) == 2 and all("a render in this path" in v for v in found), found


def test_one_stall_of_the_machine_passes() -> None:
    data = reports()
    set_time(
        next(r for r in data if r["sampleRate"] == 192000)["runs"][0], "prepareMs", 90.0
    )
    assert startup.check(data, STATES) == []


def test_silence_before_the_note_fails() -> None:
    data = reports()
    data[0]["runs"][1]["blocks"] = 2
    found = startup.check(data, STATES)
    assert len(found) == 1 and "silent for 1 blocks" in found[0], found


def test_no_control_fails() -> None:
    data = [r for r in reports() if not r["planted"]]
    assert startup.check(data, STATES) == ["no control"]


def test_a_missing_measurement_fails() -> None:
    for at in range(len(reports())):
        data = reports()
        gone = data.pop(at)
        # One control is enough: the longest counts.
        assert bool(startup.check(data, STATES)) == (not gone["planted"]), gone
    assert startup.check(reports(), STATES | {"zaag_01"})
    data = reports()
    del data[0]["runs"][1]
    assert startup.check(data, STATES)
    assert startup.check([], STATES)


@pytest.mark.parametrize("value", [float("nan"), float("inf"), -1.0])
def test_a_time_that_is_none_fails(value: float) -> None:
    data = copy.deepcopy(reports())
    data[0]["runs"][0]["totalMs"] = value
    assert any("not a time" in v for v in startup.check(data, STATES))


def test_parts_that_leave_time_out_fail() -> None:
    data = reports()
    data[0]["runs"][0]["totalMs"] += 20.0
    assert any("not the whole" in v for v in startup.check(data, STATES))


def test_the_worst_times_are_printed_for_the_ci_log() -> None:
    data = reports()
    slow = next(r for r in data if r["sampleRate"] == 48000 and not r["planted"])
    set_time(slow["runs"][1], "restoreMs", 41.0)
    assert startup.worst(data) == [
        "KM_READING plugin_startup_cold_48000 10.3 ms max 200",
        "KM_READING plugin_startup_warm_48000 50.3 ms max 200",
        "KM_READING plugin_startup_cold_192000 10.3 ms max 200",
        "KM_READING plugin_startup_warm_192000 10.3 ms max 200",
    ]


def test_a_probe_that_fails_is_a_failure(tmp_path: Path) -> None:
    done = subprocess.run(
        [
            sys.executable,
            str(REPO / "scripts" / "check_plugin_startup.py"),
            "--probe",
            str(tmp_path / "none"),
            "--out",
            str(tmp_path / "out"),
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    assert done.returncode == 1 and "FAILED" in done.stdout


def test_ctest_runs_it_alone() -> None:
    text = (REPO / "plugin" / "probe" / "CMakeLists.txt").read_text(encoding="utf-8")
    line = next(
        x for x in text.splitlines() if "set_tests_properties(plugin_startup " in x
    )
    assert "RUN_SERIAL TRUE" in line
