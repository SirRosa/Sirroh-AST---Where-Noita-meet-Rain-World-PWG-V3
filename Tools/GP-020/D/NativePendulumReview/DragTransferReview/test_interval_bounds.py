"""Synthetic, Python-only DEC035-P tests. R04 is timing context only."""
import unittest
from fractions import Fraction as F
from math import prod

from interval_bounds import interval_bounds


T = F(1, 10)
EQUAL = (T / 2, T / 2)
UNEQUAL = (T / 4, 3 * T / 4)


def evaluate(low=1, high=2, **changes):
    args = dict(coefficient_low=low, coefficient_high=high, chaos_steps=EQUAL,
                horizon=T, box_substeps=4, override=-1)
    args.update(changes)
    return interval_bounds(**args)


class IntervalBoundsTests(unittest.TestCase):
    def assert_rejected(self, result, status):
        self.assertEqual(result.status, status)
        self.assertIsNone(result.lower)
        self.assertIsNone(result.upper)
        self.assertIsNone(result.lower_box)
        self.assertIsNone(result.upper_box)

    def test_zero_coefficient(self):
        result = evaluate(0, 0)
        self.assertEqual((result.lower, result.upper), (1, 1))
        self.assertEqual((result.lower_box, result.upper_box),
                         ("ZERO_COEFFICIENT", "ZERO_COEFFICIENT"))

    def test_point_interval_exact_analytic_product(self):
        c = F(3, 2)
        result = evaluate(c, c, chaos_steps=UNEQUAL)
        expected = prod(1 - c * dt for dt in UNEQUAL)
        self.assertEqual((result.lower, result.upper), (expected, expected))
        self.assertEqual(result.status, "POSITIVE_ENVELOPE")
        self.assertEqual(result.lower_box, "FINITE_REAL_FLOAT32_NOT_CERTIFIED")

    def test_positive_interval_contains_endpoint_and_interior_products(self):
        result = evaluate(1, 3, chaos_steps=UNEQUAL)
        self.assertEqual(result.lower, prod(1 - 3 * dt for dt in UNEQUAL))
        self.assertEqual(result.upper, prod(1 - dt for dt in UNEQUAL))
        for c in (F(1), F(5, 4), F(2), F(11, 4), F(3)):
            self.assertLessEqual(result.lower, prod(1 - c * dt for dt in UNEQUAL))
            self.assertLessEqual(prod(1 - c * dt for dt in UNEQUAL), result.upper)
        # Even independently varied coefficients inside the interval are bounded.
        mixed = (1 - UNEQUAL[0]) * (1 - 3 * UNEQUAL[1])
        self.assertLessEqual(result.lower, mixed)
        self.assertLessEqual(mixed, result.upper)

    def test_variable_dt_same_horizon_changes_retention(self):
        equal = evaluate(2, 2)
        uneven = evaluate(2, 2, chaos_steps=UNEQUAL)
        self.assertEqual(sum(EQUAL), sum(UNEQUAL))
        self.assertEqual(equal.lower, F(81, 100))
        self.assertEqual(uneven.lower, F(323, 400))
        self.assertLess(uneven.lower, equal.lower)
        self.assertEqual(uneven.lower, evaluate(2, 2, chaos_steps=UNEQUAL[::-1]).lower)

    def test_clamp_possible_only_upper_coefficient(self):
        result = evaluate(1, 15, chaos_steps=UNEQUAL)
        self.assertEqual(result.status, "ZERO_POSSIBLE")
        self.assertEqual(result.lower, 0)
        self.assertGreater(result.upper, 0)
        self.assertEqual(result.lower_box, "ZERO_NO_FINITE_REAL_EQUIVALENT")
        self.assertEqual(result.upper_box, "FINITE_REAL_FLOAT32_NOT_CERTIFIED")

    def test_exact_clamp_boundary_all_zero(self):
        result = evaluate(20, 25)
        self.assertEqual(result.status, "ALL_CLAMPED_TO_ZERO")
        self.assertEqual((result.lower, result.upper), (0, 0))
        self.assertEqual(result.upper_box, "ZERO_NO_FINITE_REAL_EQUIVALENT")

    def test_override_zero_and_positive_rejected(self):
        for override in (0, F(1, 4)):
            with self.subTest(override=override):
                self.assert_rejected(evaluate(override=override), "UNSUPPORTED_OVERRIDE")

    def test_missing_coefficient_and_override_explicit(self):
        result = evaluate(None, None, override=None)
        self.assert_rejected(result, "MISSING_INPUT")
        self.assertEqual(result.missing, ("coefficient_low", "coefficient_high", "override"))
        for name in ("coefficient_low", "coefficient_high", "override",
                     "chaos_steps", "horizon", "box_substeps"):
            with self.subTest(name=name):
                result = evaluate(**{name: None})
                self.assert_rejected(result, "MISSING_INPUT")
                self.assertEqual(result.missing, (name,))

    def test_invalid_coefficient_interval(self):
        for low, high in ((-1, 2), (3, 2), (False, 2), ("1", 2)):
            with self.subTest(low=low, high=high):
                self.assert_rejected(evaluate(low, high), "INVALID_INPUT")

    def test_invalid_steps_and_substeps(self):
        for changes in (dict(chaos_steps=()), dict(chaos_steps=(0, T)),
                        dict(chaos_steps=(-T, 2*T)), dict(chaos_steps=(T/65,)*65),
                        dict(box_substeps=0), dict(box_substeps=65),
                        dict(box_substeps=True), dict(horizon=0)):
            with self.subTest(changes=changes):
                self.assert_rejected(evaluate(**changes), "INVALID_INPUT")

    def test_nonfinite_inputs(self):
        for name in ("coefficient_low", "coefficient_high", "horizon", "override", "chaos_steps"):
            for value in (float("nan"), float("inf"), -float("inf")):
                with self.subTest(name=name, value=value):
                    if name == "chaos_steps":
                        value = (value,)
                    self.assert_rejected(evaluate(**{name: value}), "INVALID_INPUT")

    def test_horizon_mismatch_rejected_without_rescaling(self):
        self.assert_rejected(evaluate(horizon=2*T), "HORIZON_MISMATCH")
        self.assert_rejected(evaluate(horizon=T+F(1, 2**100)), "HORIZON_MISMATCH")

    def test_positive_multiplier_finite_real_but_float32_overflow(self):
        # Exact positive retained multiplier, far below even binary64 range.
        c = (1 - F(1, 2**1200)) / T
        result = evaluate(c, c, chaos_steps=(T,), box_substeps=1)
        self.assertEqual(result.lower, F(1, 2**1200))
        self.assertGreater(result.lower, 0)
        self.assertEqual(result.lower_box, "FINITE_REAL_FLOAT32_COEFFICIENT_OVERFLOW")

    def test_positive_damping_inverse_rounds_to_zero_in_float32(self):
        c = F(1, 2**160)
        result = evaluate(c, c, chaos_steps=(T,), box_substeps=1)
        self.assertLess(result.upper, 1)
        self.assertEqual(result.upper_box, "FINITE_REAL_FLOAT32_COEFFICIENT_ROUNDS_TO_ZERO")

    def test_binary32_scalar_boundaries(self):
        max32 = (2**24 - 1) * 2**104
        half_min32 = F(1, 2**150)
        for b, expected in ((max32, "FINITE_REAL_FLOAT32_NOT_CERTIFIED"),
                            (max32+1, "FINITE_REAL_FLOAT32_COEFFICIENT_OVERFLOW"),
                            (half_min32, "FINITE_REAL_FLOAT32_COEFFICIENT_ROUNDS_TO_ZERO"),
                            (half_min32*2, "FINITE_REAL_FLOAT32_NOT_CERTIFIED")):
            with self.subTest(b=b):
                retention = 1 / (1 + b*T)
                c = (1-retention) / T
                result = evaluate(c, c, chaos_steps=(T,), box_substeps=1)
                self.assertEqual(result.lower, retention)
                self.assertEqual(result.lower_box, expected)

    def test_unrepresentable_box_step_same_horizon(self):
        # Stress horizons differ from nominal T, but each comparison is exact.
        for horizon in (F(1, 2**150), F(2**128)):
            with self.subTest(horizon=horizon):
                result = evaluate(0, 0, chaos_steps=(horizon,), horizon=horizon,
                                  box_substeps=1)
                self.assertEqual(result.lower, 1)
                self.assertEqual(result.lower_box, "FINITE_REAL_FLOAT32_STEP_UNREPRESENTABLE")

    def test_r04_published_timing_only_does_not_supply_native_parameters(self):
        # Published decimal durations from R04 terminal; not a new raw receipt.
        steps = (F("0.016407580673694612"),)*5 + (F("0.015125799924135208"),)*3
        exact_printed_sum = sum(steps)
        self.assertEqual(exact_printed_sum, F("0.127415303140878684"))
        result = interval_bounds(chaos_steps=steps, horizon=exact_printed_sum,
                                 box_substeps=4)
        self.assert_rejected(result, "MISSING_INPUT")
        self.assertEqual(result.missing, ("coefficient_low", "coefficient_high", "override"))


if __name__ == "__main__":
    unittest.main()
