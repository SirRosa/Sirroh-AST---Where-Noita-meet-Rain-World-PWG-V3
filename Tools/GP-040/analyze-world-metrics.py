"""Summarize already captured GP040 world-cost logs; no game/input/benchmark launch.
Never mix different measurement scopes, action roles, or replay with forward.
Missing markers remain missing; small samples do not imply a robust p95.
"""
import argparse
import collections
import hashlib
import json
import math
import re
import statistics
from pathlib import Path

MARKERS = {
    "GP040_NATIVE_GRAPH_COST": ("query_ms", "segments", "bodies", "nodes", "edges", "deps", "graph_visible_bytes"),
    "GP040_VAULT_GRAPH": ("query_ms", "nodes", "edges", "deps"),
    "GP040_HOP_GRAPH": ("deps",),
    "GP040_CLIMB_GRAPH": ("query_ms", "deps"),
    "GP040_WORLD_ACTION_COST": ("ms", "runs"),
    "GP040_MOTOR_FIELD_PERF": ("current_ms", "next_ms", "runs"),
    "GP040_NATIVE_AP_PREPARE": ("batch_ms", "total_ms", "keys"),
    "GP040_VAULT11_AP_DETAIL": ("field_ms", "ground_ms", "step_ms", "anchor_ms", "binding_ms", "binding_count", "batch_ms", "batch_keys", "runs"),
}
PATTERN = re.compile(r"\b(" + "|".join(MARKERS) + r")\s+")
FIELDS = re.compile(r"(\w+)=([^\s]+)")

def numeric(s):
    try:
        v = float(s)
        return v if math.isfinite(v) else None
    except (ValueError, TypeError):
        return None

def quant(values):
    a = sorted(values)
    return {
        "n": len(a), "min": a[0], "p50": statistics.median(a),
        "p95": a[math.ceil(.95 * len(a)) - 1] if len(a) >= 20 else None,
        "max": a[-1],
    } if a else None

def summarize(directory):
    groups = collections.defaultdict(list)
    inputs, missing, census = {}, [], {}
    for file_role in ("host", "client"):
        path = directory / (file_role + "-UE.log")
        if not path.is_file():
            missing.append(path.name)
            continue
        raw = path.read_bytes()
        inputs[path.name] = hashlib.sha256(raw).hexdigest()
        for line in raw.decode(errors="replace").splitlines():
            if "Command Line:" in line:
                continue
            if "GP040_WORLD_CENSUS player=" in line:
                d = dict(FIELDS.findall(line))
                census[(file_role, d.get("player", "?"), d.get("role", "?"))] = {
                    k: d[k] for k in ("actors", "components", "primitives", "registered", "used_physical", "peak_physical", "used_virtual") if k in d
                }
            m = PATTERN.search(line)
            if not m:
                continue
            marker = m.group(1)
            d = dict(FIELDS.findall(line[m.end():]))
            # Legacy graph log contains no role, and old AP timing may contain
            # no asset/sequence. Preserve these unknowns rather than infer.
            replay = d.get("resim", d.get("replay", "?"))
            ready = d.get("ready", d.get("accepted", d.get("valid", d.get("ok", "?"))))
            key = (marker, file_role, d.get("role", "?"), d.get("asset", "?"),
                   d.get("profile", "?"), replay, ready, d.get("stage", "?"))
            groups[key].append(d)
    out = []
    for key, rows in sorted(groups.items()):
        marker, file_role, role, asset, profile, replay, ready, stage = key
        stats = {}
        for name in MARKERS[marker]:
            v = [numeric(r.get(name)) for r in rows]
            a = [x for x in v if x is not None]
            if a:
                stats[name] = quant(a)
        out.append(dict(marker=marker, file_role=file_role, role=role, asset=asset,
                        profile=profile, replay=replay, ready=ready, stage=stage,
                        records=len(rows), stats=stats))
    observed = {key[0] for key in groups}
    return {
        "directory": str(directory), "inputs_sha256": inputs, "missing_logs": missing,
        "missing_markers": sorted(set(MARKERS) - observed),
        "census": [dict(file_role=k[0], player=k[1], role=k[2], values=v) for k,v in sorted(census.items())],
        "groups": out,
        "scope": "Preparation/graph diagnostics only; not end-to-end frame cost, live acceptance or retention proof.",
    }

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directories", nargs="+", type=Path)
    args = parser.parse_args()
    print(json.dumps([summarize(path) for path in args.directories], indent=2))
