"""D-400: processes started by the stop hook or the test script open no Windows error dialog."""

from __future__ import annotations

import importlib.util
import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[2]
HOOK = REPO / ".claude" / "hooks" / "policy.py"
COMMON = REPO / "scripts" / "_common.ps1"
NO_DIALOGS = 0x8003
PRINT_MODE = "import ctypes; print(ctypes.windll.kernel32.GetErrorMode())"
# A thread whose start address is unmapped: an access violation no handler in Python can catch.
CRASH = (
    "import ctypes, time; "
    "ctypes.windll.kernel32.CreateThread(None, 0, ctypes.c_void_p(1), None, 0, None); "
    "time.sleep(20)"
)

windows_only = pytest.mark.skipif(os.name != "nt", reason="Windows error dialogs")


def _load_policy():
    spec = importlib.util.spec_from_file_location("policy_dialogs_under_test", HOOK)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


policy = _load_policy()


@pytest.fixture
def default_error_mode():
    """Start from a parent with the dialogs on, so inheritance from the runner proves nothing."""
    import ctypes

    kernel32 = ctypes.windll.kernel32
    previous = kernel32.SetErrorMode(0)
    yield
    kernel32.SetErrorMode(previous)


def _error_windows() -> set[str]:
    """Titles of the top-level windows that look like an error box of a Python child."""
    import ctypes
    from ctypes import wintypes

    user32 = ctypes.windll.user32
    titles: set[str] = set()

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def collect(hwnd, _):
        text = ctypes.create_unicode_buffer(512)
        user32.GetWindowTextW(hwnd, text, len(text))
        low = text.value.lower()
        if "python" in low and ("error" in low or "stopped working" in low):
            titles.add(f"{hwnd}:{text.value}")
        return True

    user32.EnumWindows(collect, 0)
    return titles


@windows_only
def test_hook_child_inherits_the_error_mode(default_error_mode):
    proc = policy.run_check([sys.executable, "-c", PRINT_MODE], timeout=60)
    assert int(proc.stdout) & NO_DIALOGS == NO_DIALOGS


@windows_only
def test_crashing_child_fails_quickly_without_a_window(default_error_mode):
    before = _error_windows()
    # A dialog would keep the child alive and end in TimeoutExpired.
    proc = policy.run_check([sys.executable, "-c", CRASH], timeout=30)
    assert proc.returncode != 0
    assert _error_windows() <= before


@windows_only
def test_powershell_helper_is_inherited(default_error_mode):
    shell = shutil.which("powershell")
    assert shell
    script = f". '{COMMON}'; Disable-ErrorDialogs; & '{sys.executable}' -c 'import ctypes; print(ctypes.windll.kernel32.GetErrorMode())'"
    proc = subprocess.run(
        [
            shell,
            "-NoProfile",
            "-NonInteractive",
            "-ExecutionPolicy",
            "Bypass",
            "-Command",
            script,
        ],
        capture_output=True,
        text=True,
        timeout=60,
        check=False,
    )
    assert proc.returncode == 0, proc.stderr
    assert int(proc.stdout.strip()) & NO_DIALOGS == NO_DIALOGS


def test_test_script_turns_dialogs_off_before_running_anything():
    text = (REPO / "scripts" / "test.ps1").read_text(encoding="utf-8")
    assert 0 <= text.find("Disable-ErrorDialogs") < text.find("Initialize-Venv")
    assert text.find("Disable-ErrorDialogs") < text.find("& ctest")
