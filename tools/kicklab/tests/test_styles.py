"""Tests for the style keyword file and style resolution (synthetic names only)."""

from __future__ import annotations

import random

import pytest
import yaml

from kicklab.classify import STYLE_FILE, classify_name, load_rules


@pytest.fixture(scope="module")
def rules():
    return load_rules()


@pytest.fixture(scope="module")
def yaml_config() -> dict:
    return yaml.safe_load(STYLE_FILE.read_text(encoding="utf-8"))


# BRIEF 4 catalogue: every style id the plugin must support (D-023 item 4 adds color_zaag).
CATALOGUE = """
euphoric reverse_bass mid_intro laser hardpsy screech early_hardstyle
raw gated industrial kloenk_pvc zaag color color_zaag tonal klaplong barrel
gabber millennium mainstream frenchcore uptempo uptempo_bounce uptempo_zaag piep helicopter krach
microwave downtempo terrorcore speedcore crossbreed industrial_hardcore
hard_techno reverse_bass_techno schranz hardtek hardtekk jumpstyle
""".split()


def test_every_catalogue_style_has_a_keyword(yaml_config: dict) -> None:
    styles = yaml_config["styles"]
    for name in CATALOGUE:
        assert name in styles, f"{name} missing from the YAML"
        assert styles[name]["keywords"], f"{name} has no keyword"


def test_every_style_in_the_yaml_has_a_keyword(yaml_config: dict) -> None:
    empty = [name for name, spec in yaml_config["styles"].items() if not spec["keywords"]]
    assert empty == []


def test_color_zaag_primary(rules) -> None:
    for name in (
        "Pack/Kicks/Color Zaag 01.wav",
        "Pack/Kick Colour Zaag 2.wav",
        "Pack/Color Kicks/Zaag 02.wav",
    ):
        res = classify_name(rules, name)
        assert {"color", "zaag", "color_zaag"} <= set(res["styles"].split("|")), name
        assert res["primary_style"] == "color_zaag", name


@pytest.mark.parametrize(
    "name",
    [
        "Pack/Reverse Bass Techno Kick 01.wav",
        "Pack/Reverse Bass Kick Techno 02.wav",
        "Pack/Reverse Bass/Techno Pack/Kick 1.wav",
    ],
)
def test_reverse_bass_techno_resolves(rules, name: str) -> None:
    """P2-ANA-006: a name carrying both reverse bass and techno reaches the adjacent style."""
    res = classify_name(rules, name)
    styles = set(res["styles"].split("|"))
    assert {"reverse_bass", "hard_techno", "reverse_bass_techno"} <= styles, name
    assert res["primary_style"] == "reverse_bass_techno", name


def test_reverse_bass_techno_family(yaml_config: dict) -> None:
    assert yaml_config["styles"]["reverse_bass_techno"]["family"] == "adjacent"
    assert {"all": ["reverse_bass", "hard_techno"], "add": "reverse_bass_techno"} in yaml_config["combos"]


# Every spelling named in BRIEF 3 item 4, mapped to the style id it must reach.
BRIEF_SPELLINGS = [
    ("Zaag", "zaag"),
    ("Zaagkick", "zaag"),
    ("Saw Kick", "zaag"),
    ("Kloenk", "kloenk_pvc"),
    ("PVC", "kloenk_pvc"),
    ("Color", "color"),
    ("Colour", "color"),
    ("Rainbow", "color"),
    ("Uptempo", "uptempo"),
    ("Up-Tempo", "uptempo"),
    ("Krach", "krach"),
    ("Deutscher Krach", "krach"),
    ("Downtempo", "downtempo"),
    ("Slowtempo", "downtempo"),
    ("Traagkore", "downtempo"),
    ("Millenium", "millennium"),
    ("Millennium", "millennium"),
    ("Piep", "piep"),
    ("Peep", "piep"),
    ("Klaplong", "klaplong"),
    ("Pingpong", "klaplong"),
    ("Barrel", "barrel"),
    ("Microwave", "microwave"),
    ("Tonal", "tonal"),
    ("Rawphoric", "raw"),
]


@pytest.mark.parametrize(("word", "style"), BRIEF_SPELLINGS)
def test_feature_text_spellings_complete(rules, word: str, style: str) -> None:
    for name in (f"Pack/Kick {word} 1.wav", f"Pack/{word}/Kick 1.wav", f"Pack/Kicks/{word}kick 2.wav"):
        assert style in classify_name(rules, name)["styles"].split("|"), name


def test_yaml_schema(yaml_config: dict) -> None:
    styles = yaml_config["styles"]
    families = {"hardstyle", "rawstyle", "hardcore", "uptempo", "adjacent"}
    for name, spec in styles.items():
        assert spec["family"] in families, name
        assert isinstance(spec["specificity"], int) and spec["specificity"] > 0, name
        assert isinstance(spec["keywords"], list) and all(isinstance(k, str) and k for k in spec["keywords"])
    for combo in yaml_config["combos"]:
        assert set(combo["all"]) <= set(styles) and combo["add"] in styles
        assert len(combo["all"]) >= 2


def test_style_count_matches_progress_note(yaml_config: dict) -> None:
    """PROGRESS quotes the number of style ids; keep both in step (see docs/PROGRESS.md)."""
    assert len(yaml_config["styles"]) == 41


@pytest.mark.parametrize(
    ("name", "primary"),
    [
        ("Gated Kicks/Tonal 01.wav", "tonal"),  # file name beats folder
        ("Tonal Kicks/Gated 01.wav", "gated"),
        ("Gated/Tonal Pack/Kick 1.wav", "tonal"),  # deeper folder beats shallower
        ("Tonal/Gated Pack/Kick 1.wav", "gated"),
    ],
)
def test_primary_tie_goes_to_deepest_location(rules, name: str, primary: str) -> None:
    res = classify_name(rules, name)
    assert res["state"] == "kick"
    assert {"gated", "tonal"} <= set(res["styles"].split("|"))
    assert res["primary_style"] == primary


def _random_component(rng: random.Random, rules, words: list[str]) -> str:
    parts = [rng.choice(words) for _ in range(rng.randint(1, 2))]
    if rng.random() < 0.4:
        parts.append(rng.choice(["01", "Vol 2", "Pack", "Set", "Take 3"]))
    sep = rng.choice([" ", "_", "-", ""])
    text = sep.join(parts)
    return rng.choice([text, text.title(), text.upper(), text.lower()])


def test_primary_is_member_of_matched_set(rules, yaml_config: dict) -> None:
    """Seeded property test (D-023 item 3): 600 generated names, no extra dependency."""
    rng = random.Random(20250101)
    style_words = [w for spec in yaml_config["styles"].values() for w in spec["keywords"]]
    other_words = ["snare", "lead", "vocal", "riser", "synth", "loop", "tail", "punch", "fx", "bass"]
    kick_words = ["kick", "kicks", "bd", "kik", "bassdrum"]
    cases = kicks = styled = 0
    for _ in range(600):
        pool = style_words * 3 + kick_words * 2 + other_words
        folders = [_random_component(rng, rules, pool) for _ in range(rng.randint(0, 3))]
        stem = _random_component(rng, rules, pool)
        name = "/".join([*folders, stem + ".wav"])
        res = classify_name(rules, name)
        styles = [s for s in res["styles"].split("|") if s]
        cases += 1
        if res["state"] != "kick":
            assert styles == [] and res["primary_style"] == "", name
            continue
        kicks += 1
        if styles:
            styled += 1
            assert res["primary_style"] in styles, name
            top = max(rules.specificity[s] for s in styles)
            assert rules.specificity[res["primary_style"]] == top, name
        else:
            assert res["primary_style"] == "", name
    assert cases >= 500
    assert kicks >= 150 and styled >= 100  # the generator must exercise the interesting branch


@pytest.mark.parametrize(
    ("text", "label"),
    [
        ("uptempo zaag", "uptempo_zaag"),
        ("up tempo zaag", "uptempo_zaag"),
        ("industrial hardcore", "industrial_hardcore"),
        ("industrial gabber", "industrial_hardcore"),
        ("color zaag", "color_zaag"),
        ("colour zaag", "color_zaag"),
    ],
)
def test_phrase_keyword_matches_the_combination_label_directly(rules, text: str, label: str) -> None:
    """The label is reachable by its own phrase, not only through a combination rule."""
    assert rules.styles[label].search(text)
