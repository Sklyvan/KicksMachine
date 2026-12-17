"""P2-ANA-008: key and BPM tokens from names (synthetic names only)."""

from __future__ import annotations

import pytest

from kicklab.classify import classify_name, load_rules
from kicklab.names import key_identity, parse_bpm, parse_key, pitch_class, strip_key_and_bpm


@pytest.fixture(scope="module")
def rules():
    return load_rules()


# (name, key, bpm): all 12 pitch classes, sharps and flats, octave digits (also negative), major and
# minor words and short forms, the `key` prefix, BPM before and after the number, three separators.
KEY_BPM_TABLE = [
    ("Kick C1", "C1", None),
    ("Kick C#1", "C#1", None),
    ("Kick Db1", "Db1", None),
    ("Kick D2", "D2", None),
    ("Kick D#2", "D#2", None),
    ("Kick Eb2", "Eb2", None),
    ("Kick E-1", "E-1", None),
    ("Kick F3", "F3", None),
    ("Kick F#3", "F#3", None),
    ("Kick Gb3", "Gb3", None),
    ("Kick G0", "G0", None),
    ("Kick G#0", "G#0", None),
    ("Kick Ab0", "Ab0", None),
    ("Kick A1", "A1", None),
    ("Kick A#1", "A#1", None),
    ("Kick Bb1", "Bb1", None),
    ("Kick B2", "B2", None),
    ("Kick_Am_01", "Am", None),
    ("Kick F#m", "F#m", None),
    ("Kick Bbm 150", "Bbm", None),  # a bare number is not a tempo
    ("Kick C minor", "Cm", None),
    ("Kick G min", "Gm", None),
    ("Kick D Major", "DM", None),
    ("Kick E maj", "EM", None),
    ("Kick Key F#", "F#", None),
    ("Kick key-A", "A", None),
    ("Kick-C#2-Zaag", "C#2", None),
    ("Kick_F#1_150bpm", "F#1", 150),
    ("Loop 150 BPM", None, 150),
    ("Loop 150bpm", None, 150),
    ("Loop_bpm175", None, 175),
    ("Loop BPM 175", None, 175),
    ("Loop 175-BPM", None, 175),
    ("Loop_190_bpm_Am", "Am", 190),
    ("Loop 60 BPM", None, 60),  # lowest accepted tempo
    ("Loop 330 BPM", None, 330),  # highest accepted tempo
]


def test_key_bpm_table() -> None:
    assert len(KEY_BPM_TABLE) >= 30
    for text, key, bpm in KEY_BPM_TABLE:
        assert (parse_key(text), parse_bpm(text)) == (key, bpm), text
    assert len({k[0] for k in (parse_key(t) for t, *_ in KEY_BPM_TABLE) if k}) == 7  # every letter A to G
    assert len({pitch_class(parse_key(t)) for t, *_ in KEY_BPM_TABLE if parse_key(t)}) == 12


NO_TOKEN = [
    "Kick A",
    "Kick B",
    "Kick C 01",  # a bare letter followed by a number is a label, not a key
    "Kick 150",
    "Kick v2",
    "Kick V1 Final",
    "Bass Drum 808",
    "Dark Cafe Edge",
    "A Kick For Everyone",
    "Kick Take A1",  # variant labels are not keys
    "Kick Variant B2",
    "Kick Alt C3",
    "Kick Layer D1",
    "Kick Set E2",
    "Kick 59 BPM",
    "Kick 331 bpm",
    "Kick 1500 bpm",
    "Kick bpm",
    "Kick Fm7th",
]


@pytest.mark.parametrize("text", NO_TOKEN)
def test_no_token_returns_none(text: str) -> None:
    assert parse_key(text) is None, text
    assert parse_bpm(text) is None, text


def test_no_token_names_give_none_in_the_classifier(rules) -> None:
    res = classify_name(rules, "Pack/Kicks/Kick Take A1.wav")
    assert res["key"] is None and res["bpm"] is None


@pytest.mark.parametrize(
    ("sharp", "flat"), [("C#", "Db"), ("D#", "Eb"), ("F#", "Gb"), ("G#", "Ab"), ("A#", "Bb")]
)
def test_enharmonic_pairs_equal(sharp: str, flat: str) -> None:
    # D-023 item 7: each spelling parses to the token as written; the pitch class treats them as equal.
    assert parse_key(f"Kick {sharp}2") == f"{sharp}2" and parse_key(f"Kick {flat}2") == f"{flat}2"
    assert pitch_class(f"{sharp}2") == pitch_class(f"{flat}2") is not None
    assert key_identity(f"{sharp}2") == key_identity(f"{flat}2")
    assert key_identity(f"{sharp}2") != key_identity(f"{flat}3")  # another octave is another pitch


def test_pitch_class_values() -> None:
    assert [
        pitch_class(k) for k in ("C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B")
    ] == list(range(12))
    assert pitch_class("B#") == 0 and pitch_class("Cb") == 11 and pitch_class("E#") == 5
    assert pitch_class("Am") == 9 and pitch_class("F#1") == 6 and pitch_class("DM") == 2
    assert pitch_class(None) is None and pitch_class("") is None and pitch_class("H2") is None


def test_key_and_bpm_from_folders(rules) -> None:
    res = classify_name(rules, "Pack/C1/Kicks/D2/Kick 05.wav")
    assert res["key"] == "D2"  # the deepest folder wins
    res = classify_name(rules, "Pack/150 BPM/Kicks/175 BPM/Kick 05.wav")
    assert res["bpm"] == 175
    res = classify_name(rules, "Pack/C1/Kick 05 F#2 150 BPM.wav")
    assert (res["key"], res["bpm"]) == ("F#2", 150)  # the file name beats the folders
    res = classify_name(rules, "Pack/Kicks/Kick 05.wav")
    assert (res["key"], res["bpm"]) == (None, None)


def test_strip_key_and_bpm_keeps_labels() -> None:
    assert strip_key_and_bpm("Kick 01 Take A1 150 BPM") == "kick 01 take a1"
    assert strip_key_and_bpm("Kick 01 Db2") == strip_key_and_bpm("Kick 01 C#2")
