"""The hand-written forward difference of the pitch formula fit equals SciPy's ``"2-point"``.

The fit has near-equal local minima, so a derivative that differs in the last bit can move a curve
by tens of cents. ``_forward_jacobian`` exists only to save time and must not change any number.
"""

from __future__ import annotations

from collections.abc import Callable

import numpy as np
import pytest
from scipy.optimize import least_squares

from kicklab.features import pitch as pt

LOWER = np.array([10.0, 0.0, 1.0, 0.3])
UPPER = np.array([60.0, 72.0, 1000.0, 3.0])
T_MS = np.arange(30.0, 600.0, 5.0)


def _residual(seed: int) -> Callable[[np.ndarray], np.ndarray]:
    rng = np.random.default_rng(seed)
    measured = pt.envelope_model(T_MS, 30.0, 30.0, 40.0, 1.2) + rng.standard_t(2, len(T_MS))

    def residual(p: np.ndarray) -> np.ndarray:
        return pt.envelope_model(T_MS, *p) - measured

    return residual


@pytest.mark.parametrize(
    "start",
    [
        [30.0, 20.0, 40.0, 1.0],
        LOWER.tolist(),  # every parameter on its lower bound
        UPPER.tolist(),  # a step upwards would leave the bounds: it turns around
        [10.0, 72.0, 1.0, 3.0],
    ],
)
@pytest.mark.parametrize("seed", range(5))
def test_the_fit_is_identical_to_scipy_two_point(seed: int, start: list[float]) -> None:
    residual = _residual(seed)
    options = {
        "x0": start,
        "bounds": (LOWER, UPPER),
        "loss": "soft_l1",
        "f_scale": 0.3,
        "x_scale": "jac",
    }
    reference = least_squares(residual, **options)
    ours = least_squares(
        residual,
        jac=lambda p: pt._forward_jacobian(residual, p, residual(p), LOWER, UPPER),
        **options,
    )
    np.testing.assert_array_equal(ours.x, reference.x)
    np.testing.assert_array_equal(ours.jac, reference.jac)


def test_a_step_never_leaves_the_bounds() -> None:
    seen: list[np.ndarray] = []
    residual = _residual(0)

    def recording(p: np.ndarray) -> np.ndarray:
        seen.append(p.copy())
        return residual(p)

    lower = np.array([30.0, 20.0, 40.0, 1.0])
    upper = lower + 1e-9  # narrower than the default step on both sides
    pt._forward_jacobian(recording, lower.copy(), residual(lower), lower, upper)
    assert len(seen) == 4
    assert all(np.all(p >= lower) and np.all(p <= upper) for p in seen)
