"""Only new synthetic correlation cases; no CP112/CP114/DEC023 execution."""
import copy
import unittest

from review import PINNED, SCHEMA, review


def pair():
    # Entirely fabricated IDs and source digests, not runtime evidence.
    sources = {}
    def src(name, kind, producer="synthetic-observer"):
        sources[name] = {"kind": kind, "origin": "SYNTHETIC",
                         "artifact_sha256": "a" * 64, "locator": name,
                         "producer": producer}
        return name

    candidate = {**PINNED, "build_id": "synthetic-build", "engine_build": "synthetic-engine",
                 "module": "AST_PWGv3", "binary_sha256": "b" * 64,
                 "uht": "SUCCESS", "ubt": "SUCCESS", "source_ref": src("build", "BUILD")}
    module = {k: candidate[k] for k in ("build_id", "module", "binary_sha256")}
    module.update(load_token="load-1", source=src("module", "MODULE_LOAD"))
    local = {"role": "CLIENT", "world": 17, "local_world": "client-world-1",
             "session": "client-session-1", "field_epoch": 1, "domain_epoch": 9,
             "player": 257, "pawn_generation": 1}
    lease = {"tx": 1, "root": "root-1", "lease": "lease-1", "job": 1,
             "geometry_revision": 1, "activation_tick": 1, "origin_revision": 1,
             "digest": "c" * 64}
    feature = {"field_epoch": 1, "owner": [0, 0],
               "halo": [{"chunk": [x, z], "epoch": 1, "revision": 1}
                        for z in (-1, 0, 1) for x in (-1, 0, 1)],
               "start": [128, 3], "direction": 2, "origin_revision": 1}
    run = {"ghost_before": [129, 3], "a": [128, 3], "b": [0, 3],
           "ghost_after": [-1, 3], "direction": 2}

    def obs(name, ready, sequence, frame):
        auth = {k: local[k] for k in ("world", "field_epoch", "domain_epoch", "player", "pawn_generation")}
        auth.update({k: lease[k] for k in ("tx", "job", "geometry_revision",
                     "activation_tick", "origin_revision", "digest")})
        auth.update(frame=frame, receipt="receipt-" + name, authenticated=True,
                    channel="NATIVE_NP" if ready else "CUTOVER_PREPARATION",
                    source=src(name + "-auth", "AUTHORITY_RECEIPT"))
        return {"module": copy.deepcopy(module), "local": copy.deepcopy(local),
                "lease": copy.deepcopy(lease), "feature": copy.deepcopy(feature),
                "run": copy.deepcopy(run), "authority": auth,
                "presentation": {"state": "READY" if ready else "PENDING",
                                 "tx": 1, "root": "root-1", "lease": "lease-1",
                                 "transfer_serial": 7, "presented_serial": 7 if ready else 0,
                                 "source": src(name + "-presentation", "PRESENTATION")},
                "np": {"state": "READY" if ready else "PENDING",
                       "tx": 1 if ready else None, "frame": frame if ready else None,
                       "receipt": auth["receipt"] if ready else None,
                       "source": src(name + "-np", "NP_ALIGNMENT")},
                "latest": {"tx": 1 if ready else 0, "frame": frame if ready else 0,
                           "receipt": auth["receipt"] if ready else None,
                           "source": src(name + "-latest", "LATEST_RECEIPT")},
                "order": {"stream": "client-domain-clock-1", "sequence": sequence, "domain_frame": frame, "phase": "FORWARD",
                          "source": src(name + "-clock", "CLOCK")},
                "thread": {"game_thread": True, "source": src(name + "-thread", "THREAD")},
                "healthy": True, "np_required": True, "interactive": ready,
                "seed_token": "seed-after" if ready else None,
                "support": {"epoch": 9, "id": 42} if ready else None,
                "source": src(name + "-call", "SUPPORT_CALL")}
    before, after = obs("before", False, 10, 5), obs("after", True, 20, 6)
    binding = {k: copy.deepcopy(after[k]) for k in ("local", "lease", "feature", "run", "seed_token")}
    binding.update(receipt=after["authority"]["receipt"], support_sequence=20,
                   domain_frame=6, key={"epoch": 9, "id": 42}, matching_shapes=1,
                   current_binding_valid=True, full_shape_match=True, one_sided=True,
                   friction="0.7", source=src("binding", "LOCAL_BINDING", "synthetic-independent-observer"))
    return {"schema": SCHEMA, "mode": "SYNTHETIC", "candidate": candidate,
            "sources": sources, "before": before, "after": after, "binding": binding}


class Cases(unittest.TestCase):
    def expect(self, data, status, reason=None):
        result = review(data)
        self.assertEqual(result["status"], status, result)
        self.assertFalse(result["native_pass"])
        self.assertEqual(result["source_authentication"], "NOT_PERFORMED")
        if reason:
            self.assertTrue(any(reason in s for s in result["invalid"] + result["incomplete"]), result)

    def test_01_complete_pair_review_only(self):
        self.expect(pair(), "REVIEW_REQUIRED")

    def test_02_presentation_ready_but_np_pending(self):
        d = pair()
        d["before"]["presentation"].update(state="READY", presented_serial=7)
        self.expect(d, "REVIEW_REQUIRED")

    def test_03_missing_build_identity(self):
        d = pair()
        del d["candidate"]["binary_sha256"]
        self.expect(d, "INCOMPLETE", "binary_sha256")

    def test_04_missing_role(self):
        d = pair()
        d["after"]["local"]["role"] = "UNKNOWN"
        self.expect(d, "INCOMPLETE", "local.role")

    def test_05_wrong_epoch(self):
        d = pair()
        d["after"]["local"]["domain_epoch"] = 10
        self.expect(d, "INVALID", "domain_epoch")

    def test_06_wrong_world(self):
        d = pair()
        d["after"]["local"]["world"] = 18
        self.expect(d, "INVALID", "authority.local.world")

    def test_07_mismatched_local_lease(self):
        d = pair()
        d["after"]["lease"]["lease"] = "foreign-host-lease"
        self.expect(d, "INVALID", "pair.lease")

    def test_08_full_descriptor_ghost_changed(self):
        d = pair()
        d["after"]["run"]["ghost_after"] = [-2, 3]
        self.expect(d, "INVALID", "pair.run")

    def test_09_ambiguous_shape(self):
        d = pair()
        d["binding"]["matching_shapes"] = 2
        self.expect(d, "INVALID", "ambiguous")

    def test_10_missing_source(self):
        d = pair()
        del d["sources"]["after-np"]
        self.expect(d, "INCOMPLETE", "unresolved source")

    def test_11_nonforward_sequence(self):
        d = pair()
        d["after"]["order"]["sequence"] = 10
        self.expect(d, "INVALID", "nonforward")

    def test_12_resim_only(self):
        d = pair()
        d["before"]["order"]["phase"] = d["after"]["order"]["phase"] = "RESIM"
        self.expect(d, "INVALID", "resim")

    def test_13_wrong_latest_tx(self):
        d = pair()
        d["after"]["latest"]["tx"] = 2
        self.expect(d, "INVALID", "latest.tx")

    def test_14_cutover_is_not_native_np(self):
        d = pair()
        d["after"]["authority"]["channel"] = "CUTOVER_PREPARATION"
        self.expect(d, "INVALID", "cutover receipt")

    def test_15_wrong_presentation_serial(self):
        d = pair()
        d["after"]["presentation"]["presented_serial"] = 6
        self.expect(d, "INVALID", "presentation serial")

    def test_16_wrong_native_binding_id(self):
        d = pair()
        d["binding"]["key"]["id"] = 43
        self.expect(d, "INVALID", "binding: wrong ID")

    def test_17_wrong_native_key_epoch(self):
        d = pair()
        d["binding"]["key"]["epoch"] = 8
        self.expect(d, "INVALID", "binding: wrong ID/epoch")

    def test_18_missing_binding_id(self):
        d = pair()
        del d["binding"]["key"]["id"]
        self.expect(d, "INCOMPLETE", "binding.key.id")

    def test_19_missing_thread_provenance(self):
        d = pair()
        d["after"]["thread"]["source"] = "UNKNOWN"
        self.expect(d, "INCOMPLETE", "thread.source")

    def test_20_mock_cannot_substitute_native(self):
        d = pair()
        d["mode"] = "NATIVE_CLAIM"
        for s in d["sources"].values():
            s["origin"] = "NATIVE_TRACE"
        d["sources"]["after-presentation"]["origin"] = "PORTABLE_MOCK"
        self.expect(d, "INVALID", "mock/mixed")

    def test_21_native_claim_still_review_required(self):
        # Fabricated claim deliberately labelled native: no authentication
        # performed, still not native PASS. Never treat this fixture as evidence.
        d = pair()
        d["mode"] = "NATIVE_CLAIM"
        for s in d["sources"].values():
            s["origin"] = "NATIVE_TRACE"
        self.expect(d, "REVIEW_REQUIRED")

    def test_22_stale_binding_sequence(self):
        d = pair()
        d["binding"]["support_sequence"] = 10
        self.expect(d, "INVALID", "stale/uncorrelated")

    def test_23_no_independent_binding_witness(self):
        d = pair()
        d["sources"]["binding"]["producer"] = d["sources"]["after-call"]["producer"]
        self.expect(d, "INVALID", "separately attributed")

    def test_24_wrong_candidate_hash(self):
        d = pair()
        d["candidate"]["replica_ue"] = "d" * 40
        self.expect(d, "INVALID", "not exact CP114")

    def test_25_wrong_loaded_binary(self):
        d = pair()
        d["after"]["module"]["binary_sha256"] = "e" * 64
        self.expect(d, "INVALID", "module.binary_sha256")

    def test_26_no_support_before_required(self):
        d = pair()
        d["before"]["support"] = {"epoch": 9, "id": 42}
        self.expect(d, "INVALID", "pending denial")

    def test_27_invalid_binding_claim(self):
        d = pair()
        d["binding"]["current_binding_valid"] = False
        self.expect(d, "INVALID", "invalid current")

    def test_28_no_attached_successor(self):
        d = pair()
        d["after"]["lease"]["tx"] = 2
        self.expect(d, "INVALID", "not fixed attached tx1")

    def test_29_non_game_thread(self):
        d = pair()
        d["after"]["thread"]["game_thread"] = False
        self.expect(d, "INVALID", "not game-thread")

    def test_30_missing_provenance_origin(self):
        d = pair()
        del d["sources"]["after-call"]["origin"]
        self.expect(d, "INCOMPLETE", "origin")

    def test_31_untrusted_authority(self):
        d = pair()
        d["after"]["authority"]["authenticated"] = False
        self.expect(d, "INVALID", "not authenticated")

    def test_32_explicit_missing_resolved_support(self):
        d = pair()
        d["after"]["support"] = None
        self.expect(d, "INVALID", "missing resolved key")

    def test_33_unknown_provenance_is_not_false(self):
        d = pair()
        d["after"]["np"]["state"] = "UNKNOWN"
        self.expect(d, "INCOMPLETE", "np.state")

    def test_34_stale_domain_frame(self):
        d = pair()
        d["after"]["order"]["domain_frame"] = 4
        self.expect(d, "INVALID", "nonforward")

    def test_35_opaque_pointer_not_a_lease(self):
        d = pair()
        d["before"]["lease"]["lease"] = "0x1234abcd"
        self.expect(d, "INVALID", "lease.lease")

    def test_36_different_clock_stream(self):
        d = pair()
        d["after"]["order"]["stream"] = "other-clock"
        self.expect(d, "INVALID", "different observation clock stream")

    def test_37_different_clock_producer(self):
        d = pair()
        d["sources"]["after-clock"]["producer"] = "other-producer"
        self.expect(d, "INVALID", "different clock producer")

    def test_38_changed_presentation_reuses_event(self):
        d = pair()
        d["after"]["presentation"]["source"] = d["before"]["presentation"]["source"]
        self.expect(d, "INVALID", "pair.presentation: reused source event")

    def test_39_np_aliases_same_event_locator(self):
        d = pair()
        d["sources"]["after-np"]["locator"] = d["sources"]["before-np"]["locator"]
        self.expect(d, "INVALID", "pair.np: same event locator")

    def test_40_same_frame_forward_order_is_possible(self):
        d = pair()
        d["before"]["order"]["domain_frame"] = 6
        self.expect(d, "REVIEW_REQUIRED")


if __name__ == "__main__":
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(Cases)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    print(f"DEC024_C_WITNESS {result.testsRun - len(result.failures) - len(result.errors)}/{result.testsRun} "
          f"{'PASS' if result.wasSuccessful() else 'FAIL'}; SYNTHETIC_ONLY; native PASS NOT_DETERMINED")
    raise SystemExit(0 if result.wasSuccessful() else 1)
