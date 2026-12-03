"""Data-only DEC034 certificate lint. No filesystem inspection of declared paths.

Only the CLI opens the two explicitly supplied JSON files. No native build,
graph generation, subprocess, historical reconstruction or admission action.
"""
import argparse
import hashlib
import json
import re
import sys
import unicodedata

MANIFEST_SCHEMA = "pwg-fresh-input-manifest-v1"
CERT_SCHEMA = "pwg-fresh-evidence-certificate-v2"
GROUPS = frozenset(("target", "descriptor", "rules", "source", "plugins",
                    "toolchain", "dependencies", "config", "working_set", "candidate"))
FAMILIES = frozenset(("prefilter", "source_rules", "uht", "unity_pch",
                      "response_relative_lib", "compiler_linker_implicit",
                      "engine_sdk_toolchain", "resources_metadata",
                      "temp_cache_log", "external_native_cleanup", "isolation_restore"))
GATES = ("structural_identity", "rule_dependency_provenance", "path_families",
         "path_budget", "isolation_restore")
LIMIT = 239
LAST_SAFE = 259
MIN_MARGIN = 20

class Invalid(ValueError):
    pass

def need(ok, message):
    if not ok:
        raise Invalid(message)

def fields(x, expected, label):
    need(type(x) is dict and set(x) == set(expected.split()), label + ": fields")
    return x

def string(x, label):
    need(type(x) is str and bool(x.strip()) and x == x.strip(), label + ": string")
    return x

def digest(x, label):
    need(type(x) is str and re.fullmatch(r"[0-9a-f]{64}", x) is not None, label + ": SHA256")
    return x

def integer(x, label, low=0):
    need(type(x) is int and x >= low, label + ": integer")
    return x

def rows(x, label):
    need(type(x) is list, label + ": list")
    return x

def unique(x, key, label):
    out = {}
    for row in rows(x, label):
        k = key(row)
        need(k not in out, label + ": duplicate " + str(k))
        out[k] = row
    return out

def names(x, label):
    vals = [string(v, label) for v in rows(x, label)]
    need(len(vals) == len(set(vals)), label + ": duplicate")
    return set(vals)

def utf16(path):
    try:
        return len(path.encode("utf-16-le", errors="strict")) // 2
    except UnicodeError as exc:
        raise Invalid("path: unpaired surrogate") from exc

def canonical_path(path):
    string(path, "path")
    # Conservative supported namespace: physical absolute drive paths only.
    # No UNC/device/SUBST/8.3 alias spelling, relative traversal, ADS or
    # ambiguous Win32 normalization. Physical identity still needs evidence.
    need(re.fullmatch(r"[A-Z]:\\.+", path, re.DOTALL) is not None, "path: drive absolute")
    need(path == unicodedata.normalize("NFC", path), "path: non-NFC")
    utf16(path)
    for part in path[3:].split("\\"):
        need(part and part not in (".", "..") and not part.endswith((".", " ")),
             "path: noncanonical component")
        need(not any(ord(ch) < 32 or ch in '<>:"/|?*~' for ch in part),
             "path: ambiguous/alias component")
        stem = part.split(".", 1)[0].rstrip(" ").upper()
        need(stem not in ("CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$")
             and re.fullmatch(r"(?:COM|LPT)[1-9¹²³]", stem) is None,
             "path: reserved device")
    return path

def beneath(path, root):
    return path.casefold().startswith(root.casefold() + "\\")

def sha(raw):
    return hashlib.sha256(raw).hexdigest()

def dependency_subject(consumer, requires):
    """Injective ordered pair encoding, not delimiter concatenation."""
    return json.dumps([consumer, requires], ensure_ascii=True, separators=(",", ":"))

def decode(raw):
    def pairs(xs):
        obj = {}
        for k, v in xs:
            need(k not in obj, "duplicate JSON key: " + k)
            obj[k] = v
        return obj
    def constant(x):
        raise Invalid("nonfinite JSON value: " + x)
    try:
        return json.loads(raw.decode("utf-8"), object_pairs_hook=pairs, parse_constant=constant)
    except (UnicodeError, json.JSONDecodeError) as exc:
        raise Invalid("invalid UTF-8/JSON") from exc

def result(errors, maximum=None, margin=None):
    complete = not any(errors.values())
    return {
        "status": ("DECLARATIONS_CONSISTENT_REVIEW_REQUIRED" if complete
                   else "INCOMPLETE_NOT_READY"),
        "verdicts": {g: {"status": ("DECLARATION_CHECK_OK" if not errors[g]
                                   else "BLOCKED"), "issues": errors[g]} for g in GATES},
        "declared_lmax_utf16": maximum,
        "declared_margin": margin,
        "physical_completeness_verified": False,
        "independent_b0_required": True,
        "b0_admitted": False,
        "build_qualified": False,
        "runtime_ready": False,
    }

def validate(certificate_raw, manifest_raw=None, expected_manifest_sha256=None):
    """Pure bytes -> report. The external expected digest is not trusted from the cert."""
    errors = {g: [] for g in GATES}
    def block_all(reason):
        errors["structural_identity"].append(reason)
        for g in GATES[1:]:
            errors[g].append("not evaluated: structural/identity check blocked")
        return result(errors)
    try:
        c = decode(certificate_raw)
        if type(c) is dict and c.get("schema") != CERT_SCHEMA:
            # CP119 is an actual old evidence document, not a new certificate.
            # Do not silently adapt its partial inventory or infer any closure.
            if (c.get("status", "").startswith("INPUT_GRAPH_EQUIVALENCE_BLOCKED")
                    and isinstance(c.get("disposition"), dict)
                    and c["disposition"].get("graphEquivalence") == "NOT_ESTABLISHED"):
                return block_all("legacy incomplete evidence: historical input/graph "
                                 "equivalence not established; no fresh-baseline certificate")
            return block_all("unsupported or missing certificate schema")
        need(manifest_raw is not None, "independently pinned input manifest required")
        expected = digest(expected_manifest_sha256, "external manifest pin")
        need(sha(manifest_raw) == expected, "external manifest pin mismatch")
        m = decode(manifest_raw)
        fields(m, "schema baseline_id private_root inputs dependencies paths namespaces prefilter", "manifest")
        fields(c, "schema baseline_id manifest_sha256 proofs input_coverage group_evidence "
                  "dependency_coverage prefilter family_evidence budget private_isolation "
                  "namespace_evidence", "certificate")
        need(m["schema"] == MANIFEST_SCHEMA and c["schema"] == CERT_SCHEMA, "schema")
        need(string(m["baseline_id"], "baseline") == c["baseline_id"], "baseline identity")
        need(digest(c["manifest_sha256"], "certificate manifest pin") == expected,
             "certificate/manifest SHA256 contradiction")
        root = canonical_path(m["private_root"])
        def input_key(x):
            fields(x, "id group path sha256 origin kind", "input")
            string(x["id"], "input id")
            need(x["group"] in GROUPS, "input group")
            canonical_path(x["path"])
            digest(x["sha256"], "input digest")
            need(x["origin"] in ("current", "historical"), "input origin")
            need(x["kind"] in ("source", "data", "pinned_dependency"), "input kind")
            return x["id"]
        inputs = unique(m["inputs"], input_key, "inputs")
        unique(m["inputs"], lambda x: x["path"].casefold(), "input paths")
        def edge_key(x):
            fields(x, "consumer requires", "dependency edge")
            return string(x["consumer"], "consumer"), string(x["requires"], "requires")
        edges = unique(m["dependencies"], edge_key, "dependency edges")
        def path_key(x):
            fields(x, "path namespace families access", "path row")
            path = canonical_path(x["path"])
            string(x["namespace"], "namespace")
            families = names(x["families"], "path families")
            access = names(x["access"], "path access")
            need(bool(families) and families <= FAMILIES, "path: unknown/no family")
            need(bool(access) and access <= {"read", "write", "delete"}, "path: access")
            return path.casefold()
        paths = unique(m["paths"], path_key, "physical paths")
        def ns_key(x):
            fields(x, "id root mode", "namespace")
            key = string(x["id"], "namespace id")
            need(key != "private", "namespace: reserved id")
            canonical_path(x["root"])
            need(x["mode"] in ("readonly", "mutable"), "namespace mode")
            return key
        spaces = unique(m["namespaces"], ns_key, "external namespaces")
        roots = [root] + [n["root"] for n in spaces.values()]
        for i, a in enumerate(roots):
            for b in roots[:i]:
                need(a.casefold() != b.casefold() and not beneath(a, b) and not beneath(b, a),
                     "namespace: overlapping or alias roots")
        def proof_key(x):
            fields(x, "id kind subject sha256", "proof")
            for k in ("id", "kind", "subject"):
                string(x[k], "proof " + k)
            digest(x["sha256"], "proof digest")
            return x["id"]
        proofs = unique(c["proofs"], proof_key, "proof catalog")
        # A proof ID is a reference to evidence, not authenticated bytes or truth.
        def proof(ref, kind, subject):
            need(type(ref) is str and ref in proofs, "missing proof: " + kind + " " + subject)
            x = proofs[ref]
            need(x["kind"] == kind and x["subject"] == subject,
                 "proof scope mismatch: " + kind + " " + subject)
        def coverage_key(x):
            fields(x, "id sha256 witness historical_witness", "input coverage")
            digest(x["sha256"], "coverage digest")
            return string(x["id"], "coverage id")
        coverage = unique(c["input_coverage"], coverage_key, "input coverage")
        def edge_coverage_key(x):
            fields(x, "consumer requires witness", "dependency coverage")
            return string(x["consumer"], "consumer"), string(x["requires"], "requires")
        ec = unique(c["dependency_coverage"], edge_coverage_key, "dependency coverage")
        fields(m["prefilter"], "scope includes_non_candidate action_count non_candidate_count",
               "prefilter manifest")
        fields(c["prefilter"], "scope includes_non_candidate action_count non_candidate_count witness",
               "prefilter certificate")
    except (Invalid, TypeError, KeyError, AttributeError) as exc:
        return block_all(str(exc))

    def provenance():
        need({x["group"] for x in inputs.values()} == GROUPS, "missing input group")
        need(set(coverage) == set(inputs), "missing/extra input identity")
        ge = c["group_evidence"]
        need(type(ge) is dict and set(ge) == GROUPS, "missing/extra group closure")
        for group, ref in ge.items():
            proof(ref, "input-group-closure", group)
        for key, x in inputs.items():
            v = coverage[key]
            need(x["sha256"] == v["sha256"], "input/coverage digest contradiction: " + key)
            subject = key + ":" + x["sha256"]
            proof(v["witness"], "input-identity", subject)
            if x["origin"] == "historical":
                proof(v["historical_witness"], "historical-identity", subject)
            else:
                need(v["historical_witness"] is None, "current input mislabeled historical: " + key)
            leaf = x["path"].rsplit("\\", 1)[1].casefold()
            need(not leaf.endswith((".pch", ".obj", ".iobj", ".ipdb"))
                 and leaf not in {"makefile.bin", "actionhistory.bin", "dependencycache.bin",
                                  "sourcefilecache.bin", "xmlconfigcache.bin"},
                 "cached output reused as fresh input: " + key)
            p = paths.get(x["path"].casefold())
            need(p is not None and p["path"] == x["path"] and p["access"] == ["read"],
                 "input missing exact readonly path: " + key)
        need(set(ec) == set(edges), "missing/extra dependency edge")
        need(bool(edges), "no dependency inventory")
        required = {k for k, v in inputs.items() if v["group"] == "dependencies"}
        need(required <= {b for a, b in edges}, "unreferenced dependency input")
        for (a, b), e in ec.items():
            need(a in inputs and b in inputs and a != b, "dangling/self dependency edge")
            proof(e["witness"], "dependency-identity", dependency_subject(a, b))

    def families():
        pc, pm = c["prefilter"], m["prefilter"]
        need({k: pc[k] for k in pm} == pm, "prefilter scope/count contradiction")
        need(pm["scope"] == "full_target_before_module_filter" and
             pm["includes_non_candidate"] is True and pc["includes_non_candidate"] is True,
             "prefilter must include noncandidate actions")
        total = integer(pm["action_count"], "prefilter actions", 1)
        other = integer(pm["non_candidate_count"], "noncandidate actions", 1)
        integer(pc["action_count"], "certificate actions", 1)
        integer(pc["non_candidate_count"], "certificate noncandidate actions", 1)
        need(other <= total, "prefilter inconsistent counts")
        proof(pc["witness"], "prefilter-closure", "full_target_before_module_filter")
        fe = c["family_evidence"]
        need(type(fe) is dict and set(fe) == FAMILIES, "unclosed/missing path family")
        for family, v in fe.items():
            fields(v, "closed count derivation closure empty_reason", "family " + family)
            need(v["closed"] is True, "unclosed path family: " + family)
            count = sum(family in p["families"] for p in paths.values())
            need(integer(v["count"], "family count") == count, "family count mismatch: " + family)
            proof(v["derivation"], "path-family-derivation", family)
            proof(v["closure"], "path-family-closure", family)
            if count == 0:
                need(family != "prefilter", "empty prefilter inventory")
                string(v["empty_reason"], "empty family reason")
                # A zero count is a claim requiring a separately referenced witness.
                proof(v["closure"], "path-family-closure", family)
            else:
                need(v["empty_reason"] is None, "nonempty family has empty reason")
        need(bool(paths), "no path inventory")
        for p in paths.values():
            ns = p["namespace"]
            need(ns == "private" or ns in spaces, "unclassified namespace")
            base = root if ns == "private" else spaces[ns]["root"]
            need(beneath(p["path"], base) and p["path"].startswith(base + "\\"),
                 "path outside exact physical namespace: " + p["path"])
        for ns in spaces:
            need(any(p["namespace"] == ns for p in paths.values()), "unrepresented external namespace")

    maximum = max(map(utf16, roots + [x["path"] for x in paths.values()]))
    margin = LAST_SAFE - maximum
    def budget():
        v = fields(c["budget"], "lmax_utf16 margin", "budget")
        need(integer(v["lmax_utf16"], "lmax") == maximum, "declared maximum mismatch")
        need(type(v["margin"]) is int and v["margin"] == margin, "declared margin mismatch")
        need(maximum <= LIMIT and margin >= MIN_MARGIN, "UTF-16 path budget exceeds 239/margin20")

    def isolation():
        v = fields(c["private_isolation"], "root clean no_reused_outputs ownership absence "
                   "physical_identity protected_before rollback verification", "private isolation")
        need(v["root"] == root and v["clean"] is True and v["no_reused_outputs"] is True,
             "private clean root/old output reuse")
        for field in ("ownership", "absence", "physical_identity", "protected_before",
                      "rollback", "verification"):
            proof(v[field], "private-" + field, root)
        nse = c["namespace_evidence"]
        need(type(nse) is dict and set(nse) == set(spaces), "external namespace evidence coverage")
        for key, ns in spaces.items():
            e = nse[key]
            subject = key + ":" + ns["root"]
            used = [p for p in paths.values() if p["namespace"] == key]
            mutable = any(set(p["access"]) & {"write", "delete"} for p in used)
            if ns["mode"] == "readonly":
                fields(e, "mode physical_identity noninterference", "readonly namespace")
                need(e["mode"] == "readonly" and not mutable,
                     "write/delete in readonly namespace: " + key)
                proof(e["physical_identity"], "external-physical-identity", subject)
                proof(e["noninterference"], "external-noninterference", subject)
            else:
                fields(e, "mode physical_identity ownership before rollback verification",
                       "mutable namespace")
                need(e["mode"] == "mutable" and mutable, "mutable namespace mismatch")
                proof(e["physical_identity"], "external-physical-identity", subject)
                for field in ("ownership", "before", "rollback", "verification"):
                    proof(e[field], "external-" + field, subject)

    for gate, check in zip(GATES[1:], (provenance, families, budget, isolation)):
        try:
            check()
        except (Invalid, TypeError, KeyError, AttributeError) as exc:
            errors[gate].append(str(exc))
    # Budget OK is arithmetic for declared rows only, not a global maximum.
    return result(errors, maximum, margin)

def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("certificate")
    p.add_argument("--manifest")
    p.add_argument("--manifest-sha256")
    a = p.parse_args(argv)
    try:
        with open(a.certificate, "rb") as f:
            cert = f.read()
        manifest = None
        if a.manifest:
            with open(a.manifest, "rb") as f:
                manifest = f.read()
        report = validate(cert, manifest, a.manifest_sha256)
    except OSError as exc:
        report = result({g: ["input read failed: " + str(exc)] for g in GATES})
    print(json.dumps(report, indent=2, ensure_ascii=True, sort_keys=True))
    return 0 if report["status"] == "DECLARATIONS_CONSISTENT_REVIEW_REQUIRED" else 2

if __name__ == "__main__":
    sys.exit(main())
