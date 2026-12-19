#!/usr/bin/env python3
"""Writes tests/fixtures/preset_cases.json: the documents of the validator and loader invariant (P1-PRE-001).

    python tests/fixtures/generate_preset_cases.py            # write the file
    python tests/fixtures/generate_preset_cases.py --check    # exit 1 when the committed file differs

Each case is one document (a JSON value in "document", or the raw file text in "text" for what is not
valid JSON) with what the two programs must do with it:

  validator  "valid" | "invalid"         scripts/validate_presets.py (strict, committed presets)
  loader     "ok" | "warns" | "rejects"  render_cli --preset: exit 0 and no warning line, exit 0 with a
                                         "warning:" line, exit 1 (the tolerant C++ loader, D-287)

The invariant the tests enforce over the whole file: a document the validator accepts is loaded with
"ok"; a document the loader rejects is "invalid" for the validator. "warns" with "invalid" is the
case where the loader is tolerant and the validator is not (users edit presets, repository presets
must not carry the problem). Parameter JSON only: no audio, no paths; strings that look like paths
or audio names are assembled from pieces. Written by code so nothing here is hand edited.
"""

from __future__ import annotations

import json
import sys
from pathlib import Path
from typing import Any

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "scripts"))

import preset_oracle as o

OUT = HERE / "preset_cases.json"
SLASH, BACKSLASH = "/", chr(92)
AUDIO = "." + "wa" + "v"

Case = dict[str, Any]
CASES: list[Case] = []


def case(
    cid: str,
    doc: Any = None,
    *,
    text: str | None = None,
    validator: str,
    loader: str,
    why: str,
) -> None:
    entry: Case = {"id": cid, "validator": validator, "loader": loader, "why": why}
    if text is not None:
        entry["text"] = text
    else:
        entry["document"] = doc
    CASES.append(entry)


def edit(**patch: Any) -> dict[str, Any]:
    """base() with dotted-path patches: 'metadata.name' sets, a value of None under key '-x' deletes x."""
    doc = o.base()
    for path, value in patch.items():
        keys = path.split("__")
        node = doc
        for k in keys[:-1]:
            node = node[k]
        if value is _DELETE:
            del node[keys[-1]]
        else:
            node[keys[-1]] = value
    return doc


_DELETE = object()


def macros_with(**target_patch: Any) -> dict[str, Any]:
    doc = o.with_macros(1, 1)
    doc["macros"][0]["targets"][0].update(target_patch)
    return doc


def curves(points: list[list[float]], group: str = "shpA") -> dict[str, Any]:
    doc = o.base()
    doc["curves"] = {group: points}
    return doc


def build() -> list[Case]:
    CASES.clear()
    full = o.full()
    v_ok = {"validator": "valid", "loader": "ok"}

    # ---- the validator accepts, the loader loads without a word -------------------------------------
    case("minimal", o.base(), why="format, version, metadata, empty params", **v_ok)
    case(
        "verified_true",
        edit(metadata__verified=True),
        why="verified is a boolean either way",
        **v_ok,
    )
    case(
        "params_one_of_each_type",
        edit(
            params={
                "master.gain": -3.5,
                "vel.buckets": 3,
                "tok.enabled": True,
                "tok.waveform": "saw",
            }
        ),
        why="float, int, bool, choice by name",
        **v_ok,
    )
    case(
        "float_as_integer_literal",
        edit(params={"master.gain": 3}),
        why="a JSON integer is a number",
        **v_ok,
    )
    case(
        "params_empty_object",
        edit(params={}),
        why="missing params take defaults",
        **v_ok,
    )
    for which in ("min", "max"):
        doc = o.base()
        doc["params"] = {
            k: float(p[which])
            for k, p in o.snapshot().items()
            if p["type"] == "float" and not k.startswith("macro")
        }
        case(
            f"all_float_params_at_{which}",
            doc,
            why="every float parameter at the end of its range",
            **v_ok,
        )
    case(
        "macros_8_by_8", o.with_macros(8, 8), why="the macro and target maxima", **v_ok
    )
    case(
        "macro_tension_ends",
        macros_with(curve=1.0),
        why="curve 1.0 is inside [-1, 1]",
        **v_ok,
    )
    case(
        "curves_four_of_64",
        edit(curves={g: o.curve(64) for g in ("shpA", "shpB", "shpC", "shpD")}),
        why="the curve maxima",
        **v_ok,
    )
    case("curve_two_points", curves(o.curve(2)), why="the curve minimum", **v_ok)
    case(
        "curve_engine_limits",
        curves([[-1.0, -4.0, -1.0], [1.0, 4.0, 1.0]]),
        why="x, y and tension at the engine limits",
        **v_ok,
    )
    case(
        "unicode_name",
        edit(metadata__name="K\u00e4se kick \u00fc"),
        why="non ASCII text without a separator",
        **v_ok,
    )
    case(
        "all_metadata_fields",
        edit(
            metadata__author="a" * 64,
            metadata__description="d " * 140,
            metadata__tags=["t"] * 16,
        ),
        why="author 64, description 280, 16 tags",
        **v_ok,
    )
    case(
        "name_64_characters",
        edit(metadata__name="n" * 64),
        why="the name maximum",
        **v_ok,
    )
    case(
        "description_47_character_run",
        edit(metadata__description="x " + "A" * 47),
        why="one short of the base64 run limit",
        **v_ok,
    )
    case(
        "colon_after_a_word",
        edit(
            metadata__description="held for 2 beats: the kick length comes from the hold"
        ),
        why="a colon is not a drive",
        **v_ok,
    )
    older = next(k for k, p in o.snapshot().items() if p["since"] == 1)
    case(
        "version_1_with_an_old_parameter",
        edit(schema_version=1, params={older: o.value_for(o.snapshot()[older])}),
        why="since 1 at version 1",
        **v_ok,
    )
    case("empty_macros", edit(macros=[]), why="an explicit empty mapping", **v_ok)
    no_macros = o.base()
    case("no_macros_key", no_macros, why="the style template is used, silently", **v_ok)
    case(
        "full_canonical",
        full,
        why="every parameter at its default, 8 macros of 8 targets, 4 curves of 64 points",
        **v_ok,
    )
    for style, family in o.styles()[:3]:
        case(
            f"style_{style}",
            edit(metadata__style=style, metadata__family=family),
            why="a style with its own family",
            **v_ok,
        )

    # ---- the validator refuses what the loader takes without a word -----------------------------------
    inv_ok = {"validator": "invalid", "loader": "ok"}
    case(
        "missing_verified",
        edit(metadata__verified=_DELETE),
        why="verified is required",
        **inv_ok,
    )
    case(
        "missing_family",
        edit(metadata__family=_DELETE),
        why="family is required",
        **inv_ok,
    )
    case(
        "missing_style",
        edit(metadata__style=_DELETE, metadata__family=_DELETE),
        why="style is required",
        **inv_ok,
    )
    other = next(f for _, f in o.styles() if f != o.style_family(o.STYLE))
    case(
        "style_family_mismatch",
        edit(metadata__family=other),
        why="the family of another style",
        **inv_ok,
    )
    case(
        "name_65_characters",
        edit(metadata__name="n" * 65),
        why="the name maximum plus one",
        **inv_ok,
    )
    case(
        "description_281_characters",
        edit(metadata__description="d " * 140 + "x"),
        why="the description maximum plus one",
        **inv_ok,
    )
    case(
        "tag_upper_case",
        edit(metadata__tags=["Hard"]),
        why="tags are [a-z0-9 _+.-]",
        **inv_ok,
    )
    case(
        "tag_25_characters",
        edit(metadata__tags=["a" * 25]),
        why="the tag maximum plus one",
        **inv_ok,
    )
    case(
        "tags_17",
        edit(metadata__tags=["t"] * 17),
        why="the tags maximum plus one",
        **inv_ok,
    )
    case(
        "tag_with_comma",
        edit(metadata__tags=["a,b"]),
        why="outside the tag alphabet",
        **inv_ok,
    )
    case(
        "author_65_characters",
        edit(metadata__author="a" * 65),
        why="the author maximum plus one",
        **inv_ok,
    )
    case(
        "description_48_character_run",
        edit(metadata__description="x " + "A" * 48),
        why="the validator limit is 48, the loader's 200",
        **inv_ok,
    )
    case(
        "name_150_character_blob",
        edit(metadata__name="Zm9v" * 38),
        why="a 152 character base64 string: under the loader's 200",
        **inv_ok,
    )
    case(
        "spaced_separator_in_name",
        edit(metadata__name="a " + SLASH + " b"),
        why="the loader only sees a letter next to the slash",
        **inv_ok,
    )
    case(
        "fullwidth_slash_in_name",
        edit(metadata__name="a" + chr(0xFF0F) + "b"),
        why="NFKC makes it a slash",
        **inv_ok,
    )
    case(
        "wav_as_a_word",
        edit(metadata__name="my wav kick"),
        why="an audio extension word without a dot",
        **inv_ok,
    )
    case(
        "control_character_in_name",
        edit(metadata__name="a\u0007b"),
        why="no control characters",
        **inv_ok,
    )
    case(
        "bool_parameter_as_number",
        edit(params={"tok.enabled": 1}),
        why="the loader takes numbers for booleans",
        **inv_ok,
    )
    case(
        "choice_parameter_as_number",
        edit(params={"tok.waveform": 2}),
        why="the loader takes numbers for choices",
        **inv_ok,
    )
    case(
        "int_parameter_not_integral",
        edit(params={"vel.buckets": 3.5}),
        why="the loader rounds",
        **inv_ok,
    )
    newer = next(k for k, p in o.snapshot().items() if p["since"] > 1)
    case(
        "newer_parameter_in_an_old_preset",
        edit(schema_version=1, params={newer: o.value_for(o.snapshot()[newer])}),
        why="since is above the version; the loader does not check it",
        **inv_ok,
    )
    long_macro = o.with_macros(1, 1)
    long_macro["macros"][0]["name"] = "m" * 33
    case(
        "macro_name_33_characters",
        long_macro,
        why="over the macro name maximum",
        **inv_ok,
    )
    cut_macro = o.with_macros(1, 1)
    cut_macro["macros"][0]["name"] = "m" * 25
    case(
        "macro_name_25_characters",
        cut_macro,
        why="kMacroNameLength plus one: the loader cuts it to 24 without a warning",
        **inv_ok,
    )
    fit_macro = o.with_macros(1, 1)
    fit_macro["macros"][0]["name"] = "m" * 24
    case(
        "macro_name_24_characters",
        fit_macro,
        why="the macro name maximum, kMacroNameLength",
        **v_ok,
    )
    bad_unicode_tag = edit(metadata__tags=["\u00e4"])
    case("tag_non_ascii", bad_unicode_tag, why="outside the tag alphabet", **inv_ok)

    # ---- the validator refuses what the loader tolerates with a warning ------------------------------------
    inv_warn = {"validator": "invalid", "loader": "warns"}
    doc = o.base()
    doc["notes"] = "x"
    case("unknown_top_level_key", doc, why="additionalProperties is false", **inv_warn)
    case(
        "unknown_parameter_key",
        edit(params={"no.such.param": 1.0}),
        why="the key is not in the snapshot",
        **inv_warn,
    )
    case(
        "parameter_key_wrong_case",
        edit(params={"Tok.Enabled": True}),
        why="keys are exact",
        **inv_warn,
    )
    doc = o.base()
    doc["metadata"]["colour"] = "red"
    case("unknown_metadata_key", doc, why="metadata is closed", **inv_warn)
    case("missing_format", edit(format=_DELETE), why="format is required", **inv_warn)
    case(
        "missing_schema_version",
        edit(schema_version=_DELETE),
        why="the version is required",
        **inv_warn,
    )
    case(
        "schema_version_99",
        edit(schema_version=99),
        why="newer than any snapshot",
        **inv_warn,
    )
    case(
        "schema_version_fraction",
        edit(schema_version=2.5),
        why="a whole number from 1",
        **inv_warn,
    )
    case(
        "schema_version_string",
        edit(schema_version="2"),
        why="an integer, not text",
        **inv_warn,
    )
    case(
        "float_above_max",
        edit(params={"master.gain": 12.5}),
        why="the loader clamps and warns",
        **inv_warn,
    )
    case(
        "float_below_min",
        edit(params={"master.gain": -60.0}),
        why="the loader clamps and warns",
        **inv_warn,
    )
    case(
        "unknown_choice_name",
        edit(params={"tok.waveform": "no_such_wave"}),
        why="the loader uses the default and warns",
        **inv_warn,
    )
    case(
        "float_as_string",
        edit(params={"master.gain": "1"}),
        why="wrong type, default used",
        **inv_warn,
    )
    case(
        "unknown_style",
        edit(metadata__style="nosuchstyle"),
        why="not in styles()",
        **inv_warn,
    )
    case(
        "verified_as_string",
        edit(metadata__verified="true"),
        why="verified must be a boolean",
        **inv_warn,
    )
    case("name_as_number", edit(metadata__name=5), why="not a string", **inv_warn)
    case(
        "tags_not_an_array", edit(metadata__tags="hard"), why="not an array", **inv_warn
    )
    case(
        "metadata_not_an_object",
        edit(metadata=[]),
        why="the loader ignores it",
        **inv_warn,
    )
    case(
        "macros_not_an_array",
        edit(macros={"name": "x"}),
        why="the loader uses the style template",
        **inv_warn,
    )
    case(
        "macros_9", o.with_macros(9, 1), why="the loader ignores the ninth", **inv_warn
    )
    case(
        "macro_targets_9",
        o.with_macros(1, 9),
        why="the loader drops the ninth",
        **inv_warn,
    )
    case(
        "macro_unknown_target_param",
        macros_with(param="no.such.param"),
        why="skipped with a warning",
        **inv_warn,
    )
    case(
        "macro_target_not_automatable",
        macros_with(param="tok.enabled", **{"from": 0.0, "to": 1.0}),
        why="skipped with a warning",
        **inv_warn,
    )
    case(
        "macro_targets_a_macro",
        macros_with(param="macro2", **{"from": 0.0, "to": 1.0}),
        why="macro to macro is skipped",
        **inv_warn,
    )
    spec = o.snapshot()[o.with_macros(1, 1)["macros"][0]["targets"][0]["param"]]
    case(
        "macro_from_below_range",
        macros_with(**{"from": spec["min"] - 1.0}),
        why="clamped with a warning",
        **inv_warn,
    )
    case(
        "macro_to_above_range",
        macros_with(to=spec["max"] + 1.0),
        why="clamped with a warning",
        **inv_warn,
    )
    case(
        "macro_tension_2",
        macros_with(curve=2.0),
        why="clamped with a warning",
        **inv_warn,
    )
    case(
        "curves_not_an_object",
        edit(curves=[o.curve(4)]),
        why="the loader ignores it",
        **inv_warn,
    )
    case(
        "unknown_curve_group",
        curves(o.curve(4), "shpE"),
        why="ignored with a warning",
        **inv_warn,
    )
    case(
        "curve_one_point",
        curves([[0.0, 0.0, 0.0]]),
        why="dropped with a warning",
        **inv_warn,
    )
    case(
        "curve_65_points", curves(o.curve(65)), why="dropped with a warning", **inv_warn
    )
    bad = o.curve(4)
    bad[3] = [1.5, 0.0, 0.0]
    case("curve_x_above_1", curves(bad), why="dropped with a warning", **inv_warn)
    bad = o.curve(4)
    bad[2] = [-0.9, 0.0, 0.0]
    case("curve_x_decreasing", curves(bad), why="dropped with a warning", **inv_warn)
    bad = o.curve(4)
    bad[1] = [-0.3, 4.5, 0.0]
    case("curve_y_above_4", curves(bad), why="dropped with a warning", **inv_warn)
    bad = o.curve(4)
    bad[1] = [-0.3, 0.0, 1.5]
    case("curve_tension_above_1", curves(bad), why="dropped with a warning", **inv_warn)
    bad = o.curve(4)
    bad[1] = [-0.3, 0.0]
    case(
        "curve_point_with_two_numbers",
        curves(bad),
        why="dropped with a warning",
        **inv_warn,
    )

    # ---- the loader refuses: the validator must too ---------------------------------------------------------
    inv_rej = {"validator": "invalid", "loader": "rejects"}
    good_text = json.dumps(o.base())
    case("not_json", text="this is not a preset", why="parse error", **inv_rej)
    case("empty_text", text="", why="parse error", **inv_rej)
    case("top_level_array", text="[1, 2]", why="a preset must be an object", **inv_rej)
    case(
        "wrong_format",
        edit(format="kicksmachine.other"),
        why="not a KicksMachine preset",
        **inv_rej,
    )
    case(
        "params_an_array", edit(params=[]), why='"params" must be an object', **inv_rej
    )
    case(
        "name_with_a_folder_separator",
        edit(metadata__name="a" + SLASH + "b"),
        why="path like text",
        **inv_rej,
    )
    case(
        "description_with_a_backslash",
        edit(metadata__description="a" + BACKSLASH + "b"),
        why="path like text",
        **inv_rej,
    )
    case(
        "author_with_a_drive_path",
        edit(metadata__author="C" + ":" + BACKSLASH + "x"),
        why="path like text",
        **inv_rej,
    )
    case(
        "name_with_a_home_path",
        edit(metadata__name="~" + SLASH + "x"),
        why="starts like a path",
        **inv_rej,
    )
    case(
        "description_with_a_url",
        edit(metadata__description="file" + ":" + SLASH * 3 + "x"),
        why="a URL",
        **inv_rej,
    )
    case(
        "description_naming_an_audio_file",
        edit(metadata__description="see x" + AUDIO),
        why="an audio file name",
        **inv_rej,
    )
    case(
        "name_201_character_blob",
        edit(metadata__name="A" * 201),
        why="a long opaque blob",
        **inv_rej,
    )
    case(
        "tag_with_a_folder_separator",
        edit(metadata__tags=["a" + SLASH + "b"]),
        why="path like text in a tag",
        **inv_rej,
    )
    mac = o.with_macros(1, 1)
    mac["macros"][0]["name"] = "a" + SLASH + "b"
    case(
        "macro_name_with_a_folder_separator",
        mac,
        why="path like text in a macro name",
        **inv_rej,
    )
    case(
        "trailing_comma",
        text=good_text.replace('"params": {}', '"params": {},'),
        why="not JSON",
        **inv_rej,
    )
    case("text_after_the_value", text=good_text + " x", why="not JSON", **inv_rej)
    return CASES


def render() -> str:
    doc = {"format": "kicksmachine.preset_cases", "version": 1, "cases": build()}
    return json.dumps(doc, indent=1, ensure_ascii=True) + "\n"


def main(argv: list[str] | None = None) -> int:
    args = sys.argv[1:] if argv is None else argv
    text = render()
    if "--check" in args:
        if not OUT.is_file() or OUT.read_text(encoding="utf-8") != text:
            sys.stderr.write(
                "tests/fixtures/preset_cases.json differs from the generator output\n"
            )
            return 1
        return 0
    OUT.write_text(text, encoding="utf-8", newline="\n")
    sys.stdout.write(f"wrote {OUT.name}: {len(CASES)} cases\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
