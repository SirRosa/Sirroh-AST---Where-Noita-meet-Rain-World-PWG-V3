"""New DEC024-A synthetic Python checks only; no prior suites."""
import unittest
import review as r


def record():
    return {"profile": "legacy_np3", "owners": [[-1, 0], [0, 0]],
            "removals_by_owner": [6, 6], "side": 128, "residents": 12,
            "thickness": 1, "half": 6, "base_tx": 1, "next_tx": 2,
            "floor_bottom": 2, "total_runs": 6, "sink_count": 2,
            "invalidation_count": 4,
            **{key: "synthetic-only-reference" for key in r.REQUIRED_REFS}}


class BudgetTests(unittest.TestCase):
    def test_writer_widths(self):
        self.assertEqual((r.STAMP, r.ACTIVATION, r.HEADER, r.OWNER_META,
                          r.INVALIDATION, r.METADATA_FIXED, r.DELTA_FIXED),
                         (32, 148, 228, 320, 329, 651, 883))
        self.assertEqual(r.SNAPSHOT_PRIOR, 393625)

    def test_initial_retained_calibration(self):
        self.assertEqual(r.initial_size(), 394508)
        self.assertEqual(len(r.fragments(r.initial_size())), 25)
        self.assertEqual(r.fragments(r.initial_size())[-1], 1292)

    def test_historical_delta_count_calibration(self):
        self.assertEqual(r.payload_size("delta", 16, 2, 4), 2299)
        self.assertEqual((2299 - 883 - 16 * 5 - 2 * 10) // 329, 4)
        self.assertEqual((2299 - 883 - 16 * 5 - 2 * 10) % 329, 0)

    def test_min_conditional(self):
        self.assertEqual(r.conditional_min(4), 2279)
        self.assertEqual(r.fragments(2279), (2279,))

    def test_variable_counts(self):
        self.assertEqual(r.conditional_min(0), 963)
        self.assertEqual(r.conditional_min(1) - r.conditional_min(0), 329)
        self.assertEqual(r.conditional_min(4, 2) - r.conditional_min(4, 1), 10)
        self.assertEqual(r.conditional_min(128), 43075)
        self.assertEqual(len(r.fragments(43075)), 3)

    def test_snapshot_with_transition(self):
        self.assertEqual(r.payload_size("snapshot", 12, 2, 4),
                         2279 + 393625)

    def test_zero_and_type_rejected(self):
        for size in (0, -1, True, 1.0):
            with self.subTest(size=size), self.assertRaises(ValueError):
                r.fragments(size)

    def test_part_boundary(self):
        self.assertEqual(r.fragments(16384), (16384,))
        self.assertEqual(r.fragments(16385), (16384, 1))
        self.assertEqual(r.fragments(1), (1,))

    def test_message_boundary(self):
        self.assertEqual(r.fragments(1048576), (16384,) * 64)
        with self.assertRaises(ValueError):
            r.fragments(1048577)

    def test_authority_independent_from_codec(self):
        self.assertTrue(r.authority_cell_budget(512))
        self.assertFalse(r.authority_cell_budget(513))
        self.assertFalse(r.authority_cell_budget(0))
        self.assertGreater(r.payload_size("delta", 513, 2, 4), 0)
        self.assertGreater(r.payload_size("delta", 32768, 2, 128), 0)
        with self.assertRaises(ValueError):
            r.payload_size("delta", 32769, 2, 4)

    def test_invalid_metadata_count(self):
        for args in (("delta", 12, 3, 4), ("delta", 12, 2, 129),
                     ("delta", -1, 2, 4), ("unknown", 12, 2, 4),
                     ("delta", True, 2, 4)):
            with self.subTest(args=args), self.assertRaises(ValueError):
                r.payload_size(*args)

    def test_wrong_profile(self):
        x = record()
        x["profile"] = "attached_np5"
        self.assertEqual(r.review_min(x)["status"], "INVALID")

    def test_wrong_owner_and_removal_distribution(self):
        for key, value in (("owners", [[0, 0], [1, 0]]),
                           ("removals_by_owner", [12, 0]),
                           ("removals_by_owner", [6.0, 6])):
            x = record()
            x[key] = value
            self.assertEqual(r.review_min(x)["status"], "INVALID")

    def test_missing_receipt_and_counts(self):
        x = record()
        del x["receipt_ref"]
        del x["invalidation_count"]
        y = r.review_min(x)
        self.assertEqual(y["status"], "UNKNOWN")
        self.assertIn("receipt_ref", y["missing"])
        self.assertIn("invalidation_count", y["missing"])
        self.assertIsNone(y["payload_bytes"])

    def test_missing_ordinary_args_not_assumed(self):
        x = record()
        del x["ordinary_argv_ref"]
        del x["floor_bottom"]
        del x["starts_ref"]
        y = r.review_min(x)
        self.assertEqual(y["status"], "UNKNOWN")
        self.assertEqual(y["payload_bytes"], 2279)
        self.assertIsNone(y["total_network_bytes"])

    def test_complete_synthetic_never_pass(self):
        y = r.review_min(record())
        self.assertEqual(y["status"], "REVIEW_REQUIRED")
        self.assertEqual((y["payload_bytes"], y["parts"]), (2279, 1))
        self.assertIsNone(y["total_network_bytes"])
        self.assertEqual(r.sheet()["runtime_readiness"], "NOT_READY_FOR_RUNTIME")

    def test_combined_interval_does_not_invent_splits(self):
        y = r.timing_split(combined_ms=1.9481)
        self.assertEqual(y["prepare_commit_combined"], {"status": "COMBINED", "ms": 1.9481})
        for key in ("prepare", "commit"):
            self.assertEqual(y[key], {"status": "NOT_MEASURED", "ms": None})

    def test_missing_or_invalid_timing(self):
        self.assertEqual(r.timing_split(prepare_ms=0)["prepare"]["status"], "MEASURED")
        self.assertIsNone(r.timing_split(prepare_ms=0)["commit"]["ms"])
        for value in (float("nan"), float("inf"), -1, True):
            with self.subTest(value=value), self.assertRaises(ValueError):
                r.timing_split(commit_ms=value)

    def test_ledger_never_promotes_old_metrics(self):
        self.assertTrue(all(row[3] in ("NOT_RUN", "NOT_MEASURED", "ANALYTICAL_CONDITIONAL")
                            for row in r.COVERAGE))
        self.assertEqual(r.review_min({})["status"], "UNKNOWN")
        self.assertTrue(r.review_min({})["missing"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
