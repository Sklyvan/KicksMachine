"""P2-ANA-004 and P2-ANA-005: kick detection and categories (synthetic names only)."""

from __future__ import annotations

import random

import pandas as pd
import pytest
import yaml

from kicklab.classify import STYLE_FILE, classify_library, classify_name, load_rules


@pytest.fixture(scope="module")
def rules():
    return load_rules()


@pytest.fixture(scope="module")
def kick_cfg() -> dict:
    return yaml.safe_load(STYLE_FILE.read_text(encoding="utf-8"))["kick"]


# Labelled table: True means state == "kick" (mixed and weak count as not a kick).
KICKS = [
    "Pack/Kick 01.wav",
    "Pack/Kicks/Kick 02.wav",
    "Pack/BD 12.wav",
    "Pack/Kik 01.wav",
    "Pack/KCK 05.wav",
    "Pack/Bassdrum 03.wav",
    "Pack/Bass Drum 04.wav",
    "Pack/Kick Drum 06.wav",
    "Pack/Zaagkick 02.wav",
    "Pack/RawKick 3.wav",
    "Pack/Kick_F#1_150.wav",
    "Pack/Kick Am 07.wav",
    "Pack/Kicks/Zaag 03.wav",
    "Pack/Kicks/Raw 04.wav",
    "Pack/Kicks/Vol 2/Punch 02.wav",
    "Pack/Kick Tail 02.wav",
    "Pack/Kick Tok 02.wav",
    "Pack/Kick Tick 02.wav",
    "Pack/Kick Crunch 02.wav",
    "Pack/Kick Rumble 02.wav",
    "Pack/Kick Loop 150 BPM.wav",
    "Pack/Kick Roll 01.wav",
    "Pack/Kick Screech 01.wav",
    "Pack/Screech Kick 02.wav",
    "Pack/Kicks/FX 01.wav",
    "Pack/Kick FX 03.wav",
    "Pack/Reverse Bass Kick 1.wav",
    "Pack/Kick Sub 01.wav",
    "Pack/Kick Bass 02.wav",
    "Uptempo Kick Vault/Kick 03.wav",
    "Frenchcore Kicks/Vol 1/Kick 01.wav",
    "Pack/Kick Hardstyle 08.wav",
]
NOT_KICKS = [
    "Pack/Snare 01.wav",
    "Pack/Clap 02.wav",
    "Pack/Closed Hat 03.wav",
    "Pack/Hihat 04.wav",
    "Pack/Cymbal Crash 05.wav",
    "Pack/Zaag Lead 03.wav",
    "Pack/Leads/Zaag Lead 03.wav",
    "Pack/Screech Lead 01.wav",
    "Pack/Screech 05.wav",
    "Pack/Vocal 01.wav",
    "Pack/Vocals/Shout 01.wav",
    "Pack/FX 09.wav",
    "Pack/Riser 07.wav",
    "Pack/Sweep Up 08.wav",
    "Pack/Reverb Tail.wav",
    "Pack/Synth Pad 02.wav",
    "Pack/Bassline 03.wav",
    "Pack/Sub 04.wav",
    "Pack/Bass 05.wav",
    "Pack/MIDI 06.wav",
    "Pack/Kicks/Snare 02.wav",
    "Pack/Kick Snare Layer.wav",  # kick word plus another instrument: mixed, not counted
    "Pack/Vocals/Kick To The Bass.wav",  # kick word in a vocal folder: mixed
    "Pack/Zaag 03.wav",  # a style word alone is only a weak candidate
    "Pack/Bridge 01.wav",  # near misses of the short words bd and kck
    "Pack/Bold 02.wav",
    "Pack/Kickstart 03.wav",
    "Pack/Ambient Texture 01.wav",
    "Pack/Hardstyle Lead 02.wav",
    "Pack/Ambience 03.wav",
]


def test_labelled_table_is_big_enough() -> None:
    assert len(KICKS) + len(NOT_KICKS) >= 60 and len(KICKS) >= 25 and len(NOT_KICKS) >= 25


def test_kick_detection_precision_recall(rules) -> None:
    labelled = [(n, True) for n in KICKS] + [(n, False) for n in NOT_KICKS]
    predicted = {n: classify_name(rules, n)["state"] == "kick" for n, _ in labelled}
    tp = sum(1 for n, y in labelled if y and predicted[n])
    fp = [n for n, y in labelled if not y and predicted[n]]
    fn = [n for n, y in labelled if y and not predicted[n]]
    precision = tp / (tp + len(fp))
    recall = tp / (tp + len(fn))
    assert precision >= 0.95, f"precision {precision:.3f}, false positives: {fp}"
    assert recall >= 0.95, f"recall {recall:.3f}, misses: {fn}"


def test_screech_kick_in_screech_lead_out(rules) -> None:
    for name in ("Pack/Screech Kick 01.wav", "Pack/Kick Screech 01.wav"):
        res = classify_name(rules, name)
        assert res["state"] == "kick" and res["category"] == "kick_fx", name
    for name in ("Pack/Screech Lead 01.wav", "Pack/Screech 05.wav", "Pack/Screeches/Lead 01.wav"):
        assert classify_name(rules, name)["state"] != "kick", name


@pytest.mark.parametrize(
    "word", ["snare", "clap", "hat", "cymbal", "lead", "screech", "vocal", "fx", "riser", "sweep"]
)
def test_feature_text_exclusion_words_are_not_kicks(rules, word: str) -> None:
    for name in (f"Pack/{word} 01.wav", f"Pack/{word.title()}s/Hit 02.wav"):
        assert classify_name(rules, name)["state"] != "kick", name
    inside = classify_name(rules, f"Pack/Kicks/{word} 03.wav")
    if word in {"screech", "fx"}:  # allowed on kicks: inside a kick folder they are kick fx
        assert (inside["state"], inside["category"]) == ("kick", "kick_fx")
    else:
        assert inside["state"] != "kick"


def test_every_exclusion_word_of_the_yaml_is_covered(rules, kick_cfg: dict) -> None:
    """Alone: never a kick. Next to a kick word: fx words give kick_fx, soft words stay kicks, others mix."""
    fx_words, soft = set(kick_cfg["fx_exclude"]), set(kick_cfg["exclude_soft"])
    for word in kick_cfg["exclude"]:
        assert classify_name(rules, f"Pack/{word} 01.wav")["state"] != "kick", word
        with_kick = classify_name(rules, f"Pack/Kick {word} 01.wav")
        if word in soft:
            assert with_kick["state"] == "kick", word
        elif word in fx_words:
            assert (with_kick["state"], with_kick["category"]) == ("kick", "kick_fx"), word
        else:
            assert with_kick["state"] == "mixed", word


# ---------------------------------------------------------------- P2-ANA-005


def test_part_word_never_gives_full_kick(rules, kick_cfg: dict) -> None:
    for part, words in kick_cfg["parts"].items():
        for word in words:
            for kick_word in ("Kick", "Kicks", "BD", "Kik"):
                for name in (
                    f"Pack/{kick_word} {word} 01.wav",
                    f"Pack/{word} {kick_word} 01.wav",
                    f"Pack/{kick_word}/{word} 01.wav",
                    f"Pack/{kick_word} Pack/Vol 2/{word.title()}.wav",
                ):
                    res = classify_name(rules, name)
                    assert res["state"] == "kick", name
                    assert res["category"] == f"kick_part:{part}", name
                    assert res["category"] != "full_kick"


def test_part_never_full_kick_on_seeded_random_names(rules, kick_cfg: dict) -> None:
    rng = random.Random(4242)
    part_words = [w for words in kick_cfg["parts"].values() for w in words]
    filler = ["01", "Vol 2", "Heavy", "Dark", "F#1", "150 BPM", "Raw", "Zaag", "Pack", "Take 3"]
    for _ in range(300):
        tokens = [rng.choice(part_words), rng.choice(["Kick", "Kicks", "Kik", "BD"]), *rng.sample(filler, 2)]
        rng.shuffle(tokens)
        name = "Pack/" + " ".join(tokens) + ".wav"
        res = classify_name(rules, name)
        if res["state"] == "kick":
            assert res["category"] != "full_kick", name


@pytest.mark.parametrize(
    ("name", "category"),
    [
        ("Pack/Kick Loop Roll 01.wav", "kick_roll"),  # roll over loop
        ("Pack/Kick Roll Tail 01.wav", "kick_roll"),  # roll over part
        ("Pack/Kick Tail Loop 01.wav", "kick_loop"),  # loop over part
        ("Pack/Kick Tail Screech 01.wav", "kick_part:tail"),  # part over fx
        ("Pack/Kick Screech 01.wav", "kick_fx"),  # fx over full
        ("Pack/Kick 01.wav", "full_kick"),
        ("Pack/Kick Loops/Tail 01.wav", "kick_loop"),  # a folder decides when the file does not
        ("Pack/Kick Tail/Roll 01.wav", "kick_roll"),
    ],
)
def test_category_precedence(rules, name: str, category: str) -> None:
    assert classify_name(rules, name)["category"] == category


def test_multi_part_flag(rules) -> None:
    res = classify_name(rules, "Pack/Kick Tail Punch 01.wav")
    assert res["category"] == "kick_part:punch"  # YAML order (punch before tail), not name position
    assert "multi_part" in res["flags"].split("|")
    assert classify_name(rules, "Pack/Kick Tail 01.wav")["flags"] == ""


def _scan(paths: list[str], durations: list[float]) -> pd.DataFrame:
    n = len(paths)
    return pd.DataFrame(
        {
            "relpath": paths,
            "size": [1] * n,
            "duration": durations,
            "hash": [f"h{i}" for i in range(n)],
            "error": [""] * n,
        }
    )


def test_long_full_kick_flag(rules) -> None:
    paths = ["P/Kick 01.wav", "P/Kick 02.wav", "P/Kick 03.wav", "P/Kick Tail 04.wav", "P/Kick Loop 05.wav"]
    frame = classify_library(_scan(paths, [4.5, 4.0, 1.0, 9.0, 9.0]), rules, "salt").set_index("relpath")
    assert "long_full_kick" in frame.loc["P/Kick 01.wav", "flags"].split("|")
    assert frame.loc["P/Kick 02.wav", "flags"] == ""  # exactly 4 s is not longer than 4 s
    assert frame.loc["P/Kick 03.wav", "flags"] == ""
    assert frame.loc["P/Kick Tail 04.wav", "flags"] == ""  # only full kicks are flagged
    assert frame.loc["P/Kick Loop 05.wav", "flags"] == ""
    assert frame.loc["P/Kick 01.wav", "category"] == "full_kick"  # flagged, not reclassified
