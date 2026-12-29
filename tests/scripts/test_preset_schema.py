"""P1-PRE-001: the preset schema and the strict validator (contract docs/contracts/P1-PRE-001.md, D-287).

Written before the implementation (D-226). scripts/validate_presets.py and tools/config/preset.schema.json
do not exist yet, so every case fails at its first call into them, with a message that says so.

What is checked against what: the parameter table is the frozen snapshot (tests/golden/param_schema_v*.json),
the style table is parsed from the engine source (Macros.cpp), neither owned by the validator. Documents are
plain dicts written to a temp folder; strings that look like paths, drive letters or audio file names are
assembled from pieces so scripts/privacy_scan.py --all stays clean; no blob is committed (they are encoded
here at run time from a seeded generator).

The validator API the tests use (the implementer must provide it):
  scripts/validate_presets.py   main(argv: list[str] | None = None) -> int   (also runnable as a script)
  output: one line "<path>: <json pointer>: <message>" per problem, on stdout or stderr; exit 0 all valid,
  1 any invalid, 2 usage or no file found. A directory argument is a flat preset folder.
"""

from __future__ import annotations

import base64
import json
import random
import re
import subprocess
import sys
import time
import unicodedata
from pathlib import Path
from typing import Any

import pytest
from preset_oracle import (
    FIXTURES,
    PLUGIN_PRESETS,
    REPO,
    RETIRED_PRESETS,
    SCHEMA_FILE,
    SCRIPT,
    base,
    current_version,
    curve,
    dumps,
    full,
    lines_of,
    load_validator,
    macro,
    run_validator,
    snapshot,
    style_family,
    styles,
    validate,
    validate_bytes,
    value_for,
    with_macros,
)

# Pieces of strings that must be refused, assembled here so no literal path or file name is in this file.
SLASH = "/"
BACKSLASH = chr(92)
DRIVE = "C" + ":" + BACKSLASH + "x"
AUDIO_EXT = "." + "wa" + "v"
FULLWIDTH_SLASH = chr(0xFF0F)
PATHY: dict[str, str] = {
    "forward slash": "a" + SLASH + "b",
    "backslash": "a" + BACKSLASH + "b",
    "drive path": DRIVE,
    "home": "~" + SLASH + "x",
    "parent": ".." + SLASH + "x",
    "unc": BACKSLASH * 2 + "host" + BACKSLASH + "share",
    "file url": "file" + ":" + SLASH * 3 + "x",
    "audio extension upper": "kick" + AUDIO_EXT.upper(),
    "audio extension in a sentence": "see x" + AUDIO_EXT + " for details",
    "fullwidth slash": "a" + FULLWIDTH_SLASH + "b",
    "spaced slash": "a " + SLASH + " b",
    "data url": "data" + ":audio" + SLASH + "x;base64,AAAA",
}


def pointers(out: str) -> list[str]:
    """The pointer part of every problem line: '<path>: <pointer>: <message>'."""
    found = []
    for ln in lines_of(out):
        m = re.match(r"^.+?: (/[^ ]*|): ", ln)
        if m:
            found.append(m.group(1))
    return found


def assert_rejected(
    tmp_path: Path, doc: Any, where: str | None = None, name: str = "case.json"
) -> str:
    code, out = validate(tmp_path, doc, name)
    assert code == 1, f"expected exit 1, got {code}; output: {out[:400]}"
    assert out.strip(), "a rejection must print a reason"
    if where is not None:
        assert (
            any(p == where or p.startswith(where + "/") for p in pointers(out))
            or f": {where}: " in out
        ), f"the problem line must name {where}; output: {out[:400]}"
    return out


def assert_valid(tmp_path: Path, doc: Any, name: str = "case.json") -> None:
    code, out = validate(tmp_path, doc, name)
    assert code == 0, f"expected exit 0, got {code}; output: {out[:600]}"
    assert not out.strip(), f"a valid preset prints nothing; output: {out[:300]}"


# ------------------------------------------------------------------------------------ good presets


def test_minimal_and_full_presets_are_valid(tmp_path: Path) -> None:
    assert_valid(tmp_path, base(), "minimal.json")
    assert_valid(tmp_path, full(), "full_canonical.json")


@pytest.mark.parametrize("verified", [True, False])
def test_verified_true_and_false_are_both_valid(tmp_path: Path, verified: bool) -> None:
    doc = base()
    doc["metadata"]["verified"] = verified
    assert_valid(tmp_path, doc)


def test_the_cli_exits_zero_on_a_good_preset_and_prints_nothing(tmp_path: Path) -> None:
    path = tmp_path / "good_preset.json"
    path.write_bytes(dumps(base()))
    proc = subprocess.run(
        [sys.executable, str(SCRIPT), str(path)],
        capture_output=True,
        text=True,
        cwd=REPO,
        check=False,
    )
    assert proc.returncode == 0, proc.stdout + proc.stderr
    assert proc.stdout.strip() == "" and "Traceback" not in proc.stderr


def test_every_fixture_and_plugin_preset_validates() -> None:
    files = [
        path
        for folder in (FIXTURES, PLUGIN_PRESETS, RETIRED_PRESETS)
        for path in sorted(folder.glob("*.json"))
    ]
    assert [f for f in files if f.parent == RETIRED_PRESETS]
    assert len([f for f in files if f.parent == FIXTURES]) == 19
    code, out = run_validator([str(f) for f in files])
    assert code == 0, out[:1500]


def test_the_default_paths_are_the_repository_preset_folders() -> None:
    proc = subprocess.run(
        [sys.executable, str(SCRIPT)],
        capture_output=True,
        text=True,
        cwd=REPO,
        check=False,
    )
    assert proc.returncode == 0, proc.stdout + proc.stderr


def test_every_style_with_its_own_family_is_valid(tmp_path: Path) -> None:
    for style, family in styles():
        doc = base()
        doc["metadata"].update(style=style, family=family)
        assert_valid(tmp_path, doc)


# ------------------------------------------------------------------- repository folders are flat


def test_a_nested_folder_or_a_non_preset_json_in_a_preset_folder_fails(
    tmp_path: Path,
) -> None:
    folder = tmp_path / "presets"
    folder.mkdir()
    (folder / "good_preset.json").write_bytes(dumps(base()))
    code, out = run_validator([str(folder)])
    assert code == 0, out

    nested = folder / "nested"
    nested.mkdir()
    (nested / "deeper_preset.json").write_bytes(dumps(base()))
    code, out = run_validator([str(folder)])
    assert code == 1 and "nested" in out, out

    (nested / "deeper_preset.json").unlink()
    nested.rmdir()
    (folder / "not_a_preset.json").write_text('{"hello": "world"}', encoding="utf-8")
    code, out = run_validator([str(folder)])
    assert code == 1 and "not_a_preset.json" in out, out


def test_no_file_found_and_usage_errors_exit_two(tmp_path: Path) -> None:
    empty = tmp_path / "empty"
    empty.mkdir()
    assert run_validator([str(empty)])[0] == 2
    assert run_validator([str(tmp_path / "does_not_exist.json")])[0] == 2
    assert run_validator(["--no-such-option"])[0] == 2


def test_several_files_report_every_problem_and_the_worst_exit(tmp_path: Path) -> None:
    ok, bad1, bad2 = (
        tmp_path / "ok_preset.json",
        tmp_path / "bad_one.json",
        tmp_path / "bad_two.json",
    )
    ok.write_bytes(dumps(base()))
    d1 = base()
    del d1["metadata"]["verified"]
    d2 = base()
    d2["metadata"]["name"] = ""
    bad1.write_bytes(dumps(d1))
    bad2.write_bytes(dumps(d2))
    code, out = run_validator([str(ok), str(bad1), str(bad2)])
    assert code == 1
    assert (
        "bad_one.json" in out and "bad_two.json" in out and "ok_preset.json" not in out
    )


# ------------------------------------------------------------------- acceptance: path separators


LOCATIONS = ["name", "description", "tag", "macro"]


def put(doc: dict[str, Any], where: str, text: str) -> str:
    """Puts `text` into the document at `where`; returns the pointer that must be named."""
    if where == "name":
        doc["metadata"]["name"] = text
        return "/metadata/name"
    if where == "description":
        doc["metadata"]["description"] = text
        return "/metadata/description"
    if where == "tag":
        doc["metadata"]["tags"] = [text]
        return "/metadata/tags/0"
    doc["macros"] = [macro(text, 1)]
    return "/macros/0/name"


@pytest.mark.parametrize("where", LOCATIONS)
@pytest.mark.parametrize("label", sorted(PATHY))
def test_a_string_with_a_path_separator_or_audio_name_is_rejected_at_its_pointer(
    tmp_path: Path, where: str, label: str
) -> None:
    doc = base()
    pointer = put(doc, where, PATHY[label])
    out = assert_rejected(tmp_path, doc)
    assert pointer in out, f"the line must name {pointer}: {out[:300]}"


@pytest.mark.parametrize("where", ["name", "description", "macro"])
def test_a_json_escaped_slash_is_the_same_slash(tmp_path: Path, where: str) -> None:
    # The file holds the six characters backslash-u-0-0-2-f inside the string, not a slash.
    doc = base()
    pointer = put(doc, where, "a" + "@@" + "b")
    text = dumps(doc).decode("utf-8").replace("@@", BACKSLASH + "u002f")
    code, out = validate_bytes(tmp_path, text)
    assert code == 1 and pointer in out, out


def test_a_path_like_key_is_refused_wherever_it_appears(tmp_path: Path) -> None:
    doc = base()
    doc["a" + SLASH + "b"] = 1
    assert_rejected(tmp_path, doc)
    doc = base()
    doc["metadata"]["a" + SLASH + "b"] = "x"
    assert_rejected(tmp_path, doc, "/metadata")
    doc = base()
    doc["params"]["a" + SLASH + "b"] = 1.0
    assert_rejected(tmp_path, doc, "/params")


def test_text_is_compared_after_nfkc_and_control_characters_are_refused(
    tmp_path: Path,
) -> None:
    # Compatibility forms that normalise to a slash, a backslash or a drive colon.
    for ch in (FULLWIDTH_SLASH, chr(0xFF3C), chr(0x2215)):
        doc = base()
        doc["metadata"]["name"] = "a" + ch + "b"
        code, out = validate(tmp_path, doc)
        # U+2215 is not an NFKC slash; it is allowed only if normalisation leaves it alone. The two
        # fullwidth forms must be refused.
        if unicodedata.normalize("NFKC", ch) in (SLASH, BACKSLASH):
            assert code == 1, f"U+{ord(ch):04X}: {out[:200]}"
    for control in ("a\x00b", "a\x07b", "a\x1bb", "a\nb", "a\tb", "a\x7fb"):
        doc = base()
        doc["metadata"]["description"] = control
        assert_rejected(tmp_path, doc, "/metadata/description")


def test_a_leading_tilde_is_refused_but_colons_after_words_are_fine(
    tmp_path: Path,
) -> None:
    for text, ok in (
        ("~home", False),
        ("~", False),
        ("ab ~c", True),
        (
            "Tail layer alone, held for 2 beats: the kick length comes from the hold.",
            True,
        ),
        ("tok: sine, punch: triangle", True),
    ):
        doc = base()
        doc["metadata"]["description"] = text
        code, out = validate(tmp_path, doc)
        assert code == (0 if ok else 1), f"{text!r}: {out[:200]}"


# ----------------------------------------------------------------------- acceptance: audio and blobs


def b64_blob(n_bytes: int, seed: int = 7) -> str:
    rng = random.Random(seed)
    return base64.b64encode(bytes(rng.randrange(256) for _ in range(n_bytes))).decode(
        "ascii"
    )


def test_a_4_kib_base64_blob_is_rejected_everywhere_text_goes(tmp_path: Path) -> None:
    blob = b64_blob(4096)
    for where in LOCATIONS:
        doc = base()
        put(doc, where, blob)
        out = assert_rejected(tmp_path, doc)
        assert blob[:41] not in out, (
            "an error message may echo at most 40 characters of the value"
        )
        for ln in lines_of(out):
            assert len(ln) < 600


def test_a_data_url_audio_string_is_rejected(tmp_path: Path) -> None:
    doc = base()
    doc["metadata"]["description"] = (
        "data" + ":audio" + SLASH + "x-" + "wa" + "v;base64," + b64_blob(30)
    )
    assert_rejected(tmp_path, doc, "/metadata/description")


@pytest.mark.parametrize(
    ("run_length", "accepted"), [(47, True), (48, False), (49, False), (200, False)]
)
def test_a_base64_run_of_48_or_more_is_rejected_47_is_fine(
    tmp_path: Path, run_length: int, accepted: bool
) -> None:
    for alphabet_char in ("A", "z", "9", "+"):
        doc = base()
        doc["metadata"]["description"] = "x " + alphabet_char * run_length
        code, out = validate(tmp_path, doc)
        assert code == (0 if accepted else 1), (
            f"run of {run_length} {alphabet_char!r}: {out[:200]}"
        )
    doc = base()
    doc["metadata"]["description"] = (
        ("q" * 47) + " " + ("r" * 47) + ", " + ("s" * 47)
    )  # runs broken by spaces
    assert_valid(tmp_path, doc)


def test_sixteen_tags_of_forty_characters_are_rejected(tmp_path: Path) -> None:
    doc = base()
    doc["metadata"]["tags"] = ["a" * 40 for _ in range(16)]
    assert_rejected(tmp_path, doc, "/metadata/tags")


@pytest.mark.parametrize("where", ["top", "metadata", "params"])
def test_a_5000_number_array_named_audio_is_rejected(
    tmp_path: Path, where: str
) -> None:
    doc = base()
    target = doc if where == "top" else doc[where]
    target["audio"] = [0.0123 * (i % 7) for i in range(5000)]
    assert_rejected(tmp_path, doc)


def test_a_file_over_256_kib_is_rejected_before_it_is_parsed(tmp_path: Path) -> None:
    data = dumps(base())
    padded = data + b" " * (256 * 1024 + 1 - len(data))
    assert len(padded) == 256 * 1024 + 1
    code, out = validate_bytes(tmp_path, padded)
    assert code == 1 and out.strip()
    # Exactly at the limit is fine (valid JSON plus trailing whitespace).
    ok = data + b" " * (256 * 1024 - len(data))
    assert len(ok) == 256 * 1024
    assert validate_bytes(tmp_path, ok)[0] == 0
    # Not even JSON, and big: refused by size first, quickly.
    start = time.perf_counter()
    code, _ = validate_bytes(tmp_path, b"\xff" * (256 * 1024 + 1))
    assert code == 1
    assert time.perf_counter() - start < 1.0


def test_hostile_files_are_rejected_in_under_a_second(tmp_path: Path) -> None:
    for name, blob in (
        ("junk", bytes(random.Random(3).randrange(256) for _ in range(256 * 1024))),
        ("brackets", b"[" * 200_000),
        ("braces", b'{"a":' * 50_000),
        ("one long string", b'{"format": "' + b"a" * 250_000 + b'"}'),
    ):
        start = time.perf_counter()
        code, out = validate_bytes(tmp_path, blob, f"{name.replace(' ', '_')}.json")
        elapsed = time.perf_counter() - start
        assert code == 1, f"{name}: {out[:200]}"
        assert elapsed < 1.0, f"{name} took {elapsed:.2f} s"
        assert "Traceback" not in out


def test_one_preset_validates_within_the_budget(tmp_path: Path) -> None:
    """Under 20 ms per preset, excluding interpreter start: best of 3 per committed fixture, warm."""
    files = sorted(FIXTURES.glob("*.json"))
    assert len(files) == 19
    assert run_validator([str(files[0])])[0] == 0  # warm up: schema compile
    slow = []
    for f in files:
        best = 1e9
        for _ in range(3):
            start = time.perf_counter()
            code, out = run_validator([str(f)])
            best = min(best, time.perf_counter() - start)
            assert code == 0, out[:300]
        if best >= 0.020:
            slow.append((f.name, round(best * 1000, 1)))
    assert not slow, f"over the 20 ms budget: {slow}"


# ---------------------------------------------------------------------------- verified and metadata


def schema() -> dict[str, Any]:
    assert SCHEMA_FILE.is_file(), (
        "tools/config/preset.schema.json does not exist yet (P1-PRE-001)"
    )
    return json.loads(SCHEMA_FILE.read_text(encoding="utf-8"))


def resolve(root: dict[str, Any], node: dict[str, Any]) -> dict[str, Any]:
    seen = 0
    while "$ref" in node:
        ref = node["$ref"]
        assert ref.startswith("#/"), (
            f"only local references are supported by this test: {ref}"
        )
        cur: Any = root
        for part in ref[2:].split("/"):
            cur = cur[part.replace("~1", "/").replace("~0", "~")]
        node = cur
        seen += 1
        assert seen < 10
    return node


def test_the_schema_requires_metadata_verified_as_a_boolean() -> None:
    root = schema()
    meta = resolve(root, root["properties"]["metadata"])
    assert "verified" in meta["required"]
    verified = resolve(root, meta["properties"]["verified"])
    assert verified["type"] == "boolean"
    for key in ("name", "style", "family"):
        assert key in meta["required"]
    assert "metadata" in root["required"] and "params" in root["required"]
    assert "format" in root["required"] and "schema_version" in root["required"]


def test_the_schema_file_is_a_valid_draft_2020_12_schema_with_closed_objects() -> None:
    from jsonschema import Draft202012Validator  # pinned in tools/requirements.txt

    root = schema()
    Draft202012Validator.check_schema(root)
    assert root.get("$schema", "").endswith("2020-12/schema")
    assert root["additionalProperties"] is False
    meta = resolve(root, root["properties"]["metadata"])
    assert meta["additionalProperties"] is False
    macros = resolve(root, root["properties"]["macros"])
    item = resolve(root, macros["items"])
    assert item["additionalProperties"] is False
    target = resolve(root, resolve(root, item["properties"]["targets"])["items"])
    assert target["additionalProperties"] is False
    assert "x-style-families" in root


def test_verified_must_be_present_and_a_boolean(tmp_path: Path) -> None:
    missing = base()
    del missing["metadata"]["verified"]
    assert_rejected(tmp_path, missing, "/metadata")
    for bad in (None, "true", "false", 1, 0, [], {}, 1.0):
        doc = base()
        doc["metadata"]["verified"] = bad
        out = assert_rejected(tmp_path, doc, "/metadata/verified")
        assert "verified" in out


def test_metadata_must_be_an_object_with_the_required_fields(tmp_path: Path) -> None:
    doc = base()
    del doc["metadata"]
    assert_rejected(tmp_path, doc)
    for bad in (None, [], "x", 5, True):
        doc = base()
        doc["metadata"] = bad
        assert_rejected(tmp_path, doc, "/metadata")
    for field in ("name", "style", "family"):
        doc = base()
        del doc["metadata"][field]
        assert_rejected(tmp_path, doc, "/metadata")


def test_name_style_and_family_rules(tmp_path: Path) -> None:
    for name, ok in (
        ("", False),
        ("a", True),
        ("n" * 64, True),
        ("n" * 65, False),
        (5, False),
        (None, False),
    ):
        doc = base()
        doc["metadata"]["name"] = name
        code, out = validate(tmp_path, doc)
        assert code == (0 if ok else 1), f"name {name!r}: {out[:200]}"
    for style in ("", "unknown_style", "ZAAG", "zaag ", None, 3):
        doc = base()
        doc["metadata"]["style"] = style
        assert_rejected(tmp_path, doc, "/metadata/style")
    # A real style with the family of another style.
    (style, family), other = (
        styles()[0],
        next(f for _, f in styles() if f != styles()[0][1]),
    )
    doc = base()
    doc["metadata"].update(style=style, family=other)
    assert_rejected(tmp_path, doc, "/metadata")
    doc = base()
    doc["metadata"]["family"] = ""
    assert_rejected(tmp_path, doc, "/metadata")
    assert style_family(style) == family


def test_optional_metadata_limits(tmp_path: Path) -> None:
    cases: list[tuple[str, Any, bool]] = [
        ("author", "a" * 64, True),
        ("author", "a" * 65, False),
        ("author", 5, False),
        ("description", "d " * 140, True),  # 280 characters
        ("description", "d " * 140 + "x", False),  # 281
        ("tags", ["t"] * 16, True),
        ("tags", ["t"] * 17, False),
        ("tags", ["a" * 24], True),
        ("tags", ["a" * 25], False),
        ("tags", [""], False),
        ("tags", ["a_b+c.d-e 9"], True),
        ("tags", ["Hard"], False),  # upper case is outside [a-z0-9 _+.-]
        ("tags", ["a,b"], False),
        ("tags", ["a#b"], False),
        ("tags", ["\u00e4"], False),
        ("tags", [5], False),
        ("tags", "hard", False),
        ("tags", [], True),
    ]
    for field, value, ok in cases:
        doc = base()
        doc["metadata"][field] = value
        code, out = validate(tmp_path, doc)
        assert code == (0 if ok else 1), f"{field}={str(value)[:30]!r}: {out[:200]}"
    doc = base()
    doc["metadata"]["colour"] = "red"
    assert_rejected(tmp_path, doc, "/metadata")


def test_format_and_unknown_top_level_keys(tmp_path: Path) -> None:
    for bad in (
        "kicksmachine.preset ",
        "KicksMachine.preset",
        "kicksmachine.presets",
        "",
        None,
        1,
    ):
        doc = base()
        doc["format"] = bad
        assert_rejected(tmp_path, doc)
    doc = base()
    del doc["format"]
    assert_rejected(tmp_path, doc)
    doc = base()
    del doc["params"]
    assert_rejected(tmp_path, doc)
    doc = base()
    doc["notes"] = "x"
    assert_rejected(tmp_path, doc)


# ------------------------------------------------------------------------------------ version field


def test_the_version_field(tmp_path: Path) -> None:
    cur = current_version()
    bad: list[Any] = [0, -1, 2.5, "2", True, False, None, [], cur + 1, cur + 100, 1e9]
    for v in bad:
        doc = base()
        doc["schema_version"] = v
        assert_rejected(tmp_path, doc, "/schema_version")
    doc = base()
    del doc["schema_version"]
    assert_rejected(tmp_path, doc)
    for v in range(1, cur + 1):
        doc = base()
        doc["schema_version"] = v
        assert_valid(tmp_path, doc)


def test_a_parameter_newer_than_the_presets_version_is_rejected(tmp_path: Path) -> None:
    cur = current_version()
    newer = [k for k, p in snapshot().items() if p["since"] > 1]
    assert newer, "the snapshot has no parameter added after version 1"
    key = newer[0]
    spec = snapshot()[key]
    doc = base()
    doc["params"][key] = value_for(spec)
    doc["schema_version"] = spec["since"]
    assert_valid(tmp_path, doc)
    if spec["since"] > 1:
        doc["schema_version"] = spec["since"] - 1
        assert_rejected(tmp_path, doc, f"/params/{key}")
    older = next(k for k, p in snapshot().items() if p["since"] == 1)
    doc = base()
    doc["schema_version"] = 1
    doc["params"][older] = value_for(snapshot()[older])
    assert_valid(tmp_path, doc)
    assert cur >= spec["since"]


# --------------------------------------------------------------------------------------- parameters


FLOAT_KEY, INT_KEY, BOOL_KEY, CHOICE_KEY = (
    "master.gain",
    "vel.buckets",
    "tok.enabled",
    "tok.waveform",
)


def with_param(key: str, value: Any) -> dict[str, Any]:
    doc = base()
    doc["params"][key] = value
    return doc


def test_one_valid_value_of_each_type(tmp_path: Path) -> None:
    for key, value in (
        (FLOAT_KEY, -3.5),
        (FLOAT_KEY, 3),
        (INT_KEY, 3),
        (BOOL_KEY, True),
        (BOOL_KEY, False),
        (CHOICE_KEY, "saw"),
    ):
        assert_valid(tmp_path, with_param(key, value))


def test_the_range_ends_are_valid_and_just_outside_is_not(tmp_path: Path) -> None:
    for key in (FLOAT_KEY, INT_KEY):
        spec = snapshot()[key]
        lo, hi = spec["min"], spec["max"]
        assert_valid(tmp_path, with_param(key, lo))
        assert_valid(tmp_path, with_param(key, hi))
        assert_rejected(tmp_path, with_param(key, lo - 1e-4), f"/params/{key}")
        assert_rejected(tmp_path, with_param(key, hi + 1e-4), f"/params/{key}")
        assert_rejected(tmp_path, with_param(key, hi * 100 + 1000), f"/params/{key}")
    # Every float parameter at both ends in one document each (a table driven check, not a sample).
    for which in ("min", "max"):
        doc = base()
        doc["params"] = {
            k: float(p[which])
            for k, p in snapshot().items()
            if p["type"] == "float" and not k.startswith("macro")
        }
        assert_valid(tmp_path, doc, f"all_float_params_at_{which}.json")


def test_wrong_types_and_names_are_rejected(tmp_path: Path) -> None:
    rejected: list[tuple[str, dict[str, Any]]] = [
        ("unknown key", with_param("no.such.param", 1.0)),
        ("key in the wrong case", with_param("Tok.Enabled", True)),
        ("key with a trailing space", with_param("tok.enabled ", True)),
        ("bool for a float", with_param(FLOAT_KEY, True)),
        ("bool for an int", with_param(INT_KEY, True)),
        ("number for a bool", with_param(BOOL_KEY, 1)),
        ("number for a bool, zero", with_param(BOOL_KEY, 0)),
        ("number for a choice", with_param(CHOICE_KEY, 2)),
        ("string for a float", with_param(FLOAT_KEY, "1")),
        ("string for an int", with_param(INT_KEY, "3")),
        ("string for a bool", with_param(BOOL_KEY, "true")),
        ("non integral int", with_param(INT_KEY, 3.5)),
        ("unknown choice name", with_param(CHOICE_KEY, "no_such_wave")),
        ("choice name in the wrong case", with_param(CHOICE_KEY, "SAW")),
        ("empty choice name", with_param(CHOICE_KEY, "")),
        ("null for a float", with_param(FLOAT_KEY, None)),
        ("list for a float", with_param(FLOAT_KEY, [1.0])),
        ("object for a float", with_param(FLOAT_KEY, {"v": 1.0})),
    ]
    for label, doc in rejected:
        code, out = validate(tmp_path, doc)
        assert code == 1, f"{label}: expected rejection, got {code}; {out[:200]}"
        assert "/params" in out, f"{label}: the line must name /params; {out[:200]}"
    doc = base()
    doc["params"] = []
    assert_rejected(tmp_path, doc, "/params")
    for bad in (None, "x", 5):
        doc = base()
        doc["params"] = bad
        assert_rejected(tmp_path, doc, "/params")


def test_macro_parameters_are_not_preset_parameters_of_a_macro_target(
    tmp_path: Path,
) -> None:
    # macro1..8 are plain automatable parameters (the knob positions) and valid in params,
    # but a macro may not target another macro.
    doc = base()
    doc["macros"] = [macro("Loop", 1)]
    doc["macros"][0]["targets"][0]["param"] = "macro2"
    doc["macros"][0]["targets"][0].update({"from": 0.0, "to": 1.0})
    assert_rejected(tmp_path, doc, "/macros/0")


def test_duplicate_keys_and_non_finite_numbers_are_rejected_at_parse_time(
    tmp_path: Path,
) -> None:
    head = dumps(base()).decode("utf-8")
    texts = {
        "duplicate param key": head.replace(
            '"params": {}', '"params": {"master.gain": 1, "master.gain": 2}'
        ),
        "duplicate top level key": head.replace(
            '"params": {}', '"params": {}, "params": {}'
        ),
        "duplicate metadata key": head.replace(
            '"verified": false', '"verified": false, "verified": true'
        ),
        "NaN": head.replace('"params": {}', '"params": {"master.gain": NaN}'),
        "Infinity": head.replace('"params": {}', '"params": {"master.gain": Infinity}'),
        "negative Infinity": head.replace(
            '"params": {}', '"params": {"master.gain": -Infinity}'
        ),
        "1e999": head.replace('"params": {}', '"params": {"master.gain": 1e999}'),
        "-1e999": head.replace('"params": {}', '"params": {"master.gain": -1e999}'),
        "NaN in the version": head.replace(
            f'"schema_version": {current_version()}', '"schema_version": NaN'
        ),
    }
    for label, text in texts.items():
        assert text != head, f"{label}: the replacement did not apply"
        code, out = validate_bytes(tmp_path, text)
        assert code == 1 and out.strip(), f"{label}: {out[:200]}"
        assert "Traceback" not in out


# ---------------------------------------------------------------------------------------- JSON level


def test_json_level_rejections(tmp_path: Path) -> None:
    good = dumps(base()).decode("utf-8")
    cases: dict[str, bytes | str] = {
        "BOM": b"\xef\xbb\xbf" + good.encode("utf-8"),
        "trailing comma": good.replace('"params": {}', '"params": {},'),
        "comment": "/* c */" + good,
        "line comment": good + "\n// done",
        "text after the value": good + " x",
        "second value": good + good,
        "top level array": "[" + good + "]",
        "top level string": '"preset"',
        "top level null": "null",
        "empty file": b"",
        "whitespace only": b" \n ",
        "invalid UTF-8": b'{"format": "\xff\xfe"}',
        "lone high surrogate": good.replace('"Test kick"', '"' + BACKSLASH + 'ud800"'),
        "lone low surrogate": good.replace('"Test kick"', '"' + BACKSLASH + 'udc00"'),
        "NUL byte": good.encode("utf-8") + b"\x00",
        "escaped NUL in a string": good.replace(
            '"Test kick"', '"a' + BACKSLASH + 'u0000b"'
        ),
        "single quotes": good.replace('"', "'"),
        "unquoted key": good.replace('"format"', "format", 1),
        "truncated": good[: len(good) // 2],
    }
    for label, data in cases.items():
        code, out = validate_bytes(tmp_path, data)
        assert code == 1 and out.strip(), f"{label}: exit {code}; {out[:200]}"
        assert "Traceback" not in out, label


def test_100000_nested_brackets_are_rejected_cleanly(tmp_path: Path) -> None:
    path = tmp_path / "deep.json"
    path.write_bytes(b"[" * 100_000)
    start = time.perf_counter()
    proc = subprocess.run(
        [sys.executable, str(SCRIPT), str(path)],
        capture_output=True,
        text=True,
        cwd=REPO,
        check=False,
    )
    assert proc.returncode == 1, proc.stdout + proc.stderr
    assert "Traceback" not in proc.stderr and "Traceback" not in proc.stdout
    assert "RecursionError" not in proc.stderr
    assert time.perf_counter() - start < 5.0
    # Deep nesting inside an otherwise valid preset, in the places a schema walker recurses.
    nested = '{"x":' * 5000 + "{}" + "}" * 5000
    text = (
        f'{{"format":"kicksmachine.preset","schema_version":{current_version()},"metadata":{{"name":"x",'
        f'"style":"zaag","family":"rawstyle","verified":false,"extra":{nested}}},"params":{{}}}}'
    )
    code, out = validate_bytes(tmp_path, text)
    assert code == 1 and "Traceback" not in out


@pytest.mark.parametrize(
    ("name", "ok"),
    [
        ("good_preset.json", True),
        ("a.json", True),
        ("a_b2.json", True),
        ("z" * 64 + ".json", True),
        ("z" * 65 + ".json", False),
        ("Pack_X.json", False),
        ("a.b.json", False),
        ("1a.json", False),
        ("_a.json", False),
        ("a-b.json", False),
        ("a b.json", False),
        ("A.json", False),
        ("caf\u00e9.json", False),
    ],
)
def test_the_file_name_rule(tmp_path: Path, name: str, ok: bool) -> None:
    code, out = validate(tmp_path, base(), name)
    assert code == (0 if ok else 1), f"{name}: {out[:200]}"
    if not ok:
        assert name in out


# --------------------------------------------------------------------------------- macros and curves


def test_macro_counts_and_target_counts(tmp_path: Path) -> None:
    assert_valid(tmp_path, with_macros(0, 0))
    assert_valid(tmp_path, with_macros(1, 1))
    assert_valid(tmp_path, with_macros(8, 1))
    assert_valid(tmp_path, with_macros(1, 8))
    assert_valid(tmp_path, with_macros(8, 8))
    assert_rejected(tmp_path, with_macros(9, 1), "/macros")
    assert_rejected(tmp_path, with_macros(1, 9), "/macros/0/targets")
    doc = with_macros(1, 1)
    doc["macros"] = {"name": "x"}
    assert_rejected(tmp_path, doc, "/macros")


def test_macro_names_and_target_fields(tmp_path: Path) -> None:
    for name, ok in (
        ("a", True),
        # kMacroNameLength is 24 (D-287): the loader cuts a longer name silently, so the cap is 24, not 32.
        ("n" * 24, True),
        ("n" * 25, False),
        ("n" * 32, False),
        ("n" * 33, False),
        ("", False),
        (5, False),
        (None, False),
    ):
        doc = with_macros(1, 1)
        doc["macros"][0]["name"] = name
        code, out = validate(tmp_path, doc)
        assert code == (0 if ok else 1), f"macro name {name!r}: {out[:200]}"
    doc = with_macros(1, 1)
    del doc["macros"][0]["name"]
    assert_rejected(tmp_path, doc, "/macros/0")

    def target(**patch: Any) -> dict[str, Any]:
        d = with_macros(1, 1)
        d["macros"][0]["targets"][0].update(patch)
        return d

    key = with_macros(1, 1)["macros"][0]["targets"][0]["param"]
    lo, hi = snapshot()[key]["min"], snapshot()[key]["max"]
    bad = {
        "unknown target param": target(param="no.such.param"),
        "target param empty": target(param=""),
        "target param a number": target(param=5),
        "non automatable target": target(param=BOOL_KEY, **{"from": 0.0, "to": 1.0}),
        "from a string": target(**{"from": "0"}),
        "to null": target(to=None),
        "curve a string": target(curve="0"),
        "from below the range": target(**{"from": lo - 1.0}),
        "to above the range": target(to=hi + 1.0),
        "curve above 1": target(curve=1.5),
        "curve below -1": target(curve=-1.5),
    }
    for label, doc in bad.items():
        code, out = validate(tmp_path, doc)
        assert code == 1, f"{label}: {out[:200]}"
        assert "/macros/0" in out, f"{label}: {out[:200]}"
    assert validate(tmp_path, target(curve=1.0))[0] == 0
    assert validate(tmp_path, target(curve=-1.0))[0] == 0
    doc = with_macros(1, 1)
    doc["macros"][0]["targets"][0]["extra"] = 1
    assert_rejected(tmp_path, doc, "/macros/0/targets/0")
    doc = with_macros(1, 1)
    doc["macros"][0]["extra"] = 1
    assert_rejected(tmp_path, doc, "/macros/0")
    # A non-finite number in a target is refused at parse time.
    text = dumps(with_macros(1, 1)).decode("utf-8")
    assert (
        validate_bytes(tmp_path, text.replace('"curve": 0.0', '"curve": NaN'))[0] == 1
    )
    assert (
        validate_bytes(tmp_path, text.replace('"curve": 0.0', '"curve": 1e999'))[0] == 1
    )


def curves_doc(**groups: list[list[float]]) -> dict[str, Any]:
    doc = base()
    doc["curves"] = groups
    return doc


def test_curve_groups_and_point_counts(tmp_path: Path) -> None:
    for n in (2, 3, 63, 64):
        assert_valid(tmp_path, curves_doc(shpA=curve(n)))
    assert_valid(
        tmp_path,
        curves_doc(shpA=curve(2), shpB=curve(64), shpC=curve(10), shpD=curve(2)),
    )
    assert_valid(tmp_path, base() | {"curves": {}})
    for n in (0, 1, 65, 200):
        assert_rejected(
            tmp_path,
            curves_doc(shpA=curve(max(n, 2))[:n] if n < 2 else curve(n)),
            "/curves/shpA",
        )
    assert_rejected(tmp_path, curves_doc(shpE=curve(4)), "/curves")
    assert_rejected(tmp_path, curves_doc(shpa=curve(4)), "/curves")
    doc = base()
    doc["curves"] = [curve(4)]
    assert_rejected(tmp_path, doc, "/curves")
    doc["curves"] = curves_doc(shpA=curve(4))["curves"]
    doc["curves"]["shpA"] = "x"
    assert_rejected(tmp_path, doc, "/curves/shpA")


def test_curve_points_are_three_finite_numbers_inside_the_engine_limits(
    tmp_path: Path,
) -> None:
    def pts(index: int, value: list[Any]) -> dict[str, Any]:
        c = curve(4)
        c[index] = value
        return curves_doc(shpA=c)

    bad = {
        "two numbers": pts(1, [0.0, 0.0]),
        "four numbers": pts(1, [0.0, 0.0, 0.0, 0.0]),
        "a string": pts(1, [0.0, "0", 0.0]),
        "null": pts(1, [0.0, None, 0.0]),
        "a bool": pts(1, [0.0, True, 0.0]),
        "x above 1": pts(3, [1.5, 0.0, 0.0]),
        "x below -1": pts(0, [-1.5, 0.0, 0.0]),
        "x going backwards": pts(2, [-0.9, 0.0, 0.0]),
        "y above 4": pts(1, [-0.3, 4.5, 0.0]),
        "y below -4": pts(1, [-0.3, -4.5, 0.0]),
        "tension above 1": pts(1, [-0.3, 0.0, 1.5]),
        "tension below -1": pts(1, [-0.3, 0.0, -1.5]),
    }
    for label, doc in bad.items():
        code, out = validate(tmp_path, doc)
        assert code == 1, f"{label}: {out[:200]}"
        assert "/curves/shpA" in out, f"{label}: {out[:200]}"
    # The ends of the engine limits are valid.
    assert (
        validate(tmp_path, curves_doc(shpA=[[-1.0, -4.0, -1.0], [1.0, 4.0, 1.0]]))[0]
        == 0
    )
    assert (
        validate(tmp_path, curves_doc(shpA=[[0.5, 0.0, 0.0], [0.5, 1.0, 0.0]]))[0] == 0
    )  # equal x is allowed (non-decreasing)
    text = dumps(curves_doc(shpA=curve(3))).decode("utf-8")
    for old, new in (("-1.0,", "NaN,"), ("0.0\n", "1e999\n")):
        broken = text.replace(old, new, 1)
        assert broken != text, f"the replacement of {old!r} did not apply"
        assert validate_bytes(tmp_path, broken)[0] == 1


# ---------------------------------------------------------------------------- the CLI as a program


def test_messages_are_short_and_echo_little_of_the_value(tmp_path: Path) -> None:
    doc = base()
    doc["params"]["master.gain"] = "x" * 3000
    doc["metadata"]["description"] = "Z" * 100 + " " + "k" * 3000
    code, out = validate(tmp_path, doc)
    assert code == 1
    for ln in lines_of(out):
        m = re.match(r"^.+?: (?:/[^ ]*|): (.*)$", ln)
        assert m, f"line without the 'path: pointer: message' shape: {ln[:120]}"
        assert len(m.group(1)) <= 200, (
            f"message longer than 200 characters: {len(m.group(1))}"
        )
    assert "k" * 41 not in out and "x" * 41 not in out


def test_each_problem_line_has_path_pointer_and_message(tmp_path: Path) -> None:
    doc = base()
    del doc["metadata"]["verified"]
    doc["metadata"]["name"] = ""
    doc["params"]["no.such.param"] = 1
    path = tmp_path / "shape_case.json"
    path.write_bytes(dumps(doc))
    code, out = run_validator([str(path)])
    assert code == 1
    found = lines_of(out)
    assert len(found) >= 3, (
        f"three independent problems, expected a line each: {out[:400]}"
    )
    for ln in found:
        assert ln.startswith(str(path) + ": "), ln[:150]
        assert re.match(r"^.+?: (?:/[^ ]*|): .+$", ln), ln[:150]


def test_the_script_runs_as_a_program_with_the_same_exit_codes(tmp_path: Path) -> None:
    good, bad = tmp_path / "good_preset.json", tmp_path / "bad_preset.json"
    good.write_bytes(dumps(base()))
    doc = base()
    del doc["metadata"]["verified"]
    bad.write_bytes(dumps(doc))
    for args, want in (
        ([str(good)], 0),
        ([str(bad)], 1),
        ([str(good), str(bad)], 1),
        ([str(tmp_path / "missing.json")], 2),
    ):
        proc = subprocess.run(
            [sys.executable, str(SCRIPT), *args],
            capture_output=True,
            text=True,
            cwd=tmp_path,
            check=False,
        )
        assert proc.returncode == want, (args, proc.stdout, proc.stderr)
        assert "Traceback" not in proc.stderr
    load_validator()
