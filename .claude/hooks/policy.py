#!/usr/bin/env python3
"""Claude Code policy hooks for KicksMachine (BRIEF 13.5).

Modes (first argument), hook JSON on stdin:
  pre-edit   PreToolUse for Edit|Write|MultiEdit|NotebookEdit
  pre-bash   PreToolUse for Bash|PowerShell
  post-edit  PostToolUse for Edit|Write|MultiEdit (formatting, never blocks)
  stop       Stop / SubagentStop (change-aware fast checks, capped consecutive blocks)

Exit code 2 blocks the action and feeds stderr back to the agent. Exit 0 allows.
"""

from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

REPO = Path(os.environ.get("CLAUDE_PROJECT_DIR") or Path(__file__).resolve().parents[2])
PRIVATE = REPO / "data" / "private"
EM_DASH = "—"
RULE_FILES = {
    "docs/BRIEF.md",
    "scripts/privacy_scan.py",
    "tests/scripts/test_privacy_scan.py",
    "tests/scripts/test_policy_hook.py",
    ".claude/hooks/policy.py",
    ".claude/agents/privacy-auditor.md",
}
ATTRIBUTION_RES = (
    re.compile(
        r"co-authored-by:.*(claude|anthropic|openai|copilot|gpt)", re.IGNORECASE
    ),
    re.compile(
        r"generated (with|by) \[?(claude|chatgpt|copilot|an? ai)", re.IGNORECASE
    ),
)
MAX_STOP_BLOCKS = 3


def block(reason: str) -> None:
    sys.stderr.write(f"POLICY BLOCK: {reason}\n")
    sys.exit(2)


def norm(text: str) -> str:
    return text.replace("\\", "/").lower()


def library_root() -> str | None:
    env = os.environ.get("KICKLAB_LIBRARY_ROOT", "").strip()
    if env:
        return env
    cfg = PRIVATE / "library_root.txt"
    if cfg.is_file():
        return cfg.read_text(encoding="utf-8").strip() or None
    return None


def inside_library(path_str: str, root: str) -> bool:
    """True when path_str is inside the library root. Checks the path as written and as
    resolved: on POSIX a Windows drive path does not resolve to itself (it becomes relative)."""
    prefix = norm(root).rstrip("/") + "/"
    candidates = (norm(path_str), norm(str(Path(path_str).resolve())))
    return any(c.startswith(prefix) for c in candidates)


def rel_path(path_str: str) -> str | None:
    """Repo-relative POSIX path, or None when outside the repo."""
    try:
        return Path(path_str).resolve().relative_to(REPO.resolve()).as_posix()
    except ValueError:
        return None


def agent_of(payload: dict) -> str:
    return str(payload.get("agent_type") or "orchestrator")


def check_content(text: str, rel: str | None) -> None:
    if rel in RULE_FILES:
        return
    if EM_DASH in text:
        block(
            "content contains the em dash character (U+2014). Use commas, colons or 'to'."
        )
    for regex in ATTRIBUTION_RES:
        if regex.search(text):
            block(
                "content contains an AI attribution line. Attribution is forbidden (BRIEF 0.7)."
            )
    root = library_root()
    if (
        root
        and norm(root) in norm(text)
        and rel is not None
        and not rel.startswith(("data/private/", "docs/private/"))
    ):
        block("content contains the private library root; it must never be committed.")


def new_content_for(tool: str, ti: dict, path: Path) -> str | None:
    """Best-effort reconstruction of the file content after the edit."""
    if tool == "Write":
        return ti.get("content", "")
    try:
        current = path.read_text(encoding="utf-8")
    except OSError:
        current = ""
    edits = ti.get("edits") if tool == "MultiEdit" else [ti]
    for e in edits or []:
        old, new = e.get("old_string", ""), e.get("new_string", "")
        if e.get("replace_all"):
            current = current.replace(old, new)
        else:
            current = current.replace(old, new, 1)
    return current


def check_feature_list(before_text: str, after_text: str, agent: str) -> None:
    try:
        before = (
            {f["id"]: f for f in json.loads(before_text)["features"]}
            if before_text
            else {}
        )
        after = {f["id"]: f for f in json.loads(after_text)["features"]}
    except (ValueError, KeyError, TypeError):
        block("feature_list.json must stay valid JSON with a 'features' list.")
        return
    missing = set(before) - set(after)
    if missing:
        block(f"features may never be deleted: {sorted(missing)[:5]}")
    for fid, old in before.items():
        new = after[fid]
        if old.get("passes") != new.get("passes") and agent != "evaluator":
            block(
                f"only the evaluator agent may change 'passes' ({fid}); current agent: {agent}"
            )
        old_tests = old.get("acceptance_tests", [])
        new_tests = new.get("acceptance_tests", [])
        if new_tests[: len(old_tests)] != old_tests or old.get(
            "description"
        ) != new.get("description"):
            block(
                f"acceptance text of {fid} may not be weakened or rewritten; add a new feature instead"
            )
    for fid, new in after.items():
        if fid not in before and new.get("passes") and agent != "evaluator":
            block(f"new feature {fid} must start with passes: false")


def pre_edit(payload: dict) -> None:
    tool = payload.get("tool_name", "")
    ti = payload.get("tool_input", {}) or {}
    path_str = ti.get("file_path") or ti.get("notebook_path") or ""
    if not path_str:
        return
    agent = agent_of(payload)
    root = library_root()
    if root and inside_library(path_str, root):
        block("the reference library is read-only (BRIEF 0.2).")
    rel = rel_path(path_str)
    if rel is None:
        # Writes outside the repo: allow only Claude Code's own scratch/memory areas.
        allowed = ("/.claude/", "/appdata/local/temp/")
        if not any(a in norm(path_str) for a in allowed):
            block("writes outside the repository are not allowed.")
        return
    path = REPO / rel
    if rel.startswith("tests/golden/") and path.exists() and agent != "evaluator":
        block(
            "existing golden files and tolerances are protected; only the evaluator may change them."
        )
    if rel.startswith(".github/workflows/") and agent not in {
        "ci-release-engineer",
        "orchestrator-bootstrap",
    }:
        block("workflow edits are reserved for the ci-release-engineer agent.")
    after = new_content_for(tool, ti, path)
    if after is None:
        return
    check_content(after if tool == "Write" else "\n".join(_inserted(ti, tool)), rel)
    if rel == "feature_list.json":
        before = path.read_text(encoding="utf-8") if path.exists() else ""
        check_feature_list(before, after, agent)


def _inserted(ti: dict, tool: str) -> list[str]:
    if tool == "MultiEdit":
        return [e.get("new_string", "") for e in ti.get("edits", [])]
    return [ti.get("new_string", "") or ti.get("content", "")]


WRITE_VERBS = re.compile(
    r"\b(rm|del|erase|rmdir|mv|move|ren|rename|cp|copy|xcopy|robocopy|tee|touch|truncate|sed\s+-i|"
    r"remove-item|move-item|rename-item|copy-item|set-content|add-content|out-file|new-item|clear-content|"
    r"ffmpeg|sox)\b|>",
    re.IGNORECASE,
)
SKIP_FLAGS = re.compile(
    r"(ctest\b[^\n]*(\s-E\s|--exclude-regex)|pytest\b[^\n]*(\s-k\s+[\"']?not\b|--deselect|-p\s+no:)|"
    r"--gtest_filter=-|\[!mayfail\]|\[\.\]|KM_SKIP_TESTS)",
    re.IGNORECASE,
)


# Golden protection in the shell (D-286): a command that names tests/golden and writes. The edit tools
# are covered by pre_edit; this closes the shell route. Reads and test runs (including "2>&1" and a
# redirection into another folder) stay allowed; a write verb anywhere in a command that names the
# folder is blocked, so "cp tests/golden/a.json x" is an accepted false positive (use the Read tool).
GOLDEN_PATH = re.compile(r"(?<![a-z0-9_.-])tests/+(?:\./+)*golden(?![a-z0-9_-])")
GOLDEN_WRITE_VERBS = re.compile(
    r"\b(rm|del|erase|rmdir|rd|mv|move|ren|rename|cp|copy|xcopy|robocopy|tee|touch|truncate|install|ln|"
    r"dd|patch|chmod|attrib|icacls|unlink|shred|sed\s+-i|perl\s+-[a-z]*i|"
    r"remove-item|move-item|rename-item|copy-item|set-content|add-content|out-file|new-item|clear-content|"
    r"set-itemproperty|export-csv|export-clixml|"
    r"writealltext|writeallbytes|writealllines|appendalltext|write_text|write_bytes|shutil|"
    r"os\.(?:remove|rename|replace|unlink|rmdir|makedirs|mkdir)|"
    # Downloaders and archive extractors that take an output path, PowerShell aliases, cmake -E.
    r"curl|wget|invoke-webrequest|iwr|tar|unzip|7z|expand-archive|sc|ac|ni|ri|mi|cpi|rni|cmake\s+-e|"
    # Git commands that rewrite the tree, also after global options such as "git -C . checkout".
    r"git(?:\s+(?:-[cC]\s+\S+|--\S+))*\s+"
    r"(?:checkout|restore|rm|mv|reset|clean|stash|apply|am|cherry-pick|revert|merge|pull|switch))\b"
    r"|\bopen\s*\(",
    re.IGNORECASE,
)
# A redirection operator and its target: >, >>, 1>, 2>, *>, but not a stream merge like 2>&1.
REDIRECT_TARGET = re.compile(r"(?:\d|\*)?>>?(?!&)\s*([^\s|;&<>]+)")
# A directory change into tests/ or tests/golden makes a relative `golden/...` or a bare file name a
# golden path, so `cd tests/golden && echo x > a.json` and `cd tests && cp a golden/a.json` count too.
CHANGE_DIR = re.compile(
    r"(?:^|[;&|(]\s*|\s)(?:cd|pushd|chdir|set-location|sl|push-location)\s+['\"]?([^\s;&|'\")]+)"
)


def _cd_targets(text: str) -> list[str]:
    return [t.rstrip("/") for t in CHANGE_DIR.findall(text)]


RELATIVE_GOLDEN = re.compile(r"(?<![a-z0-9_.-])(?:\./+)?golden(?:/|$|(?![a-z0-9_.-]))")
NULL_SINKS = {"/dev/null", "$null", "nul"}


def golden_shell_write(cmd: str) -> bool:
    """True when `cmd` names tests/golden (either slash; any case on Windows) and writes."""
    text = cmd.replace("\\", "/")
    if os.name == "nt":
        text = text.lower()
    targets = _cd_targets(text)
    redirects = [t for t in REDIRECT_TARGET.findall(text) if t not in NULL_SINKS]
    writes = bool(GOLDEN_WRITE_VERBS.search(text))
    # Inside tests/golden every file name is a golden path: any write or redirect counts.
    in_golden = any(
        GOLDEN_PATH.search(t) or t in ("golden", "./golden") for t in targets
    )
    if in_golden and (writes or redirects):
        return True
    # Inside tests/, a relative golden/... is a golden path.
    in_tests = any(re.search(r"(?:^|/)tests$", t) for t in targets)
    if (
        in_tests
        and RELATIVE_GOLDEN.search(text)
        and (writes or any(RELATIVE_GOLDEN.search(t) for t in redirects))
    ):
        return True
    if not GOLDEN_PATH.search(text):
        return False
    if GOLDEN_WRITE_VERBS.search(text):
        return True
    return any(GOLDEN_PATH.search(t) for t in redirects)


def run_privacy(*args: str, stdin: str | None = None) -> None:
    script = REPO / "scripts" / "privacy_scan.py"
    proc = subprocess.run(
        [sys.executable, str(script), *args],
        cwd=REPO,
        input=stdin,
        capture_output=True,
        text=True,
        check=False,
    )
    if proc.returncode != 0:
        block("privacy scan failed:\n" + (proc.stdout + proc.stderr)[-2000:])


# Global options between "git" and the command, such as "git -c user.name=x commit" (D-720). The
# possessive repeats (Python 3.11) and the limit of 64 options keep the time in proportion to the length.
_VALUE = r"""(?:"[^"]*"|'[^']*'|\\.|\$\([^()]*\)|\$(?!\()|[^\s"'\\$])++"""
GIT_OPTIONS = re.compile(
    r"""\bgit(?:\.exe)?["']?(?:\s+(?:"""
    rf"""["']?(?:-c|--(?:git-dir|work-tree|namespace|config-env|super-prefix|attr-source))["']?\s+{_VALUE}|"""
    r""""-[^"]*"|'-[^']*'|"""
    rf"""-p\b|--[a-z][a-z-]*(?:={_VALUE})?)){{0,64}}+(?=\s+(?:commit|push)\b)""",
    re.IGNORECASE,
)
LINE_CONTINUATION = re.compile(r"[\\`]\r?\n")


def git_forms(cmd: str) -> str:
    """The command as written and, on a line of its own, without git's global options.

    The checks read both, so whatever they find in the command as written they still find.
    """
    joined = LINE_CONTINUATION.sub(" ", cmd)
    return f"{cmd}\n{GIT_OPTIONS.sub('git', joined)}".lower()


def pre_bash(payload: dict) -> None:
    cmd = (payload.get("tool_input", {}) or {}).get("command", "")
    low = git_forms(cmd)
    if re.search(
        r"git\s+push\b[^\n]*(--force\b|--force-with-lease|\s-f\b|\s\+\S)", low
    ):
        block("force pushes are forbidden.")
    if re.search(r"git\s+commit\b[^\n]*(--no-verify|\s-n\b)", low):
        block("git commit --no-verify is forbidden.")
    if re.search(r"git\s+push\b[^\n]*(\s|:)main(\s|$)", low):
        block(
            "direct pushes to main are forbidden; push a branch and open a pull request."
        )
    if SKIP_FLAGS.search(cmd):
        block("test-skip flags are forbidden (BRIEF 0.8).")
    root = library_root()
    if root and norm(root) in norm(cmd) and WRITE_VERBS.search(cmd):
        block("command with write semantics touches the read-only library.")
    if EM_DASH in cmd:
        block("command contains the em dash character (U+2014).")
    if golden_shell_write(cmd) and payload.get("agent_type") != "evaluator":
        block(
            "shell writes into tests/golden/ are blocked; only the evaluator may change golden files (D-286)."
        )
    if re.search(r"\bgit\s+commit\b", low):
        for regex in ATTRIBUTION_RES:
            if regex.search(cmd):
                block("commit message contains AI attribution.")
        run_privacy("--staged")
    if re.search(r"\bgit\s+push\b", low) or re.search(r"\bgh\s+pr\s+create\b", low):
        run_privacy("--all")
        run_privacy("--stdin", stdin=cmd)


def post_edit(payload: dict) -> None:
    ti = payload.get("tool_input", {}) or {}
    rel = rel_path(ti.get("file_path", "") or "")
    if not rel:
        return
    path = REPO / rel
    if path.suffix in {".cpp", ".h", ".hpp", ".cc"} and shutil.which("clang-format"):
        subprocess.run(
            ["clang-format", "-i", "--style=file", str(path)], cwd=REPO, check=False
        )
    elif path.suffix == ".py":
        ruff = (
            REPO
            / "tools"
            / ".venv"
            / ("Scripts/ruff.exe" if os.name == "nt" else "bin/ruff")
        )
        if ruff.exists():
            subprocess.run(
                [str(ruff), "format", "--quiet", str(path)], cwd=REPO, check=False
            )


CPP_PREFIXES = ("plugin/", "render_cli/", "bench/", "cmake/", "tests/")
CPP_FILES = {"CMakeLists.txt", "CMakePresets.json"}
KICKLAB_PREFIX = "tools/"
KICKLAB_TESTS = "tools/kicklab/tests/"
STOP_BUDGET_S = 270


def _git(root: Path, *args: str) -> str:
    proc = subprocess.run(
        ["git", *args], cwd=root, capture_output=True, text=True, check=False
    )
    return proc.stdout if proc.returncode == 0 else ""


def stop_root(payload: dict) -> Path:
    """The checkout the stopping agent worked in: its cwd's git top level, else the project."""
    cwd = payload.get("cwd")
    if cwd and Path(cwd).is_dir():
        top = _git(Path(cwd), "rev-parse", "--show-toplevel").strip()
        if top:
            return Path(top)
    return REPO


def changed_files(root: Path) -> list[str]:
    """Files this branch changes against origin/main, plus uncommitted and untracked ones."""
    names: set[str] = set()
    base = _git(root, "merge-base", "HEAD", "origin/main").strip()
    if base:
        names.update(_git(root, "diff", "--name-only", base, "HEAD").splitlines())
    names.update(_git(root, "diff", "--name-only", "HEAD").splitlines())
    names.update(_git(root, "ls-files", "--others", "--exclude-standard").splitlines())
    return sorted(n for n in names if n)


def stop_plan(changed: list[str]) -> dict[str, list[str]]:
    """Which checks a stop runs for these changed paths (pure; tested in test_stop_hook.py).

    privacy: every changed file that still exists is scanned (the caller filters).
    scripts: tests/scripts on any change (they read docs, hooks, sources and the feature list).
    kicklab: the kicklab unit tests plus every changed kicklab test file, when tools/ changed.
        The acceptance files (test_acc_*) run in full in CI and when they change themselves.
    ctest: the fast label, when C++ sources, tests or build files changed.
    """
    if not changed:
        return {}
    plan: dict[str, list[str]] = {"privacy": list(changed), "scripts": []}
    if any(c.startswith(KICKLAB_PREFIX) for c in changed):
        plan["kicklab"] = sorted(
            c
            for c in changed
            if c.startswith(KICKLAB_TESTS)
            and c.rsplit("/", 1)[-1].startswith("test_acc_")
            and c.endswith(".py")
        )
    if any(
        c in CPP_FILES
        or (c.startswith(CPP_PREFIXES) and not c.startswith("tests/scripts/"))
        for c in changed
    ):
        plan["ctest"] = []
    return plan


def stop_key(root: Path, changed: list[str]) -> str:
    """Identifies the checked state: HEAD, the diff against it and the untracked files' stamps."""
    import hashlib

    h = hashlib.sha256()
    h.update(str(root).encode())
    h.update(_git(root, "rev-parse", "HEAD").encode())
    h.update(_git(root, "diff", "HEAD").encode("utf-8", "replace"))
    for name in _git(root, "ls-files", "--others", "--exclude-standard").splitlines():
        try:
            st = (root / name).stat()
            h.update(f"{name}:{st.st_size}:{st.st_mtime_ns}".encode())
        except OSError:
            continue
    h.update("\n".join(changed).encode())
    return h.hexdigest()


def _privacy_findings(root: Path, files: list[str]) -> str:
    """Scan the root's files with the project's scanner, so the private denylists apply."""
    present = [f for f in files if (root / f).is_file()]
    if not present:
        return ""
    sys.path.insert(0, str(REPO / "scripts"))
    try:
        import privacy_scan as scanner  # type: ignore[import-not-found]
    finally:
        sys.path.pop(0)
    scanner.REPO_ROOT = root
    findings = scanner.run(present, from_index=False)
    return "\n".join(str(f) for f in findings[:30])


def _toolchain_env() -> dict[str, str]:
    """PATH with the portable clang bin first (test binaries find their DLLs, no dialogs), then the venv Scripts."""
    env = dict(os.environ)
    # The venv's Scripts holds ctest and cmake (pip), as in the CLAUDE.md commands;
    # tests/scripts/test_ctest_shards.py runs ctest. The toolchain stays first.
    venv_scripts = REPO / "tools" / ".venv" / "Scripts"
    if venv_scripts.is_dir():
        env["PATH"] = str(venv_scripts) + os.pathsep + env.get("PATH", "")
    tc_root = REPO / ".toolchains"
    if tc_root.is_dir():
        for tc in sorted(tc_root.iterdir()):
            if (tc / "bin").is_dir():
                env["PATH"] = str(tc / "bin") + os.pathsep + env.get("PATH", "")
                break
    return env


# SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX (winbase.h).
NO_ERROR_DIALOGS = 0x0001 | 0x0002 | 0x8000


def suppress_error_dialogs() -> None:
    """Windows: a crash or a missing DLL ends with an exit code, not a modal box (D-400).

    Children inherit the error mode. For a missing DLL only the parent's mode counts, so this
    runs before anything is spawned.
    """
    if os.name != "nt":
        return
    import ctypes

    kernel32 = ctypes.windll.kernel32
    kernel32.SetErrorMode(kernel32.GetErrorMode() | NO_ERROR_DIALOGS)


def run_check(cmd: list[str], **kwargs) -> subprocess.CompletedProcess:
    """Spawn one stop-hook check (ctest, pytest and the test binaries under them)."""
    suppress_error_dialogs()
    return subprocess.run(cmd, capture_output=True, text=True, check=False, **kwargs)


def stop(payload: dict) -> None:
    import time

    counter = PRIVATE / ".stop_hook_blocks"
    green_file = PRIVATE / ".stop_hook_green.json"
    PRIVATE.mkdir(parents=True, exist_ok=True)
    blocks = int(counter.read_text() or 0) if counter.exists() else 0
    root = stop_root(payload)
    changed = changed_files(root)
    plan = stop_plan(changed)
    if not plan:
        counter.write_text("0")
        return
    key = stop_key(root, changed)
    try:
        green = json.loads(green_file.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        green = {}
    if green.get(str(root)) == key:
        counter.write_text("0")
        return

    py = (
        REPO
        / "tools"
        / ".venv"
        / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    )
    py_exe = str(py) if py.exists() else sys.executable
    env = _toolchain_env()
    env["PYTHONPATH"] = str(root / "tools")
    deadline = time.monotonic() + STOP_BUDGET_S
    failures: list[str] = []
    skipped: list[str] = []

    found = _privacy_findings(root, plan["privacy"])
    if found:
        failures.append("privacy scan:\n" + found)

    commands: list[tuple[str, list[str]]] = [
        ("pytest tests/scripts", [py_exe, "-m", "pytest", "-q", "-x", "tests/scripts"])
    ]
    if "kicklab" in plan:
        tests_dir = root / "tools" / "kicklab" / "tests"
        unit = sorted(
            f"tools/kicklab/tests/{p.name}"
            for p in tests_dir.glob("test_*.py")
            if not p.name.startswith("test_acc_")
        )
        acc = [f for f in plan["kicklab"] if (root / f).is_file()]
        commands.append(
            ("pytest kicklab", [py_exe, "-m", "pytest", "-q", "-x", *unit, *acc])
        )
    if "ctest" in plan:
        venv_ctest = (
            REPO
            / "tools"
            / ".venv"
            / ("Scripts/ctest.exe" if os.name == "nt" else "bin/ctest")
        )
        ctest = str(venv_ctest) if venv_ctest.exists() else shutil.which("ctest")
        for build in ("build-clang", "build", "build-eval"):
            if ctest and (root / build / "CTestTestfile.cmake").exists():
                commands.append(
                    (
                        f"ctest -L fast ({build})",
                        [
                            ctest,
                            "--test-dir",
                            build,
                            "-L",
                            "fast",
                            "-j",
                            "6",
                            "--timeout",
                            "120",
                        ],
                    )
                )
                break

    for name, cmd in commands:
        left = deadline - time.monotonic()
        if left <= 5:
            skipped.append(name)
            continue
        try:
            proc = run_check(cmd, cwd=root, env=env, timeout=left)
        except subprocess.TimeoutExpired:
            skipped.append(name + " (time budget)")
            continue
        if proc.returncode != 0:
            failures.append(name + ":\n" + (proc.stdout + proc.stderr)[-1500:])

    if not failures:
        counter.write_text("0")
        if skipped:
            sys.stderr.write(
                "stop hook: not checked within the budget: " + ", ".join(skipped) + "\n"
            )
        else:
            green[str(root)] = key
            green_file.write_text(json.dumps(green, indent=0), encoding="utf-8")
        return
    if blocks >= MAX_STOP_BLOCKS:
        counter.write_text("0")
        sys.stderr.write(
            "fast suite still failing after repeated attempts; allowing stop. Record a BLOCKER.\n"
        )
        return
    counter.write_text(str(blocks + 1))
    block(
        "fast checks failing on this change; fix before stopping:\n"
        + "\n".join(failures)
    )


def main() -> None:
    mode = sys.argv[1] if len(sys.argv) > 1 else ""
    try:
        payload = json.loads(sys.stdin.buffer.read().decode("utf-8-sig") or "{}")
    except ValueError:
        payload = {}
    handlers = {
        "pre-edit": pre_edit,
        "pre-bash": pre_bash,
        "post-edit": post_edit,
        "stop": stop,
    }
    handler = handlers.get(mode)
    if handler:
        handler(payload)


if __name__ == "__main__":
    main()
