"""Read-only CP146+ sprint and proxy continuity observations, never a PASS.

Compare actual walk/sprint on like spatial bins; distinguish requested speed
from a native terrain cap. Correlate proxy positions to unique host seed frames.
No cross-phase inference from the client's local course phase.
"""
import argparse, collections, datetime, hashlib, json, math, re, statistics
from pathlib import Path

FIELDS = re.compile(r"\b([a-z_]+)=([^\s]+)")
STAMP = re.compile(r"^\[([^]]+)\]")
PHASES = (3, 5, 7, 9)
def fields(line, tag):
    return dict(FIELDS.findall(line.split(tag, 1)[1]))
def distribution(xs):
    if not xs: return {"n": 0}
    return dict(n=len(xs), median=round(statistics.median(xs), 4), max=round(max(xs), 4))
def read_bound(root, *, omitted=None):
    root = Path(root)
    result = json.loads((root / "result.json").read_bytes())
    logs, identities = {}, {}
    for role in ("host", "client"):
        folder = root / role / "1"
        a = json.loads((folder / "attempt.json").read_bytes())
        raw = (folder / "UE.log").read_bytes()
        if hashlib.sha256(raw).hexdigest() != result["role"][role]["logSHA256"]:
            raise ValueError(role + " log digest mismatch")
        if a["run"] != root.parent.parent.name or a["side"] not in (128, 256):
            raise ValueError(role + " attempt identity mismatch")
        identities[role] = (a["run"], a["commit"], a["side"])
        lines = raw.decode("utf-8-sig", errors="replace").splitlines()
        # Owned process termination may cut the last write. Only exclude an
        # explicitly unobserved, unterminated native commit lacking fields;
        # keep the original digest and reject malformed non-terminal records.
        if omitted is not None and lines and not raw.endswith((b"\n", b"\r")) and "GP020D32_COMMIT " in lines[-1]:
            r=fields(lines[-1],"GP020D32_COMMIT ")
            if not {"player_id","role","resim","seed_epoch","seed_frame","x","vx"} <= r.keys():
                omitted[role]={"terminalIncompleteCommit":1,"sha256":hashlib.sha256(lines[-1].encode("utf-8")).hexdigest()}
                lines.pop()
        logs[role] = lines
    if identities["host"] != identities["client"]:
        raise ValueError("paired attempts differ")
    return logs, identities["host"]

def summarize_routes(rows, value):
    byphase = {}
    for phase in PHASES:
        q = rows.get(phase, [])
        byphase[str(phase)] = dict(speed=distribution([abs(float(r[value])) for r in q]),
            travelRange=[min(float(r["x"]) for r in q),max(float(r["x"]) for r in q)] if q else None)
    pairs = {}
    for walk, sprint in ((3,7),(5,9)):
        bins = {}
        for phase in (walk,sprint):
            b = collections.defaultdict(list)
            for r in rows.get(phase, []):
                b[math.floor(float(r["x"])/50)].append(r)
            bins[phase] = b
        matched = []
        for k in sorted(set(bins[walk]) & set(bins[sprint])):
            a, b = bins[walk][k],bins[sprint][k]
            if len(a)<2 or len(b)<2: continue
            w = statistics.median(abs(float(r[value])) for r in a)
            s = statistics.median(abs(float(r[value])) for r in b)
            matched.append(dict(xRange=[k*50,(k+1)*50],walkSamples=len(a),sprintSamples=len(b),
                                walk=round(w,4),sprint=round(s,4),delta=round(s-w,4)))
        pairs[f"{walk}/{sprint}"] = matched
    return dict(phases=byphase,matched50cmBins=pairs)

def observe(root):
    omitted={}
    logs, identity = read_bound(root,omitted=omitted)
    commits = collections.defaultdict(list)
    intents = collections.defaultdict(list)
    authority = collections.defaultdict(list)
    routeReceipts = {}
    ownerIds = {}
    for role, lines in logs.items():
        localRole = "3" if role=="host" else "2"
        rows = collections.defaultdict(list)
        local = collections.defaultdict(list)
        phase=0
        for line in lines:
            if "Command Line:" in line: continue
            if "GP050_STEP_AUTO_PHASE " in line:
                phase=int(fields(line,"GP050_STEP_AUTO_PHASE ")["phase"])
            elif "GP050_STEP_AUTO_ROUTE " in line:
                r=fields(line,"GP050_STEP_AUTO_ROUTE ")
                local[int(r["phase"])].append(r)
            elif "GP020D32_COMMIT " in line:
                r=fields(line,"GP020D32_COMMIT ")
                if r.get("resim")!="0" or r.get("role")!=localRole: continue
                if phase in PHASES:
                    rows[(r["player_id"],r["seed_epoch"],r["seed_frame"])].append((phase,r))
                if role=="host":
                    authority[(r["player_id"],r["seed_frame"])].append((phase,r))
            elif role=="host" and phase in PHASES and "GP050_STEP_GAIT_INTENT " in line:
                r=fields(line,"GP050_STEP_GAIT_INTENT ")
                if r.get("local")=="1" and r.get("active")=="1":
                    intents[(phase,r["player"],r["native"])].append(r)
        if role=="host":
            owners={key[1] for key in intents}
        else:
            owners={key[0] for key in rows}
        if len(owners)!=1:
            raise ValueError(role+" local player identity ambiguous: "+repr(owners))
        owner=next(iter(owners))
        ownerIds[role]=owner
        unique=collections.defaultdict(list)
        for key,q in rows.items():
            if key[0]==owner and len(q)==1:
                unique[q[0][0]].append(q[0][1])
        commits[role]=unique
        routeReceipts[role]={str(k):v for k,v in local.items()}
    ir=collections.defaultdict(list)
    for (phase,_,_), q in intents.items():
        if len(q)==1: ir[phase].append(q[0])
    cap = {}
    for phase in PHASES:
        q=ir[phase]
        limited=[r for r in q if int(r["plan"])>0 and float(r["cap_cm"])>0 and
                 abs(float(r["target"]))>float(r["cap_cm"])+1 and
                 abs(abs(float(r["vx"]))-float(r["cap_cm"]))<=1]
        cap[str(phase)]=dict(samples=len(q),capLimitedSamples=len(limited),
            requested=distribution([abs(float(r["requested"])) for r in q]),
            capped=distribution([float(r["cap_cm"]) for r in limited]))
    pub=collections.defaultdict(list)
    for line in logs["client"]:
        if "Command Line:" in line or "GP050_STEP_REMOTE_PRESENT " not in line: continue
        r=fields(line,"GP050_STEP_REMOTE_PRESENT ")
        m=STAMP.match(line)
        if not m: continue
        pub[(r["player"],r["generation"],int(r["render"]))].append((r,m[1]))
    proxy=collections.defaultdict(list)
    for k,q in sorted(pub.items()):
        if len(q)!=1: continue
        r, stamp=q[0]
        if r["player"]!=ownerIds["host"]: continue
        a=authority.get((r["player"],r["frame"]),[])
        if len(a)!=1 or a[0][0] not in PHASES: continue
        phase,h=a[0]
        if abs(float(h["vx"]))<30: continue
        time=datetime.datetime.strptime(stamp,"%Y.%m.%d-%H.%M.%S:%f")
        proxy[(k[0],k[1],h["seed_epoch"],phase)].append((k[2],int(r["frame"]),float(r["x"]),time))
    pauses={}
    for owner,q in proxy.items():
        intervals=[]; run=longest=0.; repeated=advancing=0
        for a,b in zip(q,q[1:]):
            dt=(b[3]-a[3]).total_seconds()
            if b[0]!=a[0]+1 or b[1]<a[1] or not 0<dt<=.5:
                run=0.;continue
            intervals.append(dt)
            if abs(b[2]-a[2])<=.25:
                repeated+=int(b[1]==a[1]);advancing+=int(b[1]>a[1])
                run+=dt;longest=max(longest,run)
            else:run=0.
        pauses["/".join(map(str,owner))]=dict(samples=len(q),adjacentIntervals=len(intervals),
            stationarySameNative=repeated,stationaryAdvancedNative=advancing,
            longestStationarySeconds=round(longest,4))
    return dict(status="OBSERVATION_ONLY", run=identity[0], source=identity[1], side=identity[2],
        localPlayerIds=ownerIds, routes=routeReceipts, omitted=omitted,
        actualSpeed={k:summarize_routes(v,"vx") for k,v in commits.items()},
        hostRequestedSpeed=summarize_routes(ir,"requested"), hostCap=cap, proxy=pauses,
        limitations=["50cm bins with >=2 observations per condition are comparisons, not matched physics ticks.",
            "Cap witness uses current sample prior plan; no causal claim for next tick.",
            "Stationary means <=0.25cm on adjacent observed render frames while matched authority |vx|>=30cm/s; no inference for absent frames.",
            "No visual, gait, or sprint acceptance inferred from these measurements."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles")
    print(json.dumps(observe(p.parse_args().roles),indent=2,allow_nan=False))
