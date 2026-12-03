"""Synthetic-only changed-risk regression; CP119 document check is read-only."""
import copy
import hashlib
import json
from pathlib import Path
import unittest

import verify as v

def enc(x):
    return json.dumps(x, sort_keys=True, ensure_ascii=True, separators=(",", ":")).encode("utf-8")

def fixture():
    root = r"Q:\Synthetic\Private"
    engine = r"Q:\Synthetic\Engine"
    external = r"Q:\Synthetic\External"
    m = {"schema": v.MANIFEST_SCHEMA, "baseline_id": "FICTIONAL-ONLY",
         "private_root": root, "inputs": [], "dependencies": [], "paths": [],
         "namespaces": [{"id": "engine", "root": engine, "mode": "readonly"},
                        {"id": "external", "root": external, "mode": "mutable"}],
         "prefilter": {"scope": "full_target_before_module_filter",
                       "includes_non_candidate": True, "action_count": 12,
                       "non_candidate_count": 3}}
    c = {"schema": v.CERT_SCHEMA, "baseline_id": m["baseline_id"],
         "manifest_sha256": "", "proofs": [], "input_coverage": [],
         "group_evidence": {}, "dependency_coverage": [], "prefilter": {},
         "family_evidence": {}, "budget": {}, "private_isolation": {},
         "namespace_evidence": {}}
    def proof(kind, subject):
        key = "P" + str(len(c["proofs"]))
        c["proofs"].append({"id": key, "kind": kind, "subject": subject,
                            "sha256": v.sha(("fictional:" + key).encode())})
        return key
    for group in sorted(v.GROUPS):
        path = (engine if group in ("toolchain", "dependencies") else root) + "\\" + group + ".txt"
        h = v.sha(("synthetic:" + group).encode())
        m["inputs"].append({"id": group, "group": group, "path": path, "sha256": h,
                            "origin": "current",
                            "kind": "pinned_dependency" if group == "dependencies" else "data"})
        m["paths"].append({"path": path,
                           "namespace": "engine" if path.startswith(engine) else "private",
                           "access": ["read"], "families": ["source_rules"]})
        c["input_coverage"].append({"id": group, "sha256": h,
                                    "witness": proof("input-identity", group + ":" + h),
                                    "historical_witness": None})
        c["group_evidence"][group] = proof("input-group-closure", group)
    m["dependencies"] = [{"consumer": "source", "requires": "dependencies"},
                         {"consumer": "target", "requires": "rules"}]
    for e in m["dependencies"]:
        c["dependency_coverage"].append({**e, "witness": proof(
            "dependency-identity", json.dumps([e["consumer"], e["requires"]],
                                               ensure_ascii=True, separators=(",", ":")))})
    c["prefilter"] = {**m["prefilter"],
                      "witness": proof("prefilter-closure", "full_target_before_module_filter")}
    for family in sorted(v.FAMILIES - {"source_rules"}):
        m["paths"].append({"path": root + "\\" + family + ".out", "namespace": "private",
                           "access": ["write"], "families": [family]})
    m["paths"].append({"path": external + r"\trace.bin", "namespace": "external",
                       "access": ["write", "delete"], "families": ["external_native_cleanup"]})
    # Exactly 239 UTF-16 code units, with one supplementary character.
    prefix = root + "\\"
    path = prefix + "x" * (239 - v.utf16(prefix) - 2) + "\U0001F600"
    m["paths"].append({"path": path, "namespace": "private", "access": ["write"],
                       "families": ["compiler_linker_implicit"]})
    for family in sorted(v.FAMILIES):
        c["family_evidence"][family] = {
            "closed": True, "count": sum(family in p["families"] for p in m["paths"]),
            "derivation": proof("path-family-derivation", family),
            "closure": proof("path-family-closure", family), "empty_reason": None}
    c["budget"] = {"lmax_utf16": 239, "margin": 20}
    c["private_isolation"] = {"root": root, "clean": True, "no_reused_outputs": True,
                             **{f: proof("private-" + f, root) for f in
                                ("ownership", "absence", "physical_identity", "protected_before",
                                 "rollback", "verification")}}
    c["namespace_evidence"]["engine"] = {
        "mode": "readonly", "physical_identity": proof("external-physical-identity", "engine:" + engine),
        "noninterference": proof("external-noninterference", "engine:" + engine)}
    c["namespace_evidence"]["external"] = {
        "mode": "mutable", "physical_identity": proof("external-physical-identity", "external:" + external),
        **{f: proof("external-" + f, "external:" + external) for f in
           ("ownership", "before", "rollback", "verification")}}
    return m, c

def check(m, c):
    raw = enc(m)
    c = copy.deepcopy(c)
    c["manifest_sha256"] = v.sha(raw)
    return v.validate(enc(c), raw, v.sha(raw))

class CertificateTests(unittest.TestCase):
    def setUp(self):
        self.m, self.c = fixture()

    def blocked(self, gate, contains=None):
        r = check(self.m, self.c)
        self.assertEqual(r["status"], "INCOMPLETE_NOT_READY", r)
        self.assertEqual(r["verdicts"][gate]["status"], "BLOCKED", r)
        if contains:
            self.assertIn(contains, " ".join(r["verdicts"][gate]["issues"]))
        self.assertFalse(r["b0_admitted"])
        self.assertFalse(r["build_qualified"])

    def test_complete_239_supplementary(self):
        r = check(self.m, self.c)
        self.assertEqual(r["status"], "DECLARATIONS_CONSISTENT_REVIEW_REQUIRED", r)
        self.assertEqual((r["declared_lmax_utf16"], r["declared_margin"]), (239, 20))
        self.assertEqual(len(self.m["paths"][-1]["path"]), 238)
        self.assertTrue(all(x["status"] == "DECLARATION_CHECK_OK" for x in r["verdicts"].values()))
        self.assertFalse(r["physical_completeness_verified"])
        self.assertTrue(r["independent_b0_required"])
        self.assertFalse(r["b0_admitted"])
        self.assertFalse(r["build_qualified"])
        self.assertFalse(r["runtime_ready"])

    def test_240_supplementary(self):
        self.m["paths"][-1]["path"] += "x"
        self.c["budget"] = {"lmax_utf16": 240, "margin": 19}
        self.blocked("path_budget", "exceeds")

    def test_false_arithmetic(self):
        self.c["budget"]["lmax_utf16"] = 238
        self.blocked("path_budget", "maximum mismatch")

    def test_missing_dependency(self):
        self.c["dependency_coverage"].pop()
        self.blocked("rule_dependency_provenance", "dependency edge")

    def test_missing_rule_coverage(self):
        self.c["input_coverage"] = [x for x in self.c["input_coverage"] if x["id"] != "rules"]
        self.blocked("rule_dependency_provenance", "input identity")

    def test_missing_rule_group(self):
        self.m["inputs"] = [x for x in self.m["inputs"] if x["group"] != "rules"]
        self.blocked("rule_dependency_provenance", "input group")

    def test_historical_without_witness(self):
        self.m["inputs"][0]["origin"] = "historical"
        self.blocked("rule_dependency_provenance", "historical-identity")

    def test_current_proof_not_historical(self):
        self.m["inputs"][0]["origin"] = "historical"
        self.c["input_coverage"][0]["historical_witness"] = self.c["input_coverage"][0]["witness"]
        self.blocked("rule_dependency_provenance", "proof scope mismatch")

    def test_unclosed_family_at_safe_budget(self):
        self.c["family_evidence"]["uht"]["closed"] = False
        r = check(self.m, self.c)
        self.assertEqual(r["declared_lmax_utf16"], 239)
        self.assertEqual(r["verdicts"]["path_budget"]["status"], "DECLARATION_CHECK_OK")
        self.blocked("path_families", "unclosed")

    def test_missing_family(self):
        self.c["family_evidence"].pop("external_native_cleanup")
        self.blocked("path_families", "missing path family")

    def test_wrong_family_count(self):
        self.c["family_evidence"]["uht"]["count"] += 1
        self.blocked("path_families", "count mismatch")

    def test_module_only_scope(self):
        for x in (self.m["prefilter"], self.c["prefilter"]):
            x["scope"] = "candidate_module_only"
            x["includes_non_candidate"] = False
        self.blocked("path_families", "noncandidate")

    def test_prefilter_scope_flag(self):
        self.m["prefilter"]["includes_non_candidate"] = False
        self.c["prefilter"]["includes_non_candidate"] = False
        self.blocked("path_families", "noncandidate")

    def test_cp121_zero_noncandidate_count(self):
        for x in (self.m["prefilter"], self.c["prefilter"]):
            x["non_candidate_count"] = 0
        self.blocked("path_families", "noncandidate actions")
        r = check(self.m, self.c)
        self.assertEqual(r["verdicts"]["path_budget"]["status"], "DECLARATION_CHECK_OK")
        self.assertEqual((r["declared_lmax_utf16"], r["declared_margin"]), (239, 20))
        self.assertFalse(r["physical_completeness_verified"])
        self.assertTrue(r["independent_b0_required"])
        self.assertFalse(r["runtime_ready"])

    def test_cp121_dependency_subject_collision(self):
        # CP05 F2: same old delimiter subject for two different ordered pairs.
        def add_proof(kind, subject):
            key = "H3P" + str(len(self.c["proofs"]))
            self.c["proofs"].append(dict(id=key, kind=kind, subject=subject,
                                         sha256=v.sha(key.encode())))
            return key

        for i, group, leaf in (("rules->x", "rules", "r2"),
                               ("source->rules", "source", "s2"),
                               ("x", "dependencies", "d2")):
            p = self.m["private_root"] + "\\" + leaf + ".txt"
            h = v.sha(i.encode())
            self.m["inputs"].append(dict(
                id=i, group=group, path=p, sha256=h, origin="current",
                kind="pinned_dependency" if group == "dependencies" else "data"))
            self.m["paths"].append(dict(path=p, namespace="private",
                                        families=["source_rules"], access=["read"]))
            self.c["input_coverage"].append(dict(
                id=i, sha256=h, witness=add_proof("input-identity", i + ":" + h),
                historical_witness=None))
        self.c["family_evidence"]["source_rules"]["count"] += 3
        pairs = (("source", "rules->x"), ("source->rules", "x"))
        # Independent literal expected encodings; do not generate the oracle
        # through the implementation under test.
        subjects = ('["source","rules->x"]', '["source->rules","x"]')
        self.assertEqual("->".join(pairs[0]), "->".join(pairs[1]))
        self.assertEqual(tuple(v.dependency_subject(*p) for p in pairs), subjects)
        self.assertNotEqual(*subjects)
        legacy = add_proof("dependency-identity", "source->rules->x")
        for a, b in pairs:
            edge = dict(consumer=a, requires=b)
            self.m["dependencies"].append(edge)
            self.c["dependency_coverage"].append(dict(**edge, witness=legacy))
        with self.subTest(case="legacy ambiguous witness"):
            self.blocked("rule_dependency_provenance", "proof scope mismatch")
        first = add_proof("dependency-identity", subjects[0])
        second = add_proof("dependency-identity", subjects[1])
        with self.subTest(case="shared canonical proof ID"):
            for e in self.c["dependency_coverage"][-2:]:
                e["witness"] = first
            self.blocked("rule_dependency_provenance", "proof scope mismatch")
        with self.subTest(case="swapped distinct proof IDs"):
            self.c["dependency_coverage"][-2]["witness"] = second
            self.c["dependency_coverage"][-1]["witness"] = first
            self.blocked("rule_dependency_provenance", "proof scope mismatch")
        with self.subTest(case="distinct exact canonical proof IDs"):
            self.c["dependency_coverage"][-2]["witness"] = first
            self.c["dependency_coverage"][-1]["witness"] = second
            r = check(self.m, self.c)
            self.assertEqual(r["status"], "DECLARATIONS_CONSISTENT_REVIEW_REQUIRED", r)
            self.assertEqual((r["declared_lmax_utf16"], r["declared_margin"]), (239, 20))
            self.assertTrue(all(g["status"] == "DECLARATION_CHECK_OK"
                                for g in r["verdicts"].values()))
            self.assertFalse(r["b0_admitted"])
            self.assertFalse(r["build_qualified"])
            self.assertFalse(r["runtime_ready"])
            self.assertFalse(r["physical_completeness_verified"])
            self.assertTrue(r["independent_b0_required"])
        with self.subTest(case="old certificate schema not silently accepted"):
            old = copy.deepcopy(self.c)
            old["schema"] = "pwg-fresh-evidence-certificate-v1"
            r = check(self.m, old)
            self.assertEqual(r["status"], "INCOMPLETE_NOT_READY")
            self.assertEqual(r["verdicts"]["structural_identity"]["status"], "BLOCKED")

    def test_prefix_false_match(self):
        self.m["paths"][-1]["path"] = self.m["private_root"] + r"Sibling\out"
        self.blocked("path_families", "outside exact")

    def test_noncanonical(self):
        for suffix in (r"\..\out", r"\.\out", r"\A~1\out", r"\a. \out",
                       r"\NUL.txt", r"\x:stream", r"\\out"):
            with self.subTest(suffix=suffix):
                m, c = fixture()
                m["paths"][-1]["path"] = m["private_root"] + suffix
                self.assertEqual(check(m, c)["verdicts"]["structural_identity"]["status"], "BLOCKED")

    def test_duplicate_case_alias(self):
        item = copy.deepcopy(self.m["paths"][0])
        item["path"] = item["path"].upper()
        self.m["paths"].append(item)
        self.blocked("structural_identity", "duplicate")

    def test_overlapping_namespace(self):
        self.m["namespaces"][0]["root"] = self.m["private_root"] + r"\nested"
        self.blocked("structural_identity", "overlapping")

    def test_missing_private_isolation(self):
        self.c["private_isolation"].pop("absence")
        self.blocked("isolation_restore", "fields")

    def test_missing_private_restore(self):
        self.c["private_isolation"]["rollback"] = None
        self.blocked("isolation_restore", "missing proof")

    def test_missing_external_ownership(self):
        self.c["namespace_evidence"]["external"]["ownership"] = None
        self.blocked("isolation_restore", "missing proof")

    def test_missing_external_rollback(self):
        self.c["namespace_evidence"]["external"].pop("rollback")
        self.blocked("isolation_restore", "fields")

    def test_readonly_external_write(self):
        next(x for x in self.m["paths"] if x["namespace"] == "engine")["access"] = ["read", "write"]
        self.blocked("isolation_restore", "write/delete")

    def test_reused_cached_pch_and_object(self):
        for extension in (".pch", ".obj", r"\ActionHistory.bin"):
            with self.subTest(extension=extension):
                m, c = fixture()
                old = m["inputs"][0]["path"]
                new = m["private_root"] + r"\Old" + extension
                m["inputs"][0]["path"] = new
                next(x for x in m["paths"] if x["path"] == old)["path"] = new
                self.assertIn("cached output reused", " ".join(
                    check(m, c)["verdicts"]["rule_dependency_provenance"]["issues"]))

    def test_old_output_flag(self):
        self.c["private_isolation"]["no_reused_outputs"] = False
        self.blocked("isolation_restore", "reuse")

    def test_contradictory_input_sha(self):
        self.c["input_coverage"][0]["sha256"] = "f" * 64
        self.blocked("rule_dependency_provenance", "digest contradiction")

    def test_contradictory_manifest_sha(self):
        raw = enc(self.m)
        self.c["manifest_sha256"] = "f" * 64
        r = v.validate(enc(self.c), raw, v.sha(raw))
        self.assertIn("contradiction", str(r["verdicts"]["structural_identity"]))

    def test_external_pin_mismatch(self):
        raw = enc(self.m)
        self.c["manifest_sha256"] = v.sha(raw)
        r = v.validate(enc(self.c), raw, "f" * 64)
        self.assertIn("pin mismatch", str(r["verdicts"]["structural_identity"]))

    def test_duplicate_json_key(self):
        r = v.validate(b'{"schema":"a","schema":"b"}')
        self.assertIn("duplicate JSON key", str(r["verdicts"]["structural_identity"]))

    def test_no_manifest(self):
        self.assertEqual(v.validate(enc(self.c))["status"], "INCOMPLETE_NOT_READY")

    def test_actual_cp119_not_ready(self):
        p = Path(__file__).resolve().parents[4] / (
            "Docs/Stages/GP-020/Tasks/GP-020-D/J3-D10-CP119-H03GraphEquivalenceCertificate.json")
        raw = p.read_bytes()
        self.assertEqual(hashlib.sha1(b"blob " + str(len(raw)).encode() + b"\0" + raw).hexdigest(),
                         "1d4ce9db9d6530b73229b59e55f5e8585ce8fcc7")
        r = v.validate(raw)
        self.assertEqual(r["status"], "INCOMPLETE_NOT_READY")
        self.assertIn("legacy incomplete evidence", str(r["verdicts"]["structural_identity"]))
        self.assertIsNone(r["declared_lmax_utf16"])
        self.assertFalse(r["b0_admitted"])
        self.assertFalse(r["build_qualified"])
        print("CP119_DOCUMENT_ONLY INCOMPLETE_NOT_READY 1d4ce9db9d6530b73229b59e55f5e8585ce8fcc7")

if __name__ == "__main__":
    unittest.main()
