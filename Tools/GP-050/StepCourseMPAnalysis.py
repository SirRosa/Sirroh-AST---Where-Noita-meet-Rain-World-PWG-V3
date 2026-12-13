"""Read-only MP course evidence. Never turn observations into acceptance.
Usage: py -3 StepCourseMPAnalysis.py <run>/GP-010-B/roles
"""
import argparse
import collections
import hashlib
import json
import re
from pathlib import Path

FIELDS = re.compile(r"\b([a-z_]+)=([^\s]+)")
ARCHIVE = ("epoch", "frame", "geometry", "own", "raw", "packed", "codec")
def records(lines, marker):
    for line in lines:
        if marker in line and "Command Line:" not in line:
            yield dict(FIELDS.findall(line.split(marker, 1)[1]))

def observe(root):
    root = Path(root)
    result = json.loads((root / "result.json").read_bytes())
    views, receipts = {}, {}
    for role in ("host", "client"):
        directory = root / role / "1"
        if role not in result["role"]:
            continue
        attempt = json.loads((directory / "attempt.json").read_bytes())
        raw = (directory / "UE.log").read_bytes()
        if hashlib.sha256(raw).hexdigest() != result["role"][role]["logSHA256"]:
            raise ValueError(f"{role}: final log digest mismatch")
        if attempt["run"] != root.parent.parent.name or attempt["side"] not in (128, 256):
            raise ValueError(f"{role}: attempt identity mismatch")
        lines = raw.decode("utf-8-sig", errors="replace").splitlines()
        archives = collections.defaultdict(collections.Counter)
        for row in records(lines, "J3H_NP_ARCHIVE "):
            if all(k in row for k in (*ARCHIVE, "loading")):
                archives[int(row["loading"])][tuple(int(row[k]) for k in ARCHIVE)] += 1
        receipts[role] = archives
        pawns = collections.defaultdict(list)
        for row in records(lines, "GP020D32_COMMIT "):
            if all(k in row for k in ("player_id","role","native_frame","resim","x","z","vx")):
                if int(row["resim"]) == 0:
                    pawns[(int(row["player_id"]),int(row["role"]))].append(row)
        motion = {}
        for (pid, netrole), rows in pawns.items():
            xs = [float(r["x"]) for r in rows]
            zs = [float(r["z"]) for r in rows]
            motion[f"{pid}/{netrole}"] = dict(samples=len(rows), xRange=[min(xs),max(xs)],
                zRange=[min(zs),max(zs)], peakAbsVx=max(abs(float(r["vx"])) for r in rows),
                nativeFrames=len(set(r["native_frame"] for r in rows)))
        agreements = [r for r in records(lines, "GP040_NP_AGREED ") if r.get("protocol") == "11"]
        pack = [k[5] for a in archives.values() for k in a]
        phases = list(records(lines, "GP050_STEP_AUTO_PHASE "))
        views[role] = dict(pid=attempt["pid"], side=attempt["side"], source=attempt["commit"],
            protocol11=agreements, phases=[r.get("phase") for r in phases],
            routes=list(records(lines, "GP050_STEP_AUTO_ROUTE ")),
            saved=sum(archives[0].values()), loaded=sum(archives[1].values()),
            maxPackedBytes=max(pack,default=None), motion=motion,
            exactConfirmed=list(records(lines,"J3_EXACT_CONFIRMED "))[-1:],
            apSupport=sum(1 for _ in records(lines,"GP050_STEP_MP_AP_SUPPORT ")),
            archiveRefusal=sum("J3H_NP_SERIALIZE_REFUSED" in l for l in lines),
            renderRows=sum(1 for _ in records(lines,"GP050_STEP_RENDER_FRAME ")))
    matched = receipts.get("host",{}).get(0,{})
    received = receipts.get("client",{}).get(1,{})
    common = set(matched).intersection(received)
    return dict(status="OBSERVATION_ONLY", run=root.parent.parent.name,
        runnerStatus=result["status"], reason=result["reason"],
        protectedUnchanged=result["protectedUnchanged"], role=views,
        matchingArchiveMetadata=len(common),
        matchingArchiveFrames=len({k[:4] for k in common}),
        limitations=["Archive metadata equality is not byte identity.",
          "Visual rows lack pawn IDs; no per-pawn visual acceptance.",
          "No mutation, reconnect, late join or cold replay inferred."])

if __name__ == "__main__":
    p=argparse.ArgumentParser()
    p.add_argument("roles")
    a=p.parse_args()
    print(json.dumps(observe(a.roles),indent=2,allow_nan=False))
