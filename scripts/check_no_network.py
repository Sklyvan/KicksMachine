#!/usr/bin/env python3
"""No network access in the plugin (P5-PRV-001, D-484, D-523).

``--sources [--root DIR]``
    Every file under ``plugin/Source/`` and ``plugin/probe/`` and every preset, read as bytes, holds
    none of ``http``, ``socket``, ``curl`` (any case, no allowlist). The CMake files of ``plugin/``
    may hold them in two exact lines only, must define ``JUCE_WEB_BROWSER=0`` and
    ``JUCE_USE_CURL=0`` and name no JUCE module that talks to the network. ``cmake/`` and
    ``scripts/`` are not scanned.

``--binary PATH... [--tool PATH]... [--control]``
    A path is a binary or a bundle (``.vst3``, ``.app``), of which every binary is checked.
    The file's own magic decides which listing is read: PE ``dumpbin /imports`` (``objdump -p`` when
    dumpbin is not there), Mach-O ``otool -L`` and ``nm -u`` on
    each architecture of the file, ELF ``readelf -d -W`` and ``nm -D -u``.
    A tool given by path or name is used for its kind, and its absence is an error; the others come
    from PATH.
    ``--control`` also checks the system's own curl, which does use the network: the run fails unless
    that is refused for a library it imports, so a check that sees nothing cannot pass.

Matching rules:

- Libraries and symbols are compared as whole names. ``socketpair`` (an in-process pair that JUCE's
  Linux message loop uses) and ``XConnectionNumber`` are not ``socket`` or ``connect``. Symbol
  version suffixes and the Mach-O leading underscore are removed first.
- PE only, the string scan (ASCII and UTF-16LE), because a library loaded by name at run time has no
  import entry: a denied ``<name>.dll`` that is not the end of a longer name, or a whole string equal
  to the bare name. ``webservices`` is an ordinary word and counts with ``.dll`` only. The same scan
  covers delay loads that ``objdump`` does not list.
- Mach-O, the same idea: the path or file name of a denied framework or library as a string, or a
  whole string that is the name of a denied class.
- ``http://`` and ``https://`` strings are printed, never a violation.

Output holds file names inside the repository or base names of the binaries, never a full path.

Exit code 0 when clean, 1 for a violation, 2 when something could not be checked (missing or failing
tool, empty listing, unknown format, unreadable file, nothing to scan).
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from collections.abc import Iterator
from pathlib import Path

WORDS = ("http", "socket", "curl")
SOURCE_DIRS = (Path("plugin") / "Source", Path("plugin") / "probe")
PLUGIN_CMAKE = Path("plugin") / "CMakeLists.txt"
PRESET_DIR = Path("plugin") / "presets"
ALLOWED_BUILD_LINES = (
    'COMPANY_WEBSITE "https://github.com/Sklyvan/KicksMachine"',
    "JUCE_USE_CURL=0",
)
REQUIRED_DEFINITIONS = ("JUCE_WEB_BROWSER=0", "JUCE_USE_CURL=0")
DENIED_MODULES = ("juce_osc", "juce_analytics", "juce_product_unlocking")

WINDOWS_LIBRARIES = (
    "ws2_32",
    "wsock32",
    "mswsock",
    "wininet",
    "winhttp",
    "urlmon",
    "iphlpapi",
    "dnsapi",
    "netapi32",
    "httpapi",
    "webservices",
    "rasapi32",
    "wldap32",
)
BARE_NAMES = frozenset(WINDOWS_LIBRARIES) - {"webservices"} | {
    "libcurl",
    "libcurl-4",
    "libcurl-x64",
}
DENIED_CALLS = frozenset(
    {
        "socket",
        "connect",
        "bind",
        "listen",
        "accept",
        "accept4",
        "getaddrinfo",
        "getaddrinfo_a",
        "gethostbyname",
        "gethostbyname_r",
        "gethostbyname2",
        "gethostbyname2_r",
        "gethostbyaddr",
        "gethostbyaddr_r",
        "getnameinfo",
        "getifaddrs",
        "sendto",
        "recvfrom",
        "setsockopt",
        "CFReadStreamCreateForHTTPRequest",
        "CFStreamCreatePairWithSocketToHost",
    }
)
DENIED_OBJC = re.compile(r"^_?OBJC_(?:META)?CLASS_\$_NSURL(?:Session\w*|Connection)$")
DENIED_ELF_LIBRARY = re.compile(r"^lib(?:curl|ssl|ssh|resolv|nsl|soup|webkit|nghttp)")
DENIED_FRAMEWORKS = frozenset(
    {"cfnetwork.framework", "network.framework", "webkit.framework"}
)

PE_LIBRARY = re.compile(
    r"^(?:[ \t]*DLL Name:[ \t]*|[ \t]+)([^\s\\/:]+\.(?i:dll|drv|ocx|sys|cpl|exe))[ \t\r]*$",
    re.MULTILINE,
)
MACHO_LIBRARY = re.compile(
    r"^[ \t]+(\S.*?)(?:[ \t]+\([^()]*\))?[ \t\r]*$", re.MULTILINE
)
ELF_ENTRY = re.compile(r"^\s*0x[0-9a-fA-F]+\s+\(?\w+\)?", re.MULTILINE)
ELF_NEEDED = re.compile(r"\bNEEDED\b[^\[\n]*\[([^\]\n]+)\]")

ASCII_RUN = re.compile(rb"[\x20-\x7e]{4,}")
WIDE_RUN = re.compile(rb"(?:[\x20-\x7e]\x00){4,}")
DLL_IN_STRING = re.compile(
    r"(?<![\w.-])((?:"
    + "|".join(WINDOWS_LIBRARIES)
    + r"|[\w.+-]*curl[\w.+-]*)\.dll)(?![\w-])",
    re.IGNORECASE,
)
URL = re.compile(r"""https?://[^\s"'<>\\`]+""", re.IGNORECASE)

MACHO_THIN = {
    b"\xfe\xed\xfa\xce",
    b"\xfe\xed\xfa\xcf",
    b"\xce\xfa\xed\xfe",
    b"\xcf\xfa\xed\xfe",
}
MACHO_FAT = {
    b"\xca\xfe\xba\xbe": "big",
    b"\xca\xfe\xba\xbf": "big",
    b"\xbe\xba\xfe\xca": "little",
    b"\xbf\xba\xfe\xca": "little",
}
MACHO_ARCHITECTURES = {
    (0x01000007, 3): "x86_64",
    (0x01000007, 8): "x86_64h",
    (0x0100000C, 0): "arm64",
    (0x0100000C, 2): "arm64e",
}
MACHO_IN_STRING = re.compile(r"[\w./@+-]+\.(?:framework(?:/[\w./-]*)?|dylib)")
MACHO_CLASS_NAMES = frozenset({"NSURLSession", "NSURLConnection"})
UNIX_CURL = Path("/usr/bin/curl")
LIBRARY_SUFFIXES = (".dll", ".exe", ".vst3", ".dylib", ".so")
TOOL_KINDS = ("dumpbin", "objdump", "otool", "readelf", "nm")


class CheckError(Exception):
    """Something could not be checked (exit 2). The message holds no path."""


# Sources, build files and presets.


def walk(root: Path, directory: Path, errors: list[str]) -> Iterator[Path]:
    """Every file below, symlinks followed, each real directory once."""
    seen: set[str] = set()

    def unreadable(error: OSError) -> None:
        errors.append(f"{directory.as_posix()}: unreadable ({type(error).__name__})")

    for current, folders, files in os.walk(
        root / directory, onerror=unreadable, followlinks=True
    ):
        real = os.path.realpath(current)
        if real in seen:
            folders[:] = []
            continue
        seen.add(real)
        folders.sort()
        for name in sorted(files):
            yield Path(current) / name


def read_source(root: Path, path: Path, errors: list[str]) -> bytes | None:
    try:
        if path.is_file():  # not a broken link or a pipe
            return path.read_bytes()
        errors.append(f"{path.relative_to(root).as_posix()}: not a readable file")
    except OSError as error:
        errors.append(
            f"{path.relative_to(root).as_posix()}: unreadable ({type(error).__name__})"
        )
    return None


def word_lines(data: bytes) -> Iterator[tuple[int, list[str]]]:
    # Dropping NUL bytes lets the same search read UTF-16 text; line numbers stay.
    for number, line in enumerate(data.replace(b"\0", b"").lower().split(b"\n"), 1):
        found = [word for word in WORDS if word.encode() in line]
        if found:
            yield number, found


def check_words(root: Path, files: list[Path], errors: list[str]) -> list[str]:
    out: list[str] = []
    for path in files:
        data = read_source(root, path, errors)
        if data is None:
            continue
        where = path.relative_to(root).as_posix()
        out += [
            f"{where}:{number}: holds {', '.join(found)}"
            for number, found in word_lines(data)
        ]
    return out


def check_build_file(where: str, text: str) -> list[str]:
    out: list[str] = []
    for number, line in enumerate(text.split("\n"), 1):
        stripped = line.strip()
        code = stripped.split("#", 1)[0]
        if stripped not in ALLOWED_BUILD_LINES:
            found = [word for word in WORDS if word in stripped.lower()]
            if found:
                out.append(f"{where}:{number}: holds {', '.join(found)}")
        for module in DENIED_MODULES:
            if module in code:
                out.append(f"{where}:{number}: links {module}")
        for value in re.findall(r"\bJUCE_WEB_BROWSER=(\w*)", code):
            if value != "0":
                out.append(f"{where}:{number}: JUCE_WEB_BROWSER is not 0")
    return out


def check_sources(root: Path) -> tuple[list[str], list[str]]:
    """(violations, errors)."""
    violations: list[str] = []
    errors: list[str] = []

    for directory in SOURCE_DIRS:
        files = list(walk(root, directory, errors))
        if not files:
            errors.append(f"{directory.as_posix()}: nothing to scan")
        violations += check_words(root, files, errors)

    presets = [p for p in walk(root, PRESET_DIR, errors) if p.suffix.lower() == ".json"]
    if not presets:
        errors.append(f"{PRESET_DIR.as_posix()}: no preset to scan")
    violations += check_words(root, presets, errors)

    main_seen = False
    for path in walk(root, Path("plugin"), errors):
        if path.name != "CMakeLists.txt" and path.suffix != ".cmake":
            continue
        data = read_source(root, path, errors)
        if data is None:
            continue
        where = path.relative_to(root).as_posix()
        text = data.decode("utf-8-sig", errors="replace")
        violations += check_build_file(where, text)
        if where == PLUGIN_CMAKE.as_posix():
            main_seen = True
            code = "\n".join(line.split("#", 1)[0] for line in text.split("\n"))
            for definition in REQUIRED_DEFINITIONS:
                if not re.search(rf"(?<!\w){definition}(?!\w)", code):
                    violations.append(f"{where}: {definition} is missing")
    if not main_seen:
        errors.append(f"{PLUGIN_CMAKE.as_posix()}: missing")
    # The source folders and the build files overlap; one line per finding.
    return list(dict.fromkeys(violations)), errors


# Built binaries.


def file_format(data: bytes) -> str | None:
    if data[:4] == b"\x7fELF":
        return "ELF"
    if data[:2] == b"MZ" and len(data) >= 0x40:
        offset = int.from_bytes(data[0x3C:0x40], "little")
        return "PE" if data[offset : offset + 4] == b"PE\0\0" else None
    if data[:4] in MACHO_THIN:
        return "Mach-O"
    order = MACHO_FAT.get(data[:4])
    # A Java class file has the same magic; its next field is far larger than any architecture count.
    if order and 0 < int.from_bytes(data[4:8], order) < 30:
        return "Mach-O"
    return None


def macho_architecture(cpu: int, subtype: int) -> str:
    subtype &= 0x00FFFFFF  # the high byte holds feature flags
    return MACHO_ARCHITECTURES.get((cpu, subtype), f"cpu {cpu:#x}/{subtype}")


def macho_slices(data: bytes) -> list[tuple[str, bytes]]:
    """(architecture, thin file) of each part of a universal Mach-O file, read from its own table: by
    default the listing tools show one architecture, and LLVM's otool ignores "-arch all"."""
    order = MACHO_FAT[data[:4]]
    size = 8 if data[:4] in (b"\xca\xfe\xba\xbf", b"\xbf\xba\xfe\xca") else 4
    entry = 32 if size == 8 else 20
    count = int.from_bytes(data[4:8], order)
    table = 8 + count * entry
    if len(data) < table:
        raise CheckError("the architecture table is cut off")
    out: dict[str, bytes] = {}
    first = len(data)
    for at in range(8, table, entry):
        cpu, subtype = (
            int.from_bytes(data[at + i : at + i + 4], order) for i in (0, 4)
        )
        start, length = (
            int.from_bytes(data[at + i : at + i + size], order) for i in (8, 8 + size)
        )
        name = macho_architecture(cpu, subtype)
        part = data[start : start + length]
        if start < table or len(part) != length or part[:4] not in MACHO_THIN:
            raise CheckError(f"the part for {name} is not a whole Mach-O file")
        own = "little" if part[:1] in (b"\xce", b"\xcf") else "big"
        header = (int.from_bytes(part[i : i + 4], own) for i in (4, 8))
        if macho_architecture(*header) != name:
            raise CheckError(f"the part for {name} holds another architecture")
        if name in out:
            raise CheckError(f"the architecture {name} is there twice")
        out[name] = part
        first = min(first, start)
    # An arm64 entry can follow the counted ones (lipo -hideARM64).
    if data[table:first].strip(b"\0"):
        raise CheckError("there is data between the architecture table and the parts")
    return list(out.items())


def tool_kind(path: str) -> str | None:
    name = re.sub(r"\.(exe|cmd|bat)$", "", Path(path).name.lower())
    name = re.sub(r"-\d+$", "", name)
    return next((k for k in TOOL_KINDS if name == k or name.endswith(f"-{k}")), None)


def locate(given: dict[str, str], *candidates: tuple[str, str]) -> tuple[str, str]:
    """(kind, executable) of the first candidate (kind, program name): given paths first."""
    for kind, _ in candidates:
        if kind in given:
            found = shutil.which(given[kind])
            if found is None:
                raise CheckError(f"the given {kind} is missing")
            return kind, found
    for kind, name in candidates:
        found = shutil.which(name)
        if found:
            return kind, found
    names = " or ".join(name for _, name in candidates)
    raise CheckError(f"no {names} on the path")


def listing(kind: str, tool: str, options: list[str], binary: Path) -> str:
    try:
        done = subprocess.run(
            [tool, *options, str(binary)],
            capture_output=True,
            timeout=120,
            check=False,
            env={**os.environ, "LC_ALL": "C"},
        )
    except (OSError, subprocess.SubprocessError) as error:
        raise CheckError(f"{kind} did not run ({type(error).__name__})") from None
    if done.returncode != 0:
        raise CheckError(f"{kind} failed with exit code {done.returncode}")
    text = done.stdout.decode("utf-8", errors="replace")
    if not text.strip():
        raise CheckError(f"{kind} printed nothing")
    return text


def pe_libraries(text: str) -> list[str]:
    return PE_LIBRARY.findall(text)


def macho_libraries(text: str) -> list[str]:
    return MACHO_LIBRARY.findall(text)


def elf_libraries(text: str) -> list[str] | None:
    """None when the text has no dynamic section (a static binary, or not a readelf listing)."""
    return ELF_NEEDED.findall(text) if ELF_ENTRY.search(text) else None


def symbols(text: str, macho: bool) -> list[str]:
    """The bare names of an ``nm -u`` listing; the "file (for architecture x):" lines are skipped."""
    out = []
    for line in text.split("\n"):
        line = line.strip()
        if not line or line.endswith(":"):
            continue
        name = line.split()[-1]
        if not macho:
            name = name.split("@", 1)[0]
        elif not DENIED_OBJC.match(name):
            name = name.split("$", 1)[0].removeprefix("_")
        out.append(name)
    return out


def denied_pe_library(name: str) -> bool:
    lower = name.lower()
    return lower.rsplit(".", 1)[0] in WINDOWS_LIBRARIES or "curl" in lower


def denied_macho_library(name: str) -> bool:
    parts = name.lower().split("/")
    base = parts[-1]
    return (
        base in ("cfnetwork", "webkit")
        or base.startswith("libcurl")
        or any(part in DENIED_FRAMEWORKS for part in parts)
    )


def denied_elf_library(name: str) -> bool:
    return DENIED_ELF_LIBRARY.match(name.rsplit("/", 1)[-1].lower()) is not None


def denied_call(name: str) -> bool:
    return (
        name in DENIED_CALLS
        or name.startswith("curl_")
        or DENIED_OBJC.match(name) is not None
    )


def binary_strings(data: bytes) -> Iterator[str]:
    for match in ASCII_RUN.finditer(data):
        yield match.group().decode("ascii")
    for match in WIDE_RUN.finditer(data):
        yield match.group()[::2].decode("ascii")


def denied_names_in(strings: list[str]) -> list[str]:
    found: set[str] = set()
    for text in strings:
        lower = text.lower()
        if lower in BARE_NAMES:
            found.add(lower)
        if ".dll" in lower:
            found.update(DLL_IN_STRING.findall(lower))
    return sorted(found)


def denied_macho_names_in(strings: list[str]) -> list[str]:
    found: set[str] = set()
    for text in strings:
        if text in MACHO_CLASS_NAMES:
            found.add(text)
        if ".framework" in text or ".dylib" in text:
            found.update(
                name.rstrip("/").rsplit("/", 1)[-1]
                for name in MACHO_IN_STRING.findall(text)
                if denied_macho_library(name)
            )
    return sorted(found)


def urls_in(strings: list[str]) -> list[str]:
    found: set[str] = set()
    for text in strings:
        if "://" in text:
            found.update(url[:200] for url in URL.findall(text))
    return sorted(found)


def binaries_of(path: Path) -> list[tuple[str, Path]]:
    """(label, file) of a binary, or of every binary in a bundle. A file that should be a binary, by
    its folder or its suffix, is returned even when its format is unknown: the check then fails."""
    contents = path / "Contents"
    if not contents.is_dir():
        return [(path.name, path)]
    out = []
    try:
        for file in sorted(p for p in contents.rglob("*") if p.is_file()):
            folder = file.relative_to(contents).parts[0].lower()
            if (
                folder == "macos"
                or folder.endswith(("-win", "-linux"))
                or file.suffix.lower() in LIBRARY_SUFFIXES
                or file_format(file.read_bytes()) is not None
            ):
                out.append((f"{path.name}/{file.name}", file))
    except OSError as error:
        raise CheckError(f"unreadable ({type(error).__name__})") from None
    if not out:
        raise CheckError("the bundle holds no binary")
    return out


def control_binary() -> tuple[Path, str]:
    """(the system's own curl, the start of the network library it must be refused for)."""
    if sys.platform == "win32":
        root = os.environ.get("SystemRoot")
        if not root:
            raise CheckError("SystemRoot is not set")
        return Path(root) / "System32" / "curl.exe", "WS2_32.dll"
    return UNIX_CURL, "libcurl"


def check_control(given: dict[str, str]) -> list[str]:
    """Violations: the control was not refused. Prints why it was, when it was."""
    path, library = control_binary()
    _, found = check_binary(path.name, path, given)
    wanted = f"{path.name}: imports the library {library}".lower()
    reasons = [line for line in found if line.lower().startswith(wanted)]
    data = path.read_bytes()
    archs = [a for a, _ in macho_slices(data)] if data[:4] in MACHO_FAT else [""]
    if not all(any(r.endswith(f"({a})") or not a for r in reasons) for a in archs):
        return [
            f"control: {path.name} was not refused for {library}: the check is blind"
        ]
    print(f"control: {reasons[0]} (refused, as it must be)")
    return []


def macho_imports(path: Path, given: dict[str, str]) -> tuple[list[str], list[str]]:
    """(libraries, calls) of a Mach-O file with one architecture."""
    kind, tool = locate(given, ("otool", "otool"), ("otool", "llvm-otool"))
    libraries = macho_libraries(listing(kind, tool, ["-L"], path))
    if not libraries:
        raise CheckError("no library was recognised in the otool listing")
    kind, tool = locate(given, ("nm", "nm"), ("nm", "llvm-nm"))
    calls = symbols(listing(kind, tool, ["-u"], path), True)
    if not calls:
        raise CheckError("no symbol was recognised in the nm listing")
    return libraries, calls


def check_universal(
    label: str, path: Path, data: bytes, given: dict[str, str]
) -> tuple[list[str], list[str]]:
    """The import half of ``check_binary`` for a universal file: each part on its own."""
    report: list[str] = []
    violations: list[str] = []
    with tempfile.TemporaryDirectory() as folder:
        for number, (arch, part) in enumerate(macho_slices(data)):
            file = Path(folder) / str(number) / path.name
            try:
                file.parent.mkdir()
                file.write_bytes(part)
            except OSError as error:
                raise CheckError(
                    f"a part was not written ({type(error).__name__})"
                ) from None
            try:
                libraries, calls = macho_imports(file, given)
            except CheckError as error:
                raise CheckError(f"{error} ({arch})") from None
            base = dict.fromkeys(name.rsplit("/", 1)[-1] for name in libraries)
            report.append(f"{label} (Mach-O, {arch}) libraries: {', '.join(base)}")
            violations += [
                f"{label}: imports the library {name.rsplit('/', 1)[-1]} ({arch})"
                for name in libraries
                if denied_macho_library(name)
            ]
            violations += [
                f"{label}: imports the call {name} ({arch})"
                for name in calls
                if denied_call(name)
            ]
    return report, violations


def check_binary(
    label: str, path: Path, given: dict[str, str]
) -> tuple[list[str], list[str]]:
    """(report lines, violations) of one binary; CheckError when it cannot be checked."""
    try:
        data = path.read_bytes()
    except OSError as error:
        raise CheckError(f"unreadable ({type(error).__name__})") from None
    form = file_format(data)
    if form is None:
        raise CheckError("unknown file format")

    calls: list[str] = []
    if data[:4] in MACHO_FAT:
        report, violations = check_universal(label, path, data, given)
        libraries, denied = [], []
    elif form == "PE":
        kind, tool = locate(
            given,
            ("dumpbin", "dumpbin"),
            ("objdump", "llvm-objdump"),
            ("objdump", "objdump"),
        )
        options = ["/nologo", "/imports"] if kind == "dumpbin" else ["-p"]
        libraries = pe_libraries(listing(kind, tool, options, path))
        if not libraries:
            raise CheckError(f"no import was recognised in the {kind} listing")
        denied = [n for n in libraries if denied_pe_library(n)]
    elif form == "ELF":
        kind, tool = locate(given, ("readelf", "readelf"), ("readelf", "llvm-readelf"))
        found = elf_libraries(listing(kind, tool, ["-d", "-W"], path))
        if found is None:
            raise CheckError("no dynamic section in the readelf listing")
        libraries = found
        denied = [n for n in libraries if denied_elf_library(n)]
        kind, tool = locate(given, ("nm", "nm"), ("nm", "llvm-nm"))
        calls = symbols(listing(kind, tool, ["-D", "-u"], path), False)
        if not calls:
            raise CheckError("no symbol was recognised in the nm listing")
    else:
        libraries, calls = macho_imports(path, given)
        denied = [n for n in libraries if denied_macho_library(n)]

    strings = list(binary_strings(data))
    if data[:4] not in MACHO_FAT:
        base = [name.replace("\\", "/").rsplit("/", 1)[-1] for name in libraries]
        report = [f"{label} ({form}) libraries: {', '.join(dict.fromkeys(base))}"]
        violations = []
    report += [f"{label}: url (report only): {url}" for url in urls_in(strings)]

    violations += [
        f"{label}: imports the library {name.rsplit('/', 1)[-1]}" for name in denied
    ]
    violations += [
        f"{label}: imports the call {name}" for name in calls if denied_call(name)
    ]
    if form != "ELF":
        names = denied_names_in if form == "PE" else denied_macho_names_in
        violations += [f"{label}: holds the name {name}" for name in names(strings)]
    return report, list(dict.fromkeys(violations))


def check_binaries(
    files: list[Path], tools: list[str], control: bool = False
) -> tuple[list[str], list[str]]:
    """(violations, errors); prints the report lines."""
    violations: list[str] = []
    errors: list[str] = []
    given: dict[str, str] = {}
    for tool in tools:
        kind = tool_kind(tool)
        if kind is None:
            name = Path(tool).name
            errors.append(f"--tool {name}: not one of {', '.join(TOOL_KINDS)}")
        else:
            given.setdefault(kind, tool)
    targets: list[tuple[str, Path]] = []
    for path in files:
        try:
            targets += binaries_of(path)
        except CheckError as error:
            errors.append(f"{path.name}: {error}")
    for label, path in targets:
        try:
            report, found = check_binary(label, path, given)
        except CheckError as error:
            errors.append(f"{label}: {error}")
            continue
        for line in report:
            print(line)
        violations += found
    if control:
        try:
            violations += check_control(given)
        except CheckError as error:
            errors.append(f"control: {error}")
    return violations, errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--sources", action="store_true")
    mode.add_argument("--binary", nargs="+", action="extend", type=Path)
    parser.add_argument("--tool", action="append", default=[])
    parser.add_argument("--control", action="store_true")
    parser.add_argument(
        "--root", type=Path, default=Path(__file__).resolve().parents[1]
    )
    args = parser.parse_args(argv)
    if args.control and not args.binary:
        parser.error("--control goes with --binary")

    if args.sources:
        violations, errors = check_sources(args.root)
        what = "sources"
    else:
        violations, errors = check_binaries(args.binary, args.tool, args.control)
        what = f"{len(args.binary)} binaries"

    for line in violations + errors:
        print(line)
    if errors:
        print(f"no-network check could NOT run: {len(errors)} error(s)")
        return 2
    if violations:
        print(f"no-network check FAILED: {len(violations)} violation(s)")
        return 1
    print(f"no-network check passed ({what})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
