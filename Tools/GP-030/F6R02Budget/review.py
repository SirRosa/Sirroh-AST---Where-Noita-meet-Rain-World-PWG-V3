"""DEC024-A: data-only J3 v1 size accounting; never a codec or admission oracle.

No simulation, packets, native execution or runtime acceptance. Counts are
inputs, not reconstructed field state. Known measurements stay in their scope.
"""
import argparse
import json
import math
import subprocess

COMMON = "abed75cb0eb78367bd1d0430630c96c9b5ddea76"
MODULE = "Plugins/AST_PWGv3/Source/AST_PWGv3/"
PINS = {
    MODULE + "Public/WorldField/J3FieldWireA.h": "88173be8dbb111eedabe81ca1ebbb930755b5597",
    MODULE + "Private/Physics2D/GP020Terrain/J3FieldFraming32.h": "f024f41f001e7eefe8952897341bcd514d79da0f",
    MODULE + "Private/Physics2D/GP020Terrain/J3RemovalAuthority32.h": "f417d0ce3bf1d5feb044100011630c5aa0ceb0c3",
    MODULE + "Public/Integration/GP020GP030J1.h": "085b842ca8afb7b21d02111c5122e3bcc13d0e59",
    MODULE + "Public/WorldField/JointFixtureA.h": "7b1e1c89f08a8c6dc7026c8f41bdd770be9e70e8",
    "Tools/GP-030/J3FieldTests.cpp": "ff285f102631ad59ff4a85268e45b84f34e609ed",
}
OWNERS = ((-1, 0), (0, 0))
PART_MAX = 16 * 1024
MESSAGE_MAX = 1024 * 1024
PARTS_MAX = 64
AUTHORITY_MAX = 512
CODEC_REMOVALS_MAX = 2 * 128 * 128
STAMP = 16 + 8 + 8
DIGEST = 32
HALO = 9
ACTIVATION = 8 * 8 + 16 + 8 + 4 + DIGEST + 3 * 8
HEADER = 4 + 2 + 1 + 1 + ACTIVATION + DIGEST + 8 + DIGEST
OWNER_META = (1 + HALO) * STAMP
# owner count, two owner manifests, cell/run/sink counts, invalidation count.
METADATA_FIXED = 1 + 2 * OWNER_META + 4 + 2 + 2 + 2
INVALIDATION = 8 + 16 + HALO * STAMP + 4 + 4 + 1 + 8
SINK = 2 + 8
REMOVAL = 1 + 2 + 2
DELTA_FIXED = HEADER + 4 + METADATA_FIXED
SNAPSHOT_PRIOR = 1 + 12 * (STAMP + 2 + 128 * 128 * 2)


def integer(value, low, high, name):
    if type(value) is not int or not low <= value <= high:
        raise ValueError(name)
    return value


def fragments(payload):
    """Sizes of application-payload slices; no RPC or packet headers."""
    integer(payload, 1, MESSAGE_MAX, "payload")
    n = (payload + PART_MAX - 1) // PART_MAX
    if n > PARTS_MAX:
        raise ValueError("parts")
    return (PART_MAX,) * (n - 1) + (payload - (n - 1) * PART_MAX,)


def payload_size(kind, removals, sinks, invalidations):
    """Byte arithmetic only; fitting bounds does NOT make a valid transition."""
    if kind not in ("snapshot", "delta"):
        raise ValueError("kind")
    integer(removals, 0, CODEC_REMOVALS_MAX, "removals")
    integer(sinks, 0, 2, "sinks")
    integer(invalidations, 0, 128, "invalidations")
    size = DELTA_FIXED + REMOVAL * removals + SINK * sinks + INVALIDATION * invalidations
    if kind == "snapshot":
        size += SNAPSHOT_PRIOR
    fragments(size)
    return size


def authority_cell_budget(removals):
    """Only numeric authority cap, not eligibility, ownership, or receipt."""
    return type(removals) is int and 0 < removals <= AUTHORITY_MAX


def initial_size():
    return payload_size("snapshot", 0, 0, 0)


def conditional_min(invalidations, sinks=2):
    return payload_size("delta", 12, sinks, invalidations)


REQUIRED_REFS = (
    "integration_ref", "manifest_ref", "ordinary_argv_ref", "starts_ref",
    "activation_ref", "canonical_digest_ref", "receipt_ref", "counts_ref",
)


def review_min(record):
    """Completeness only. Ref strings are unverified labels, not proof.

    Missing fields -> UNKNOWN. Contradictions -> INVALID.
    Complete self-consistent inputs -> REVIEW_REQUIRED, never READY/PASS.
    """
    if not isinstance(record, dict):
        return {"status": "INVALID", "invalid": ["record"]}
    missing, invalid = [], []
    expected = {"profile": "legacy_np3", "owners": [list(x) for x in OWNERS],
                "removals_by_owner": [6, 6], "side": 128, "residents": 12,
                "thickness": 1, "half": 6, "base_tx": 1, "next_tx": 2}
    for key, value in expected.items():
        supplied = record.get(key)
        if supplied is None:
            missing.append(key)
        elif supplied != value or type(supplied) is not type(value):
            invalid.append(key)
        elif key in ("owners", "removals_by_owner"):
            flat = [i for pair in supplied for i in pair] if key == "owners" else supplied
            if any(type(i) is not int for i in flat):
                invalid.append(key)
    for key, low, high in (("floor_bottom", 1, 126), ("total_runs", 0, 128),
                           ("sink_count", 2, 2), ("invalidation_count", 0, 128)):
        value = record.get(key)
        if value is None:
            missing.append(key)
        else:
            try:
                integer(value, low, high, key)
            except ValueError:
                invalid.append(key)
    for key in REQUIRED_REFS:
        value = record.get(key)
        if value is None or (isinstance(value, str) and not value.strip()):
            missing.append(key)
        elif not isinstance(value, str):
            invalid.append(key)
    result = {"status": "INVALID" if invalid else ("UNKNOWN" if missing else "REVIEW_REQUIRED"),
              "invalid": invalid, "missing": missing,
              "payload_bytes": None, "parts": None,
              "total_network_bytes": None}
    # Count-only calculation is useful even if evidence refs are missing.
    if not invalid and all(record.get(k) is not None for k in ("sink_count", "invalidation_count")):
        result["payload_bytes"] = conditional_min(record["invalidation_count"], record["sink_count"])
        result["parts"] = len(fragments(result["payload_bytes"]))
    return result


def timing_split(prepare_ms=None, commit_ms=None, combined_ms=None):
    """Do not subtract a split from a combined interval or infer a split."""
    result = {}
    for key, value in (("prepare", prepare_ms), ("commit", commit_ms),
                       ("prepare_commit_combined", combined_ms)):
        if value is None:
            result[key] = {"status": "NOT_MEASURED", "ms": None}
        elif type(value) not in (int, float) or not math.isfinite(value) or value < 0:
            raise ValueError(key)
        else:
            result[key] = {"status": "COMBINED" if key.endswith("combined") else "MEASURED",
                           "ms": value}
    return result


# One bounded coverage ledger, not measurements of proposed R02.
# Columns: stage, retained scope, retained status, R02 status.
COVERAGE = (
    ("field request/derive", "B016 isolated SP", "MEASURED", "NOT_RUN"),
    ("edit prepare+commit interval", "B016 isolated SP", "COMBINED", "NOT_RUN"),
    ("separate edit prepare/CAS", "B016 isolated SP", "NOT_MEASURED", "NOT_MEASURED"),
    ("actual UE worker queue", "B016 isolated SP", "NOT_MEASURED", "NOT_MEASURED"),
    ("canonical delta byte count/parts", "old J3 portable and D5 MP, not MIN", "MEASURED_OTHER_SCOPE", "ANALYTICAL_CONDITIONAL"),
    ("ordinary startup payload/parts", "R07 B042 tx1 394508/25", "MEASURED_OTHER_SCOPE", "NOT_RUN"),
    ("encode/decode and staging intervals", "raw J3 source markers, no MIN trace", "SOURCE_ONLY", "NOT_RUN"),
    ("field part ACK/install and viewport", "D5 ordinary MP/R07 startup only", "MEASURED_OTHER_SCOPE", "NOT_RUN"),
    ("actual native viewport/pixel witness", "B016 isolated SP", "MEASURED", "NOT_RUN"),
    ("actual NP3 receipt/align/forward", "R07 B042 tx1", "MEASURED_OTHER_SCOPE", "NOT_RUN"),
    ("native step CPU duration", "no compatible MIN evidence", "UNKNOWN", "NOT_MEASURED"),
    ("process working/private memory", "B016 isolated SP", "MEASURED", "NOT_RUN"),
    ("RPC framing/retransmit/total network", "no attributed MIN capture", "UNKNOWN", "NOT_MEASURED"),
    ("RHI/GPU fence/scanout", "B016 isolated SP", "NOT_MEASURED", "NOT_MEASURED"),
)


def verify_pins(checkout):
    def git(*args):
        return subprocess.check_output(["git", "-C", str(checkout), *args], text=True).strip()
    if git("rev-parse", "HEAD") != COMMON:
        raise ValueError("common checkout mismatch")
    for path, expected in PINS.items():
        actual = git("rev-parse", "HEAD:" + path)
        if actual != expected:
            raise ValueError(path + " pin mismatch")
        print("DEC024_A_PIN", actual, path)
    print("DEC024_A_PINS", len(PINS), "PASS", COMMON)


def sheet():
    candidate = conditional_min(4)
    upper = conditional_min(128)
    return {
        "scope": "ANALYTICAL_ONLY",
        "initial_snapshot_bytes": initial_size(),
        "initial_parts": len(fragments(initial_size())),
        "historical_delta_conditional_bytes": payload_size("delta", 16, 2, 4),
        "min_if_s2_i4_bytes": candidate,
        "min_if_s2_i4_parts": len(fragments(candidate)),
        "min_s2_i0_to_i128_bytes": [conditional_min(0), upper],
        "min_s2_i128_parts": len(fragments(upper)),
        "actual_min": review_min({}),
        "coverage": [{"stage": s, "prior_scope": p, "prior_status": q, "r02_status": a}
                     for s, p, q, a in COVERAGE],
        "split_example_synthetic": timing_split(combined_ms=1.5),
        "runtime_readiness": "NOT_READY_FOR_RUNTIME",
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify-common")
    args = parser.parse_args()
    if args.verify_common:
        verify_pins(args.verify_common)
    print(json.dumps(sheet(), indent=2))
