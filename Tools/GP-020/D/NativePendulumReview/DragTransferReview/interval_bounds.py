"""DEC035-P: conditional damping bounds, not native calibration or an adapter.

All arithmetic on supplied numbers is exact rational arithmetic. Floats mean
their exact binary64 values; use Fraction for deliberate rational horizons.
No implied coefficient, override, elapsed tolerance, or fitted Box2D value.
"""
from dataclasses import dataclass
from fractions import Fraction
from math import isfinite, prod


MAX_STEPS = 64  # Same domain cap as DragTransfer.h finiteMatch.
F32_MAX = Fraction((2**24 - 1) * 2**104)
F32_HALF_MIN = Fraction(1, 2**150)  # round-to-nearest-even zero boundary
F32_OVERFLOW = Fraction(2**128 - 2**103)


@dataclass(frozen=True)
class Bounds:
    status: str
    lower: Fraction | None = None
    upper: Fraction | None = None
    lower_box: str | None = None
    upper_box: str | None = None
    missing: tuple[str, ...] = ()


def _number(value):
    if type(value) not in (int, float, Fraction):
        raise ValueError("expected a real int, float or Fraction")
    if type(value) is float and not isfinite(value):
        raise ValueError("nonfinite number")
    return Fraction(value)


def _retention(coefficient, steps):
    return prod((max(Fraction(0), 1 - coefficient * dt) for dt in steps),
                start=Fraction(1))


def _box_status(multiplier, h, count):
    # Box2D's conditional equal-substep law is (1+b*h)^(-count).
    # Test necessary binary32 scalar ranges WITHOUT estimating b or rounding
    # the exact retained multiplier. No claim of exact float recurrence match.
    if multiplier == 0:
        return "ZERO_NO_FINITE_REAL_EQUIVALENT"
    if h <= F32_HALF_MIN or h >= F32_OVERFLOW:
        return "FINITE_REAL_FLOAT32_STEP_UNREPRESENTABLE"
    if multiplier == 1:
        return "ZERO_COEFFICIENT"
    if multiplier < (1 + F32_MAX * h) ** (-count):
        return "FINITE_REAL_FLOAT32_COEFFICIENT_OVERFLOW"
    if multiplier >= (1 + F32_HALF_MIN * h) ** (-count):
        return "FINITE_REAL_FLOAT32_COEFFICIENT_ROUNDS_TO_ZERO"
    return "FINITE_REAL_FLOAT32_NOT_CERTIFIED"


def interval_bounds(*, coefficient_low=None, coefficient_high=None,
                    chaos_steps=None, horizon=None, box_substeps=None,
                    override=None):
    """Return inclusive bounds for a supplied exact positive step sequence.

    Negative explicit override is the *conditional* inactive branch of the
    pinned source law; this is not native attestation. Nonnegative override
    cannot be used to transfer the body property. Endpoints also bound any
    per-step coefficient inside the same interval. Exact common horizon only;
    reject disagreement rather than silently rescale a step or infer timing.
    Endpoint Box2D statuses are analytical diagnostics, not recommendations.
    """
    required = {"coefficient_low": coefficient_low,
                "coefficient_high": coefficient_high,
                "chaos_steps": chaos_steps, "horizon": horizon,
                "box_substeps": box_substeps, "override": override}
    missing = tuple(name for name, value in required.items() if value is None)
    if missing:
        return Bounds("MISSING_INPUT", missing=missing)
    try:
        low, high, elapsed, ov = map(_number, (coefficient_low,
                                                coefficient_high, horizon, override))
        if low < 0 or high < low or elapsed <= 0:
            return Bounds("INVALID_INPUT")
        if type(box_substeps) is not int or not 1 <= box_substeps <= MAX_STEPS:
            return Bounds("INVALID_INPUT")
        if type(chaos_steps) not in (tuple, list) or not 1 <= len(chaos_steps) <= MAX_STEPS:
            return Bounds("INVALID_INPUT")
        steps = tuple(map(_number, chaos_steps))
        if any(dt <= 0 for dt in steps):
            return Bounds("INVALID_INPUT")
    except (ValueError, TypeError, OverflowError):
        return Bounds("INVALID_INPUT")
    if ov >= 0:
        return Bounds("UNSUPPORTED_OVERRIDE")
    if sum(steps, Fraction(0)) != elapsed:
        return Bounds("HORIZON_MISMATCH")
    lower = _retention(high, steps)
    upper = _retention(low, steps)
    h = elapsed / box_substeps
    status = ("ALL_CLAMPED_TO_ZERO" if upper == 0 else
              "ZERO_POSSIBLE" if lower == 0 else "POSITIVE_ENVELOPE")
    return Bounds(status, lower, upper, _box_status(lower, h, box_substeps),
                  _box_status(upper, h, box_substeps))
