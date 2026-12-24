#!/usr/bin/env python3
"""Nothing the audio callbacks can reach touches the window, the message thread or a lock (P5-PLG-009, D-566).

The call graph is read from the sources: the bodies of ``processBlock``, ``processBlockBypassed`` and
``reset`` under ``plugin/Source/plugin/`` and, to a fixed point, every function and macro they name, there
and under ``plugin/Source/engine/`` and ``dsp/``. In the glue a name stands for every function that has it, called or not, so the graph
is too large rather than too small; only ``x.load()`` and ``x.load(std::memory_order...)`` are known to be an
atomic's. The engine has hundreds of functions, many with one name, and marks those of the audio thread: there
only calls count, to what the calling file's includes declare, and of several functions with one name those
marked KM_REALTIME, if any is. The virtual calls to the render thread, which includes do not show, are those
through ``executor_``: forbidden here by that name.
Code of every platform is read, whatever ``#if`` it is in: RealtimeSanitizer checks the same rules at run
time, but on Linux only.

- in the glue: no repaint, no async update, no message thread, no host notification, no lock, no logging;
- the processor is no ``ChangeBroadcaster``. An ``AsyncUpdater`` it may be (D-565): the state restore uses it,
  and triggering it from the graph is what this check finds;
- in the engine: no lock, no wait, and nothing that wakes the render thread: that thread polls.

Usage
-----
    python scripts/check_audio_callgraph.py [--root DIR] [--list]     # default: the repository

Exit code 0 when clean; 1 with one line per violation (and the path to it) otherwise. ``--list`` prints the
functions in the graph.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path
from typing import NamedTuple

SOURCES = Path("plugin") / "Source"
GLUE = "plugin"
ENGINE = "engine"  # and dsp/, which follows the same rules
SUFFIXES = {".h", ".hpp", ".cpp", ".cc", ".mm", ".inl"}
ROOTS = ("processBlock", "processBlockBypassed", "reset")

COMMENT_OR_LITERAL = re.compile(
    r"""//[^\n]*|/\*.*?\*/|R"([^()\s]*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|(?<![0-9A-Za-z])'(?:\\.|[^'\\\n])+'""",
    re.DOTALL,
)
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"([^"\n]+)"', re.MULTILINE)
DEFINE = re.compile(
    r"^[ \t]*#[ \t]*define[ \t]+(\w+)(?:\([^)\n]*\))?((?:\\\n|[^\n])*)", re.MULTILINE
)
# A name, its parameters, what may stand between them and the body, and the body's brace.
DEFINITION = re.compile(r"(~?\b[A-Za-z_]\w*)\s*\(")
QUALIFIERS = re.compile(
    r"(?:\s*(?:const\b|noexcept\b(?:\s*\([^()]*\))?|override\b|final\b|KM_REALTIME\b|\[\[[^\]]*\]\]"
    r"|->\s*[\w:<>,&*\s]+?(?=\{)))*\s*"
)
NOT_FUNCTIONS = {
    "if",
    "for",
    "while",
    "switch",
    "catch",
    "return",
    "sizeof",
    "alignas",
    "alignof",
    "decltype",
    "noexcept",
    "static_assert",
    "constexpr",
    "requires",
    "defined",
}
ATOMIC_LOAD = re.compile(
    r"(?:\.|->)\s*load\s*\(\s*(?:std\s*::\s*memory_order\w+\s*)?\)"
)
WORD = re.compile(r"\b[A-Za-z_]\w*\b")
CALL = re.compile(r"\b([A-Za-z_]\w*)\s*(?:<[^<>;{}()]*>\s*)?\(")

BROADCASTER = re.compile(r"\bclass\s+\w+[^;{]*:[^;{]*\bChangeBroadcaster\b[^;{]*\{")
# Runs once, off the audio thread, whoever names it there later.
BUILT_BEFORE = {
    "buildSpecs": "the registry behind ParamRegistry::instance(); KickVoice::prepare() builds it",
}

EVERYWHERE = (
    r"std\s*::\s*(?:\w*mutex|lock_guard|unique_lock|scoped_lock|condition_variable\w*|cout|cerr|clog|async|thread|jthread)",
    r"(?:lock_guard|unique_lock|scoped_lock|notify_one|notify_all|wait_for|wait_until|sleep_for|sleep_until|yield)",
    r"(?:f|s|sn|v)?printf|fputs|puts|fwrite|fopen|syscall|kevent|SetEvent|WaitForSingleObject|WaitForMultipleObjects",
)
IN_THE_ENGINE = (r"executor_",)
IN_THE_GLUE = (
    r"repaint|triggerAsyncUpdate|handleUpdateNowIfNeeded|sendChangeMessage|sendSynchronousChangeMessage",
    r"callAsync|callFunctionOnMessageThread|MessageManager\w*|getActiveEditor|postMessage|updateHostDisplay",
    r"setLatencySamples|suspendProcessing|startTimer(?:Hz)?",
    r"setValueNotifyingHost|beginChangeGesture|endChangeGesture",
    r"ScopedLock|GenericScopedLock|CriticalSection|SpinLock|WaitableEvent|DBG|Logger|FileLogger",
)


class Function(NamedTuple):
    name: str
    where: str
    body: str
    area: str


def code_only(text: str) -> str:
    """Comments and literals blanked, line numbers kept."""
    return COMMENT_OR_LITERAL.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), text)


def closing(code: str, start: int, pair: str) -> int:
    """Index after the bracket that closes the one at start; the end of the text when none does."""
    depth = 0
    for i in range(start, len(code)):
        if code[i] == pair[0]:
            depth += 1
        elif code[i] == pair[1]:
            depth -= 1
            if depth == 0:
                return i + 1
    return len(code)


def functions(code: str, where: str, area: str) -> list[Function]:
    """Every definition with a body, constructors with their initialisers, and every macro."""
    found = []

    def add(name: str, start: int, body: str) -> None:
        line = code.count("\n", 0, start) + 1
        found.append(Function(name, f"{where}:{line}", body, area))

    for match in DEFINE.finditer(code):
        add(match.group(1), match.start(), match.group(2))
    initialised = 0  # up to here everything belongs to a constructor's initialisers
    for match in DEFINITION.finditer(code):
        name = match.group(1)
        if name in NOT_FUNCTIONS or match.start() < initialised:
            continue
        after = closing(code, match.end() - 1, "()")
        at = QUALIFIERS.match(code, after).end()  # always matches, maybe nothing
        if at < len(code) and code[at] == ":" and code[at : at + 2] != "::":
            # Constructor initialisers: skip `member(...)` and `member{...}`, up to the body.
            at += 1
            while True:
                item = re.compile(r"\s*[\w:<>]+\s*(?=[({])").match(code, at)
                if item is None:
                    break
                bracket = "()" if code[item.end()] == "(" else "{}"
                at = closing(code, item.end(), bracket)
                comma = re.compile(r"\s*,").match(code, at)
                if comma is None:
                    break
                at = comma.end()
            at = initialised = re.compile(r"\s*").match(code, at).end()
        if at < len(code) and code[at] == "{":
            body = code[after : closing(code, at, "{}")]
            add(name, match.start(), body.replace("\\\n", ""))
    return found


def read(root: Path) -> tuple[list[Function], dict[str, set[str]]]:
    """Every function, and per file the files it includes, directly or not."""
    found, includes = [], {}
    for folder, area in ((GLUE, GLUE), (ENGINE, ENGINE), ("dsp", ENGINE)):
        directory = root / SOURCES / folder
        for path in sorted(directory.rglob("*")) if directory.is_dir() else []:
            if path.suffix in SUFFIXES:
                text = path.read_text(encoding="utf-8", errors="replace")
                where = path.relative_to(root).as_posix()
                found += functions(code_only(text), where, area)
                near = [path.parent / name for name in INCLUDE.findall(text)]
                far = [root / SOURCES / name for name in INCLUDE.findall(text)]
                includes[where] = {
                    p.relative_to(root).as_posix()
                    for p in near + far
                    if p.is_file() and p.is_relative_to(root)
                }
    grown = True
    while grown:
        grown = False
        for files in includes.values():
            more = set().union(*(includes.get(f, set()) for f in files)) - files
            files |= more
            grown = grown or bool(more)
    return found, includes


def realtime(f: Function) -> bool:
    """The definition carries the mark (it stands between the parameters and the body)."""
    return "KM_REALTIME" in f.body.split("{", 1)[0]


def visible(callee: Function, caller: Function, includes: dict[str, set[str]]) -> bool:
    """Whether the caller's file can name the callee; a source file is known by the header of its name."""
    here, there = (f.where.rsplit(":", 1)[0] for f in (caller, callee))
    header = there.rsplit(".", 1)[0] + ".h"
    if header not in includes:
        header = there if there.endswith((".h", ".hpp", ".inl")) else ""
    return here == there or not header or header in includes[here]


def reach(
    all_functions: list[Function], includes: dict[str, set[str]]
) -> dict[Function, Function | None]:
    """Every function in the graph, with the one that names it first."""
    by_name: dict[str, list[Function]] = {}
    for f in all_functions:
        if f.name in BUILT_BEFORE:
            continue
        by_name.setdefault(f.name, []).append(f)
    queue = [f for f in all_functions if f.area == GLUE and f.name in ROOTS]
    parent: dict[Function, Function | None] = dict.fromkeys(queue)
    while queue:
        caller = queue.pop(0)
        words = CALL if caller.area == ENGINE else WORD
        for word in dict.fromkeys(words.findall(ATOMIC_LOAD.sub("", caller.body))):
            callees = [
                f
                for f in by_name.get(word, [])
                if f.area == GLUE or visible(f, caller, includes)
            ]
            if any(realtime(f) for f in callees if f.area == ENGINE):
                callees = [f for f in callees if f.area == GLUE or realtime(f)]
            for callee in callees:
                if callee.area == GLUE and caller.area == ENGINE:
                    continue  # the engine does not know the glue (tests/scripts/test_dsp_no_juce.py)
                if callee not in parent:
                    parent[callee] = caller
                    queue.append(callee)
    return parent


def path_to(f: Function, parent: dict[Function, Function | None]) -> str:
    names = [f.name]
    while (up := parent[f]) is not None:
        names.append(up.name)
        f = up
    return " <- ".join(names)


def check(root: Path) -> tuple[list[str], dict[Function, Function | None]]:
    graph = reach(*read(root))
    out = []
    if not any(f.name == "processBlock" and f.area == GLUE for f in graph):
        out.append(
            f"{(SOURCES / GLUE).as_posix()}: no processBlock definition found, nothing was checked"
        )
    if (root / SOURCES / ENGINE).is_dir() and not any(f.area == ENGINE for f in graph):
        out.append(
            f"{(SOURCES / ENGINE).as_posix()}: the graph does not reach the engine"
        )
    for path in sorted((root / SOURCES / GLUE).rglob("*.h")):
        if BROADCASTER.search(
            code_only(path.read_text(encoding="utf-8", errors="replace"))
        ):
            out.append(
                f"{path.relative_to(root).as_posix()}: a ChangeBroadcaster in the glue"
            )
    for f in graph:
        rules = EVERYWHERE + (IN_THE_GLUE if f.area == GLUE else IN_THE_ENGINE)
        for match in re.finditer(rf"(?<!\w)(?:{'|'.join(rules)})(?!\w)", f.body):
            out.append(
                f"{f.where}: {re.sub(chr(92) + 's+', '', match.group(0))} on the audio thread ({path_to(f, graph)})"
            )
    return out, graph


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument(
        "--root", type=Path, default=Path(__file__).resolve().parents[1]
    )
    parser.add_argument("--list", action="store_true")
    args = parser.parse_args(argv)
    violations, graph = check(args.root)
    if args.list:
        for f in graph:
            print(f"{f.where}: {path_to(f, graph)}")
    for violation in violations:
        print(violation)
    if violations:
        print(f"audio call graph check FAILED: {len(violations)} violation(s)")
        return 1
    print(f"audio call graph check passed ({len(graph)} functions)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
