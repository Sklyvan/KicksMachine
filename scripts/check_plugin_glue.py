#!/usr/bin/env python3
"""The JUCE glue only converts and copies (P5-PLG-001, P5-PLG-002 rows 2 and 9).

Checks every source file under ``plugin/Source/plugin/`` and ``plugin/CMakeLists.txt``:

- no ``dsp/`` header, and no ``engine/`` header outside the allowlist;
- the engine is reached through ``engine/KickEngine.h``;
- no ``std::sin``, ``cos``, ``tanh``, ``exp``, ``pow``, ``log`` or ``sqrt``, no ``juce::dsp``, no
  ``process(float*`` function;
- ``processBlock`` flushes denormals, holds no container that can grow and copies no MIDI message
  (``juce::MidiMessage`` allocates for messages over 8 bytes);
- the play head is read in one place, and note-ons carry their velocity and sample offset;
- the latency is reported to the host in one place, inside ``prepareToPlay`` (P5-PLG-003 row 7);
- with ``engine/PresetLoader.h`` included, loads and blocks go through the loader: no ``.publish(``
  and no ``engine_.processBlock(`` in the glue (D-520);
- with ``engine/RenderPool.h`` or ``engine/InstanceRenderThread.h`` included, the ``PooledExecutor`` or
  the thread is declared above the engine that uses it, in the same file, and ``releaseResources()`` releases the engine (D-538);
- nothing in a ``processBlock`` body calls the window or the message thread (P5-PAR-004 row 9);
- nobody listens to a host parameter, JUCE's own attachments included: JUCE's VST3 wrapper calls the
  listeners on the audio thread when the host automates (D-580). ``km_automation_host`` measures it;
- the plugin does not link ``juce_dsp``;
- only the window's own files (``WINDOW_FILES``) know the window (P5-PLG-006): every other glue file
  reaches none of their headers, not even through another header, nothing in ``plugin/Source/ui/`` and
  no JUCE GUI module header,
  has none of the names of ``WINDOW_NAME`` (their classes, JUCE's window classes, what starts the message
  thread or waits for it), and the audio callbacks are not in a window file. It is a list of names, so an
  unusual one can pass; ``km_plugin_probe --no-editor`` looks at run time.

Usage
-----
    python scripts/check_plugin_glue.py [--root DIR]     # default: the repository

Exit code 0 when clean; 1 with one line per violation otherwise.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

GLUE_DIR = Path("plugin") / "Source" / "plugin"
PLUGIN_CMAKE = Path("plugin") / "CMakeLists.txt"
SUFFIXES = {".h", ".hpp", ".cpp", ".cc", ".mm", ".inl"}
ENGINE_ALLOWED = {
    "KickEngine.h",
    "InstanceRenderThread.h",
    "RenderPool.h",
    "HostParams.h",
    "HostPoints.h",
    "ParamRegistry.h",
    "Preset.h",
    "Session.h",
    "SessionController.h",
    "PresetCatalog.h",
    "Favourites.h",
    "BundledPresets.h",
    "PresetLoader.h",
}

COMMENT_OR_LITERAL = re.compile(
    r"""//[^\n]*|/\*.*?\*/|R"([^()\s]*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|(?<![0-9A-Za-z])'(?:\\.|[^'\\\n])+'""",
    re.DOTALL,
)
INCLUDE = re.compile(
    r'^[ \t]*#[ \t]*(?:include|import)[ \t]*[<"]([^>"]+)[>"]', re.MULTILINE
)
INCLUDE_BY_MACRO = re.compile(r"^[ \t]*#[ \t]*(?:include|import)[ \t]+\w", re.MULTILINE)
MATH = re.compile(
    r"(?:\bstd::|(?<![\w:])::|(?<![\w.:>]))(sin|cos|tanh|exp|pow|log|sqrt)f?\s*\("
)
JUCE_DSP = re.compile(r"\bjuce\s*::\s*dsp\b")
PROCESS_FLOAT = re.compile(r"\bprocess\s*\(\s*(?:const\s+)?float\s*\*")
EXECUTOR_HEADERS = {"InstanceRenderThread.h", "RenderPool.h"}
THREAD_THEN_ENGINE = re.compile(
    r"\b(?:InstanceRenderThread|PooledExecutor)\s+\w+\s*[;{].*?\bKickEngine\s+\w+\s*[;{(]",
    re.DOTALL,
)
ENGINE_MEMBER = re.compile(r"\bKickEngine\s+\w+\s*[;{(]")
RELEASES = re.compile(
    r"\breleaseResources\s*\(\s*\)[^;{}]*\{[^}]*(?:\.|->)\s*release\s*\(\s*\)"
)
PROCESS_BLOCK = re.compile(r"\bprocessBlock\s*\(([^;{}()]*)\)[^;{}()]*\{")
# What processBlock() hands its block to (P4-CCH-009): the same rules, but for the flush of denormals.
BLOCK_PARTS = re.compile(
    r"\b(?:playLive|playOffline|readInput|copyToAllChannels)\s*\(([^;{}()]*)\)[^;{}()]*\{"
)
PREPARE = re.compile(r"\bprepareToPlay\s*\(([^;{}()]*)\)[^;{}()]*\{")
GROWS = re.compile(
    r"\bstd::(?:vector|string|deque|list|map|set|unordered_\w+|function)\b"
    r"|\bjuce::(?:String|Array|OwnedArray|StringArray|MidiBuffer|MidiMessage|AudioBuffer|HeapBlock|MemoryBlock|var|DynamicObject)\b"
    r"|\b(?:push_back|emplace_back|push_front|emplace|insert|resize|reserve|append|assign|addEvent)\s*\("
    r"|\bnew\b|\bmake_(?:unique|shared)\b|\b(?:malloc|calloc|realloc)\s*\("
)
AUDIO_CALLBACK = re.compile(r"\bprocessBlock(?:Bypassed)?\s*\(([^;{}()]*)\)[^;{}()]*\{")
UI_CALL = re.compile(
    r"\b(?:repaint|triggerAsyncUpdate|startTimer(?:Hz)?|callAsync|MessageManager|"
    r"sendChangeMessage)\b"
)
# The files the window is made of, by stem. A new one is added here on purpose.
WINDOW_FILES = {"PluginEditor", "ParameterBinding"}
WINDOW_STEMS = {name.lower() for name in WINDOW_FILES}  # Windows and macOS ignore case
# Theme, drawing and view state (P7-UI-001): all of plugin/Source/ui/ belongs to the window.
UI_FOLDER = re.compile(r"(?:^|/)ui/", re.IGNORECASE)
GUI_HEADER = re.compile(
    r"(?:^|/)juce_(?:gui_\w+|audio_utils|opengl|animation|graphics)(?:/|\.h|$)|(?:^|/)JuceHeader\.h$",
    re.IGNORECASE,
)
# AudioProcessorEditor stays allowed: createEditor() returns a pointer to one.
WINDOW_NAME = re.compile(
    r"\bKicksMachineEditor\b|\bParameterBinding\b|\busing\s+namespace\s+juce\b"
    r"|\bnamespace\s+\w+\s*=\s*(?:::\s*)?juce\b|\bgetActiveEditor\b|\bcreateEditorIfNeeded\b"
    r"|\binitialiseJuce_GUI\b|\brunDispatchLoop\w*"
    r"|\bjuce\s*::\s*(?:\w*Component|Label|Slider|ComboBox|\w*Button|PopupMenu|TextEditor|Viewport"
    r"|ListBox|TreeView|LookAndFeel\w*|Desktop|Displays?|\w*Window|\w*Browser|FileChooser|SplashScreen"
    r"|Font\w*|Typeface\w*|Graphics\w*|Image\w*|Drawable\w*|Path|Timer|VBlankAttachment|MouseCursor"
    r"|MouseEvent|ProgressBar|Toolbar\w*|OpenGL\w*|NativeMessageBox|ComponentPeer|MultiTimer"
    r"|SystemClipboard|ScopedJuceInitialiser_GUI|ModalComponentManager|GenericAudioProcessorEditor|MessageManagerLock|WaitableEvent)\b"
    r"|\bnew\s+(?:\w+\s*::\s*)*\w*Editor\b"
    r"|\bMessageManager\s*::\s*(?:getInstance|callSync|Lock)\b|\bcallFunctionOnMessageThread\b"
)
LISTENS = re.compile(
    r"\b\w*ParameterAttachment\b|\b(?:Slider|ComboBox|Button)Attachment\b"
    r"|\b(?:AudioProcessorParameter|AudioProcessorValueTreeState)\s*::\s*Listener\b"
    r"|\bAudioProcessorListener\b|\baddParameterListener\b|\bparameterValueChanged\b"
    r"|\baddListener\b|\bGenericAudioProcessorEditor\b"
)
# What goes round engine/PresetLoader.h when the glue has one.
PAST_THE_LOADER = re.compile(
    r"(?:\.|->)\s*publish\s*\(|\bengine_\s*(?:\.|->)\s*processBlock\s*\("
)
MIDI_COPY = re.compile(r"\bgetMessage\s*\(")
VELOCITY = re.compile(
    r"\bgetVelocity\b|\bgetRawData\b|\bdata\s*\[\s*2\s*\]|(?:\.|->)\s*data\b(?!\s*\()"
)


def code_only(text: str, keep_strings: bool = False) -> str:
    """The text without comments (and without literals), line numbers kept."""

    def blank(match: re.Match[str]) -> str:
        token = match.group(0)
        if keep_strings and not token.startswith("/"):
            return token
        return re.sub(r"[^\n]", " ", token)

    return COMMENT_OR_LITERAL.sub(blank, text)


def line_of(text: str, position: int) -> int:
    return text.count("\n", 0, position) + 1


def function_bodies(code: str, pattern: re.Pattern[str]) -> list[tuple[int, str, str]]:
    """(start of the body, parameter list, body) for every definition the pattern finds."""
    found = []
    for match in pattern.finditer(code):
        depth = 1
        end = match.end()
        while end < len(code) and depth:
            depth += {"{": 1, "}": -1}.get(code[end], 0)
            end += 1
        found.append((match.end(), match.group(1), code[match.end() : end - 1]))
    return found


def glue_files(root: Path) -> list[Path]:
    directory = root / GLUE_DIR
    if not directory.is_dir():
        return []
    return sorted(p for p in directory.rglob("*") if p.suffix in SUFFIXES)


def window_reached(root: Path, start: Path) -> list[str]:
    """How ``start`` gets at the window: chains of quoted includes, read inside plugin/Source."""
    source = root / "plugin" / "Source"
    found: list[str] = []
    seen = {start.resolve()}
    waiting = [(start, start.name)]
    while waiting:
        path, chain = waiting.pop()
        text = code_only(
            path.read_text(encoding="utf-8", errors="replace"), keep_strings=True
        )
        for match in INCLUDE.finditer(text):
            header = match.group(1).replace("\\", "/")
            step = f"{chain} > {header}"
            target = next(
                (p for p in (path.parent / header, source / header) if p.is_file()),
                None,
            )
            if (
                GUI_HEADER.search(header)
                or UI_FOLDER.search(header)
                or Path(header).stem.lower() in WINDOW_STEMS
            ):
                found.append(step)
            elif target is not None and target.resolve() not in seen:
                seen.add(target.resolve())
                waiting.append((target, step))
    return found


def check(root: Path) -> list[str]:
    files = glue_files(root)
    if not files:
        return [f"{GLUE_DIR.as_posix()}: no glue sources found, nothing was checked"]
    violations: list[str] = []
    includes_engine = False
    block_definitions = 0
    play_head_reads = 0
    offset_seen = velocity_seen = latency_seen = latency_in_prepare = False
    latency_calls = 0
    uses_loader = False
    uses_thread = thread_above = releases = False
    past_loader: list[str] = []

    for path in files:
        where = path.relative_to(root).as_posix()
        text = path.read_text(encoding="utf-8", errors="replace")
        with_strings = code_only(text, keep_strings=True)
        code = code_only(text)

        def report(
            position: int, message: str, where: str = where, code: str = code
        ) -> None:
            violations.append(f"{where}:{line_of(code, position)}: {message}")

        for match in INCLUDE.finditer(with_strings):
            header = match.group(1).replace("\\", "/")
            parts = header.split("/")[:-1]
            name = header.rsplit("/", 1)[-1]
            line = line_of(with_strings, match.start())
            if "dsp" in parts or header.startswith("juce_dsp"):
                violations.append(f"{where}:{line}: includes a DSP header ({header})")
            elif "engine" in parts and name not in ENGINE_ALLOWED:
                violations.append(
                    f"{where}:{line}: includes {header}, outside the engine allowlist"
                )
            if "engine" in parts and name == "KickEngine.h":
                includes_engine = True
            if "engine" in parts and name == "PresetLoader.h":
                uses_loader = True
            if "engine" in parts and name in EXECUTOR_HEADERS:
                uses_thread = True
        ordered = THREAD_THEN_ENGINE.search(code)
        if ordered is not None and not ENGINE_MEMBER.search(code[: ordered.start()]):
            thread_above = True
        releases = releases or RELEASES.search(code) is not None
        for match in MATH.finditer(code):
            report(match.start(), f"signal math in the glue ({match.group(1)})")
        for match in JUCE_DSP.finditer(code):
            report(match.start(), "names juce::dsp")
        for match in PROCESS_FLOAT.finditer(code):
            report(match.start(), "declares a process(float* function")

        if path.stem in WINDOW_FILES:
            for start, _, _ in function_bodies(code, AUDIO_CALLBACK):
                report(start, "an audio callback in a file of the window")
        else:
            violations.extend(
                f"{where}: knows the window ({chain})"
                for chain in window_reached(root, path)
            )
            for match in INCLUDE_BY_MACRO.finditer(code):
                report(match.start(), "knows the window, maybe: an include by macro")
            for match in WINDOW_NAME.finditer(code):
                report(
                    match.start(),
                    f"names the window or the message thread ({' '.join(match.group(0).split())})",
                )

        past_loader += [
            f"{where}:{line_of(code, match.start())}: goes past the PresetLoader "
            f"({match.group(0).rstrip('( ')})"
            for match in PAST_THE_LOADER.finditer(code)
        ]
        parts = function_bodies(code, BLOCK_PARTS)
        for start, _, body in function_bodies(code, AUDIO_CALLBACK) + parts:
            for match in UI_CALL.finditer(body):
                report(
                    start + match.start(),
                    f"processBlock calls the message thread or the window ({match.group(0)})",
                )

        for match in LISTENS.finditer(code):
            report(
                match.start(),
                f"{match.group(0)}: a parameter listener runs on the audio thread; use ParameterBinding",
            )

        play_head_reads += len(re.findall(r"\bgetPlayHead\s*\(", code))
        offset_seen = offset_seen or "samplePosition" in code
        latency_seen = latency_seen or "setLatencySamples" in code
        latency_calls += len(re.findall(r"\bsetLatencySamples\s*\(", code))
        for _, _, body in function_bodies(code, PREPARE):
            latency_in_prepare = latency_in_prepare or "setLatencySamples" in body
        velocity_seen = velocity_seen or VELOCITY.search(code) is not None

        blocks = [
            found
            for found in function_bodies(code, PROCESS_BLOCK)
            if "MidiBuffer" in found[1]
        ]
        block_definitions += len(blocks)
        for start, _, body in blocks:
            if "ScopedNoDenormals" not in body:
                report(start, "processBlock has no ScopedNoDenormals")
        for start, _, body in blocks + parts:
            if "setLatencySamples" in body:
                report(start, "processBlock changes the reported latency")
            for match in GROWS.finditer(body):
                report(
                    start + match.start(),
                    f"processBlock can allocate ({match.group(0).strip()})",
                )
            for match in MIDI_COPY.finditer(body):
                report(
                    start + match.start(),
                    "processBlock copies a MidiMessage (allocates for sysex); read the raw bytes",
                )

    if uses_loader:
        violations += past_loader
    glue = GLUE_DIR.as_posix()
    if uses_thread and not thread_above:
        violations.append(
            f"{glue}: what renders in the background is not declared above its KickEngine"
        )
    if uses_thread and not releases:
        violations.append(f"{glue}: releaseResources() does not release the engine")
    if not includes_engine:
        violations.append(f"{glue}: the glue does not use engine/KickEngine.h")
    if block_definitions == 0:
        violations.append(f"{glue}: no processBlock definition found")
    if play_head_reads != 1:
        violations.append(
            f"{glue}: the play head must be read in one place, found {play_head_reads}"
        )
    if latency_calls > 1:
        violations.append(
            f"{glue}: setLatencySamples is called {latency_calls} times, it must be once (P5-PLG-003)"
        )
    elif latency_calls == 1 and not latency_in_prepare:
        violations.append(
            f"{glue}: setLatencySamples is called outside prepareToPlay (P5-PLG-003)"
        )
    if not latency_seen:
        violations.append(f"{glue}: the latency is never reported to the host")
    if not offset_seen:
        violations.append(f"{glue}: note-ons do not carry their sample offset")
    if not velocity_seen:
        violations.append(f"{glue}: note-ons do not carry their velocity")

    cmake = root / PLUGIN_CMAKE
    if not cmake.is_file():
        violations.append(f"{PLUGIN_CMAKE.as_posix()}: missing")
    else:
        for number, line in enumerate(
            cmake.read_text(encoding="utf-8", errors="replace").splitlines(), start=1
        ):
            if "juce_dsp" in line.split("#", 1)[0]:
                violations.append(
                    f"{PLUGIN_CMAKE.as_posix()}:{number}: the plugin links juce_dsp"
                )
    return violations


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument(
        "--root", type=Path, default=Path(__file__).resolve().parents[1]
    )
    args = parser.parse_args(argv)
    violations = check(args.root)
    for violation in violations:
        print(violation)
    if violations:
        print(f"plugin glue check FAILED: {len(violations)} violation(s)")
        return 1
    print("plugin glue check passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
