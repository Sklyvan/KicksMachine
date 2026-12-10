"""Offline tables for the atan and algebraic waveshaper antiderivatives (DECISIONS D-022).

Generates plugin/Source/dsp/WaveshaperTables.h. Run from the repo root:

    tools\\.venv\\Scripts\\python.exe tools\\dsp_design\\design_waveshaper_tables.py

The reference renderer calls F2 once per oversampled sample (ADAA2), and the closed forms cost an
atan and a log1p (atan curve) or an asinh (algebraic curve) per call, which broke the per-kick
budget for four waveshaper groups at 16x (PR #7 review, round 2). Both curves are odd, so F is even
and F2 odd, and both have their nearest complex singularity at distance >= |x| from a real x. So
the tables use intervals whose width grows with |x|: every binade [2^e, 2^(e+1)) for
MIN_EXP <= e <= MAX_EXP is split into SUB equal intervals, centred at c, and on each one

    F2(c + t) = sum_j b_j t^j, b_0 = F2(c), b_1 = F(c), b_j = f^(j-2)(c) / j! (j >= 2),

with F(c + t) = sum_j j b_j t^(j-1), the derivative of the same polynomial, so F and F2 stay
exactly consistent. |t| <= c / (2 SUB + 1), so one degree serves every interval. Below 2^MIN_EXP
the Taylor series around 0 is used (F2 = a^3 sum s_k a^(2k), F = a^2 sum r_k a^(2k)); from
2^(MAX_EXP + 1) on, the C++ code keeps the closed form (inputs that large need drive above +48 dB
or a signal far above full scale).

Exact functions: mpmath at 60 digits, with the curve constant of the C++ code as a double (the atan
curve's c = pi / 2 rounded to double), so the tables integrate exactly the f the C++ code computes.
Every coefficient is rounded once to double. The degree (and the series length) is the smallest
whose truncation error relative to F2 and to F, at 33 probe points of every interval, is below
2^-58 (1/32 ulp): what is left is the double rounding of the coefficients and of Horner's rule.
The output is byte-reproducible (fixed formatting, no timestamps).
"""

from __future__ import annotations

import math
from pathlib import Path

import mpmath as mp

mp.mp.dps = 60
REPO = Path(__file__).resolve().parents[2]
OUT = REPO / "plugin" / "Source" / "dsp" / "WaveshaperTables.h"

MIN_EXP = -6  # tables from 2^-6 = 0.015625
MAX_EXP = 9  # to 2^10 = 1024
SUB_BITS = 3
SUB = 1 << SUB_BITS
REL_LIMIT = mp.mpf(2) ** -58
MAX_DEGREE = 24
PROBES = 16  # 2 * PROBES + 1 points per interval


class Curve:
    def __init__(self, name, f, F, F2, odd_coeff):  # noqa: N803 (F and F2 are the antiderivatives)
        self.name = name
        self.f = f
        self.F = F
        self.F2 = F2
        self.odd_coeff = odd_coeff  # k -> coefficient of x^(2k+1) in the Taylor series of f at 0


C_ATAN = mp.mpf(math.pi / 2)  # the double the C++ code uses for 0.5 * pi


def atan_f(x):
    return mp.atan(C_ATAN * x) / C_ATAN


def atan_F(x):  # noqa: N802
    u = C_ATAN * x
    return (u * mp.atan(u) - mp.log(1 + u * u) / 2) / C_ATAN**2


def atan_F2(x):  # noqa: N802
    u = C_ATAN * x
    return ((u * u - 1) / 2 * mp.atan(u) + u / 2 - u / 2 * mp.log(1 + u * u)) / C_ATAN**3


def atan_coeff(k):
    return (-1) ** k * C_ATAN ** (2 * k) / (2 * k + 1)


def alg_f(x):
    return x / mp.sqrt(1 + x * x)


def alg_F(x):  # noqa: N802
    return mp.sqrt(1 + x * x) - 1


def alg_F2(x):  # noqa: N802
    return (x * mp.sqrt(1 + x * x) + mp.asinh(x)) / 2 - x


def alg_coeff(k):
    return mp.binomial(mp.mpf(-1) / 2, k)


CURVES = [
    Curve("Atan", atan_f, atan_F, atan_F2, atan_coeff),
    Curve("Algebraic", alg_f, alg_F, alg_F2, alg_coeff),
]


def centres():
    out = []
    for e in range(MIN_EXP, MAX_EXP + 1):
        base = mp.mpf(2) ** e
        for s in range(SUB):
            lo = base * (1 + mp.mpf(s) / SUB)
            hi = base * (1 + mp.mpf(s + 1) / SUB)
            out.append((lo, hi, (lo + hi) / 2))
    return out


def taylor(curve, c):
    """b_0 .. b_MAX_DEGREE of F2 around c."""
    fd = mp.taylor(curve.f, c, MAX_DEGREE - 2)  # f^(i)(c) / i!
    b = [curve.F2(c), curve.F(c)]
    for j in range(2, MAX_DEGREE + 1):
        i = j - 2
        b.append(fd[i] * mp.factorial(i) / mp.factorial(j))
    return b


def interval_error(curve, lo, hi, c, b, degree):
    worst2 = worst1 = mp.mpf(0)
    for s in range(-PROBES, PROBES + 1):
        x = c + (hi - lo) / 2 * s / PROBES
        t = x - c
        p2 = sum(b[j] * t**j for j in range(degree + 1))
        p1 = sum(j * b[j] * t ** (j - 1) for j in range(1, degree + 1))
        worst2 = max(worst2, abs(p2 - curve.F2(x)) / abs(curve.F2(x)))
        worst1 = max(worst1, abs(p1 - curve.F(x)) / abs(curve.F(x)))
    return worst2, worst1


def series(curve):
    """F2 = a^3 sum s_k a^(2k), F = a^2 sum r_k a^(2k) on (0, 2^MIN_EXP)."""
    s_all, r_all = [], []
    for i in range(40):
        k = 2 * i + 1  # f term a_k x^k
        a = curve.odd_coeff(i)
        r_all.append(a / (k + 1))  # F term x^(k+1)
        s_all.append(a / ((k + 1) * (k + 2)))  # F2 term x^(k+2)
    edge = mp.mpf(2) ** MIN_EXP
    probes = [edge * s / 32 for s in range(1, 33)]
    for terms in range(2, len(s_all) + 1):
        ok = True
        for a in probes:
            p2 = a**3 * sum(s_all[k] * a ** (2 * k) for k in range(terms))
            p1 = a**2 * sum(r_all[k] * a ** (2 * k) for k in range(terms))
            if abs(p2 - curve.F2(a)) > REL_LIMIT * abs(curve.F2(a)):
                ok = False
                break
            if abs(p1 - curve.F(a)) > REL_LIMIT * abs(curve.F(a)):
                ok = False
                break
        if ok:
            return s_all[:terms], r_all[:terms]
    raise SystemExit(f"{curve.name}: series does not converge below 2^{MIN_EXP}")


def design(curve):
    cs = centres()
    tables = [taylor(curve, c) for _, _, c in cs]
    for degree in range(4, MAX_DEGREE + 1):
        errs = [
            interval_error(curve, lo, hi, c, b, degree) for (lo, hi, c), b in zip(cs, tables, strict=True)
        ]
        worst2 = max(e[0] for e in errs)
        worst1 = max(e[1] for e in errs)
        if worst2 < REL_LIMIT and worst1 < REL_LIMIT:
            return cs, [b[: degree + 1] for b in tables], degree, worst2, worst1
    raise SystemExit(f"{curve.name}: no degree up to {MAX_DEGREE} meets 2^-58")


def d(v) -> str:
    return repr(float(v))


def emit(curve) -> list[str]:
    cs, tables, degree, worst2, worst1 = design(curve)
    s2, s1 = series(curve)
    name = curve.name
    print(
        f"{name}: {len(cs)} intervals, degree {degree}, series {len(s2)} terms, "
        f"truncation F2 {mp.nstr(worst2, 3)}, F {mp.nstr(worst1, 3)}"
    )
    lines = [
        f"/// {name} curve: degree {degree}; truncation error relative to the value (mpmath, 60 digits):",
        f"/// F2 {mp.nstr(worst2, 3)}, F {mp.nstr(worst1, 3)}; series below 2^{MIN_EXP}: {len(s2)} terms.",
        f"struct {name} {{",
        f"    static constexpr int kDegree = {degree};",
        f"    static constexpr int kSeriesTerms = {len(s2)};",
        "    /// F2(a) = a^3 sum_k kSeriesF2[k] a^(2k) and F(a) = a^2 sum_k kSeriesF[k] a^(2k) below kLo.",
        "    static constexpr std::array<double, kSeriesTerms> kSeriesF2{{"
        + ", ".join(d(v) for v in s2)
        + "}};",
        "    static constexpr std::array<double, kSeriesTerms> kSeriesF{{"
        + ", ".join(d(v) for v in s1)
        + "}};",
        "    static constexpr std::array<double, kIntervals> kCentre{{",
    ]
    lines += [f"        {d(c)}," for _, _, c in cs]
    lines.append("    }};")
    lines.append("    static constexpr std::array<std::array<double, kDegree + 1>, kIntervals> kF2{{")
    lines += ["        {" + ", ".join(d(v) for v in b) + "}," for b in tables]
    lines.append("    }};")
    lines.append("    /// kF[k][j] = (j + 1) kF2[k][j + 1], rounded once from the exact values.")
    lines.append("    static constexpr std::array<std::array<double, kDegree>, kIntervals> kF{{")
    lines += ["        {" + ", ".join(d((j + 1) * b[j + 1]) for j in range(degree)) + "}," for b in tables]
    lines.append("    }};")
    lines.append("};")
    return lines


def main() -> None:
    intervals = (MAX_EXP - MIN_EXP + 1) * SUB
    lines = [
        "#pragma once",
        "// GENERATED by tools/dsp_design/design_waveshaper_tables.py. Do not edit by hand;",
        "// rerun the script.",
        "// Taylor tables of the atan and algebraic waveshaper antiderivatives (DECISIONS D-022): every",
        f"// binade [2^e, 2^(e+1)), {MIN_EXP} <= e <= {MAX_EXP}, split into {SUB} equal intervals centred at",
        "// c_k; F2(c + t) = sum_j kF2[k][j] t^j and F(c + t) = sum_j kF[k][j] t^j (its derivative),",
        "// t = |x| - c.",
        "// Index of |x| in [kLo, kHi): (exponent - kMinExp) * kSub + the top kSubBits mantissa bits.",
        "",
        "#include <array>",
        "",
        "namespace km::dsp::waveshaper_tables {",
        "",
        f"inline constexpr int kMinExp = {MIN_EXP};",
        f"inline constexpr int kMaxExp = {MAX_EXP};",
        f"inline constexpr int kSubBits = {SUB_BITS};",
        "inline constexpr int kSub = 1 << kSubBits;",
        f"inline constexpr int kIntervals = {intervals};",
        f"inline constexpr double kLo = {d(mp.mpf(2) ** MIN_EXP)}; // 2^kMinExp",
        f"inline constexpr double kHi = {d(mp.mpf(2) ** (MAX_EXP + 1))}; // 2^(kMaxExp + 1)",
        "",
    ]
    for curve in CURVES:
        lines += emit(curve)
        lines.append("")
    lines.append("} // namespace km::dsp::waveshaper_tables")
    lines.append("")
    OUT.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    print(f"-> {OUT}")


if __name__ == "__main__":
    main()
