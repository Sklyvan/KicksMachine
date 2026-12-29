#!/usr/bin/env python3
"""Check the output of ``km_plugin_probe`` against the parameter schema (P5-PAR-001 rows 1 and 8,
P5-PLG-001 row 9, D-422, D-424; presets and editor: P5-PRE-001 rows 6, 10 and 12, P5-PAR-004
rows 7 and 8; render cache: P4-CCH-003 and P4-CCH-004).

Probe output (JSON on stdout):

``km_plugin_probe --params``::

    {"mode": "params", "parameterCount": 208,
     "parameters": [{"id": "master.gain", "versionHint": 1, "type": "float", "min": -48, "max": 12,
                     "discrete": false, "steps": 0}, ...],
     "sampleRate": 48000, "blockSize": 128, "blocksProcessed": 100, "latencySamples": 75,
     "busLayouts": {"mono": true, "stereo": true}}

``km_plugin_probe --state-roundtrip``::

    {"mode": "state-roundtrip", "parameterCount": 208, "parametersSet": 208,
     "maxNormalisedError": 0.0,
     "badInputs": [{"name": "empty", "maxNormalisedErrorFromDefault": 0.0},
                   {"name": "truncated", ...}, {"name": "random", ...},
                   {"name": "large", "bytes": 10485760, ...}],
     "headless": [{"id": "zaag_01", "sampleRate": 44100, "plugin": "<sha256 of the samples>",
                   "engine": "<the same>", "afterEditor": "<the same>"}, ...],
     "unknownKey": {"maxNormalisedError": 0.0}}

``km_plugin_probe --presets`` ("init" first, then every bundled preset)::

    {"mode": "presets",
     "presets": [{"id": "init", "sha256": ""},
                 {"id": "euphoric_01", "sha256": "<hex of the embedded bytes>",
                  "maxHostError": 0.0, "unverified": true}, ...],
     "rejected": 0, "parameterCountAfterLoads": 208, "parameterIdsUnchanged": true,
     "tempo": {"preset": "frenchcore_01", "samplesAt90": 40000, "samplesAt150": 24000},
     "unknownPresetIgnored": true}

``km_plugin_probe --editor``::

    {"mode": "editor",
     "presetItems": [{"id": "init", "text": "Init", "heading": ""},
                     {"id": "zaag_02", "text": "Zaag 02 (unverified)", "heading": "rawstyle"}, ...],
     "selectSetsPreset": true, "maxHostError": 0.0, "presetSelectIsTopMost": true,
     "paramControls": 208, "macroPreset": "raw_01",
     "macroKnobs": [{"component": "macroKnob1", "parameter": "macro1", "label": "1 Tail",
                     "enabled": true}, ... 8 entries],
     "macroCount": 6, "macroGroup": "Macro knobs", "gestureBegin": 1, "gestureEnd": 1,
     "moveChangesHost": true, "moveChangesSound": true, "mappedDisabled": true,
     "windowRefreshes": true, "openCloseCycles": 50, "audioAllocations": 0}

``km_plugin_probe --cache`` (P4-CCH-003, P4-CCH-004; the probe itself fails on a wrong sample)::

    {"mode": "cache",
     "presets": [{"id": "init", "liveFirst": true, "hitIsReference": true, "prewarmedHit": true}, ...],
     "changesDuringRender": 80, "hitsAfterChange": 60, "missesAfterChange": 20,
     "lifecycleRounds": 40, "audioAllocations": 0}

``km_plugin_probe --latency`` (P5-PLG-003 row 6; "reported": after prepare, after blocks, after every
preset, after a restore and after the editor was open)::

    {"mode": "latency",
     "rates": [{"sampleRate": 48000, "limiter": 75, "reported": [75, 75, 75, ...]}, ...]}

``--host-params`` (the frozen ``host_params_v2.json``) is what a host saw at schema 2: ``--params`` must
still hold it, entry by entry and in that order, with new ones anywhere between (P5-PAR-005 row 3).
``--preset-dir`` (``plugin/presets``) adds the files as the reference for ids, hashes, the
unverified badge and the macro names; ``--presets`` is the reference for the editor's list.
``--retired-dir`` (``tests/fixtures/retired``) names the presets that ``--cache`` must hold as well, opened as
saved projects, and that no list may show (D-697).

Usage
-----
    python scripts/check_plugin_probe.py --schema schema.json
        [--params params.json [--host-params host_params_v2.json]] [--state state.json] [--presets presets.json]
        [--editor editor.json] [--cache cache.json] [--latency latency.json] [--preset-dir plugin/presets] [--retired-dir tests/fixtures/retired] [--pluginval-log log.txt]

``schema.json`` is ``render_cli --param-schema``. Exit code 0 when everything holds; 1 with one line
per violation otherwise (an unreadable or incomplete file is a violation).
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from ctypes import c_float
from pathlib import Path

MAX_AUTOMATABLE = 256
TOLERANCE = 1e-6
BAD_INPUTS = ("empty", "truncated", "random", "large")
LARGE_BYTES = 10 * 1024 * 1024
LIMITER_LATENCY_48K = 75  # D-421
MIN_BLOCKS = 100
HEADLESS_RATES = (44100, 96000)
FROZEN_STATES = {"state_v1_minimal", "state_v2_schema2_full"}
HOST_PARAMS_COUNT = 208  # of schema 2
SHA256 = re.compile(r"[0-9a-f]{64}")
INIT_ID = "init"
MIN_PRESETS = 6  # bundled presets, "init" not counted
MACRO_KNOBS = 8
MACRO_GROUP = "Macro knobs"
MIN_OPEN_CLOSE = 50
MIN_CACHE_CHANGES = 50  # state changes while a render is on its way
MIN_CACHE_ROUNDS = 20
LATENCY_RATES = [44100, 48000, 88200, 96000, 176400, 192000]
MIN_TEMPO_RATIO = 1.3  # kick length at 90 BPM over the one at 150 BPM
PLUGINVAL_COUNT = re.compile(
    r"(?:num|number of)\s+parameters\s*[:=]\s*(\d+)", re.IGNORECASE
)


def number(value: object) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def within(value: object) -> bool:
    return number(value) and 0.0 <= value <= TOLERANCE  # NaN fails both


def automatable_keys(schema: dict) -> list[str]:
    return [p["key"] for p in schema["params"] if p["automatable"]]


def check_params(report: dict, keys: list[str]) -> list[str]:
    out: list[str] = []
    if report.get("mode") != "params":
        return ['params: "mode" is not "params"']
    count = report.get("parameterCount")
    listed = report.get("parameters")
    if count != len(keys):
        out.append(f"params: the plugin has {count} parameters, the schema {len(keys)}")
    if not number(count) or count > MAX_AUTOMATABLE:
        out.append(f"params: parameter count {count} is over {MAX_AUTOMATABLE}")
    if not isinstance(listed, list):
        return [*out, 'params: "parameters" is missing']
    if [p.get("id") for p in listed] != keys:
        out.append("params: host IDs are not the automatable keys in schema order")
    if any(p.get("versionHint") != 1 for p in listed):
        out.append("params: every parameter needs version hint 1")
    blocks = report.get("blocksProcessed")
    if not number(blocks) or blocks < MIN_BLOCKS:
        out.append(f"params: fewer than {MIN_BLOCKS} blocks were processed")
    latency = report.get("latencySamples")
    if report.get("sampleRate") != 48000:
        out.append("params: the probe must run at 48000 Hz")
    if latency != LIMITER_LATENCY_48K:
        out.append(
            f"params: latency {latency} at 48 kHz, expected {LIMITER_LATENCY_48K}"
        )
    layouts = report.get("busLayouts") or {}
    if layouts.get("mono") is not True or layouts.get("stereo") is not True:
        out.append("params: mono and stereo output layouts must be supported")
    return out


def check_host_params(report: dict, frozen: dict) -> list[str]:
    """P5-PAR-005 row 3: what hosts wrote automation for is still there, the same and in the same order."""
    old = frozen["parameters"]
    if (
        frozen.get("format") != "kicksmachine.host-params"
        or len(old) != HOST_PARAMS_COUNT
    ):
        return ["host params: not the frozen list of schema 2"]
    out: list[str] = []
    now = {p.get("id"): (i, p) for i, p in enumerate(report["parameters"])}
    last = -1
    for want in old:
        name = want["id"]
        if name not in now:
            out.append(f"host params: {name} is gone")
            continue
        place, have = now[name]
        if place <= last:
            out.append(f"host params: {name} changed its place")
        last = max(last, place)
        for field, value in want.items():
            if not same_field(have.get(field), value):
                out.append(
                    f"host params: {field} of {name} is {have.get(field)}, was {value}"
                )
    return out


def same_field(have: object, want: object) -> bool:
    """The plugin's numbers are 32-bit floats, the frozen ones decimals."""
    if number(have) and number(want):
        return c_float(have).value == c_float(want).value
    return type(have) is type(want) and have == want


def check_state(report: dict, keys: list[str]) -> list[str]:
    out: list[str] = []
    if report.get("mode") != "state-roundtrip":
        return ['state: "mode" is not "state-roundtrip"']
    for field in ("parameterCount", "parametersSet"):
        if report.get(field) != len(keys):
            out.append(f"state: {field} is {report.get(field)}, expected {len(keys)}")
    if not within(report.get("maxNormalisedError")):
        out.append(f"state: round trip error {report.get('maxNormalisedError')}")
    bad = {e.get("name"): e for e in report.get("badInputs") or []}
    for name in BAD_INPUTS:
        entry = bad.get(name)
        if entry is None:
            out.append(f"state: bad input '{name}' was not tried")
        elif not within(entry.get("maxNormalisedErrorFromDefault")):
            out.append(f"state: bad input '{name}' did not leave the defaults")
    large = bad.get("large")
    if large is not None and not (
        number(large.get("bytes")) and large["bytes"] >= LARGE_BYTES
    ):
        out.append("state: the large input is under 10 MB")
    if not within((report.get("unknownKey") or {}).get("maxNormalisedError")):
        out.append("state: a state with an unknown key did not load the rest")
    return out + check_headless(report.get("headless"))


def check_headless(listed: object) -> list[str]:
    """P5-PLG-004 row 9: one state, three ways to play it, one hash."""
    if not isinstance(listed, list) or not all(isinstance(e, dict) for e in listed):
        return ['state: "headless" is missing']
    out: list[str] = []
    ids = {str(e.get("id")) for e in listed}
    if not ids >= FROZEN_STATES or len(ids - FROZEN_STATES - {INIT_ID}) < MIN_PRESETS:
        out.append("state: the headless render left out presets or old states")
    seen: dict[str, str] = {}
    for name in sorted(ids):
        for rate in HEADLESS_RATES:
            found = [
                e
                for e in listed
                if str(e.get("id")) == name and e.get("sampleRate") == rate
            ]
            if len(found) != 1:
                out.append(
                    f"state: {len(found)} headless renders of {name} at {rate} Hz"
                )
                continue
            sound = str(found[0].get("plugin"))
            if not SHA256.fullmatch(sound):
                out.append(f"state: no hash of {name} at {rate} Hz without an editor")
            for other in ("engine", "afterEditor"):
                if found[0].get(other) != sound:
                    out.append(f"state: {name} at {rate} Hz differs from {other}")
            if sound in seen:
                out.append(f"state: {name} at {rate} Hz sounds like {seen[sound]}")
            seen[sound] = f"{name} at {rate} Hz"
    return out


def check_log(text: str, count: int) -> list[str]:
    return [
        f"pluginval log: reports {found} parameters, the schema has {count}"
        for found in (int(m) for m in PLUGINVAL_COUNT.findall(text))
        if found != count
    ]


def integer(value: object) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def read_presets(directory: Path) -> dict[str, dict]:
    """id -> hash, badge and macro names, from the preset files themselves."""
    out = {}
    for path in sorted(directory.glob("*.json")):
        raw = path.read_bytes()
        preset = json.loads(raw.decode("utf-8"))
        out[path.stem] = {
            "sha256": hashlib.sha256(raw).hexdigest(),
            "unverified": preset["metadata"].get("verified") is not True,
            "macros": [macro["name"] for macro in preset.get("macros", [])],
            "family": preset["metadata"].get("family"),
        }
    if not out:
        raise ValueError("no preset file")
    return out


def check_ids(where: str, ids: list, files: dict | None) -> list[str]:
    """A preset list: "init" first, no id twice, enough bundled ones and those of the folder."""
    out: list[str] = []
    if ids[:1] != [INIT_ID]:
        out.append(f'{where}: "{INIT_ID}" is not the first preset')
    if len(set(ids)) != len(ids):
        out.append(f"{where}: a preset id is listed twice")
    bundled = set(ids) - {INIT_ID}
    if len(bundled) < MIN_PRESETS:
        out.append(f"{where}: {len(bundled)} bundled presets, at least {MIN_PRESETS}")
    if files is not None:
        out += [f"{where}: {i} is missing" for i in sorted(set(files) - bundled)]
        out += [f"{where}: {i} has no file" for i in sorted(bundled - set(files))]
    return out


def check_presets(report: dict, count: int, files: dict | None) -> list[str]:
    if report.get("mode") != "presets":
        return ['presets: "mode" is not "presets"']
    listed = report.get("presets")
    if not isinstance(listed, list):
        return ['presets: "presets" is missing']
    ids = [entry.get("id") for entry in listed]
    out = check_ids("presets", ids, files)
    for entry in listed:
        name = entry.get("id")
        if name == INIT_ID:
            if entry.get("sha256") != "":
                out.append("presets: init is not a file and has an empty sha256")
            if "maxHostError" in entry and not within(entry["maxHostError"]):
                out.append(
                    f"presets: host values of init off by {entry['maxHostError']}"
                )
            continue
        sha = entry.get("sha256")
        if not (isinstance(sha, str) and re.fullmatch(r"[0-9a-fA-F]{64}", sha)):
            out.append(f"presets: {name} has no SHA-256")
        if not within(entry.get("maxHostError")):
            out.append(
                f"presets: host values of {name} off by {entry.get('maxHostError')}"
            )
        if not isinstance(entry.get("unverified"), bool):
            out.append(f"presets: {name} does not say whether it is unverified")
        known = (files or {}).get(name)
        if known is not None:
            if str(sha).lower() != known["sha256"]:
                out.append(f"presets: the bytes of {name} are not those of its file")
            if entry.get("unverified") != known["unverified"]:
                out.append(f"presets: {name} has the wrong unverified flag")

    rejected = report.get("rejected")
    if not (integer(rejected) and rejected == 0):
        out.append(f"presets: rejected is {rejected}, expected 0")
    after = report.get("parameterCountAfterLoads")
    if not (integer(after) and after == count):
        out.append(
            f"presets: {after} parameters after the loads, the schema has {count}"
        )
    for field in ("parameterIdsUnchanged", "unknownPresetIgnored"):
        if report.get(field) is not True:
            out.append(f"presets: {field} is not true")

    tempo = report.get("tempo") or {}
    name = tempo.get("preset")
    if name == INIT_ID or name not in ids:
        out.append(f"presets: the tempo case uses no bundled preset ({name})")
    slow, fast = tempo.get("samplesAt90"), tempo.get("samplesAt150")
    if not (number(slow) and number(fast) and slow > 0 and fast > 0):
        out.append("presets: the tempo case needs two kick lengths above 0")
    elif not slow >= MIN_TEMPO_RATIO * fast:
        out.append(
            f"presets: {slow} samples at 90 BPM is under {MIN_TEMPO_RATIO} x {fast} at 150"
        )
    return out


def check_items(items: list, files: dict | None, presets: dict | None) -> list[str]:
    ids = [item.get("id") for item in items]
    out = check_ids("editor", ids, files)
    unverified = {i: known["unverified"] for i, known in (files or {}).items()}
    if presets is not None:
        entries = presets.get("presets") or []
        unverified |= {
            e.get("id"): e.get("unverified") is True
            for e in entries
            if e.get("id") != INIT_ID
        }
        wanted = {e.get("id") for e in entries}
        out += [
            f"editor: {i} of the probe's presets is not in the list"
            for i in sorted(map(str, wanted - set(ids)))
        ]
        out += [
            f"editor: {i} is listed but the probe has no such preset"
            for i in sorted(map(str, set(ids) - wanted))
        ]

    headings: list[str] = []
    by_family: dict[str, str] = {}  # the files' families: one heading each
    for item in items:
        name, text, heading = item.get("id"), item.get("text"), item.get("heading")
        if not isinstance(text, str) or not text:
            out.append(f"editor: {name} has no text")
            continue
        marked = "unverified" in text.lower()
        if name == INIT_ID:
            if "Init" not in text or marked:
                out.append(f'editor: the first item reads "{text}", expected "Init"')
            continue
        if name in unverified and marked != unverified[name]:
            state = "lacks" if unverified[name] else "wrongly has"
            out.append(f'editor: {name} {state} the text "unverified"')
        family = ((files or {}).get(name) or {}).get("family")
        if not isinstance(heading, str) or not heading:
            out.append(f"editor: {name} is under no family heading")
            continue
        if family and by_family.setdefault(family, heading) != heading:
            out.append(f"editor: {name} is not under the heading of {family}")
        if heading not in headings:
            headings.append(heading)
        elif headings[-1] != heading:
            out.append(f"editor: the heading {heading} is split in two")
            headings.append(heading)
    if len(set(by_family.values())) != len(by_family):
        out.append("editor: two families share one heading")
    return out


def check_knobs(report: dict, names: list[str] | None) -> list[str]:
    """The eight macro knobs; names are those of the shown preset's file, when it was read."""
    knobs = report.get("macroKnobs")
    if not isinstance(knobs, list) or len(knobs) != MACRO_KNOBS:
        return [f"editor: there must be {MACRO_KNOBS} macro knobs"]
    used = report.get("macroCount")
    if not (integer(used) and 1 <= used <= MACRO_KNOBS):
        return [f"editor: macroCount is {used}, expected 1 to {MACRO_KNOBS}"]
    out: list[str] = []
    if names is not None and used != len(names):
        out.append(f"editor: macroCount is {used}, the preset has {len(names)} macros")
    for n, knob in enumerate(knobs, 1):
        where = f"editor: macro knob {n}"
        if knob.get("component") != f"macroKnob{n}":
            out.append(f"{where} is not the component macroKnob{n}")
        if knob.get("parameter") != f"macro{n}":
            out.append(f"{where} is not attached to macro{n}")
        label = knob.get("label")
        if n > used:
            if label != f"{n} unused" or knob.get("enabled") is not False:
                out.append(f'{where} must be disabled and labelled "{n} unused"')
            continue
        prefix, _, name = str(label).partition(" ")
        if prefix != str(n) or name in ("", "unused"):
            out.append(f'{where} is labelled "{label}", expected "{n} <macro name>"')
        elif names is not None and n <= len(names) and name != names[n - 1]:
            out.append(f'{where} is labelled "{label}", the preset says {names[n - 1]}')
        if knob.get("enabled") is not True:
            out.append(f"{where} is disabled but the preset uses it")
    return out


def check_editor(
    report: dict, count: int, files: dict | None, presets: dict | None
) -> list[str]:
    if report.get("mode") != "editor":
        return ['editor: "mode" is not "editor"']
    items = report.get("presetItems")
    if not isinstance(items, list):
        return ['editor: "presetItems" is missing']
    out = check_items(items, files, presets)

    for field in (
        "selectSetsPreset",
        "presetSelectIsTopMost",
        "moveChangesHost",
        "moveChangesSound",
        "mappedDisabled",
    ):
        if report.get(field) is not True:
            out.append(f"editor: {field} is not true")
    if not within(report.get("maxHostError")):
        out.append(
            f"editor: host values off by {report.get('maxHostError')} after a choice"
        )
    controls = report.get("paramControls")
    if not (integer(controls) and controls == count):
        out.append(
            f"editor: {controls} parameter controls, the schema has {count} parameters"
        )
    shown = report.get("macroPreset")
    if shown == INIT_ID or shown not in [item.get("id") for item in items]:
        out.append(
            f"editor: the macro knobs were checked on no bundled preset ({shown})"
        )
    out += check_knobs(report, ((files or {}).get(shown) or {}).get("macros"))
    if report.get("macroGroup") != MACRO_GROUP:
        out.append(f'editor: the group label is not "{MACRO_GROUP}"')
    for field in ("gestureBegin", "gestureEnd"):
        value = report.get(field)
        if not (integer(value) and value == 1):
            out.append(f"editor: {field} is {value}, one move sends one")
    if not isinstance(report.get("windowRefreshes"), bool):  # false without a display
        out.append("editor: windowRefreshes is missing")
    cycles = report.get("openCloseCycles")
    if not (integer(cycles) and cycles >= MIN_OPEN_CLOSE):
        out.append(f"editor: {cycles} open and close cycles, at least {MIN_OPEN_CLOSE}")
    allocations = report.get("audioAllocations")
    if not (integer(allocations) and allocations == 0):
        out.append(f"editor: {allocations} allocations on the audio thread")
    return out


def check_cache(report: dict, files: dict | None) -> list[str]:
    if report.get("mode") != "cache":
        return ['cache: "mode" is not "cache"']
    listed = report.get("presets")
    if not isinstance(listed, list):
        return ['cache: "presets" is missing']
    out = check_ids("cache", [entry.get("id") for entry in listed], files)
    for entry in listed:
        for field in ("liveFirst", "hitIsReference", "prewarmedHit"):
            if entry.get(field) is not True:
                out.append(f"cache: {field} is not true for {entry.get('id')}")
    for field, least in (
        ("changesDuringRender", MIN_CACHE_CHANGES),
        ("hitsAfterChange", 1),
        ("missesAfterChange", 1),
        ("lifecycleRounds", MIN_CACHE_ROUNDS),
    ):
        value = report.get(field)
        if not (integer(value) and value >= least):
            out.append(f"cache: {field} is {value}, at least {least}")
    allocations = report.get("audioAllocations")
    if not (integer(allocations) and allocations == 0):
        out.append(f"cache: {allocations} allocations on the audio thread")
    return out


def load(path: Path) -> dict:
    """JSON object of a file; PowerShell 5 redirection writes UTF-16, so a BOM decides."""
    raw = path.read_bytes()
    encoding = "utf-16" if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf-8-sig"
    value = json.loads(raw.decode(encoding))
    if not isinstance(value, dict):
        raise TypeError("not a JSON object")
    return value


def check_latency(report: dict) -> list[str]:
    if report.get("mode") != "latency":
        return ['latency: "mode" is not "latency"']
    rates = report["rates"]
    out = []
    if [r["sampleRate"] for r in rates] != LATENCY_RATES:
        out.append(f"latency: the rates are not {LATENCY_RATES}")
    for entry in rates:
        where = f"latency: at {entry['sampleRate']} Hz"
        limiter, reported = entry["limiter"], entry["reported"]
        if not integer(limiter) or limiter <= 0:
            out.append(f"{where} the limiter has no latency")
        if entry["sampleRate"] == 48000 and limiter != LIMITER_LATENCY_48K:
            out.append(f"{where} {limiter} samples, expected {LIMITER_LATENCY_48K}")
        if len(reported) < 4 + MIN_PRESETS + 1:
            out.append(f"{where} only {len(reported)} figures were read")
        if any(value != limiter for value in reported):
            out.append(
                f"{where} the host is told {reported}, the audio is {limiter} late"
            )
    return out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--schema", type=Path, required=True)
    parser.add_argument("--params", type=Path)
    parser.add_argument("--host-params", type=Path)
    parser.add_argument("--state", type=Path)
    parser.add_argument("--presets", type=Path)
    parser.add_argument("--editor", type=Path)
    parser.add_argument("--cache", type=Path)
    parser.add_argument("--latency", type=Path)
    parser.add_argument("--preset-dir", type=Path)
    parser.add_argument("--retired-dir", type=Path)
    parser.add_argument("--pluginval-log", type=Path)
    args = parser.parse_args(argv)
    if not (
        args.params
        or args.state
        or args.presets
        or args.editor
        or args.cache
        or args.latency
    ):
        parser.error(
            "give at least one of --params, --state, --presets, --editor, --cache, --latency"
        )

    if args.host_params and not args.params:
        parser.error("--host-params needs --params")

    violations: list[str] = []
    try:
        keys = automatable_keys(load(args.schema))
        if not keys:
            violations.append("schema: no automatable parameter")
        if args.params:
            params = load(args.params)
            violations += check_params(params, keys)
            if args.host_params:
                violations += check_host_params(params, load(args.host_params))
        if args.state:
            violations += check_state(load(args.state), keys)
        files = read_presets(args.preset_dir) if args.preset_dir else None
        presets = load(args.presets) if args.presets else None
        if presets is not None:
            violations += check_presets(presets, len(keys), files)
        if args.editor:
            violations += check_editor(load(args.editor), len(keys), files, presets)
        if args.cache:
            retired = read_presets(args.retired_dir) if args.retired_dir else {}
            played = None if files is None else files | retired
            violations += check_cache(load(args.cache), played)
        if args.latency:
            violations += check_latency(load(args.latency))
        if args.pluginval_log:
            log = args.pluginval_log.read_text(encoding="utf-8", errors="replace")
            violations += check_log(log, len(keys))
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        violations.append(f"unreadable input: {type(error).__name__}")

    for violation in violations:
        print(violation)
    if violations:
        print(f"plugin probe check FAILED: {len(violations)} violation(s)")
        return 1
    print(f"plugin probe check passed ({len(keys)} parameters)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
