"""Summarize already captured GP040 world-cost logs; no game/input/benchmark launch.
Never mix different measurement scopes, action roles, or replay with forward.
Missing markers remain missing; small samples do not imply a robust p95.
"""
import argparse
import collections
import datetime
import hashlib
import json
import math
import re
import statistics
from pathlib import Path

MARKERS = {
    "GP040_WORLD_DENSITY_FIXTURE": ("islands", "island_cm"),
    "GP031_F6_ACCOUNT": ("owners", "resident", "runs", "raw_cells", "raw_channels", "bgra_batch", "content_charge", "tracked_roots", "root_charge", "tracked_contents", "all_content_charge", "pending", "worker_us", "solver_history", "exact_wire"),
    "GP031_F6_TIME": ("ms",),
    "GP031_F6_WIRE": ("raw", "payload_capacity", "cutover_capacity", "fragment_capacity"),
    "GP040_NATIVE_GRAPH_COST": ("query_ms", "segments", "bodies", "nodes", "edges", "deps", "graph_visible_bytes"),
    "GP040_VAULT_GRAPH": ("query_ms", "nodes", "edges", "deps"),
    "GP040_HOP_GRAPH": ("deps",),
    "GP040_CLIMB_GRAPH": ("query_ms", "deps"),
    "GP040_APPROACH_GRAPH": ("query_ms", "deps"),
    "GP040_WORLD_ACTION_COST": ("ms", "runs"),
    "GP040_NATIVE_OWNER_COST": ("receipt_ms", "batch_ms", "field_ms", "prepare_ms", "field_prepare_ms", "runs"),
    "GP040_MOTOR_FIELD_PERF": ("current_ms", "next_ms", "runs"),
    "GP040_NATIVE_AP_PREPARE": ("batch_ms", "total_ms", "keys"),
    "GP040_VAULT11_AP_DETAIL": ("field_ms", "ground_ms", "step_ms", "anchor_ms", "binding_ms", "binding_count", "batch_ms", "batch_keys", "runs"),
}
PATTERN = re.compile(r"\b(" + "|".join(MARKERS) + r")\s+")
FIELDS = re.compile(r"(\w+)=([^\s]+)")
STAMP = re.compile(r"\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3})\]")
PACE = re.compile(r"\b(J3_INITIAL_PACE_SEND|J3_INITIAL_PACE_DEFER|J3_SERVER_TRANSFER|J3_CUTOVER_SENT|J3_SERVER_CLIENT_INSTALLED)\s+")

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
        "max": a[-1], "first": values[0], "last": values[-1],
    } if a else None

def initial_transfers(lines):
    # Host log only. Group by actual serial, not density or guessed frame.
    # Trace diagnostics, not a second transport implementation/acceptance gate.
    groups = collections.defaultdict(lambda: collections.defaultdict(list))
    for line in lines:
        if "Command Line:" in line:
            continue
        m, stamp = PACE.search(line), STAMP.search(line)
        if not m or not stamp:
            continue
        d = dict(FIELDS.findall(line[m.end():]))
        try:
            when = datetime.datetime.strptime(stamp[1], "%Y.%m.%d-%H.%M.%S:%f")
            serial = int(d["serial"])
        except (ValueError, KeyError):
            continue
        if serial > 0:
            groups[serial][m[1]].append((when, d))
    result = []
    for serial, rows in sorted(groups.items()):
        sends = rows.get("J3_INITIAL_PACE_SEND", [])
        transfer = rows.get("J3_SERVER_TRANSFER", [])
        cutover = rows.get("J3_CUTOVER_SENT", [])
        installed = rows.get("J3_SERVER_CLIENT_INSTALLED", [])
        defers = rows.get("J3_INITIAL_PACE_DEFER", [])
        # Nonpaced transfers are outside this metric; do not claim zero cost.
        if not sends:
            continue
        parts = collections.defaultdict(list)
        malformed = 0
        for when, d in sends:
            try:
                part, offset, n, total = (int(d[k]) for k in ("part", "offset", "bytes", "total"))
                queued, bound, reserve = (int(d[k]) for k in ("queued", "packet_bound_bits", "reserve_bits"))
                if part < 0 or offset < 0 or n <= 0 or total <= 0 or offset+n > total:
                    raise ValueError("invalid shape")
            except (ValueError, KeyError):
                malformed += 1
                continue
            parts[part].append((when, offset, n, total, -queued-bound-reserve))
        summaries = []
        for part, ranges in sorted(parts.items()):
            cursor, total = 0, ranges[0][3]
            contiguous = True
            for _, offset, n, advertised, _ in ranges:
                if offset != cursor or advertised != total:
                    contiguous = False
                cursor = offset+n
            summaries.append(dict(part=part, advertised_bytes=total, sent_bytes=sum(r[2] for r in ranges),
                                  fragments=len(ranges), contiguous_complete=contiguous and cursor==total,
                                  min_logged_credit_margin_bits=min(r[4] for r in ranges)))
        gaps = [(b[0]-a[0]).total_seconds() for a,b in zip(sends,sends[1:])]
        # Repeated transfer/receipt log records are not silently merged into a
        # single successful initial transfer; unique metadata is required.
        meta = transfer[0][1] if len(transfer)==1 else {}
        receipt = cutover[0][1] if len(cutover)==1 else {}
        try:
            field_bytes, cutover_bytes, count = int(meta["bytes"]), int(receipt["bytes"]), int(meta["parts"])
            expected = field_bytes + cutover_bytes + 81*count
            complete = (not malformed and count>0 and [p["part"] for p in summaries]==list(range(count))
                        and all(p["contiguous_complete"] for p in summaries)
                        and sum(p["sent_bytes"] for p in summaries)==expected)
        except (ValueError, KeyError):
            field_bytes = cutover_bytes = expected = None
            complete = False
        installed_match = (len(installed)==1 and bool(meta) and installed[0][1].get("tx")==meta.get("tx")
                           and installed[0][1].get("player")==meta.get("player"))
        result.append(dict(serial=serial, tx=meta.get("tx"), player=meta.get("player"),
                           field_bytes=field_bytes, cutover_bytes=cutover_bytes, expected_logical_bytes=expected,
                           fragments=len(sends), malformed_fragments=malformed, parts=summaries,
                           complete_logged_ranges=complete, installed_marker=installed_match,
                           send_span_s=(sends[-1][0]-sends[0][0]).total_seconds(),
                           inter_send_gap_s=quant(gaps), sampled_defers=len(defers),
                           defer_ready_counts=dict(collections.Counter(d.get("ready","?") for _,d in defers)),
                           encode_to_installed_s=(installed[0][0]-transfer[0][0]).total_seconds() if installed_match else None,
                           scope="Logged send ranges/credit only; no packet-level overhead or full gameplay proof. Defers are sampled."))
    return result

def summarize(directory):
    groups = collections.defaultdict(list)
    inputs, missing, census, transfers = {}, [], {}, []
    for file_role in ("host", "client"):
        path = directory / (file_role + "-UE.log")
        if not path.is_file():
            missing.append(path.name)
            continue
        raw = path.read_bytes()
        inputs[path.name] = hashlib.sha256(raw).hexdigest()
        lines = raw.decode(errors="replace").splitlines()
        if file_role == "host":
            transfers = initial_transfers(lines)
        for line in lines:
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
            ready = d.get("ready", d.get("accepted", d.get("valid", d.get("ok", d.get("commit", "?")))))
            key = (marker, file_role, d.get("role", "?"), d.get("player", "?"), d.get("asset", "?"),
                   d.get("profile", "?"), d.get("side", "?"), replay, ready,
                   d.get("stage", d.get("phase", "?")), d.get("tx", "?"), d.get("sequence", "?"),
                   d.get("body", "?"), d.get("held", "?"), d.get("runs", d.get("segments", "?")))
            groups[key].append(d)
    out = []
    for key, rows in sorted(groups.items()):
        marker, file_role, role, player, asset, profile, side, replay, ready, stage, tx, sequence, body, held, runs = key
        stats = {}
        for name in MARKERS[marker]:
            v = [numeric(r.get(name)) for r in rows]
            a = [x for x in v if x is not None]
            if a:
                stats[name] = quant(a)
        frames = [r.get("frame", r.get("tick")) for r in rows]
        frames = [int(x) for x in frames if x is not None and x.isdigit()]
        out.append(dict(marker=marker, file_role=file_role, role=role, player=player, asset=asset,
                        profile=profile, terrain_side=side, replay=replay, ready=ready, stage=stage, tx=tx,
                        sequence=sequence, body=body, held=held, contour_runs=runs,
                        first_frame=frames[0] if frames else None, last_frame=frames[-1] if frames else None,
                        records=len(rows), stats=stats))
    observed = {key[0] for key in groups}
    return {
        "directory": str(directory), "inputs_sha256": inputs, "missing_logs": missing,
        "missing_markers": sorted(set(MARKERS) - observed),
        "census": [dict(file_role=k[0], player=k[1], role=k[2], values=v) for k,v in sorted(census.items())],
        "groups": out,
        "paced_transfers": transfers,
        "scope": "Scoped preparation/graph/F6 diagnostics. First/last retained counts are samples, not a proof of leak freedom or gameplay acceptance.",
    }

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directories", nargs="+", type=Path)
    args = parser.parse_args()
    print(json.dumps([summarize(path) for path in args.directories], indent=2))
