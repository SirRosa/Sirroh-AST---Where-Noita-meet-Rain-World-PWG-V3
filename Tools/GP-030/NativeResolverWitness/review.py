"""DEC024-C: data-only correlation of a single attached R07 Support pair.

No resolver, native access, source authentication, wire decoding, or PASS
decision. A structurally complete, consistent claim still needs review of
the actual source artifacts. Synthetic records are never native evidence.
"""
from __future__ import annotations

import json
import re
import sys
from pathlib import Path

SCHEMA = "NativeResolverWitness/v1"
PINNED = {
    "profile": "ATTACHED_R07_TX1",
    "source": "3136c283ac63b0ed12db99a541fb6e2b769f8c8c",
    "manifest": "9d8a69e097227303eff87fb601989c2820a80af9",
    "client_domain": "3a6c05a9ec03635343364645560b7de80fb79770",
    "replica_domain": "fa80aa5c03f547bf63a8515b8feeef4f488ffd2b",
    "replica_ue": "f7ec46a323c5cd603e8944723694d632779d2d45",
    "query": "941770ae0bf7aec5f451c94a5d976351bf3e4fd7",
}
MAX_U64 = (1 << 64) - 1
UNKNOWN = "UNKNOWN"
MISSING = object()


def token(v):
    # Opaque observation identifier, not a dereferenceable serialized pointer.
    return (type(v) is str and 0 < len(v) <= 256 and v.strip() == v
            and not any(ord(ch) < 32 for ch in v)
            and not re.fullmatch(r"0[xX][0-9a-fA-F]+", v))


def sha(n):
    return lambda v: type(v) is str and re.fullmatch(
        r"[0-9a-f]{" + str(n) + r"}", v) is not None and any(ch != "0" for ch in v)


def uint(v):
    return type(v) is int and 0 <= v <= MAX_U64


def pos(v):
    return uint(v) and v > 0


def integer(v):
    return type(v) is int and -(1 << 63) <= v < (1 << 63)


def boolean(v):
    return type(v) is bool


def one_of(*values):
    return lambda v: type(v) is str and v in values


def coord(v):
    return type(v) is list and len(v) == 2 and all(integer(x) for x in v)


def direction(v):
    return type(v) is int and 0 <= v <= 3


# Explicit nullable fields distinguish observed absence from unknown evidence.
# Missing/UNKNOWN/null on all other fields is incomplete, not evidence of false.
class Nullable:
    def __init__(self, schema):
        self.schema = schema


class Array:
    def __init__(self, schema, size):
        self.schema, self.size = schema, size


class Mapping:
    def __init__(self, schema, limit):
        self.schema, self.limit = schema, limit


KEY = {"epoch": pos, "id": pos}
STAMP = {"chunk": coord, "epoch": pos, "revision": pos}
FEATURE = {
    "field_epoch": pos, "owner": coord, "halo": Array(STAMP, 9),
    "start": coord, "direction": direction, "origin_revision": pos,
}
RUN = {"ghost_before": coord, "a": coord, "b": coord,
       "ghost_after": coord, "direction": direction}
LOCAL = {
    "role": one_of("CLIENT"), "world": pos, "local_world": token,
    "session": token, "field_epoch": pos, "domain_epoch": pos,
    "player": pos, "pawn_generation": pos,
}
LEASE = {
    "tx": pos, "root": token, "lease": token, "job": pos,
    "geometry_revision": pos, "activation_tick": pos,
    "origin_revision": pos, "digest": sha(64),
}
MODULE = {
    "build_id": token, "module": token, "binary_sha256": sha(64),
    "load_token": token, "source": token,
}
SOURCE = {
    "kind": one_of("BUILD", "MODULE_LOAD", "SUPPORT_CALL", "CLOCK",
                   "THREAD", "AUTHORITY_RECEIPT", "PRESENTATION",
                   "NP_ALIGNMENT", "LATEST_RECEIPT", "LOCAL_BINDING"),
    "origin": one_of("SYNTHETIC", "NATIVE_TRACE", "PORTABLE_MOCK"),
    "artifact_sha256": sha(64), "locator": token, "producer": token,
}
CANDIDATE = {
    **{k: (token if k == "profile" else sha(40)) for k in PINNED},
    "build_id": token, "engine_build": token, "module": token,
    "binary_sha256": sha(64), "uht": one_of("SUCCESS", "FAILURE"),
    "ubt": one_of("SUCCESS", "FAILURE"), "source_ref": token,
}
AUTHORITY = {
    "world": pos, "field_epoch": pos, "domain_epoch": pos, "player": pos,
    "pawn_generation": pos, "tx": pos, "job": pos, "geometry_revision": pos,
    "activation_tick": pos, "origin_revision": pos, "digest": sha(64),
    "frame": pos, "receipt": token, "authenticated": boolean,
    "channel": one_of("CUTOVER_PREPARATION", "NATIVE_NP"), "source": token,
}
PRESENTATION = {
    "state": one_of("PENDING", "READY"), "tx": pos, "root": token,
    "lease": token, "transfer_serial": pos, "presented_serial": uint,
    "source": token,
}
NP = {
    "state": one_of("PENDING", "READY"), "tx": Nullable(pos),
    "frame": Nullable(pos), "receipt": Nullable(token), "source": token,
}
LATEST = {"tx": uint, "frame": uint, "receipt": Nullable(token), "source": token}
OBSERVATION = {
    "module": MODULE, "local": LOCAL, "lease": LEASE, "feature": FEATURE,
    "run": RUN, "authority": AUTHORITY, "presentation": PRESENTATION,
    "np": NP, "latest": LATEST,
    "order": {"stream": token, "sequence": pos, "domain_frame": pos,
              "phase": one_of("FORWARD", "RESIM", "ROLLBACK"),
              "source": token},
    "thread": {"game_thread": boolean, "source": token},
    "healthy": boolean, "np_required": boolean, "interactive": boolean,
    "seed_token": Nullable(token), "support": Nullable(KEY), "source": token,
}
BINDING = {
    "local": LOCAL, "lease": LEASE, "feature": FEATURE, "run": RUN,
    "receipt": token, "seed_token": token, "support_sequence": pos,
    "domain_frame": pos, "key": KEY, "matching_shapes": uint,
    "current_binding_valid": boolean, "full_shape_match": boolean,
    "one_sided": boolean, "friction": one_of("0.7"),
    "source": token,
}
DOCUMENT = {
    "schema": one_of(SCHEMA), "mode": one_of("SYNTHETIC", "NATIVE_CLAIM"),
    "candidate": CANDIDATE, "sources": Mapping(SOURCE, 64),
    "before": OBSERVATION, "after": OBSERVATION, "binding": BINDING,
}


class Review:
    def __init__(self):
        self.invalid = []
        self.incomplete = []

    def require(self, ok, reason):
        if not ok:
            self.invalid.append(reason)

    def structure(self, value, schema, path):
        if value is MISSING or value == UNKNOWN:
            self.incomplete.append(path + ": missing/UNKNOWN")
            return
        if isinstance(schema, Nullable):
            if value is not None:
                self.structure(value, schema.schema, path)
            return
        if value is None:
            self.incomplete.append(path + ": missing value")
            return
        if isinstance(schema, dict):
            if type(value) is not dict:
                self.invalid.append(path + ": expected object")
                return
            for key in sorted(value.keys() - schema.keys()):
                self.invalid.append(path + "." + str(key) + ": unexpected field")
            for key, child in schema.items():
                self.structure(value.get(key, MISSING), child, path + "." + key)
        elif isinstance(schema, Array):
            if type(value) is not list:
                self.invalid.append(path + ": expected array")
            elif len(value) != schema.size:
                self.invalid.append(path + ": wrong cardinality")
            else:
                for index, item in enumerate(value):
                    self.structure(item, schema.schema, f"{path}[{index}]")
        elif isinstance(schema, Mapping):
            if type(value) is not dict or len(value) > schema.limit:
                self.invalid.append(path + ": invalid source map")
            else:
                for key, item in value.items():
                    if not token(key) or key == UNKNOWN:
                        self.invalid.append(path + ": invalid source ID")
                    else:
                        self.structure(item, schema.schema, path + "." + key)
        elif not schema(value):
            self.invalid.append(path + ": invalid value/type")

    def result(self, mode=None):
        status = ("INVALID" if self.invalid else "INCOMPLETE" if self.incomplete
                  else "REVIEW_REQUIRED")
        return {"status": status, "mode": mode, "native_pass": False,
                "invalid": self.invalid, "incomplete": self.incomplete,
                "source_authentication": "NOT_PERFORMED",
                "native_acceptance": "NOT_DETERMINED"}


def review(record):
    r = Review()
    r.structure(record, DOCUMENT, "record")
    mode = record.get("mode") if type(record) is dict else None
    # Correlation requires structurally complete data. A partial record is
    # never eligible even if some of its known values happen to agree.
    if r.invalid or r.incomplete:
        return r.result(mode)
    c, before, after, binding, sources = (
        record[k] for k in ("candidate", "before", "after", "binding", "sources"))
    expected_origin = "SYNTHETIC" if mode == "SYNTHETIC" else "NATIVE_TRACE"

    def source(ref, kind, path):
        entry = sources.get(ref)
        if entry is None:
            r.incomplete.append(path + ": unresolved source " + ref)
            return None
        r.require(entry["kind"] == kind, path + ": wrong source kind")
        r.require(entry["origin"] == expected_origin, path + ": mock/mixed source origin")
        return entry

    def equal_fields(a, b, fields, path):
        for k in fields:
            r.require(a[k] == b[k], path + "." + k + ": mismatch")

    for k, v in PINNED.items():
        r.require(c[k] == v, "candidate." + k + ": not exact CP114 generated pin")
    r.require(c["module"] == "AST_PWGv3", "candidate.module: unexpected module")
    r.require(c["uht"] == c["ubt"] == "SUCCESS", "candidate: unsuccessful UHT/UBT claim")
    source(c["source_ref"], "BUILD", "candidate.build")

    for name, o in (("before", before), ("after", after)):
        l, lease, feature, run, auth = (o[k] for k in
            ("local", "lease", "feature", "run", "authority"))
        pres, np, latest = o["presentation"], o["np"], o["latest"]
        equal_fields(o["module"], c, ("build_id", "module", "binary_sha256"), name + ".module")
        source(o["module"]["source"], "MODULE_LOAD", name + ".module")
        source(o["source"], "SUPPORT_CALL", name + ".support")
        source(o["order"]["source"], "CLOCK", name + ".order")
        source(o["thread"]["source"], "THREAD", name + ".thread")
        source(auth["source"], "AUTHORITY_RECEIPT", name + ".authority")
        source(pres["source"], "PRESENTATION", name + ".presentation")
        source(np["source"], "NP_ALIGNMENT", name + ".np")
        source(latest["source"], "LATEST_RECEIPT", name + ".latest")
        r.require(o["thread"]["game_thread"], name + ": not game-thread")
        r.require(o["order"]["phase"] == "FORWARD", name + ": resim/rollback not a forward witness")
        r.require(o["healthy"] and o["np_required"], name + ": unhealthy or NP not required")
        r.require(lease["tx"] == 1, name + ": not fixed attached tx1")
        equal_fields(auth, l, ("world", "field_epoch", "domain_epoch", "player", "pawn_generation"),
                     name + ".authority.local")
        equal_fields(auth, lease, ("tx", "job", "geometry_revision", "activation_tick",
                                   "origin_revision", "digest"), name + ".authority.lease")
        r.require(auth["authenticated"], name + ": receipt not authenticated")
        r.require(lease["activation_tick"] <= auth["frame"] <= o["order"]["domain_frame"],
                  name + ": authority frame outside observed domain interval")
        r.require(feature["field_epoch"] == l["field_epoch"], name + ": feature epoch mismatch")
        r.require(feature["origin_revision"] == lease["origin_revision"], name + ": feature origin mismatch")
        halo = feature["halo"]
        ox, oz = feature["owner"]
        expected_halo = {(ox + dx, oz + dz) for dx in (-1, 0, 1) for dz in (-1, 0, 1)}
        r.require({tuple(s["chunk"]) for s in halo} == expected_halo and
                  all(s["epoch"] == l["field_epoch"] for s in halo),
                  name + ": incomplete/foreign halo")
        r.require(feature["start"] == run["a"] and feature["direction"] == run["direction"],
                  name + ": FeatureKey/Run disagree")
        r.require(run["a"] != run["b"], name + ": degenerate Run")
        equal_fields(pres, lease, ("tx", "root", "lease"), name + ".presentation")
        ready_display = pres["state"] == "READY"
        ready_np = np["state"] == "READY"
        if ready_display:
            r.require(pres["presented_serial"] == pres["transfer_serial"],
                      name + ": presentation serial mismatch")
        if latest["tx"] == 0:
            r.require(latest["frame"] == 0 and latest["receipt"] is None,
                      name + ": no-latest marker inconsistent")
        else:
            equal_fields(latest, auth, ("tx", "frame", "receipt"), name + ".latest")
            r.require(auth["channel"] == "NATIVE_NP", name + ": cutover receipt is not LatestTx evidence")
        if ready_np:
            r.require(ready_display and auth["channel"] == "NATIVE_NP",
                      name + ": NP aligned without actual presentation/native NP receipt")
            equal_fields(np, auth, ("tx", "frame", "receipt"), name + ".np")
            equal_fields(np, latest, ("tx", "frame", "receipt"), name + ".np.latest")
        else:
            r.require(np["tx"] is None and np["frame"] is None and np["receipt"] is None,
                      name + ": pending NP contains claimed alignment")
        r.require(o["interactive"] == (ready_display and ready_np and latest["tx"] == lease["tx"]),
                  name + ": inconsistent Interactive gate")
        if o["support"] is not None:
            r.require(o["support"]["epoch"] == l["domain_epoch"], name + ": native key epoch mismatch")

    # Exact same client-local observation domain and immutable request/lease.
    for field in ("module", "local", "lease", "feature", "run"):
        r.require(before[field] == after[field], "pair." + field + ": changed identity/descriptor")
    r.require(before["presentation"]["transfer_serial"] == after["presentation"]["transfer_serial"],
              "pair: transfer changed")
    r.require(before["order"]["stream"] == after["order"]["stream"],
              "pair: different observation clock stream")
    r.require(before["order"]["sequence"] < after["order"]["sequence"] and
              before["order"]["domain_frame"] <= after["order"]["domain_frame"],
              "pair: stale/nonforward observation order")
    def distinct_event(a, b, path, same_producer=False):
        r.require(a != b, path + ": reused source event")
        if a in sources and b in sources:
            x, y = sources[a], sources[b]
            r.require((x["artifact_sha256"], x["locator"]) !=
                      (y["artifact_sha256"], y["locator"]), path + ": same event locator")
            if same_producer:
                r.require(x["producer"] == y["producer"], path + ": different clock producer")
    distinct_event(before["order"]["source"], after["order"]["source"],
                   "pair.clock", same_producer=True)
    for field in ("presentation", "np", "latest", "authority"):
        a, b = before[field], after[field]
        if {k: v for k, v in a.items() if k != "source"} != {
                k: v for k, v in b.items() if k != "source"}:
            distinct_event(a["source"], b["source"], "pair." + field)
    r.require(before["authority"]["frame"] <= after["authority"]["frame"] and
              before["latest"]["frame"] <= after["latest"]["frame"] and
              before["latest"]["tx"] <= after["latest"]["tx"],
              "pair: authority/latest regressed")
    if before["authority"]["receipt"] == after["authority"]["receipt"]:
        r.require(before["authority"] == after["authority"], "pair: receipt identity changed")
    distinct_event(before["source"], after["source"], "pair.support")
    r.require(not before["interactive"] and before["support"] is None and
              (before["presentation"]["state"] == "PENDING" or before["np"]["state"] == "PENDING"),
              "before: no genuine presentation/NP pending denial")
    r.require(after["interactive"] and after["presentation"]["state"] == "READY" and
              after["np"]["state"] == "READY" and after["latest"]["tx"] == after["lease"]["tx"],
              "after: presentation/NP/LatestTx not coherent")
    r.require(after["support"] is not None, "after: missing resolved key")
    r.require(after["seed_token"] is not None, "after: absent current local seed identity")

    # Correlate an independently supplied witness, not a second resolver.
    for field in ("local", "lease", "feature", "run"):
        r.require(binding[field] == after[field], "binding." + field + ": mismatched observation")
    r.require(binding["receipt"] == after["authority"]["receipt"] and
              binding["seed_token"] == after["seed_token"] and
              binding["support_sequence"] == after["order"]["sequence"] and
              binding["domain_frame"] == after["order"]["domain_frame"],
              "binding: stale/uncorrelated local witness")
    r.require(binding["matching_shapes"] == 1, "binding: missing/ambiguous native shape")
    r.require(binding["full_shape_match"] and binding["one_sided"] and binding["current_binding_valid"],
              "binding: invalid current full-shape/native binding claim")
    r.require(binding["key"] == after["support"] and
              binding["key"]["epoch"] == after["local"]["domain_epoch"],
              "binding: wrong ID/epoch")
    bs = source(binding["source"], "LOCAL_BINDING", "binding")
    ss = sources.get(after["source"])
    if bs is not None and ss is not None:
        r.require(binding["source"] != after["source"] and
                  bs["producer"] != ss["producer"] and
                  (bs["artifact_sha256"], bs["locator"]) != (ss["artifact_sha256"], ss["locator"]),
                  "binding: not a separately attributed witness")
    return r.result(mode)


def _unique_pairs(pairs):
    out = {}
    for key, value in pairs:
        if key in out:
            raise ValueError("duplicate JSON field: " + key)
        out[key] = value
    return out


def main():
    if len(sys.argv) != 2:
        print("usage: python review.py evidence.json", file=sys.stderr)
        return 2
    try:
        # Bounded offline input; no source files fetched or interpreted.
        with Path(sys.argv[1]).open("rb") as stream:
            raw = stream.read(1024 * 1024 + 1)
        if len(raw) > 1024 * 1024:
            raise ValueError("evidence exceeds 1 MiB")
        document = json.loads(raw, object_pairs_hook=_unique_pairs,
                              parse_constant=lambda x: (_ for _ in ()).throw(ValueError(x)))
        result = review(document)
    except (OSError, ValueError, UnicodeError, RecursionError) as exc:
        result = {"status": "INVALID", "native_pass": False,
                  "invalid": [str(exc)], "incomplete": [],
                  "source_authentication": "NOT_PERFORMED",
                  "native_acceptance": "NOT_DETERMINED"}
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0 if result["status"] == "REVIEW_REQUIRED" else 1


if __name__ == "__main__":
    sys.exit(main())
