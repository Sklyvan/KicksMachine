"""Tests for kicklab.classify and kicklab.names (synthetic names only)."""

from __future__ import annotations

import pandas as pd
import pytest

from kicklab.classify import (
    apply_style_overrides,
    assign_duplicates,
    assign_groups,
    classify_library,
    classify_name,
    load_rules,
)
from kicklab.names import normalise, parse_bpm, parse_key, strip_key_and_bpm


@pytest.fixture(scope="module")
def rules():
    return load_rules()


def test_normalise_handles_accents_and_camel_case() -> None:
    assert normalise("ColorZaag_Café-01") == "color zaag cafe 01"


@pytest.mark.parametrize(
    ("name", "category"),
    [
        ("Pack/Kick 01.wav", "full_kick"),
        ("Pack/Kicks/Zaag 03.wav", "full_kick"),
        ("Pack/BD 12.wav", "full_kick"),
        ("Pack/Kik 01.wav", "full_kick"),
        ("Pack/Kick Tail 02.wav", "kick_part:tail"),
        ("Pack/Kicks/Punch 02.wav", "kick_part:punch"),
        ("Pack/Kick Tok 02.wav", "kick_part:tok"),
        ("Pack/Kick Tick 02.wav", "kick_part:tick"),
        ("Pack/Kick Crunch 02.wav", "kick_part:crunch"),
        ("Pack/Kick Rumble 02.wav", "kick_part:rumble"),
        ("Pack/Kick Loop 150 BPM.wav", "kick_loop"),
        ("Pack/Kick Rolls/Roll 01.wav", "kick_roll"),
        ("Pack/Kick Screech 01.wav", "kick_fx"),
        ("Pack/Kicks/FX 01.wav", "kick_fx"),
    ],
)
def test_categories(rules, name: str, category: str) -> None:
    res = classify_name(rules, name)
    assert res["state"] == "kick" and res["category"] == category


@pytest.mark.parametrize(
    "name",
    [
        "Pack/Snare 01.wav",
        "Pack/Leads/Zaag Lead 03.wav",
        "Pack/Reverb Tail.wav",
        "Pack/Kicks/Snare 02.wav",
        "Pack/Vocals/Shout 01.wav",
        "Pack/Riser 01.wav",
        "Pack/Synth 03.wav",
    ],
)
def test_exclusions_are_not_kicks(rules, name: str) -> None:
    assert classify_name(rules, name)["state"] != "kick"


def test_kick_with_other_instrument_is_mixed(rules) -> None:
    assert classify_name(rules, "Pack/Kick Snare Layer.wav")["state"] == "mixed"
    assert classify_name(rules, "Pack/Vocals/Kick To The Bass.wav")["state"] == "mixed"
    assert classify_name(rules, "Pack/Reverse Bass Kick 1.wav")["state"] == "kick"


def test_style_alone_is_weak_candidate(rules) -> None:
    assert classify_name(rules, "Pack/Zaag 03.wav")["state"] == "weak"


def test_multi_style_with_primary(rules) -> None:
    res = classify_name(rules, "Uptempo Kick Vault/Zaag 03.wav")
    assert set(res["styles"].split("|")) >= {"uptempo", "zaag", "uptempo_zaag"}
    assert res["primary_style"] == "uptempo_zaag"
    res = classify_name(rules, "Pack/Kicks/Color Zaag 01.wav")
    assert {"color", "zaag"} <= set(res["styles"].split("|"))


@pytest.mark.parametrize(
    ("name", "style"),
    [
        ("P/Kick Zaagkick 1.wav", "zaag"),
        ("P/Kick Saw Kick 1.wav", "zaag"),
        ("P/Kick Kloenk 1.wav", "kloenk_pvc"),
        ("P/Kick PVC 1.wav", "kloenk_pvc"),
        ("P/Kick Colour 1.wav", "color"),
        ("P/Kick Rainbow 1.wav", "color"),
        ("P/Kick Up-Tempo 1.wav", "uptempo"),
        ("P/Kick Deutscher Krach 1.wav", "krach"),
        ("P/Kick Slowtempo 1.wav", "downtempo"),
        ("P/Kick Traagkore 1.wav", "downtempo"),
        ("P/Kick Millenium 1.wav", "millennium"),
        ("P/Kick Piep 1.wav", "piep"),
        ("P/Kick Pingpong 1.wav", "klaplong"),
        ("P/Kick Barrel 1.wav", "barrel"),
        ("P/Kick Microwave 1.wav", "microwave"),
        ("P/Kick Tonal 1.wav", "tonal"),
        ("P/Kick Rawphoric 1.wav", "raw"),
    ],
)
def test_style_spellings(rules, name: str, style: str) -> None:
    assert style in classify_name(rules, name)["styles"].split("|")


def test_folder_style_is_inherited(rules) -> None:
    res = classify_name(rules, "Frenchcore Kicks/Vol 1/Kick 01.wav")
    assert res["primary_style"] == "frenchcore"


@pytest.mark.parametrize(
    ("text", "key"),
    [("Kick F#1", "F#1"), ("Kick_Am_01", "Am"), ("Kick Bb", "Bb"), ("Kick A", None), ("Kick D minor", "Dm")],
)
def test_parse_key(text: str, key: str | None) -> None:
    assert parse_key(text) == key


@pytest.mark.parametrize(
    ("text", "bpm"), [("Loop 150 BPM", 150), ("Loop_bpm175", 175), ("Kick 1", None), ("999 bpm", None)]
)
def test_parse_bpm(text: str, bpm: int | None) -> None:
    assert parse_bpm(text) == bpm


def test_strip_key_and_bpm() -> None:
    assert strip_key_and_bpm("Kick 01 F#2 150 BPM") == "kick 01"
    assert strip_key_and_bpm("Kick 01 F#2") == strip_key_and_bpm("Kick 01 A#1")


def _scan_frame(paths: list[str], hashes: list[str] | None = None) -> pd.DataFrame:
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


def test_pitched_copies_form_one_weighted_group(rules) -> None:
    paths = [f"Pack/Kicks/Kick Zaag 01 {k}1.wav" for k in ["C", "C#", "D", "D#", "E", "F#", "G", "A#"]]
    paths += ["Pack/Kicks/Kick Other.wav"]
    frame = classify_library(_scan_frame(paths), rules, "salt")
    grouped = frame[frame["group_id"] != ""]
    assert len(grouped) == 8 and grouped["group_id"].nunique() == 1
    assert grouped["is_group_rep"].sum() == 1
    assert grouped["weight"].sum() == pytest.approx(1.0)
    assert frame[frame["group_id"] == ""]["weight"].iloc[0] == 1.0


def test_pitched_copies_in_key_folders_group(rules) -> None:
    paths = [f"Pack/Kicks/{k}/Kick 05.wav" for k in ["C1", "D1", "F#1"]]
    frame = classify_library(_scan_frame(paths), rules, "salt")
    assert frame["group_id"].nunique() == 1 and (frame["group_size"] == 3).all()


def test_duplicates_get_zero_weight(rules) -> None:
    frame = classify_library(
        _scan_frame(["A/Kick 1.wav", "B/Kick 1.wav", "C/Kick 2.wav"], ["x", "x", "y"]), rules, "salt"
    )
    assert frame["dup_of"].ne("").sum() == 1
    assert frame["weight"].sum() == pytest.approx(2.0)
    assert assign_duplicates(assign_groups(frame))["weight"].sum() == pytest.approx(2.0)


def test_style_override_keeps_uptempo_markers(rules) -> None:
    paths = [
        "Pack/Odd Folder/Kick_01_F_165_1.wav",  # BPM below the threshold: mapped to the override style
        "Pack/Odd Folder/Kick_02_F_200_1.wav",  # BPM 200: stays uptempo
        "Pack/Odd Folder/Uptempo Kick 03.wav",  # uptempo keyword: keeps its style
        "Pack/Odd Folder/Kick 04.wav",  # no marker: mapped
        "Pack/Other/Kick_05_F_165_1.wav",  # outside the folder: untouched
    ]
    frame = classify_library(_scan_frame(paths), rules, "salt")
    frame["primary_style"] = "uptempo"
    override = {
        "folder": "pack/odd folder",
        "style": "mainstream",
        "unless_family": "uptempo",
        "unless_bpm_at_least": 180,
        "keep_style": "uptempo",
        "bpm_regex": r"_(\d{2,3})_\d+$",
    }
    out = apply_style_overrides(frame, rules, [override])
    assert out["primary_style"].tolist() == ["mainstream", "uptempo", "uptempo", "mainstream", "uptempo"]
    assert out["bpm"].iloc[0] == 165 and out["bpm"].iloc[1] == 200
    assert out["flags"].str.contains("style_override").tolist() == [True, True, True, True, False]
    assert apply_style_overrides(frame, rules, []) is frame


def test_unconditional_style_override_maps_every_kick(rules) -> None:
    paths = [
        "Pack/Odd Folder/Kick_01_F_165_1.wav",
        "Pack/Odd Folder/Kick_02_F_220_1.wav",  # high BPM: still mapped
        "Pack/Odd Folder/Sub/Uptempo Kick 03.wav",  # uptempo keyword, nested folder: still mapped
        "Pack/Odd Folder/Snare 04.wav",  # not a kick: untouched
        "Pack/Other/Uptempo Kick 05.wav",  # outside the folder: untouched
    ]
    frame = classify_library(_scan_frame(paths), rules, "salt")
    frame.loc[frame["state"].eq("kick"), ["primary_style", "styles"]] = ["uptempo", "uptempo"]
    override = {"folder": "Pack\\Odd Folder\\", "style": "mainstream", "bpm_regex": r"_(\d{2,3})_\d+$"}
    out = apply_style_overrides(frame, rules, [override])
    assert out["primary_style"].iloc[:3].tolist() == ["mainstream"] * 3
    assert out["styles"].iloc[:3].tolist() == ["mainstream"] * 3  # no uptempo label left
    assert out["primary_style"].iloc[4] == "uptempo" and out["state"].iloc[3] != "kick"
    assert out["bpm"].iloc[1] == 220
