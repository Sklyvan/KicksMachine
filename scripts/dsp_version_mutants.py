"""P1-ENG-011: prove that the DSP fingerprint sees a coefficient change (docs/DSP_VERSION.md).

Each mutant is a one-line change of one DSP constant or formula. The script copies the source tree to a
work folder (the checkout is never edited), builds km_tests DSP only, requires the fingerprint case to
pass unchanged, then applies the mutants one at a time, rebuilds and requires that case to fail.
A mutant that does not compile proves nothing and counts as a failure of the run.

    python scripts/dsp_version_mutants.py --list
    python scripts/dsp_version_mutants.py --verify            # every pattern matches exactly once
    python scripts/dsp_version_mutants.py                     # portable clang, about 1 minute per mutant
    python scripts/dsp_version_mutants.py --only rbj-peak --cmake-arg=-DCMAKE_CXX_COMPILER=cl \
        --cmake-arg=-DCMAKE_C_COMPILER=cl                     # from an MSVC developer shell

Exit 0: every mutant was killed. Exit 1: a mutant survived or could not run. Exit 2: the unchanged tree
does not pass (for example no tests/golden/dsp_version.json), so no result would mean anything.
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from collections.abc import Callable, Sequence
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FINGERPRINT_CASE = "the DSP fingerprint matches the golden record"
SRC = "plugin/Source"


@dataclass(frozen=True)
class Mutant:
    name: str
    path: str  # repository relative
    old: str  # must occur exactly once
    new: str


MUTANTS: tuple[Mutant, ...] = (
    # The eight the contract names.
    Mutant(
        "oscillator-table",
        f"{SRC}/dsp/BlepTables.h",
        "0.113067523f, ",
        "0.113967523f, ",
    ),
    Mutant(
        "envelope-tension",
        f"{SRC}/dsp/Envelope.cpp",
        "kMaxCurve = 10.0;",
        "kMaxCurve = 10.05;",
    ),
    Mutant(
        "half-band", f"{SRC}/dsp/HalfbandCoeffs.h", "0.0896980315f, ", "0.0897980315f, "
    ),
    Mutant(
        "rbj-peak",
        f"{SRC}/dsp/RbjBiquad.h",
        "c.b0 = (1.0 + alpha * A) / a0;",
        "c.b0 = (1.0 + 1.001 * alpha * A) / a0;",
    ),
    Mutant(
        "tanh-table",
        f"{SRC}/dsp/TanhTables.h",
        "{0.03904010103517965, ",
        "{0.03904910103517965, ",
    ),
    Mutant("fdn-delay", f"{SRC}/dsp/FdnReverb.h", "29.6, 37.9}", "29.6, 38.6}"),
    Mutant(
        "limiter-release",
        f"{SRC}/dsp/TruePeak.cpp",
        "kReleaseMs = 80.0;",
        "kReleaseMs = 81.0;",
    ),
    Mutant(
        "repitch-beta", f"{SRC}/dsp/Repitch.cpp", "k(64, 512, 8.5, ", "k(64, 512, 8.6, "
    ),
    # Blocks with no table behind them: only the render fingerprint can see these.
    Mutant(
        "repitch-beta-live",
        f"{SRC}/dsp/Repitch.cpp",
        "k(32, 256, 8.5, ",
        "k(32, 256, 8.6, ",
    ),
    Mutant(
        "ring-mod",
        f"{SRC}/dsp/RingModulator.cpp",
        "rs_ = std::sin(w);",
        "rs_ = std::sin(w * 1.001);",
    ),
    Mutant(
        "disperser",
        f"{SRC}/dsp/AllpassDisperser.cpp",
        "std::sin(w0) / (2.0 * static_cast<double>(pendingPinch_))",
        "std::sin(w0) / (2.02 * static_cast<double>(pendingPinch_))",
    ),
    Mutant("phaser", f"{SRC}/dsp/Phaser.cpp", "+ m * v);", "+ m * 0.999f * v);"),
    Mutant(
        "flanger",
        f"{SRC}/dsp/CombFilter.cpp",
        "(1.0 - frac) / (1.0 + frac)",
        "(1.0 - frac) / (1.001 + frac)",
    ),
    Mutant(
        "plate",
        f"{SRC}/dsp/PlateReverb.cpp",
        "kOutputGain = 0.6 * 0.5;",
        "kOutputGain = 0.6 * 0.505;",
    ),
    Mutant(
        "resonator-decay",
        f"{SRC}/dsp/ResonatorBank.cpp",
        "kLn1000 = 6.907755278982137;",
        "kLn1000 = 6.93;",
    ),
    Mutant(
        "subsonic",
        f"{SRC}/dsp/ZeroPhaseSubsonic.h",
        "kCutoffHz = 12.0;",
        "kCutoffHz = 12.5;",
    ),
    Mutant(
        "velocity",
        f"{SRC}/engine/Velocity.h",
        "kTimbreDriveRangeDb = 18.0f;",
        "kTimbreDriveRangeDb = 18.2f;",
    ),
    Mutant(
        "noise",
        f"{SRC}/engine/KickVoice.cpp",
        "N.state ^= N.state >> 17;",
        "N.state ^= N.state >> 16;",
    ),
    # One per shaper type (review F1; registry order of ParamRegistry.cpp kShaperTypes). Each changes
    # the curve, F (ADAA1, the live tiers) or F2 (ADAA2, the reference), where the kick variants of the
    # fingerprint drive that type outside its linear range.
    Mutant(
        "shaper-hard",
        f"{SRC}/dsp/Shapers.h",
        "return a <= 1.0 ? 0.5 * x * x : a - 0.5;",
        "return a <= 1.0 ? 0.5 * x * x : a - 0.4995;",
    ),
    Mutant(
        "shaper-tanh",
        f"{SRC}/dsp/Shapers.h",
        "g = tableF2(a);",
        "g = 1.0001 * tableF2(a);",
    ),
    Mutant(  # the reviewer's M4: the curve itself, reached by the ADAA fallback near equal inputs
        "shaper-cubic",
        f"{SRC}/dsp/Shapers.h",
        "return 1.5 * x - 0.5 * x * x * x;",
        "return 1.5 * x - 0.501 * x * x * x;",
    ),
    Mutant(
        "shaper-sinefold",
        f"{SRC}/dsp/Shapers.h",
        "static double F(double x) noexcept { return -std::cos(x); }",
        "static double F(double x) noexcept { return -1.001 * std::cos(x); }",
    ),
    Mutant(
        "shaper-overdrive",
        f"{SRC}/dsp/Shapers.h",
        "return a + 0.25 * std::expm1(-4.0 * a);",
        "return a + 0.2501 * std::expm1(-4.0 * a);",
    ),
    Mutant(  # the reviewer's M3 of the first review; Character sets the asymmetry since D-645
        "shaper-diode",
        f"{SRC}/dsp/Waveshapers.h",
        "a = 1.0 - 0.8 * std::clamp(asymmetry, 0.0, 1.0);",
        "a = 1.0 - 0.81 * std::clamp(asymmetry, 0.0, 1.0);",
    ),
    Mutant(
        "bias-rest",
        f"{SRC}/dsp/NonlinearStage.h",
        "{bias, fn_.f(bias)};",
        "{bias, 0.99 * fn_.f(bias)};",
    ),
    Mutant(
        "bias-dc-blocker",
        f"{SRC}/dsp/NonlinearStage.h",
        "-std::expm1(-2.0 * std::numbers::pi * 7.0 / sampleRate)",
        "-std::expm1(-2.0 * std::numbers::pi * 7.5 / sampleRate)",
    ),
    Mutant(
        "character-inflator",
        f"{SRC}/engine/LayerGraph.cpp",
        "fn.setCurve(c - 0.5);",
        "fn.setCurve(c - 0.51);",
    ),
    Mutant(
        "character-wavefolder",
        f"{SRC}/engine/LayerGraph.cpp",
        "fn.setSoftness(c <= 0.5 ? 1.0 - c :",
        "fn.setSoftness(c <= 0.5 ? 1.01 - c :",
    ),
    Mutant(
        "shaper-waveshaper",
        f"{SRC}/dsp/Waveshapers.h",
        "case Curve::Tanh: return Tanh::F(x);",
        "case Curve::Tanh: return 1.001 * Tanh::F(x);",
    ),
    Mutant(
        "shaper-inflator", f"{SRC}/dsp/Waveshapers.h", "A = 1.5 + c,", "A = 1.501 + c,"
    ),
    Mutant(
        "shaper-halfsine",
        f"{SRC}/dsp/Waveshapers.h",
        "return 2.0 * h * h / c;",
        "return 2.002 * h * h / c;",
    ),
    Mutant(
        "shaper-wavefolder",
        f"{SRC}/dsp/Waveshapers.h",
        "const double c = h > 0.0 ? 0.5 / h : 0.0;",
        "const double c = h > 0.0 ? 0.505 / h : 0.0;",
    ),
    Mutant(
        "shaper-bitcrusher",
        f"{SRC}/dsp/Waveshapers.h",
        "return 0.5 * (x * x - u * u);",
        "return 0.5 * (x * x - 1.01 * u * u);",
    ),
    # One per rendered oscillator waveform (wavetable and slice fall back to sine, test_dsp_version.cpp).
    Mutant(
        "osc-sine",
        f"{SRC}/dsp/Oscillator.cpp",
        "y = std::sin(2.0 * std::numbers::pi * t);",
        "y = 1.001 * std::sin(2.0 * std::numbers::pi * t);",
    ),
    Mutant(
        "osc-saw",
        f"{SRC}/dsp/Oscillator.cpp",
        "y = 2.0 * t - 1.0;",
        "y = 2.002 * t - 1.0;",
    ),
    Mutant(
        "osc-square",
        f"{SRC}/dsp/Oscillator.cpp",
        "y = t < 0.5 ? 1.0 : -1.0;",
        "y = t < 0.5 ? 1.001 : -1.0;",
    ),
    Mutant(
        "osc-triangle",
        f"{SRC}/dsp/Oscillator.cpp",
        "y += 8.0 * dt * (",
        "y += 8.08 * dt * (",
    ),
    # Break-it probes: code only the added cases reach (the 2x tier of Eco at low drive, the DC
    # blocker that runs only after an asymmetric shaper, the diode).
    Mutant(
        "eco-2x-stage",
        f"{SRC}/dsp/Oversampler.cpp",
        "if (stage == 1) return halfband::kIir2xStage1;",
        "if (stage == 1) return halfband::kIir4xStage1;",
    ),
    Mutant(
        "shaper-dc-blocker",
        f"{SRC}/dsp/NonlinearStage.h",
        "void prepare(double sampleRate, double cutoffHz = 7.0) noexcept {",
        "void prepare(double sampleRate, double cutoffHz = 7.5) noexcept {",
    ),
    # The band-limit filter before the clippers (#51, P3-DSP-026): one coefficient of its generated
    # table (the table hash and the renders), and the section recursion outside the table (renders only).
    Mutant(
        "bus-band-limit-table",
        f"{SRC}/dsp/BusBandLimitCoeffs.h",
        "0.32513550734039026",
        "0.32523550734039026",
    ),
    Mutant(
        "bus-band-limit-section",
        f"{SRC}/dsp/BusBandLimit.h",
        "s[k][1] = c[k][2] * v - c[k][4] * y;",
        "s[k][1] = c[k][2] * v - 1.001 * c[k][4] * y;",
    ),
)

# Changes the fingerprint cannot see because no parameter reaches the code: they move no render, so
# no bump is due. Each names the setter that has no caller in plugin/Source or render_cli yet
# (tests/scripts/test_dsp_version_mutants.py checks that); when the setter gains one, the mutant moves
# to MUTANTS. None today: the last one, the diode's asymmetry, got its caller with D-645.
EQUIVALENT: tuple[tuple[Mutant, str], ...] = ()


def apply(root: Path, mutant: Mutant) -> bytes:
    """Applies `mutant` under `root` and returns the original bytes of the file."""
    path = root / mutant.path
    original = path.read_bytes()
    count = original.count(mutant.old.encode("utf-8"))
    if count != 1:
        raise ValueError(
            f"{mutant.name}: pattern occurs {count} times in {mutant.path}, expected once"
        )
    path.write_bytes(
        original.replace(mutant.old.encode("utf-8"), mutant.new.encode("utf-8"))
    )
    return original


class BaselineError(RuntimeError):
    """The unchanged tree does not build or does not pass the fingerprint case."""


def run_mutants(
    root: Path,
    mutants: Sequence[Mutant],
    build: Callable[[], bool],
    test: Callable[[], str],
    report: Callable[[str], None] = print,
) -> dict[str, str]:
    """Runs every mutant. `build()` says whether km_tests built; `test()` returns "passed", "failed" or
    "error" for the fingerprint case. Result per mutant: "killed", "survived", "build error" or "error".
    """
    if not build():
        raise BaselineError("the unchanged tree does not build")
    baseline = test()
    if baseline != "passed":
        raise BaselineError(
            f'the unchanged tree does not pass "{FINGERPRINT_CASE}" ({baseline})'
        )
    results: dict[str, str] = {}
    for mutant in mutants:
        original = apply(root, mutant)
        try:
            if not build():
                results[mutant.name] = "build error"
            else:
                results[mutant.name] = {"failed": "killed", "passed": "survived"}.get(
                    test(), "error"
                )
        finally:
            (root / mutant.path).write_bytes(original)
        report(f"{mutant.name:20s} {results[mutant.name]}")
    return results


# ---------------------------------------------------------------- the real build


def copy_tree(root: Path, dest: Path) -> None:
    """Copies what a DSP-only build reads. Unchanged files keep their time stamp."""
    listed = subprocess.run(
        [
            "git",
            "ls-files",
            "-z",
            "--cached",
            "--others",
            "--exclude-standard",
            "--",
            "CMakeLists.txt",
            "cmake",
            "plugin",
            "render_cli",
            "tests",
            "bench",
        ],
        cwd=root,
        check=True,
        capture_output=True,
    ).stdout.decode("utf-8")
    for rel in filter(None, listed.split("\0")):
        source, target = root / rel, dest / rel
        if not source.is_file():
            continue
        if target.is_file() and target.read_bytes() == source.read_bytes():
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(source.read_bytes())


def above(root: Path, pattern: str) -> Path | None:
    """The first match of `pattern` in `root` or a parent (a worktree borrows the checkout's tools)."""
    for base in (root, *root.parents):
        found = sorted(base.glob(pattern))
        if found:
            return found[0]
    return None


def tool_env(root: Path) -> dict[str, str]:
    """PATH with the venv tools and, when no MSVC is on PATH, the portable clang (its DLLs too)."""
    extra = [above(root, "tools/.venv/Scripts"), above(root, "tools/.venv/bin")]
    if not shutil.which("cl"):
        extra.insert(0, above(root, ".toolchains/*/bin"))
    env = dict(os.environ)
    env["PATH"] = os.pathsep.join([*(str(p) for p in extra if p), env.get("PATH", "")])
    return env


def dependency_args(root: Path) -> list[str]:
    """Reuses already fetched third-party sources, so the run needs no network."""
    args = []
    for name in ("xxhash", "xsimd", "catch2"):
        base = os.environ.get("FETCHCONTENT_BASE_DIR")
        source = Path(base) / f"{name}-src" if base else None
        if not (source and source.is_dir()):
            source = above(root, f"build*/_deps/{name}-src")
        if source:
            args.append(
                f"-DFETCHCONTENT_SOURCE_DIR_{name.upper()}={source.resolve().as_posix()}"
            )
    return args


def case_result(xml: str, returncode: int) -> str:
    """Reads Catch2's XML report of the one fingerprint case. A crash is an error, not a kill."""
    found = re.search(r'<OverallResultsCases successes="(\d+)" failures="(\d+)"', xml)
    if not found:
        return "error"
    successes, failures = int(found[1]), int(found[2])
    if failures == 1 and successes == 0 and returncode != 0:
        return "failed"
    if successes == 1 and failures == 0 and returncode == 0:
        return "passed"
    return "error"


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument(
        "--list", action="store_true", help="print the mutants and exit"
    )
    parser.add_argument(
        "--verify", action="store_true", help="check that every pattern matches once"
    )
    parser.add_argument(
        "--only", action="append", default=[], help="run this mutant only (repeatable)"
    )
    parser.add_argument(
        "--work", type=Path, default=ROOT / "build" / "dsp-mutants", help="work folder"
    )
    parser.add_argument(
        "--record", type=Path, help="copy this file in as tests/golden/dsp_version.json"
    )
    parser.add_argument(
        "--cmake-arg", action="append", default=[], help="extra configure argument"
    )
    parser.add_argument("--parallel", type=int, default=4)
    args = parser.parse_args(argv)

    unknown = set(args.only) - {m.name for m in MUTANTS}
    if unknown:
        parser.error(f"unknown mutant: {', '.join(sorted(unknown))}")
    mutants = [m for m in MUTANTS if not args.only or m.name in args.only]

    if args.list:
        for m in mutants:
            print(f"{m.name:20s} {m.path}: {m.old!r} -> {m.new!r}")
        for m, setter in EQUIVALENT if not args.only else ():
            print(f"{m.name:20s} equivalent, {setter}() has no caller: {m.path}")
        return 0
    if args.verify:
        bad = 0
        equivalent = [m for m, _ in EQUIVALENT if not args.only]
        for m in [*mutants, *equivalent]:
            count = (ROOT / m.path).read_text(encoding="utf-8").count(m.old)
            if count != 1:
                print(
                    f"{m.name}: pattern occurs {count} times in {m.path}",
                    file=sys.stderr,
                )
                bad += 1
        return 1 if bad else 0

    if (
        sys.platform == "win32"
    ):  # no modal dialogs on a missing DLL or a crash (inherited by children)
        import ctypes

        ctypes.windll.kernel32.SetErrorMode(0x8003)

    source, build_dir = args.work.resolve() / "src", args.work.resolve() / "build"
    copy_tree(ROOT, source)
    if args.record:
        (source / "tests" / "golden" / "dsp_version.json").write_bytes(
            args.record.read_bytes()
        )
    env = tool_env(ROOT)
    cmake = shutil.which("cmake", path=env["PATH"]) or "cmake"
    configure = [
        cmake,
        "-S",
        str(source),
        "-B",
        str(build_dir),
        "-G",
        "Ninja",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DKM_BUILD_PLUGIN=OFF",
        *dependency_args(ROOT),
        *args.cmake_arg,
    ]
    if not any("CMAKE_CXX_COMPILER=" in a for a in args.cmake_arg) and shutil.which(
        "clang++", path=env["PATH"]
    ):
        configure += ["-DCMAKE_C_COMPILER=clang", "-DCMAKE_CXX_COMPILER=clang++"]
    subprocess.run(configure, check=True, env=env)
    log = args.work.resolve() / "build.log"

    def build() -> bool:
        with log.open("wb") as out:
            command = [
                cmake,
                "--build",
                str(build_dir),
                "--target",
                "km_tests",
                "--parallel",
                str(args.parallel),
            ]
            return (
                subprocess.run(
                    command, check=False, env=env, stdout=out, stderr=out
                ).returncode
                == 0
            )

    def test() -> str:
        exe = (
            build_dir
            / "tests"
            / ("km_tests.exe" if sys.platform == "win32" else "km_tests")
        )
        proc = subprocess.run(
            [str(exe), FINGERPRINT_CASE, "-r", "xml"],
            check=False,
            env=env,
            capture_output=True,
            text=True,
            errors="replace",
        )
        return case_result(proc.stdout, proc.returncode)

    try:
        results = run_mutants(source, mutants, build, test)
    except BaselineError as exc:
        print(f"dsp_version_mutants: {exc}; build log: {log}", file=sys.stderr)
        return 2
    killed = sum(r == "killed" for r in results.values())
    print(f"{killed} of {len(results)} mutants killed")
    return 0 if killed == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
