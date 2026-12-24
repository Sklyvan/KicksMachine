"""P4-CI-001 rows 2, 4, 5 and 6, P5-PLG-009 row 7: the real-time proofs run in CI and cannot be switched off."""

from __future__ import annotations

import re
import shutil
import subprocess
from pathlib import Path

import pytest
import yaml

REPO = Path(__file__).resolve().parents[2]
WORKFLOW = REPO / ".github" / "workflows" / "linux-quality.yml"
SOURCES = REPO / "plugin" / "Source"

HOST_CASES = [f"keeps the real-time rules: blocks of {n}" for n in (64, 128)]
MODES = ["malloc", "new", "vector-growth", "mutex", "fwrite", "sleep"]


def job(name: str) -> dict:
    return yaml.safe_load(WORKFLOW.read_text(encoding="utf-8"))["jobs"][name]


def steps(name: str) -> str:
    """The commands and environment of a job's steps, expressions included."""
    return "\n".join(
        str(step.get("run", ""))
        + "\n"
        + "\n".join(f"{k}={v}" for k, v in step.get("env", {}).items())
        for step in job(name)["steps"]
    )


def step_with(name: str, text: str) -> dict:
    found = [s for s in job(name)["steps"] if text in str(s.get("run", ""))]
    assert len(found) == 1, (name, text, len(found))
    return found[0]


def test_the_sanitizer_job_runs_everything_under_rtsan() -> None:
    matrix = job("sanitizers")["strategy"]["matrix"]["include"]
    shards = [e for e in matrix if e["sanitizer"] == "rtsan"]
    assert shards and {e["shard"] for e in shards} == set(
        range(1, shards[0]["shards"] + 1)
    )
    run = step_with("sanitizers", "ctest --test-dir build --output-on-failure")
    assert "--no-tests=error" in run["run"]
    assert "halt_on_error=1" in run["env"]["RTSAN_OPTIONS"]
    assert re.findall(r"-L \w+", run["run"]) == [
        "-L threads"
    ]  # TSan's, by its condition
    assert "matrix.sanitizer == 'tsan' && '-L threads' || ''" in run["run"]
    assert "continue-on-error" not in run and "if" not in run


def test_the_rtsan_job_proves_its_tests_are_registered() -> None:
    step = step_with("sanitizers", "rtsan.selftest")
    assert (
        "rtsan" in str(step.get("if", ""))
        and "ctest --test-dir build -N" in step["run"]
    )
    for name in (*HOST_CASES, *(f"rtsan.selftest.{m}" for m in (*MODES, "engine"))):
        assert name in step["run"], name
    assert "exit 1" in step["run"]


def test_the_debug_job_has_the_guard_and_proves_it() -> None:
    assert (
        "-DKM_ALLOC_GUARD=ON" in step_with("debug-tests", "cmake -S . -B build")["run"]
    )
    step = step_with("debug-tests", "allocguard.negative")
    for name in (
        *HOST_CASES,
        *(
            f"allocguard.negative.{m}"
            for m in ("malloc", "new", "vector-growth", "free", "delete", "engine")
        ),
    ):
        assert name in step["run"], name
    assert (
        "the facade marks its own audio calls" in step["run"]
        and "exit 1" in step["run"]
    )


def test_the_plugin_runs_under_rtsan() -> None:
    text = steps("rtsan-plugin")
    assert "-DKM_SANITIZE=rtsan" in text and "-DKM_BUILD_PLUGIN=OFF" not in text
    assert "MIN_CLANG" in text and "km_plugin_probe" in text
    run = step_with("rtsan-plugin", "--output-on-failure")
    assert "--no-tests=error" in run["run"] and "plugin_rt_midi" in run["run"]
    assert "halt_on_error=1" in run["env"]["RTSAN_OPTIONS"]
    registered = step_with("rtsan-plugin", "-N")
    for name in (
        "plugin_rt_midi",
        *(f"plugin_rt_midi.plant.{p}" for p in ("alloc", "lock", "log")),
    ):
        assert name in registered["run"], name
    assert "exit 1" in registered["run"]
    result = job("linux-quality-result")
    assert "rtsan-plugin" in result["needs"]
    assert "needs.rtsan-plugin.result" in str(result["steps"])


def test_automation_with_the_window_open_is_proven() -> None:
    build = step_with("rtsan-plugin", "cmake --build")
    assert "km_automation_host" in build["run"].split()
    registered = step_with("rtsan-plugin", "-N")["run"]
    run = step_with("rtsan-plugin", "--output-on-failure")["run"]
    selected = re.search(r"-R '([^']+)'", run)
    assert selected and "--no-tests=error" in run
    for name in ("plugin_automation", "plugin_automation.plant.listener"):
        assert f'"{name}"' in registered, name
        assert re.search(selected[1], name), name


def test_there_is_no_way_around_the_sanitizer() -> None:
    assert "suppressions" not in WORKFLOW.read_text(encoding="utf-8")
    for path in [*SOURCES.rglob("*.h"), *SOURCES.rglob("*.cpp")]:
        text = path.read_text(encoding="utf-8")
        assert not re.search(
            r"ScopedDisabler|__rtsan_|clang::blocking|no_sanitize", text
        ), path.name


def test_the_audio_scope_is_the_first_statement_of_the_facade() -> None:
    text = (SOURCES / "engine" / "KickEngine.cpp").read_text(encoding="utf-8")
    assert re.search(
        r"void KickEngine::processBlock\([^)]*\) noexcept KM_REALTIME \{\s*KM_AUDIO_SCOPE;",
        text,
    )


ALLOCATORS = re.compile(
    r"\b(?:malloc|calloc|realloc|reallocarray|free|aligned_alloc|posix_memalign|memalign|valloc|pvalloc|mmap|strdup"
    r"|_mm_malloc|_mm_free|_aligned_\w+|VirtualAlloc|HeapAlloc|aligned_allocator|aligned_malloc|aligned_free|alloca)\s*[(<]"
)


def allocators_in(root: Path) -> list[str]:
    found = []
    for path in sorted(p for p in root.rglob("*") if p.suffix in {".h", ".cpp", ".mm"}):
        code = re.sub(
            r"//[^\n]*|/\*.*?\*/", "", path.read_text(encoding="utf-8"), flags=re.DOTALL
        )
        found += [f"{path.name}: {m}" for m in ALLOCATORS.findall(code)]
    return found


def test_operator_new_is_the_only_allocator_of_our_sources(tmp_path: Path) -> None:
    # The guard knows operator new everywhere, but the C allocator on glibc only.
    assert allocators_in(SOURCES) == []
    for line in (
        "std::malloc(8);",
        "free (p);",
        "aligned_alloc(64, n);",
        "xsimd::aligned_allocator<float> a;",
        "_aligned_malloc(n, 64);",
        "xsimd::aligned_malloc(n, 32);",
        "::posix_memalign(&p, 64, n);",
    ):
        (tmp_path / "a.cpp").write_text(
            f"void f() {{ {line} }} // malloc(", encoding="utf-8"
        )
        assert len(allocators_in(tmp_path)) == 1, line


CMAKE = shutil.which("cmake")


@pytest.mark.skipif(CMAKE is None, reason="needs cmake")
@pytest.mark.parametrize("build_type", ["Release", "MinSizeRel"])
def test_the_guard_is_refused_in_a_build_for_people(
    tmp_path: Path, build_type: str
) -> None:
    # The options file alone, so that nothing is fetched and no compiler is needed.
    (tmp_path / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.22)\nproject(guard NONE)\n"
        f'include("{(REPO / "cmake" / "CompilerOptions.cmake").as_posix()}")\n',
        encoding="utf-8",
    )
    done = subprocess.run(
        [
            str(CMAKE),
            "-S",
            str(tmp_path),
            "-B",
            str(tmp_path / "b"),
            f"-DCMAKE_BUILD_TYPE={build_type}",
            "-DKM_ALLOC_GUARD=ON",
            *(["-G", "Ninja"] if shutil.which("ninja") else []),
        ],
        capture_output=True,
        text=True,
        timeout=120,
        check=False,
    )
    assert done.returncode != 0
    assert "KM_ALLOC_GUARD is for Debug" in done.stderr


def test_the_release_engine_has_no_guard() -> None:
    nm = shutil.which("llvm-nm") or shutil.which("nm")
    library = REPO / "build" / "plugin" / "Source" / "engine" / "libkm_engine.a"
    cache = REPO / "build" / "CMakeCache.txt"
    if (
        nm is None
        or not library.is_file()
        or "CMAKE_BUILD_TYPE:STRING=Release" not in cache.read_text(encoding="utf-8")
    ):
        pytest.skip("needs a Release build in build/ and nm")
    done = subprocess.run(
        [nm, str(library)], capture_output=True, text=True, timeout=120, check=False
    )
    assert "KickEngine" in done.stdout and "allocguard" not in done.stdout
