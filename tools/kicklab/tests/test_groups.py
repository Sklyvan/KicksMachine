"""P2-ANA-009: pitched-copy grouping and group weights (synthetic names only)."""

from __future__ import annotations

import pandas as pd
import pytest

from kicklab.classify import classify_library, load_rules

TWELVE_KEYS = ["C1", "C#1", "D1", "Eb1", "E1", "F1", "F#1", "G1", "Ab1", "A1", "Bb1", "B1"]


@pytest.fixture(scope="module")
def rules():
    return load_rules()


def _scan(paths: list[str], hashes: list[str] | None = None) -> pd.DataFrame:
    n = len(paths)
    return pd.DataFrame(
        {
            "relpath": paths,
            "size": [1] * n,
            "duration": [0.5] * n,
            "hash": hashes or [f"h{i}" for i in range(n)],
            "error": [""] * n,
        }
    )


def test_twelve_key_variants_one_group(rules) -> None:
    paths = [f"Pack/Kicks/Kick Zaag 01 {k}.wav" for k in TWELVE_KEYS]
    paths[11] = "Pack/Kicks/Kick Zaag 01 B1 150 BPM.wav"  # one variant also carries a tempo token
    paths.append("Pack/Kicks/Kick Other.wav")
    frame = classify_library(_scan(paths), rules, "salt")
    grouped = frame[frame["group_id"] != ""]
    assert len(grouped) == 12 and grouped["group_id"].nunique() == 1
    assert (grouped["group_size"] == 12).all() and grouped["is_group_rep"].sum() == 1
    assert grouped["weight"].sum() == pytest.approx(1.0)
    assert grouped.loc[grouped["is_group_rep"], "relpath"].iloc[0] == min(grouped["relpath"])
    assert frame.loc[frame["group_id"] == "", "weight"].iloc[0] == 1.0
    assert grouped["group_id"].iloc[0].startswith("grp_") and "Zaag" not in grouped["group_id"].iloc[0]


def test_same_key_or_no_key_does_not_group(rules) -> None:
    cases = {
        "same key twice": ["Pack/Kick Zaag 01 C1.wav", "Pack/Kick Zaag 01 C1 150 BPM.wav"],
        "enharmonic spelling of one pitch": ["Pack/Kick Zaag 01 C#1.wav", "Pack/Kick Zaag 01 Db1.wav"],
        "no key token": ["Pack/Kick Zaag 01.wav", "Pack/Kick Zaag 01 150 BPM.wav"],
        "one keyed, one not": ["Pack/Kick Zaag 01 C1.wav", "Pack/Kick Zaag 01.wav"],
        "variant labels are not keys": ["Pack/Kick Zaag 01 Take A1.wav", "Pack/Kick Zaag 01 Take B2.wav"],
    }
    for label, paths in cases.items():
        frame = classify_library(_scan(paths), rules, "salt")
        assert (frame["group_id"] == "").all(), label
        assert (frame["weight"] == 1.0).all(), label


def test_octave_copies_of_one_pitch_class_do_group(rules) -> None:
    frame = classify_library(_scan([f"Pack/Kick Zaag 01 {k}.wav" for k in ("C1", "C2", "C3")]), rules, "salt")
    assert frame["group_id"].nunique() == 1 and (frame["group_size"] == 3).all()


def test_duplicate_inside_group_keeps_weight_one(rules) -> None:
    paths = [f"Pack/Kicks/Kick Zaag 01 {k}.wav" for k in ("C1", "D1", "E1", "F1")]
    frame = classify_library(_scan(paths, ["x", "y", "y", "z"]), rules, "salt")
    assert frame["group_id"].nunique() == 1
    dup = frame[frame["dup_of"] != ""]
    assert len(dup) == 1 and dup["weight"].iloc[0] == 0.0
    assert frame["weight"].sum() == pytest.approx(1.0)
    assert list(frame.loc[frame["dup_of"] == "", "weight"]) == pytest.approx([1 / 3] * 3)


CHROMATIC = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def test_bare_naturals_join_their_sharps_in_one_group(rules) -> None:
    """Naturals written as bare letters count as keys when sibling sharps have parsed keys."""
    paths = [f"Pack/Kicks/Kick Zaag 01 {k}.wav" for k in CHROMATIC]
    paths.append("Pack/Kicks/Kick Other.wav")
    frame = classify_library(_scan(paths), rules, "salt")
    grouped = frame[frame["group_id"] != ""]
    assert len(grouped) == 12 and grouped["group_id"].nunique() == 1
    assert (grouped["group_size"] == 12).all() and grouped["is_group_rep"].sum() == 1
    assert grouped["weight"].sum() == pytest.approx(1.0)
    assert frame.loc[frame["group_id"] == "", "weight"].iloc[0] == 1.0


def test_bare_letter_is_not_a_parsed_key(rules) -> None:
    """parse_key stays strict (P2-ANA-008 never guesses): only grouping treats the letter as a key."""
    paths = [f"Pack/Kicks/Kick Zaag 01 {k}.wav" for k in CHROMATIC]
    frame = classify_library(_scan(paths), rules, "salt")
    bare = frame[~frame["relpath"].str.contains("#")]
    assert len(bare) == 7 and bare["key"].isna().all() and (bare["group_id"] != "").all()


def test_bare_letters_alone_do_not_group(rules) -> None:
    cases = {
        "no keyed sibling": [f"Pack/Kick Zaag 01 {k}.wav" for k in ("C", "D", "E")],
        "keyed sibling with another name": ["Pack/Kick Zaag 01 C.wav", "Pack/Kick Other 01 C#.wav"],
        "variant labels stay labels": [
            "Pack/Kick Zaag 01 C#.wav",
            "Pack/Kick Zaag 01 Take A.wav",
            "Pack/Kick Zaag 01 Take B.wav",
        ],
        "two bare letters in one name": ["Pack/Kick Zaag 01 C#.wav", "Pack/Kick Zaag A B 01.wav"],
    }
    for label, paths in cases.items():
        frame = classify_library(_scan(paths), rules, "salt")
        assert (frame["group_id"] == "").all(), label
        assert (frame["weight"] == 1.0).all(), label
