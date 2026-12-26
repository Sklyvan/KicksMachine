#!/usr/bin/env python3
"""Nothing the audio callbacks can reach touches the window, the message thread or a lock (P5-PLG-009, D-566).

The call graph is read from the sources: the bodies of ``processBlock``, ``processBlockBypassed`` and
``reset`` and of the two functions JUCE's wrapper calls around them (``HostPointReader.cpp``) under
``plugin/Source/plugin/`` and, to a fixed point, every function and macro they name, there
and under ``plugin/Source/engine/`` and ``dsp/``. A name stands for every function that has it, and a type for
its constructors and destructor; operators are always followed. So the graph is too large rather than too
small; only ``x.load()`` and ``x.load(std::memory_order...)`` are known to be an atomic's. In the engine, where
many functions share a name, a function counts when the calling file can see it (included or declared); one name
needs the mark KM_REALTIME as well (MARKED_ONLY). The virtual calls to the render thread, which
includes do not show, are those through ``executor_``: forbidden here by that name. A definition in a form this
script does not know is an error.
Code of every platform is read, whatever ``#if`` it is in: RealtimeSanitizer checks the same rules at run
time, but on Linux only.

- in the glue: no repaint, no async update, no message thread, no host notification, no lock, no logging;
- the processor is no ``ChangeBroadcaster``. An ``AsyncUpdater`` it may be (D-565): the state restore uses it,
  and triggering it from the graph is what this check finds;
- in the engine: no lock, no wait, and nothing that wakes the render thread: that thread polls;
- a host that renders to a file is not in real time (P4-CCH-009, D-596): ``processBlockOffline`` is not followed.
  In return nothing but the glue's ``playOffline`` may name it, and nothing but ``if (isNonRealtime())`` in
  ``processBlock`` may name that one. What they do besides belongs to the graph like everything else.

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
GLUE = "plugin"  # and every folder that is not named below
ENGINE = "engine"  # and dsp/, which follows the same rules
SUFFIXES = {".h", ".hpp", ".cpp", ".cc", ".mm", ".inl"}
ROOTS = (
    "processBlock",
    "playLive",
    "processBlockBypassed",
    "reset",
    # Called by the build's copy of JUCE's VST3 wrapper (P5-PAR-002, D-650).
    "beginHostPoints",
    "endHostPoints",
)

COMMENT_OR_LITERAL = re.compile(
    r"""//[^\n]*|/\*.*?\*/|R"([^()\s]*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|(?<![0-9A-Za-z])'(?:\\.|[^'\\\n])+'""",
    re.DOTALL,
)
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"([^"\n]+)"', re.MULTILINE)
DEFINE = re.compile(
    r"^[ \t]*#[ \t]*define[ \t]+(\w+)(?:\([^)\n]*\))?((?:\\\n|[^\n])*)", re.MULTILINE
)
# A name, its parameters, what may stand between them and the body, and the body's brace.
DEFINITION = re.compile(
    r"(~\s*[A-Za-z_]\w*|\boperator\s*(?:\(\s*\)|\[\s*\]|[^\s\w(){};]+|[\w:<>*& ]+?)|\b[A-Za-z_]\w*)\s*\("
)
QUALIFIERS = re.compile(
    r"(?:\s*(?:const\b|noexcept\b(?:\s*\([^()]*\))?|override\b|final\b|KM_REALTIME\b|\[\[[^\]]*\]\]"
    r"|requires\b[^{;]*|try\b|&&?|->\s*[\w:<>,&*\s]+?(?=\{)))*\s*"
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
NAMED_SCOPE = re.compile(r"\b[A-Za-z_]\w*\s*::")  # X::member does not make an X
# What stands before a declared name, so that a call is not taken for a declaration.
CALLED = re.compile(
    r"\b([A-Za-z_]\w*)\s*[(<{]|&\s*(?:\w+\s*::\s*)+(\w+)"
)  # or its address taken
DATA_MEMBER = re.compile(
    r"(?:\.|->)\s*[A-Za-z_]\w*\b(?!\s*[(<{])"
)  # x.start, not x.start()
DECLARED = re.compile(
    r"(?:\b(?!return\b|else\b|throw\b|new\b|case\b|do\b)[\w>]+|[&*>])\s+[&*]*(\w+)\s*\([^;{}]*\)[^;{}()=]*;"
)
CLASS = re.compile(
    r"\b(?:class|struct|union)\s+(?:\[\[[^\]]*\]\]\s*|alignas\s*\([^)]*\)\s*)?(\w+)"
)
LAMBDA = re.compile(r"\b(\w+)\s*=\s*\[[^\[\]]*\]\s*(?=[({]|noexcept\b|mutable\b|->)")
REQUIRES_EXPRESSION = re.compile(r"\brequires\s*(?:\([^()]*\)\s*)?$")
ALIAS = re.compile(r"\busing\s+(\w+)\s*=\s*([^;]+);|\btypedef\s+([^;]+?)\s+(\w+)\s*;")

BROADCASTER = re.compile(r"\bclass\s+\w+[^;{]*:[^;{]*\bChangeBroadcaster\b[^;{]*\{")
# Runs once, off the audio thread, whoever names it there later.
BUILT_BEFORE = {
    "buildSpecs": "the registry behind ParamRegistry::instance(); KickVoice::prepare() builds it",
}

TYPES = (
    r"(?:\w*_)?mutex|lock_guard|unique_lock|scoped_lock|shared_lock|condition_variable\w*|jthread",
    r"counting_semaphore|binary_semaphore|promise|packaged_task|basic_\w*stream|\w*[io]f?stream|filebuf|syncstream",
    r"\w*Scoped\w*Lock\w*|CriticalSection|SpinLock|ReadWriteLock|InterProcessLock|WaitableEvent",
    r"cout|cerr|clog|cin",
)
CALLS = (
    r"notify_one|notify_all|notify_all_at_thread_exit|wait_for|wait_until|sleep|usleep|nanosleep|sleep_for|sleep_until|yield",
    r"\w*printf|fputs|fputc|putchar|puts|fwrite|fread|fopen|fclose|fflush|syscall|kevent|kqueue|ioctl",
    r"SetEvent|ResetEvent|WaitFor\w+|WakeByAddress\w+|WaitOnAddress|WakeConditionVariable|WakeAllConditionVariable",
    r"SetWaitableTimer\w*|ReleaseSemaphore|PostMessage\w*|SendMessage\w*|PostThreadMessage\w*|OutputDebugString\w*",
    r"pthread_\w+|sem_\w+|dispatch_\w+|os_unfair_lock\w*|os_log\w*|os_sync_\w+|mach_msg\w*|semaphore_\w+|NSLog|syslog",
)
# Too short to forbid as a word: only as x.name( or x->name(.
METHODS = r"lock|unlock|try_lock\w*|lock_shared|unlock_shared|wait|signal|set_value\w*|set_exception|detach|join|notify"
# The way out of real time, and the one function that may take it, only right behind the question.
OFFLINE = "processBlockOffline"
OFFLINE_CALLER = "playOffline"
ASKED = re.compile(r"\bif\s*\(\s*isNonRealtime\s*\(\s*\)\s*\)\s*$")
RETURNS_VOID = re.compile(
    r"\bvoid\s+(?:\w+\s*::\s*)*$"
)  # a declaration or the definition
# Names of an audio-side function and of one for other threads: only those marked KM_REALTIME count.
MARKED_ONLY = {
    "publish": "TripleBuffer's is the audio side's; PresetHandoff's is for the other threads and takes a mutex",
}
EVERYWHERE = (
    *TYPES,
    *CALLS,
    r"std\s*::\s*(?:async|thread)",
    rf"(?:(?<=\.)|(?<=->))(?:{METHODS})(?=\s*\()",
)
JUCE = (
    r"on[A-Z]\w*Changed?|handleAsyncUpdate",  # what the processor tells the open editor with
    r"repaint|triggerAsyncUpdate|handleUpdateNowIfNeeded|sendChangeMessage|sendSynchronousChangeMessage",
    r"callAsync|callFunctionOnMessageThread|MessageManager\w*|getActiveEditor|postMessage|updateHostDisplay",
    r"setLatencySamples|suspendProcessing|startTimer(?:Hz)?|getCallbackLock|ValueTree|File|FileOutputStream",
    r"setValueNotifyingHost|sendValueChangedMessageToListeners|beginChangeGesture|endChangeGesture|DBG|\w*Logger",
)
IN_THE_ENGINE = (r"executor_", *JUCE)  # a template there can be handed the processor
IN_THE_GLUE = (
    *JUCE,
    r"(?:(?<=\.)|(?<=->))(?:enter|tryEnter|exit|enterRead|enterWrite|setProperty|notify\w*|start\w*Thread)(?=\s*\()",
)


class Function(NamedTuple):
    name: str
    where: str
    body: str
    area: str
    free: bool = True  # not written as Class::name


class Source(NamedTuple):
    includes: set[str]
    declares: set[str]  # functions it declares


class Unread(Exception):
    """A definition whose form this script does not know."""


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


def functions(code: str, where: str, area: str, classes: set[str]) -> list[Function]:
    """Every definition with a body, constructors with their initialisers, and every macro."""
    found = []

    def add(name: str, start: int, body: str) -> None:
        line = code.count("\n", 0, start) + 1
        owner = re.search(
            r"(\w+)\s*(?:<[^<>]*>\s*)?::\s*$", code[max(0, start - 120) : start]
        )
        # A constructor, X::X, is reached by naming X; a namespace before the name owns nothing.
        free = owner is None or owner.group(1) == name or owner.group(1) not in classes
        name = "operator" if name.startswith("operator") else re.sub(r"\s", "", name)
        found.append(Function(name, f"{where}:{line}", body, area, free))

    for match in DEFINE.finditer(code):
        add(match.group(1), match.start(), match.group(2))
    read_up_to = 0  # the end of the outermost definition read
    bodies = []
    initialised = 0  # up to here everything belongs to a constructor's initialisers
    for match in DEFINITION.finditer(code):
        name = match.group(1)
        if name in NOT_FUNCTIONS or match.start() < initialised:
            continue
        after = closing(code, match.end() - 1, "()")
        at = QUALIFIERS.match(code, after).end()  # always matches, maybe nothing
        while code[at : at + 1] == "{" and REQUIRES_EXPRESSION.search(code[after:at]):
            at = QUALIFIERS.match(code, closing(code, at, "{}")).end()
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
            end = closing(code, at, "{}")
            body = code[after:end]
            read_up_to = max(read_up_to, end)
            bodies.append((match.start(), end))
            add(name, match.start(), body.replace("\\\n", ""))
        elif match.start() >= read_up_to:
            # Not in a body: a declaration, or a definition in a form that is not known.
            rest = re.compile(r"(?!\s*(?:[,)>.]|\([^()]*\)\s*>))[^;{}]*|").match(
                code, after
            )
            before = code[code.rfind("\n", 0, match.start()) + 1 : match.start()]
            before = re.sub(r"\btemplate\s*<.*>", "", before)
            if code[rest.end() : rest.end() + 1] == "{" and not re.search(
                r"[=#]", before + rest.group(0)
            ):
                line = code.count("\n", 0, match.start()) + 1
                raise Unread(
                    f"{where}:{line}: the form of {name} is not known to this check"
                )
    for match in LAMBDA.finditer(code):
        if any(start < match.start() < end for start, end in bodies):
            continue  # part of the function that holds it
        at = code.find("{", match.end())
        if at >= 0:
            add(
                match.group(1),
                match.start(),
                code[match.end() : closing(code, at, "{}")],
            )
    return found


def read(root: Path) -> tuple[list[Function], dict[str, Source]]:
    """Every function, and per file what it includes, directly or not, and declares."""
    root = root.resolve()
    found, includes, declares = [], {}, {}
    classes: set[str] = set()
    for path in (root / SOURCES).rglob("*"):
        if path.suffix in SUFFIXES:
            text = path.read_text(encoding="utf-8", errors="replace")
            classes.update(CLASS.findall(code_only(text)))
    # A folder nobody named here, such as a later ui/, is read as glue.
    for path in sorted((root / SOURCES).rglob("*")):
        area = path.relative_to(root / SOURCES).parts[0]
        area = ENGINE if area in (ENGINE, "dsp") else GLUE
        if path.suffix in SUFFIXES:
            text = path.read_text(encoding="utf-8", errors="replace")
            where = path.relative_to(root).as_posix()
            code = code_only(text)
            found += functions(code, where, area, classes)
            declares[where] = set(DECLARED.findall(code))
            near = [path.parent / name for name in INCLUDE.findall(text)]
            far = [root / SOURCES / name for name in INCLUDE.findall(text)]
            includes[where] = {
                p.relative_to(root).as_posix()
                for p in (q.resolve() for q in near + far)
                if p.is_file() and p.is_relative_to(root)
            }
    grown = True
    while grown:
        grown = False
        for files in includes.values():
            more = set().union(*(includes.get(f, set()) for f in files)) - files
            files |= more
            grown = grown or bool(more)
    return found, {f: Source(files, declares[f]) for f, files in includes.items()}


def realtime(f: Function) -> bool:
    """The definition carries the mark (it stands between the parameters and the body)."""
    return "KM_REALTIME" in f.body.split("{", 1)[0]


def visible(callee: Function, caller: Function, sources: dict[str, Source]) -> bool:
    """Whether the caller's file can name the callee: its header is included, or a declaration is in sight."""
    here, there = (f.where.rsplit(":", 1)[0] for f in (caller, callee))
    header = there.rsplit(".", 1)[0] + ".h"
    if header not in sources:
        header = there if there.endswith((".h", ".hpp", ".inl")) else ""
    if here in (there, header) or not header or header in sources[here].includes:
        return True
    in_sight = (
        {here} | sources[here].includes
    ) & sources.keys()  # not a header of another folder
    return callee.free and any(callee.name in sources[f].declares for f in in_sight)


def reach(
    all_functions: list[Function], sources: dict[str, Source]
) -> dict[Function, Function | None]:
    """Every function in the graph, with the one that names it first."""
    by_name: dict[str, list[Function]] = {}
    for f in all_functions:
        if f.name in BUILT_BEFORE or f.name == OFFLINE:
            continue
        by_name.setdefault(f.name, []).append(f)
    queue = [f for f in all_functions if f.area == GLUE and f.name in ROOTS]
    parent: dict[Function, Function | None] = dict.fromkeys(queue)
    while queue:
        caller = queue.pop(0)
        body = NAMED_SCOPE.sub(" ", ATOMIC_LOAD.sub("", caller.body))
        if caller.area == ENGINE:
            body = DATA_MEMBER.sub(" ", body)
        # A type that is named may be constructed and destroyed; an operator shows no name at its use.
        words = dict.fromkeys(WORD.findall(body))
        called = {name for pair in CALLED.findall(caller.body) for name in pair}
        for word in (*words, *(f"~{w}" for w in words), "operator"):
            callees = [
                f
                for f in by_name.get(word, [])
                if f.area == GLUE
                # Written as X::name it is no macro and no constructor: only a call reaches it.
                or (
                    (f.free or word in called or word[0] == "~" or word == "operator")
                    and visible(f, caller, sources)
                )
            ]
            if word in MARKED_ONLY:
                callees = [f for f in callees if f.area == GLUE or realtime(f)]
            for callee in callees:
                if callee.area == GLUE and caller.area == ENGINE:
                    continue  # the engine does not know the glue (tests/scripts/test_dsp_no_juce.py)
                if callee not in parent:
                    parent[callee] = caller
                    queue.append(callee)
    return parent


def aliases(root: Path) -> list[str]:
    """Names the sources give to a forbidden type, also by way of another such name."""
    given = []
    for path in sorted((root / SOURCES).rglob("*")):
        if path.suffix in SUFFIXES:
            text = code_only(path.read_text(encoding="utf-8", errors="replace"))
            given += [
                (new or new_c, old or old_c)
                for new, old, old_c, new_c in ALIAS.findall(text)
            ]
    found: set[str] = set()
    while True:
        forbidden = re.compile(
            rf"(?<!\w)(?:{'|'.join((*TYPES, *sorted(found)))})(?!\w)"
        )
        more = {new for new, old in given if forbidden.search(old)} - found
        if not more:
            return sorted(found)
        found |= more


def bodies(code: str, name: str) -> list[tuple[int, int]]:
    """Where the definitions of a function begin and end."""
    found = re.finditer(rf"\b{name}\s*\([^;{{}}]*\)[^;{{}}]*\{{", code)
    return [(m.end(), closing(code, m.end() - 1, "{}")) for m in found]


def ways_offline(root: Path) -> list[str]:
    """Every use of the offline path that is not behind the question, wherever it is written."""
    out = []
    for path in sorted((root / SOURCES).rglob("*")):
        if path.suffix not in SUFFIXES:
            continue
        code = code_only(path.read_text(encoding="utf-8", errors="replace"))
        glue = path.relative_to(root / SOURCES).parts[0] not in (ENGINE, "dsp")
        for name, caller in ((OFFLINE, OFFLINE_CALLER), (OFFLINE_CALLER, ROOTS[0])):
            inside = bodies(code, caller) if glue else []
            for match in re.finditer(rf"\b{name}\b", code):
                before = code[: match.start()]
                if RETURNS_VOID.search(before):
                    continue
                if any(start < match.start() < end for start, end in inside) and (
                    name == OFFLINE or ASKED.search(before)
                ):
                    continue
                line = code.count("\n", 0, match.start()) + 1
                out.append(
                    f"{path.relative_to(root).as_posix()}:{line}: {name} is used without asking isNonRealtime()"
                )
    return out


def path_to(f: Function, parent: dict[Function, Function | None]) -> str:
    names = [f.name]
    while (up := parent[f]) is not None:
        names.append(up.name)
        f = up
    return " <- ".join(names)


def check(root: Path) -> tuple[list[str], dict[Function, Function | None]]:
    try:
        all_functions, sources = read(root)
    except Unread as unread:
        return [str(unread)], {}
    graph = reach(all_functions, sources)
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
    out += ways_offline(root)
    given = aliases(root)
    for f in graph:
        rules = (*EVERYWHERE, *given) + (
            IN_THE_GLUE if f.area == GLUE else IN_THE_ENGINE
        )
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
