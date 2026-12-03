"""Feature cache reuse rules of kicklab.analyze (synthetic rows, no audio)."""

from __future__ import annotations

from pathlib import Path

from kicklab.analyze import FEATURE_VERSION, Job, _write_shard, load_cache, pending_jobs


def _job(ident: str, bpm: float | None) -> Job:
    return Job(
        id=ident, relpath=f"Pack/{ident}.wav", hash=f"h_{ident}", category="full_kick", bpm=bpm, key=None
    )


def test_rows_are_reanalysed_when_the_bpm_changes(tmp_path: Path) -> None:
    legacy = [  # an older shard without the bpm_used column
        {"id": "a", "hash": "h_a", "error": "", "feature_version": FEATURE_VERSION},
        {"id": "b", "hash": "h_b", "error": "", "feature_version": FEATURE_VERSION},
    ]
    _write_shard(legacy, tmp_path)
    current = [{"id": "c", "hash": "h_c", "error": "", "feature_version": FEATURE_VERSION, "bpm_used": 200.0}]
    _write_shard(current, tmp_path)
    jobs = [_job("a", None), _job("b", 210.0), _job("c", 200.0), _job("d", None)]
    pending = [j.id for j in pending_jobs(jobs, tmp_path, retry_failed=False)]
    assert pending == ["b", "d"]  # b now has a BPM; d is new
    assert [j.id for j in pending_jobs([_job("c", 190.0)], tmp_path, retry_failed=False)] == ["c"]
    cache = load_cache(tmp_path, columns=["id", "bpm_used"])
    assert set(cache["id"]) == {"a", "b", "c"} and cache["bpm_used"].notna().sum() == 1


def test_rows_of_an_older_feature_version_are_reanalysed(tmp_path: Path) -> None:
    rows = [
        {"id": "a", "hash": "h_a", "error": "", "feature_version": FEATURE_VERSION - 1, "bpm_used": None},
        {"id": "b", "hash": "h_b", "error": "", "feature_version": FEATURE_VERSION, "bpm_used": None},
    ]
    _write_shard(rows, tmp_path)
    pending = pending_jobs([_job("a", None), _job("b", None)], tmp_path, retry_failed=False)
    assert [j.id for j in pending] == ["a"]
