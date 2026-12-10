"""Acceptance tests of P2-ANA-027: kill-and-resume, unreadable files, and no library path in error rows.

Synthetic kicks only. The pool runs are real (process pool, no PESTO) on a handful of short files.
"""

from __future__ import annotations

import ast
import logging
import os
import subprocess
import sys
import threading
import time
from pathlib import Path
from typing import Any

import numpy as np
import pandas as pd
import pytest
import soundfile as sf

from kicklab import analyze
from kicklab.analyze import (
    Job,
    analyze_job,
    error_label,
    features_dir,
    load_cache,
    pending_jobs,
    run_pool,
    select_jobs,
    to_jobs,
)
from kicklab.classify import classify_library, load_rules
from kicklab.cli import main
from kicklab.scan import fs_path, scan_library
from kicklab.tests.conftest import Layout
from kicklab.tests.synth import SR, KickSpec, make_kick

PACKAGE = Path(analyze.__file__).resolve().parent
SALT = "fixed-fixture-salt"
# built from pieces so that the privacy scan does not see an absolute path in this file
FAKE_WIN_PATH = "".join(["Z", ":", "\\", "secret", "\\", "path.wav"])
FAKE_POSIX_PATH = "".join(["Z", ":", "/", "secret", "/", "x.wav"])
N_KICKS = 6
NAMES = ["Alpha", "Bravo", "Charlie", "Delta", "Echo", "Foxtrot", "Golf", "Hotel"]


def write_kicks(root: Path, n: int = N_KICKS) -> list[str]:
    """``n`` distinct synthetic kicks (different sweeps, so no duplicates); returns relative paths."""
    rels = []
    for i in range(n):
        spec = KickSpec(f_start=250 + 40 * i, f_end=45 + 3 * i, tau_ms=15 + 4 * i, length_ms=350, hold_ms=200)
        rel = f"Fixture Pack {i % 2}/Kick {NAMES[i]} {i + 1:02d}.wav"
        (root / rel).parent.mkdir(parents=True, exist_ok=True)
        sf.write(root / rel, make_kick(spec), SR, subtype="PCM_16")
        rels.append(rel)
    return rels


def jobs_for(root: Path, private: Path) -> list[Job]:
    """Scan and classify ``root`` with the fixed salt; the jobs that ``kicklab analyze`` would run."""
    private.mkdir(parents=True, exist_ok=True)
    table = scan_library(root, private / "scan.parquet", workers=1).table
    classified = classify_library(table, load_rules(), SALT)
    return to_jobs(select_jobs(classified))


def feature_table(private: Path) -> pd.DataFrame:
    """The cache as one table sorted by id; wall-clock bookkeeping is the only column that may differ."""
    return load_cache(private).drop(columns=["seconds"]).sort_values("id").reset_index(drop=True)


def assert_same_table(a: pd.DataFrame, b: pd.DataFrame) -> None:
    """Column for column equality (NaN equals NaN, arrays element by element, bytes exactly)."""
    assert list(a.columns) == list(b.columns)
    assert a["id"].tolist() == b["id"].tolist() and len(a) == len(b) > 0
    for col in a.columns:
        for i, (x, y) in enumerate(zip(a[col], b[col], strict=True)):
            if x is None or y is None or isinstance(x, (str, bytes)) or isinstance(y, (str, bytes)):
                assert x == y, (col, i)
            else:
                assert np.array_equal(
                    np.asarray(x, dtype=float), np.asarray(y, dtype=float), equal_nan=True
                ), (
                    col,
                    i,
                )


@pytest.fixture(scope="module")
def straight(tmp_path_factory: pytest.TempPathFactory) -> pd.DataFrame:
    """An uninterrupted run over the fixture library (the reference for every resume test)."""
    base = tmp_path_factory.mktemp("straight")
    root = base / "lib"
    write_kicks(root)
    jobs = jobs_for(root, base / "scan")
    assert len(jobs) == N_KICKS and {j.category for j in jobs} == {"full_kick"}
    stats = run_pool(jobs, root, base / "cache", workers=2, use_pesto=False)
    assert stats["files"] == N_KICKS and stats["failed"] == 0
    return feature_table(base / "cache")


class InterruptedRunError(Exception):
    """Raised from the progress callback: stands in for a kill after some shards."""


def test_interrupt_and_restart_yields_identical_feature_table(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, straight: pd.DataFrame
) -> None:
    """Interrupt and restart yields identical feature table (pool, shards of two rows)."""
    root = tmp_path / "lib"
    write_kicks(root)
    jobs = jobs_for(root, tmp_path / "scan")
    cache = tmp_path / "cache"
    monkeypatch.setattr(analyze, "SHARD_ROWS", 2)

    def stop_after_first_shard(done: int, total: int, elapsed: float) -> None:
        raise InterruptedRunError

    with pytest.raises(InterruptedRunError):
        run_pool(jobs, root, cache, workers=2, use_pesto=False, on_progress=stop_after_first_shard)
    partial = load_cache(cache)
    assert 2 <= len(partial) < N_KICKS  # some shards are on disk, the run did not finish
    assert not list(features_dir(cache).glob("*.tmp"))  # shards are written atomically
    left = pending_jobs(jobs, cache, retry_failed=False)
    assert {j.id for j in left} == {j.id for j in jobs} - set(partial["id"])
    stats = run_pool(left, root, cache, workers=2, use_pesto=False)
    assert stats["files"] == len(left)  # only the missing files were analysed again
    assert pending_jobs(jobs, cache, retry_failed=False) == []
    assert_same_table(feature_table(cache), straight)


def test_kill_the_process_and_restart_yields_identical_feature_table(
    layout: Layout, straight: pd.DataFrame
) -> None:
    """A real kill: the analyze command is terminated after its first shard, then run again."""
    write_kicks(layout.root, 8)
    layout.private.mkdir(parents=True)
    (layout.private / "id_salt.txt").write_text(SALT, encoding="utf-8")
    assert main(["scan"]) == 0 and main(["classify"]) == 0
    driver = (
        "import kicklab.analyze as a, sys\n"
        "a.SHARD_ROWS = 1\n"
        "from kicklab.cli import main\n"
        "sys.exit(main(['analyze', '--workers', '1', '--no-pesto']))\n"
    )
    env = os.environ | {"PYTHONPATH": str(PACKAGE.parent), "PYTHONUNBUFFERED": "1"}
    kwargs: dict[str, Any] = (
        {"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP}
        if os.name == "nt"
        else {"start_new_session": True}
    )
    proc = subprocess.Popen(
        [sys.executable, "-c", driver],
        env=env,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        **kwargs,
    )
    try:
        deadline = time.monotonic() + 180
        while not list(features_dir(layout.private).glob("shard_*.parquet")):
            assert proc.poll() is None and time.monotonic() < deadline, "no shard was written"
            time.sleep(0.02)
    finally:
        if os.name == "nt":  # the worker child dies with the tree
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(proc.pid)], capture_output=True, check=False)
        else:
            import signal

            os.killpg(proc.pid, signal.SIGKILL)
        proc.wait(timeout=60)
    time.sleep(0.5)
    cached = load_cache(layout.private)
    assert 1 <= len(cached) < 8, len(cached)  # killed in the middle of the run
    assert main(["analyze", "--workers", "2", "--no-pesto"]) == 0
    table = feature_table(layout.private)
    assert len(table) == 8 and table["error"].eq("").all()
    first_six = table[table["id"].isin(straight["id"])].reset_index(drop=True)
    assert_same_table(first_six, straight[straight["id"].isin(first_six["id"])].reset_index(drop=True))
    assert len(first_six) == N_KICKS  # the six kicks of the reference run have identical rows


def test_rows_done_before_an_interrupt_are_flushed_and_the_rerun_resumes(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, straight: pd.DataFrame
) -> None:
    """The run ends by an interrupt with rows in the buffer and no shard due: the final flush saves them.

    ``SHARD_ROWS`` stays at its default, far above the number of files, so nothing is written during
    the run. The interrupt (Ctrl-C) arrives while the pool waits for the second batch of results.
    """
    root = tmp_path / "lib"
    write_kicks(root, 4)
    jobs = jobs_for(root, tmp_path / "scan")
    cache = tmp_path / "cache"
    assert analyze.SHARD_ROWS > len(jobs) == 4
    real_wait, calls = analyze.wait, []

    def interrupted_wait(*args: Any, **kwargs: Any) -> Any:
        calls.append(1)
        if len(calls) > 1:
            raise KeyboardInterrupt
        return real_wait(*args, **kwargs)

    with monkeypatch.context() as patch:
        patch.setattr(analyze, "wait", interrupted_wait)
        with pytest.raises(KeyboardInterrupt):
            run_pool(jobs, root, cache, workers=2, use_pesto=False)
    assert len(calls) == 2
    partial = load_cache(cache)
    assert 1 <= len(partial) < len(jobs)  # the rows of the first batch, written on the way out
    assert partial["error"].eq("").all() and partial["pitch_tail_midi"].notna().all()
    assert len(list(features_dir(cache).glob("shard_*.parquet"))) == 1
    assert not list(features_dir(cache).glob("*.tmp"))
    left = pending_jobs(jobs, cache, retry_failed=False)
    assert {j.id for j in left} == {j.id for j in jobs} - set(partial["id"])
    stats = run_pool(left, root, cache, workers=2, use_pesto=False)
    assert stats["files"] == len(left) and stats["failed"] == 0
    assert pending_jobs(jobs, cache, retry_failed=False) == []
    table = feature_table(cache)
    assert_same_table(table, straight[straight["id"].isin(table["id"])].reset_index(drop=True))
    assert len(table) == 4


# --------------------------------------------------------------------------- unreadable files


def _corrupt_tree(root: Path) -> dict[str, str]:
    """Four good kicks plus a truncated wav, a zero-byte file and a non-audio file with a kick name."""
    write_kicks(root, 4)
    good = (root / "Fixture Pack 0" / "Kick Alpha 01.wav").read_bytes()
    bad = {
        "Fixture Pack 1/Kick Truncated 91.wav": good[:30],  # header cut inside the format chunk
        "Fixture Pack 1/Kick Zero 92.wav": b"",
        "Fixture Pack 1/Kick Text 93.wav": b"this is not audio, just text " * 40,
    }
    for rel, data in bad.items():
        (root / rel).write_bytes(data)
    return bad


def test_corrupt_file_fixture_is_logged_as_unreadable_and_others_complete(
    layout: Layout, caplog: pytest.LogCaptureFixture
) -> None:
    """Corrupt file fixture is logged as unreadable and others complete."""
    bad = _corrupt_tree(layout.root)
    caplog.set_level(logging.DEBUG, logger="kicklab")
    assert main(["scan"]) == 0 and main(["classify"]) == 0
    classified = pd.read_parquet(layout.private / "classified.parquet")
    flagged = classified[classified["error"].ne("")]
    assert sorted(flagged["relpath"]) == sorted(bad)  # listed with an error row
    assert flagged["error"].str.startswith("decode: ").all()
    assert main(["analyze", "--workers", "2", "--no-pesto"]) == 0  # the others complete
    table = feature_table(layout.private)
    assert len(table) == 4 and table["error"].eq("").all() and table["pitch_tail_midi"].notna().all()
    assert not set(table["id"]) & set(flagged["id"])
    text = caplog.text
    assert text.count("unreadable file (decode: ") == len(bad)  # logged at scan
    for ident in flagged["id"]:
        assert f"unreadable at scan, not analysed: {ident} (decode: " in text  # and named by id at analyze
    assert "3 unreadable at scan" in text
    for rel in bad:
        assert not any(part in text for part in rel.replace("/", " ").split() if len(part) > 4)
    assert str(layout.root) not in text


def test_files_that_break_after_the_scan_get_an_error_row_and_others_complete(
    layout: Layout, caplog: pytest.LogCaptureFixture
) -> None:
    """A file replaced or removed between classify and analyze: error row, one warning, run completes."""
    write_kicks(layout.root, 6)
    assert main(["scan"]) == 0 and main(["classify"]) == 0
    classified = pd.read_parquet(layout.private / "classified.parquet").set_index("relpath")
    victims = {
        "Fixture Pack 0/Kick Alpha 01.wav": "zero",
        "Fixture Pack 1/Kick Bravo 02.wav": "text",
        "Fixture Pack 0/Kick Charlie 03.wav": "gone",
    }
    for rel, how in victims.items():
        path = layout.root / rel
        if how == "gone":
            path.unlink()
        else:
            path.write_bytes(b"" if how == "zero" else b"garbage " * 100)
    caplog.set_level(logging.DEBUG, logger="kicklab")
    assert main(["analyze", "--workers", "2", "--no-pesto"]) == 0
    cache = load_cache(layout.private).set_index("id")
    assert len(cache) == 6
    ids = {rel: classified.loc[rel, "id"] for rel in victims}
    assert cache.loc[ids["Fixture Pack 0/Kick Charlie 03.wav"], "error"] == "FileNotFoundError"
    for rel in ("Fixture Pack 0/Kick Alpha 01.wav", "Fixture Pack 1/Kick Bravo 02.wav"):
        assert cache.loc[ids[rel], "error"] == "LibsndfileError:format"
    assert cache["error"].ne("").sum() == 3 and cache["error"].eq("").sum() == 3
    assert cache.loc[cache["error"].eq(""), "pitch_tail_midi"].notna().all()
    for ident in ids.values():
        assert f"analysis failed for {ident}: " in caplog.text  # logged once per failed file
    assert caplog.text.count("analysis failed for ") == 3
    for rel in victims:
        assert not any(part in caplog.text for part in rel.replace("/", " ").split() if len(part) > 4)
    assert str(layout.root) not in caplog.text and str(layout.private) not in caplog.text
    # failed rows are cached: a plain rerun skips them, --retry-failed runs them again
    jobs = to_jobs(select_jobs(pd.read_parquet(layout.private / "classified.parquet")))
    assert pending_jobs(jobs, layout.private, retry_failed=False) == []
    assert {j.id for j in pending_jobs(jobs, layout.private, retry_failed=True)} == set(ids.values())


def test_a_job_whose_worker_returns_no_row_gets_an_error_row_and_the_run_completes(
    tmp_path: Path, caplog: pytest.LogCaptureFixture
) -> None:
    """The pool cannot hand one job to a worker at all: a typed error row, and the others complete.

    The job carries a lock, which does not pickle, so its future fails outside ``analyze_job`` (no
    worker ever returns a row for it). The run must not stop: the job gets the row of
    ``_error_row`` (exception type only) and counts as failed.
    """
    root = tmp_path / "lib"
    write_kicks(root, 2)
    good = jobs_for(root, tmp_path / "scan")
    broken = Job(
        id="ref_00000000ff",
        relpath="Fixture Pack 9/Kick Hidden 99.wav",
        hash="h99",
        category="full_kick",
        bpm=150.0,
        key=threading.Lock(),  # type: ignore[arg-type]
    )
    cache = tmp_path / "cache"
    caplog.set_level(logging.DEBUG, logger="kicklab")
    stats = run_pool([good[0], broken, good[1]], root, cache, workers=2, use_pesto=False)
    assert stats["files"] == 3 and stats["failed"] == 1
    table = load_cache(cache).set_index("id")
    assert len(table) == 3
    row = table.loc[broken.id]
    assert row["error"] in ("TypeError", "PicklingError") and row["hash"] == "h99"
    assert row["category"] == "full_kick" and row["seconds"] == 0.0
    assert row["feature_version"] == analyze.FEATURE_VERSION and row["bpm_used"] == 150.0
    assert pd.isna(row["pitch_tail_midi"])  # no features at all
    others = table.drop(index=broken.id)
    assert others["error"].eq("").all() and others["pitch_tail_midi"].notna().all()
    assert set(others.index) == {j.id for j in good}
    assert caplog.text.count("analysis failed for ") == 1
    assert f"analysis failed for {broken.id}: {row['error']}" in caplog.text
    assert "Hidden" not in caplog.text and "lock" not in caplog.text  # neither the path nor the message
    # the error row is cached like any failed file: skipped on a rerun, run again with --retry-failed
    picklable = [
        good[0],
        Job(broken.id, broken.relpath, broken.hash, broken.category, broken.bpm, None),
        good[1],
    ]
    assert pending_jobs(picklable, cache, retry_failed=False) == []
    assert [j.id for j in pending_jobs(picklable, cache, retry_failed=True)] == [broken.id]


# --------------------------------------------------------------------------- no library path in a row


def _plant(root: Path) -> tuple[Path, list[str]]:
    """A deep folder of Unicode names (over 300 characters) below ``root``; returns it and its parts."""
    parts = [f"Ünï\u2606 päck dëep {i} \u00e9\u00e8 \u65e5\u672c\u8a9e {'x' * 24}" for i in range(6)]
    deep = root.joinpath(*parts)
    assert len(str(deep)) > 300
    os.makedirs(fs_path(deep), exist_ok=True)
    return deep, [*parts, *root.parts[-2:]]


def _job(name: str) -> Job:
    return Job(id="ref_0123456789", relpath=name, hash="h", category="full_kick", bpm=None, key=None)


def test_a_long_unicode_path_never_reaches_the_row_or_the_log(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch, caplog: pytest.LogCaptureFixture
) -> None:
    root = tmp_path / "library root \u00fcnicode"
    deep, parts = _plant(root)
    rel_deep = "/".join(parts[:6])
    good = make_kick(KickSpec(length_ms=300))
    sf.write(fs_path(deep / "Kick Fine 01.wav"), good, SR, subtype="PCM_16")
    for name, data in {
        "Kick Zero.wav": b"",
        "Kick Text.wav": b"not audio at all",
        "Kick Cut.wav": (deep / "Kick Fine 01.wav").read_bytes()[:30],
    }.items():
        Path(fs_path(deep / name)).write_bytes(data)
    monkeypatch.setitem(analyze._STATE, "root", root)
    monkeypatch.setitem(analyze._STATE, "use_pesto", False)
    caplog.set_level(logging.DEBUG, logger="kicklab")
    rows = {
        "zero": analyze_job(_job(f"{rel_deep}/Kick Zero.wav")),
        "text": analyze_job(_job(f"{rel_deep}/Kick Text.wav")),
        "cut": analyze_job(_job(f"{rel_deep}/Kick Cut.wav")),
        "gone": analyze_job(_job(f"{rel_deep}/Kick Missing \u00e9.wav")),
        "dir": analyze_job(_job(rel_deep)),  # a folder where a file was expected
    }
    ok = analyze_job(_job(f"{rel_deep}/Kick Fine 01.wav"))
    assert ok["error"] == "" and np.isfinite(ok["pitch_tail_midi"])  # long Unicode paths are read fine
    assert rows["gone"]["error"] == "FileNotFoundError"
    assert rows["zero"]["error"] == rows["text"]["error"] == "LibsndfileError:format"
    assert all(r["error"] for r in rows.values())
    secrets = [*parts, str(root), "Kick Zero", "Kick Text", "Kick Missing", "Kick Cut", rel_deep]
    pieces = [p for s in secrets for p in (s, *s.split()) if len(p) >= 3]
    hay = [str(r["error"]) for r in rows.values()] + [rec.getMessage() for rec in caplog.records]
    hay += [caplog.text, repr(rows)]
    for text in hay:
        assert not any(p in text for p in pieces), (text[:80], [p for p in pieces if p in text][:3])
    assert any("analysis failed" in rec.getMessage() for rec in caplog.records)  # the debug record exists


def test_error_label_is_type_plus_a_fixed_reason_only() -> None:
    assert error_label(FileNotFoundError(2, "No such file", FAKE_WIN_PATH)) == "FileNotFoundError"
    assert error_label(ValueError(FAKE_WIN_PATH)) == "ValueError"
    assert error_label(analyze.UnusableAudioError("x")) == "UnusableAudioError"
    err = sf.LibsndfileError(3, prefix=f"Error opening '{FAKE_POSIX_PATH}': ")
    assert error_label(err) == "LibsndfileError:malformed" and "secret" not in error_label(err)
    assert error_label(sf.LibsndfileError(99, prefix=FAKE_POSIX_PATH)) == "LibsndfileError"


def test_silent_and_too_short_files_get_a_typed_error_row(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    sf.write(tmp_path / "Kick Silent.wav", np.zeros(SR // 2), SR)
    sf.write(tmp_path / "Kick Short.wav", np.ones(10) * 0.5, SR)
    sf.write(tmp_path / "Kick Mono 16k.wav", make_kick(KickSpec(length_ms=300))[:6000], 16000)
    monkeypatch.setitem(analyze._STATE, "root", tmp_path)
    monkeypatch.setitem(analyze._STATE, "use_pesto", False)
    assert analyze_job(_job("Kick Silent.wav"))["error"] == "UnusableAudioError"
    assert analyze_job(_job("Kick Short.wav"))["error"] == "UnusableAudioError"
    assert analyze_job(_job("Kick Mono 16k.wav"))["error"] in (
        "",
        "UnusableAudioError",
    )  # resampled, no crash


# --------------------------------------------------------------------------- static: messages


ALLOWED_PARENTS = ("type", "error_label", "_where", "_error_row")  # all four return the type only


def _exception_message_uses(path: Path) -> list[str]:
    """Places where an ``except ... as exc`` handler uses ``exc`` other than by its type."""
    tree = ast.parse(path.read_text(encoding="utf-8"))
    parents = {child: node for node in ast.walk(tree) for child in ast.iter_child_nodes(node)}
    found = []
    for handler in (n for n in ast.walk(tree) if isinstance(n, ast.ExceptHandler) and n.name):
        for node in (n for stmt in handler.body for n in ast.walk(stmt)):
            if not (
                isinstance(node, ast.Name) and node.id == handler.name and isinstance(node.ctx, ast.Load)
            ):
                continue
            parent = parents[node]
            ok = (
                (isinstance(parent, ast.Call) and getattr(parent.func, "id", "") in ALLOWED_PARENTS)
                or (isinstance(parent, ast.Attribute) and parent.attr in {"__traceback__", "code"})
                or isinstance(parent, ast.Raise)
            )
            if not ok:
                found.append(f"{path.name}:{node.lineno}")
    return found


def test_no_module_logs_or_stores_an_exception_message() -> None:
    """Exception messages quote file paths: handlers may use the type, not the message (D-024, D-182)."""
    uses = [
        u for p in sorted(PACKAGE.rglob("*.py")) if "tests" not in p.parts for u in _exception_message_uses(p)
    ]
    # cli.py logs the message of LibraryWriteError, which carries no path by design (D-024 item 1)
    assert [u for u in uses if not u.startswith("cli.py")] == [], uses
    cli = [u for u in uses if u.startswith("cli.py")]
    assert len(cli) == 1, cli


def test_the_checker_flags_a_message_use(tmp_path: Path) -> None:
    bad = tmp_path / "m.py"
    bad.write_text(
        "def f():\n    try:\n        pass\n    except OSError as exc:\n        return str(exc)\n"
        "def g():\n    try:\n        pass\n    except OSError as e:\n        return type(e).__name__\n",
        encoding="utf-8",
    )
    assert _exception_message_uses(bad) == ["m.py:5"]
