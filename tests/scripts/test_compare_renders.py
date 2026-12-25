"""scripts/compare_renders.py: two render_cli builds compared by the hash of their audio data.

Checked with a stand-in for render_cli that writes small WAV files. No real render, no network.
"""

from __future__ import annotations

import importlib.util
import struct
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "compare_renders", REPO / "scripts" / "compare_renders.py"
)
assert SPEC and SPEC.loader
cr = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(cr)

# Audio from the settings of the job; MODE changes one thing about it.
FAKE = """
import json, struct, sys
mode = {mode!r}
entries = json.load(open(sys.argv[2], encoding="utf-8"))["entries"]
if mode == "fail":
    sys.exit("cannot write")
for e in entries:
    text = f"{{e['quality']}} {{e['note']}} {{e['bpm']}} {{e['velocity']}} {{e['sample_rate']}}"
    if mode == "live_moves" and e["quality"] == "live" and e["note"] == 36:
        text += "!"
    if mode == "deaf":
        text = "same"
    data = text.encode().ljust(48, b".")
    extra = b"LIST" + struct.pack("<I", 4) + mode.encode()[:4].ljust(4)
    body = b"WAVEfmt " + struct.pack("<I", 4) + b"abcd" + extra + b"data" + struct.pack("<I", len(data)) + data
    open(e["out"], "wb").write(b"RIFF" + struct.pack("<I", len(body)) + body)
"""


@pytest.fixture
def fake(tmp_path: Path):
    def make(mode: str) -> list[str]:
        script = tmp_path / f"{mode}.py"
        script.write_text(FAKE.format(mode=mode), encoding="utf-8")
        return [sys.executable, str(script)]

    return make


JOBS = cr.grid([Path("a.json")])


def test_the_grid_covers_the_settings() -> None:
    assert len(JOBS) == 4 * 4 * 3 + 2 * 2
    assert {j["quality"] for j in JOBS} == {"reference", "live", "livehq", "eco"}
    assert len({j["note"] for j in JOBS}) == 4
    assert len({(j["bpm"], j["velocity"]) for j in JOBS}) == 3
    assert {j["sample_rate"] for j in JOBS} == {44100, 48000, 96000}
    names = {p.name for p in cr.preset_files()}
    assert "zaag_01.json" in names and "all_layers_default.json" in names


def test_equal_audio_passes_whatever_the_other_chunks_say(fake) -> None:
    assert cr.compare(fake("old"), fake("new"), JOBS) == ([], len(JOBS))


def test_a_render_that_moved_is_named(fake) -> None:
    differing, _ = cr.compare(fake("old"), fake("live_moves"), JOBS)
    assert len(differing) == 3
    assert {(j["quality"], j["note"]) for j in differing} == {("live", 36)}


def test_distinct_outputs_show_a_tool_that_ignores_its_settings(fake) -> None:
    assert cr.compare(fake("deaf"), fake("deaf"), JOBS) == ([], 1)


def test_chunks_do_not_change_the_result(fake, monkeypatch) -> None:
    monkeypatch.setattr(cr, "CHUNK", 7)
    differing, distinct = cr.compare(fake("old"), fake("live_moves"), JOBS)
    assert (len(differing), distinct) == (3, len(JOBS))


def test_a_failed_render_is_an_error(fake) -> None:
    with pytest.raises(RuntimeError, match="cannot write"):
        cr.compare(fake("old"), fake("fail"), JOBS)


@pytest.mark.parametrize(
    "wav",
    [
        b"",
        b"RIFF\0\0\0\0WAVE",
        b"RIFF\0\0\0\0WAVEdata" + struct.pack("<I", 99) + b"short",
    ],
)
def test_a_broken_file_has_no_hash(wav: bytes) -> None:
    with pytest.raises(ValueError):
        cr.audio_hash(wav)


def test_no_audio_is_left_behind(fake, tmp_path: Path, monkeypatch) -> None:
    monkeypatch.setattr(cr.tempfile, "tempdir", str(tmp_path))
    cr.compare(fake("old"), fake("new"), JOBS)
    assert not list(tmp_path.glob("km_compare_*"))
    assert not list(tmp_path.rglob("*.wav"))


PRESETS = len(cr.preset_files())
RENDERS = len(cr.grid(cr.preset_files()))


@pytest.mark.parametrize(
    ("differing", "distinct", "code"),
    [
        ([], RENDERS // 2, 0),
        ([JOBS[0]], RENDERS // 2, 1),
        ([], 1, 2),  # silence, or one sound whatever is asked for
        ([], PRESETS * (4 * 3 + 2), 2),  # the quality is ignored
        ([], PRESETS * (4 * 3 + 4), 2),  # the note is ignored
        ([], PRESETS * (4 * 4 + 4), 2),  # tempo and velocity are ignored
        ([JOBS[0]], 1, 1),  # a render that moved says more than the count
    ],
)
def test_exit_code_and_summary(
    differing, distinct: int, code: int, tmp_path: Path, monkeypatch, capsys
) -> None:
    exe = tmp_path / "render_cli"
    exe.write_text("")
    monkeypatch.setattr(cr, "compare", lambda *_: (differing, distinct))
    assert cr.main(["--old", str(exe), "--new", str(exe)]) == code
    out, err = capsys.readouterr()
    assert f"{distinct} distinct outputs, {len(differing)} differ" in out
    assert ("too few different outputs" in err) == (code == 2)


def test_a_missing_tool_is_a_usage_error(tmp_path: Path) -> None:
    with pytest.raises(SystemExit) as stop:
        cr.main(["--old", str(tmp_path / "none"), "--new", str(tmp_path / "none")])
    assert stop.value.code == 2
