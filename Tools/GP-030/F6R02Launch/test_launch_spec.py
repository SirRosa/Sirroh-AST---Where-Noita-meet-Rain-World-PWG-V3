"""New DEC028 dry-run cases, no original launcher or native tests."""
import copy
import unittest
import launch_spec as s


class LaunchSpecTests(unittest.TestCase):
    def setUp(self):
        self.spec = s.make_spec()

    def check_rejected(self, x, reason):
        result = s.validate_spec(x)
        self.assertEqual(result["status"], "DRY_RUN_REJECTED")
        self.assertIn(reason, result["errors"])

    def test_candidate(self):
        x = s.dry_run()
        self.assertEqual(x["validation"]["status"], "DRY_RUN_VALIDATED_SCOPED")
        self.assertEqual(x["readiness"]["runtime_readiness"], "NOT_READY_FOR_RUNTIME")
        self.assertFalse(x["readiness"]["native_pass"])

    def test_shared_field_arguments(self):
        for role in ("host", "client"):
            args = self.spec["roles"][role]["argv_template"]
            for arg in ("-PWGv3J1WorldId=17", "-PWGv3J1FloorBottom=2",
                        "-PWGv3J1FloorThickness=1", "-PWGv3J1RemovalHalfCells=6",
                        "-PWGv3D32FixedNP", "-PWGv3J3TerrainMP", s.NP_OVERRIDE,
                        "-ResX=1600", "-ResY=900"):
                self.assertEqual(args.count(arg), 1)
            self.assertFalse(any("attached" in a.casefold() for a in args))

    def test_expected_effective_not_seed_cli(self):
        for role in ("host", "client"):
            row = self.spec["roles"][role]
            self.assertEqual(row["expected_effective"], s.effective_config())
            self.assertEqual(row["expected_effective"]["effective_seed"], 847)
            self.assertFalse(any(a.startswith("-PWGv3Seed=") for a in row["argv_template"]))

    def test_role_specific_args(self):
        h, c = (self.spec["roles"][r]["argv_template"] for r in ("host", "client"))
        self.assertTrue(h[2].endswith("?listen"))
        self.assertEqual(c[2], "127.0.0.1:<FRESH_PORT>")
        self.assertIn("-PWGv3D2Pilot", h)
        self.assertNotIn("-PWGv3D2Pilot", c)
        self.assertIn("-UserDir=<PRIVATE_HOST_ROOT>", h)
        self.assertIn("-UserDir=<PRIVATE_CLIENT_ROOT>", c)

    def test_identity_unresolved(self):
        for role in ("host", "client"):
            args = self.spec["roles"][role]["argv_template"]
            self.assertIn("-PWGv3Commit=<D10_SOURCE>", args)
            self.assertIn("-PWGv3Build=<D10_BUILD>", args)
        self.assertEqual(self.spec["future_export_opt_in"], "UNSPECIFIED_BY_D10")

    def test_candidate_nominal_landmarks(self):
        p = s.nominal_projection(1600, 900)
        self.assertEqual(len(p["landmarks_world_xz_cm"]), 15)
        self.assertEqual(p["landmarks_world_xz_cm"][6:12],
                         [(-45, 25), (-25, 25), (-15, 25),
                          (15, 25), (35, 25), (45, 25)])
        self.assertEqual(p["min_world_separation_cm"], 10)
        self.assertEqual(p["ortho_width_cm"], 2680)
        self.assertAlmostEqual(p["nominal_10cm_pixels"], 16000/2680)
        self.assertGreaterEqual(p["nominal_min_rounded_chebyshev_px"], 5)
        self.assertTrue(p["native_plan_guard_analytical"])
        self.assertEqual(p["actual_projection"], "NOT_RUN")

    def test_old_880_rejected(self):
        x = s.dry_run(880, 540)["validation"]
        self.assertEqual(x["status"], "DRY_RUN_REJECTED")
        self.assertIn("minimum_requested_viewport_width", x["errors"])
        self.assertIn("native_pair_guard", x["errors"])
        self.assertFalse(x["projection"]["native_plan_guard_analytical"])

    def test_policy_below_1600_even_if_rounding_fits(self):
        self.check_rejected(s.make_spec(1599, 900), "minimum_requested_viewport_width")

    def test_pixel_cap(self):
        self.check_rejected(s.make_spec(4096, 2160), "native_dimension_cap")

    def test_height_and_offscreen(self):
        self.check_rejected(s.make_spec(1600, 64), "nominal_offscreen")

    def test_invalid_dimension(self):
        for w in (0, -1, True, 1600.0):
            with self.subTest(w=w), self.assertRaises(ValueError):
                s.make_spec(w, 900)

    def test_larger_nominal_viewport(self):
        self.assertEqual(s.dry_run(1920, 1080)["validation"]["status"],
                         "DRY_RUN_VALIDATED_SCOPED")

    def test_wrong_role_world_or_legacy_geometry(self):
        for flag, bad in (
            ("-PWGv3J1WorldId=17", "-PWGv3J1WorldId=18"),
            ("-PWGv3J1FloorBottom=2", "-PWGv3J1FloorBottom=1"),
            ("-PWGv3J1FloorThickness=1", "-PWGv3J1FloorThickness=2"),
            ("-PWGv3J1RemovalHalfCells=6", "-PWGv3J1RemovalHalfCells=20"),
            ("-ResX=1600", "-ResX=880"),
        ):
            x = copy.deepcopy(self.spec)
            args = x["roles"]["client"]["argv_template"]
            args[args.index(flag)] = bad
            self.check_rejected(x, "client_argv_mismatch")

    def test_attached_case_insensitive(self):
        self.spec["roles"]["host"]["argv_template"].append("-pwgV3J3aTTACHEDpilot")
        self.check_rejected(self.spec, "host_attached_forbidden")

    def test_duplicate_flag(self):
        self.spec["roles"]["client"]["argv_template"].append("-PWGv3J1FloorBottom=2")
        self.check_rejected(self.spec, "client_argv_mismatch")

    def test_role_directory_not_shared(self):
        args = self.spec["roles"]["client"]["argv_template"]
        args[args.index("-UserDir=<PRIVATE_CLIENT_ROOT>")] = "-UserDir=<PRIVATE_HOST_ROOT>"
        self.check_rejected(self.spec, "client_argv_mismatch")

    def test_effective_profile_and_seed_mismatch(self):
        for key, bad in (("effective_seed", 0), ("profile", "Attached"), ("np_protocol", 5),
                         ("ortho_width_cm", 1340), ("min_landmark_separation_cm", 20)):
            x = copy.deepcopy(self.spec)
            x["roles"]["client"]["expected_effective"][key] = bad
            self.check_rejected(x, "client_effective_config_mismatch")

    def test_tx1_only_not_ready(self):
        x = s.readiness({key: "synthetic-reference-only" for key in s.REQUIRED_EVIDENCE
                         if "tx1" in key})
        self.assertEqual(x["runtime_readiness"], "NOT_READY_FOR_RUNTIME")
        self.assertIn("actual_tx2_delta_export", x["missing"])
        self.assertIn("actual_tx2_authority_activation_receipt", x["missing"])
        self.assertFalse(x["tx2_references_complete"])

    def test_tx2_missing_export_or_receipt_not_ready(self):
        for missing in ("actual_tx2_delta_export", "actual_tx2_cutover_export",
                        "actual_tx2_authority_activation_receipt",
                        "actual_tx2_matching_peer_install_np_presentation"):
            record = {k: "synthetic-reference-only" for k in s.REQUIRED_EVIDENCE}
            record.pop(missing)
            x = s.readiness(record)
            self.assertIn(missing, x["missing"])
            self.assertEqual(x["runtime_readiness"], "NOT_READY_FOR_RUNTIME")

    def test_complete_references_do_not_authorize(self):
        x = s.readiness({k: "synthetic-reference-only" for k in s.REQUIRED_EVIDENCE})
        self.assertFalse(x["missing"])
        self.assertEqual(x["evidence_status"], "INDEPENDENT_REVIEW_REQUIRED")
        self.assertEqual(x["runtime_readiness"], "NOT_READY_FOR_RUNTIME")
        self.assertFalse(x["native_pass"])
        self.assertEqual(x["source_authentication"], "NOT_PERFORMED")

    def test_tx1_only_transition_contract_rejected(self):
        self.spec["expected_transition"]["next_tx"] = 1
        self.check_rejected(self.spec, "spec_contract")

    def test_no_invented_export_switch(self):
        self.spec["future_export_opt_in"] = "-ImaginaryExport"
        self.check_rejected(self.spec, "spec_contract")


if __name__ == "__main__":
    unittest.main(verbosity=2)
