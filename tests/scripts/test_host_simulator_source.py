"""P4-PRF-001 row 3: the host simulator measures thread time, never wall time (code check)."""

from __future__ import annotations

import re
from pathlib import Path

import pytest

BENCH = Path(__file__).resolve().parents[2] / "bench"
WALL_CLOCK = re.compile(
    r"steady_clock|system_clock|high_resolution_clock|<chrono>|QueryPerformanceCounter|GetTickCount"
    r"|gettimeofday|CLOCK_MONOTONIC|CLOCK_REALTIME|__rdtsc|timeGetTime|std::clock"
)


def code(name: str) -> str:
    """The source without its comments."""
    text = (BENCH / name).read_text(encoding="utf-8")
    return re.sub(r"//[^\n]*|/\*.*?\*/", "", text, flags=re.DOTALL)


def body(text: str, head: str) -> str:
    start = text.index("{", text.index(head))
    depth = 0
    for i in range(start, len(text)):
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        if depth == 0:
            return text[start : i + 1]
    raise AssertionError(f"no body for {head}")


@pytest.mark.parametrize("name", ["HostSimulator.h", "bench_host_sim.cpp"])
def test_no_wall_clock(name: str) -> None:
    assert not WALL_CLOCK.findall(code(name))


def test_a_block_is_timed_with_the_thread_clock() -> None:
    text = code("HostSimulator.h")
    assert body(text, "double timedUs(").count("threadTicks()") == 2
    step = body(text, "Block step()")
    assert step.count("timedUs(") == 1
    timed = step[step.index("timedUs(") :]
    assert "process(" in timed


def test_the_thread_clock_is_the_system_call() -> None:
    windows, other = code("ThreadTime.h").split("#else", 2)[1:]
    assert re.search(r"QueryThreadCycleTime\(GetCurrentThread\(\)", windows)
    assert "clock_gettime(CLOCK_THREAD_CPUTIME_ID" in other


def test_the_benchmark_iterates_by_block() -> None:
    text = code("bench_host_sim.cpp")
    assert "UseManualTime()" in text
    assert "SetIterationTime(" in text
    assert "testPresets()" in text  # the bundled and the retired presets
