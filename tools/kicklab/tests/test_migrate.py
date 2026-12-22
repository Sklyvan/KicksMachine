"""``kicklab migrate``: id stability across a library reorganisation (synthetic libraries only)."""

from __future__ import annotations

import logging
import random
import shutil
from pathlib import Path

import pandas as pd
import pytest

from kicklab import anon
from kicklab.cli import main
from kicklab.migrate import BACKUP_SUFFIX, fresh_ids, label_paths_for, match_files
from kicklab.tests.conftest import Layout, write_wav
from kicklab.tests.test_readonly import WriteSpy, _install, _snapshot


def _scan(rows: list[tuple[str, int, str, str]]) -> pd.DataFrame:
    """Scan-like frame from ``(relpath, size, hash, hash_kind)`` rows."""
    return pd.DataFrame(rows, columns=["relpath", "size", "hash", "hash_kind"])


def _ids(rows: list[tuple[str, int, str, str]]) -> dict[str, str]:
    return {rel: f"ref_{i:010x}" for i, (rel, *_rest) in enumerate(rows)}


def _match(old: list[tuple[str, int, str, str]], new: list[tuple[str, int, str, str]], hash_fn=None):  # type: ignore[no-untyped-def]
    return match_files(_scan(old), _ids(old), _scan(new), hash_fn or (lambda rel, kind: ""))


# ------------------------------------------------------------------ assign_ids overrides


def test_assign_ids_override_wins_and_is_order_independent() -> None:
    rels = ["a/x.wav", "b/y.wav", "c/z.wav"]
    plain = anon.assign_ids(rels, "salt")
    fixed = anon.assign_ids(rels, "salt", {"b/y.wav": "ref_0123456789"})
    assert fixed[1] == "ref_0123456789"
    assert fixed[0] == plain[0] and fixed[2] == plain[2]
    assert anon.assign_ids(list(reversed(rels)), "salt", {"b/y.wav": "ref_0123456789"}) == list(
        reversed(fixed)
    )


def test_assign_ids_override_for_absent_path_is_ignored() -> None:
    assert anon.assign_ids(["a.wav"], "s", {"gone.wav": "ref_1"}) == anon.assign_ids(["a.wav"], "s")


def test_assign_ids_reserves_override_ids_against_derived_collisions() -> None:
    derived = anon.make_id("a/x.wav", "salt")
    ids = anon.assign_ids(["a/x.wav", "b/y.wav"], "salt", {"b/y.wav": derived})
    assert ids[1] == derived
    assert ids[0] != derived and ids[0].startswith(derived[:10])  # lengthened, still stable
    assert len(set(ids)) == 2


def test_assign_ids_rejects_duplicate_override_ids() -> None:
    with pytest.raises(ValueError, match="same override id"):
        anon.assign_ids(["a.wav", "b.wav"], "s", {"a.wav": "ref_1", "b.wav": "ref_1"})


def test_override_file_round_trip(tmp_path: Path) -> None:
    assert anon.load_id_overrides(tmp_path) == {}
    data = {"é/ü.wav": "ref_0000000001", "b.wav": "ref_0000000002"}
    anon.write_id_overrides(data, tmp_path)
    assert anon.load_id_overrides(tmp_path) == data


# ------------------------------------------------------------------ matching


def test_moved_file_keeps_its_id() -> None:
    old = [("Old/Pack/kick 1.wav", 100, "h1", "full")]
    new = [("New/Deep/Pack/kick 1.wav", 100, "h1", "full")]
    res = _match(old, new)
    assert res.overrides == {"New/Deep/Pack/kick 1.wav": _ids(old)["Old/Pack/kick 1.wav"]}
    assert (res.matched, res.ambiguous, res.new, res.missing) == (1, 0, 0, 0)


def test_unmoved_file_is_matched_too() -> None:
    old = [("a/k.wav", 5, "h", "full")]
    assert _match(old, old).overrides == {"a/k.wav": _ids(old)["a/k.wav"]}


def test_new_and_missing_files_are_counted() -> None:
    old = [("a/k.wav", 5, "h", "full"), ("a/gone.wav", 6, "g", "full")]
    new = [("b/k.wav", 5, "h", "full"), ("b/fresh.wav", 7, "f", "full")]
    res = _match(old, new)
    assert (res.matched, res.new, res.missing, res.ambiguous) == (1, 1, 1, 0)
    assert res.new_paths == ["b/fresh.wav"] and res.missing_paths == ["a/gone.wav"]
    assert "b/fresh.wav" not in res.overrides


def test_same_name_and_size_with_differing_hashes_is_ambiguous() -> None:
    old = [("a/x.wav", 10, "h1", "full"), ("b/x.wav", 10, "h2", "full")]
    new = [("c/x.wav", 10, "h1", "full"), ("d/x.wav", 10, "h3", "full")]
    res = _match(old, new)
    assert res.overrides == {"c/x.wav": _ids(old)["a/x.wav"]}
    assert res.ambiguous == 1 and res.ambiguous_old == 1 and res.matched == 1
    assert res.ambiguous_paths == ["d/x.wav"]
    assert "d/x.wav" not in res.overrides


def test_changed_content_with_same_name_and_size_is_ambiguous_not_matched() -> None:
    res = _match([("a/x.wav", 10, "h1", "full")], [("b/x.wav", 10, "h2", "full")])
    assert res.overrides == {}
    assert (res.matched, res.ambiguous, res.ambiguous_old, res.new, res.missing) == (0, 1, 1, 0, 0)


def test_different_size_is_never_matched() -> None:
    res = _match([("a/x.wav", 10, "h", "full")], [("a/x.wav", 11, "h", "full")])
    assert res.overrides == {} and (res.new, res.missing) == (1, 1)


def test_identical_copies_pair_by_leaf_folder_then_sorted_order() -> None:
    old = [("A/pack1/x.wav", 9, "h", "full"), ("B/pack2/x.wav", 9, "h", "full")]
    new = [("Z/pack2/x.wav", 9, "h", "full"), ("Y/pack1/x.wav", 9, "h", "full")]
    res = _match(old, new)
    ids = _ids(old)
    assert res.overrides == {"Y/pack1/x.wav": ids["A/pack1/x.wav"], "Z/pack2/x.wav": ids["B/pack2/x.wav"]}
    assert res.matched == 2 and res.copies == 2


def test_identical_copies_without_folder_hint_pair_in_sorted_order() -> None:
    old = [("A/p/x.wav", 9, "h", "full"), ("B/q/x.wav", 9, "h", "full")]
    new = [("Y/r/x.wav", 9, "h", "full"), ("Z/s/x.wav", 9, "h", "full")]
    res = _match(old, new)
    ids = _ids(old)
    assert res.overrides == {"Y/r/x.wav": ids["A/p/x.wav"], "Z/s/x.wav": ids["B/q/x.wav"]}


def test_removed_copy_is_missing_and_added_copy_is_new() -> None:
    old = [("A/p/x.wav", 9, "h", "full"), ("B/q/x.wav", 9, "h", "full")]
    res = _match(old, [("C/q/x.wav", 9, "h", "full")])
    assert res.overrides == {"C/q/x.wav": _ids(old)["B/q/x.wav"]}  # leaf folder q wins
    assert (res.matched, res.missing, res.new, res.ambiguous) == (1, 1, 0, 0)
    single = [("B/q/x.wav", 9, "h", "full")]
    res = _match(single, [("C/q/x.wav", 9, "h", "full"), ("C/z/x.wav", 9, "h", "full")])
    assert res.overrides == {"C/q/x.wav": _ids(single)["B/q/x.wav"]}
    assert (res.matched, res.new, res.missing) == (1, 1, 0)


def test_hash_kind_mismatch_asks_for_the_comparable_hash() -> None:
    calls: list[tuple[str, str]] = []

    def hash_fn(rel: str, kind: str) -> str:
        calls.append((rel, kind))
        return "full-h"

    res = _match([("a/x.wav", 10, "full-h", "full")], [("b/x.wav", 10, "edge-h", "edge")], hash_fn)
    assert res.matched == 1 and calls == [("b/x.wav", "full")]
    res = _match([("a/x.wav", 10, "e1", "edge")], [("b/x.wav", 10, "e2", "full")], lambda r, k: "e1")
    assert res.matched == 1


def test_unreadable_new_file_cannot_be_hash_checked_so_it_is_ambiguous() -> None:
    def boom(rel: str, kind: str) -> str:
        raise OSError("denied")

    res = _match([("a/x.wav", 10, "h", "full")], [("b/x.wav", 10, "e", "edge")], boom)
    assert res.overrides == {} and res.ambiguous == 1


def test_old_row_without_hash_matches_only_when_name_and_size_are_unique() -> None:
    res = _match([("a/x.wav", 10, "", "")], [("b/x.wav", 10, "e", "edge")])
    assert res.matched == 1
    old = [("a/x.wav", 10, "", ""), ("c/x.wav", 10, "h", "full")]
    res = _match(old, [("b/x.wav", 10, "h", "full"), ("d/x.wav", 10, "g", "full")])
    assert res.overrides == {"b/x.wav": _ids(old)["c/x.wav"]}
    assert res.ambiguous == 1 and res.ambiguous_old == 1


def test_unicode_and_long_paths() -> None:
    long = "d/" * 120 + "kick é ü 日本.wav"
    old = [("Ünï/kick é ü 日本.wav", 3, "h", "full")]
    res = _match(old, [(long, 3, "h", "full")])
    assert res.overrides == {long: _ids(old)["Ünï/kick é ü 日本.wav"]}


def test_matching_is_independent_of_row_order() -> None:
    old = [(f"o{i % 5}/n{i % 7}.wav", 10 + i % 3, f"h{i % 4}", "full") for i in range(60)]
    old = list({r[0]: r for r in old}.values())
    new = [(f"n{i % 6}/n{i % 7}.wav", 10 + i % 3, f"h{i % 4}", "full") for i in range(60)]
    new = list({r[0]: r for r in new}.values())
    ids = _ids(old)
    a = match_files(_scan(old), ids, _scan(new), lambda r, k: "")
    shuffled_old, shuffled_new = old[:], new[:]
    random.Random(3).shuffle(shuffled_old)
    random.Random(4).shuffle(shuffled_new)
    b = match_files(_scan(shuffled_old), ids, _scan(shuffled_new), lambda r, k: "")
    assert a.overrides == b.overrides and (a.matched, a.ambiguous, a.new) == (b.matched, b.ambiguous, b.new)


@pytest.mark.parametrize("seed", range(5))
def test_random_reorganisations_keep_ids_unique_and_consistent(seed: int) -> None:
    rng = random.Random(seed)
    old = []
    for _ in range(80):
        name = f"k{rng.randrange(30)}.wav"
        old.append(
            (
                f"P{rng.randrange(6)}/S{rng.randrange(4)}/{name}",
                rng.randrange(5, 9),
                f"h{rng.randrange(5)}",
                "full",
            )
        )
    old = list({r[0]: r for r in old}.values())
    new = []
    for rel, size, h, kind in old:
        if rng.random() < 0.1:
            continue
        new.append(
            (f"N{rng.randrange(9)}/{rel.split('/')[-1]}", size, h if rng.random() > 0.1 else "x", kind)
        )
    new = list({r[0]: r for r in new}.values())
    ids = _ids(old)
    res = match_files(_scan(old), ids, _scan(new), lambda r, k: "")
    assert len(set(res.overrides.values())) == len(res.overrides) <= len(old)
    assert set(res.overrides.values()) <= set(ids.values())
    assert set(res.overrides) <= {r[0] for r in new}
    assert res.matched == len(res.overrides)
    assert res.matched + res.ambiguous + res.new == len(new)
    assert res.matched + res.ambiguous_old + res.missing == len(old)
    by_new = {r[0]: r for r in new}
    by_id = {ids[r[0]]: r for r in old}
    for rel, ident in res.overrides.items():  # same name and size, and the same content when known
        o, n = by_id[ident], by_new[rel]
        assert o[0].split("/")[-1] == n[0].split("/")[-1] and o[1] == n[1] and o[2] == n[2]


def test_fresh_ids_avoid_every_retired_id() -> None:
    retired = {anon.make_id("a/x.wav", "salt")}
    out = fresh_ids(["a/x.wav", "b/y.wav"], retired, "salt")
    assert out == {"a/x.wav": anon.make_id("a/x.wav", "salt", 12)}  # only the clashing path needs one
    assert out["a/x.wav"] not in retired


# ------------------------------------------------------------------ end to end


def _migration_library(layout: Layout) -> None:
    root = layout.root
    write_wav(root / "Pack One" / "Kick Zaag 01.wav", seed=1)
    write_wav(root / "Pack One" / "Kick Hardstyle 02.wav", seed=2)
    write_wav(root / "Pack One" / "Snare 01.wav", seed=3)
    write_wav(root / "Pack Two" / "Kick Raw 05.wav", seed=4)
    write_wav(root / "Pack Two" / "Kick Raw 06.wav", seed=5)
    write_wav(root / "Pack Two" / "Kick Gone.wav", seed=6)
    write_wav(root / "Pack Two" / "same.wav", seed=7)
    write_wav(root / "Other" / "same.wav", seed=8)  # same name and size, other content
    (root / "Other" / "notes.txt").write_text("x", encoding="utf-8")


def _reorganise(layout: Layout) -> None:
    root = layout.root
    (root / "Sorted" / "Hardstyle").mkdir(parents=True)
    shutil.move(str(root / "Pack One"), str(root / "Sorted" / "Hardstyle" / "Wolf Pack One"))
    shutil.move(str(root / "Pack Two"), str(root / "Sorted" / "Wolf Pack Two"))
    (root / "Sorted" / "Wolf Pack Two" / "Kick Gone.wav").unlink()
    write_wav(root / "Sorted" / "Wolf Pack Two" / "Kick Fresh 09.wav", seed=9)
    (root / "Other" / "same.wav").unlink()
    write_wav(root / "Other" / "same.wav", seed=18)  # content changed, name and size kept


def _id_by_name(private: Path) -> dict[str, str]:
    table = pd.read_parquet(private / "id_map.parquet")
    return {rel.split("/")[-1]: ident for rel, ident in zip(table["relpath"], table["id"], strict=True)}


def test_migrate_end_to_end_keeps_ids_and_reports_aggregates(
    layout: Layout, caplog: pytest.LogCaptureFixture
) -> None:
    _migration_library(layout)
    assert main(["scan"]) == 0
    assert main(["classify"]) == 0
    before = _id_by_name(layout.private)
    old_ids = set(pd.read_parquet(layout.private / "id_map.parquet")["id"])
    _reorganise(layout)
    tree = _snapshot(layout.root)

    with caplog.at_level(logging.INFO, logger="kicklab"):
        assert main(["migrate"]) == 0
    assert _snapshot(layout.root) == tree  # read-only

    after = _id_by_name(layout.private)
    for name in [
        "Kick Zaag 01.wav",
        "Kick Hardstyle 02.wav",
        "Snare 01.wav",
        "Kick Raw 05.wav",
        "Kick Raw 06.wav",
    ]:
        assert after[name] == before[name]
    assert after["Kick Fresh 09.wav"] not in old_ids
    table = pd.read_parquet(layout.private / "id_map.parquet")
    assert table["id"].is_unique and len(table) == 8
    assert set(pd.read_parquet(layout.private / "scan.parquet")["relpath"]) == set(table["relpath"])
    other = table[table["relpath"].str.startswith("Other/")]
    assert other["id"].iloc[0] not in old_ids  # an ambiguous file never reuses a retired id

    text = caplog.text
    assert "matched=6" in text and "ambiguous=1" in text and "new=1" in text and "missing=1" in text
    assert "Sorted" not in text and "Wolf" not in text and "Kick" not in text  # aggregates only

    denylist = (layout.private / "privacy_denylist.txt").read_text(encoding="utf-8")
    assert "Wolf Pack One" in denylist and "Wolf Pack Two" in denylist
    for name in ("scan.parquet", "id_map.parquet", "privacy_denylist.txt", "classified.parquet"):
        assert (layout.private / f"{name}{BACKUP_SUFFIX}").is_file()
    assert (layout.private / "id_overrides.parquet").is_file()

    assert main(["classify"]) == 0  # classify and a rescan keep the migrated ids
    classified = pd.read_parquet(layout.private / "classified.parquet")
    assert (
        dict(zip(classified["relpath"].str.split("/").str[-1], classified["id"], strict=True))[
            "Kick Zaag 01.wav"
        ]
        == before["Kick Zaag 01.wav"]
    )
    assert main(["scan"]) == 0
    assert _id_by_name(layout.private) == after


def test_migrate_freezes_labels_of_moved_files_to_their_old_paths(layout: Layout) -> None:
    """New folder names (a genre bucket, renamed packs) must not change the label of a moved file."""
    _migration_library(layout)
    assert main(["scan"]) == 0
    assert main(["classify"]) == 0
    old = pd.read_parquet(layout.private / "classified.parquet").set_index("id")
    _reorganise(layout)
    assert main(["migrate"]) == 0
    assert main(["classify"]) == 0
    frozen = pd.read_parquet(layout.private / "classified.parquet").set_index("id")
    both = old.index.intersection(frozen.index)
    assert len(both) == 6
    cols = ["state", "category", "styles", "primary_style", "flags", "pack", "group_id", "dup_of", "weight"]
    pd.testing.assert_frame_equal(old.loc[both, cols], frozen.loc[both, cols])
    assert all(r.startswith("Sorted/") for r in frozen.loc[both, "relpath"])  # real paths are kept
    assert frozen.loc[both, "pack"].isin(["Pack One", "Pack Two"]).all()
    assert "hardstyle" not in str(old.loc[old["relpath"].str.endswith("Kick Zaag 01.wav"), "styles"].iloc[0])

    (layout.private / "label_paths.parquet").unlink()  # dropping the freeze adopts the new layout
    assert main(["classify"]) == 0
    live = pd.read_parquet(layout.private / "classified.parquet").set_index("id")
    zaag = live[live["relpath"].str.endswith("Kick Zaag 01.wav")].iloc[0]
    assert "hardstyle" in zaag["styles"] and zaag["pack"] == "Sorted"


def test_label_paths_round_trip(tmp_path: Path) -> None:
    assert anon.load_label_paths(tmp_path) == {}
    anon.write_label_paths({"new/é.wav": "old/é.wav"}, tmp_path)
    assert anon.load_label_paths(tmp_path) == {"new/é.wav": "old/é.wav"}


def test_label_paths_chain_over_a_second_migration() -> None:
    moved = {"v1/a.wav": "v2/a.wav", "v1/b.wav": "v1/b.wav", "v1/c.wav": "v2/c.wav"}
    first_generation = {"v1/c.wav": "v0/c.wav"}  # c was already frozen to its v0 path
    assert label_paths_for(moved, first_generation) == {"v2/a.wav": "v1/a.wav", "v2/c.wav": "v0/c.wav"}


def test_migrate_is_resumable_and_idempotent(layout: Layout) -> None:
    _migration_library(layout)
    assert main(["scan"]) == 0
    before = _id_by_name(layout.private)
    _reorganise(layout)
    assert main(["migrate"]) == 0
    first = (layout.private / "id_map.parquet").read_bytes()
    backup = (layout.private / f"id_map.parquet{BACKUP_SUFFIX}").read_bytes()
    assert main(["migrate"]) == 0  # again: the backup still holds the pre-migration state
    assert (layout.private / "id_map.parquet").read_bytes() == first
    assert (layout.private / f"id_map.parquet{BACKUP_SUFFIX}").read_bytes() == backup
    assert _id_by_name(layout.private)["Kick Zaag 01.wav"] == before["Kick Zaag 01.wav"]


def test_migrate_makes_no_write_call_under_the_library(
    layout: Layout, monkeypatch: pytest.MonkeyPatch
) -> None:
    _migration_library(layout)
    assert main(["scan"]) == 0
    _reorganise(layout)
    spy = WriteSpy(layout.root)
    _install(spy, monkeypatch)
    assert main(["migrate"]) == 0
    assert spy.calls == []


def test_migrate_without_a_previous_scan_exits_2(layout: Layout, caplog: pytest.LogCaptureFixture) -> None:
    _migration_library(layout)
    with caplog.at_level(logging.ERROR, logger="kicklab"):
        assert main(["migrate"]) == 2
    assert "no previous scan" in caplog.text


def test_migrate_without_library_root_exits_2(layout: Layout, monkeypatch: pytest.MonkeyPatch) -> None:
    _migration_library(layout)
    assert main(["scan"]) == 0
    monkeypatch.setenv("KICKLAB_LIBRARY_ROOT", str(layout.root / "nope"))
    assert main(["migrate"]) == 2


def test_migrate_refuses_private_dir_inside_the_library(
    layout: Layout, monkeypatch: pytest.MonkeyPatch
) -> None:
    _migration_library(layout)
    monkeypatch.setenv("KICKLAB_PRIVATE_DIR", str(layout.root / "data" / "private"))
    assert main(["migrate"]) == 2
    assert not (layout.root / "data").exists()


def test_scan_without_migration_is_unchanged(layout: Layout) -> None:
    """No override file: ids are the plain salted ids (existing behaviour)."""
    _migration_library(layout)
    assert main(["scan"]) == 0
    table = pd.read_parquet(layout.private / "id_map.parquet")
    salt = anon.load_or_create_salt(layout.private)
    assert list(table["id"]) == anon.assign_ids(list(table["relpath"]), salt)


def test_migrate_turns_a_library_write_into_exit_2_without_a_path(
    layout: Layout, monkeypatch: pytest.MonkeyPatch, caplog: pytest.LogCaptureFixture
) -> None:
    from kicklab import migrate
    from kicklab.config import LibraryWriteError

    _migration_library(layout)
    assert main(["scan"]) == 0

    def refuse(path: Path) -> None:
        raise LibraryWriteError(str(layout.root))

    monkeypatch.setattr(migrate, "_backup", refuse)
    with caplog.at_level(logging.ERROR, logger="kicklab"):
        assert main(["migrate"]) == 2
    assert str(layout.root) not in caplog.text and "read-only" in caplog.text
