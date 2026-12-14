"""Digest-bound ordered per-pawn floor/continuity observations for CP133+.
Legacy floor-target rows have no player ID. Attach them ONLY to the immediate
render witness in the same logged engine frame, with both sides and exact
native frame. Discard ambiguous rows; no cross-pawn merge or acceptance inference.
"""
import argparse, collections, hashlib, json, math, re, statistics
from pathlib import Path
ROW=re.compile(r"\b([a-z_]+)=([^\s]+)")
ENGINE=re.compile(r"^\[[^]]+\]\[\s*(\d+)\]")
def values(line,tag):
    return dict(ROW.findall(line.split(tag,1)[1]))
def stats(xs):
    if not xs:return dict(n=0)
    xs=sorted(xs)
    return dict(n=len(xs),median=round(statistics.median(xs),4),p95=round(xs[math.ceil(.95*len(xs))-1],4),max=round(xs[-1],4))
def observe(root):
    root=Path(root)
    result=json.loads((root/"result.json").read_bytes());views={}
    for role,receipt in result["role"].items():
        raw=(root/role/"1/UE.log").read_bytes()
        if hashlib.sha256(raw).hexdigest()!=receipt["logSHA256"]:raise ValueError(role+" log mismatch")
        rows=collections.defaultdict(list);deltas=collections.defaultdict(list)
        pending=[];target_stamp=None;current=None;blend=None;gait=None
        unmatched=0;bad=0;phase=0
        lines=raw.decode("utf-8-sig",errors="replace").splitlines()
        omitted={}
        if lines and not raw.endswith((b"\r",b"\n")) and "GP050_STEP_FINAL_DELTA " in lines[-1]:
            r=values(lines[-1],"GP050_STEP_FINAL_DELTA ")
            if not {"player","role","render","native","active","max_deg","max_cm","dt"} <= r.keys():
                omitted={"terminalIncompleteFinalDelta":1,"sha256":hashlib.sha256(lines[-1].encode("utf-8")).hexdigest()}
                lines.pop()
        for line in lines:
            if "Command Line:" in line:continue
            eng=ENGINE.search(line)
            if not eng:continue
            stamp=eng[1]
            if "GP050_STEP_AUTO_PHASE " in line:phase=int(values(line,"GP050_STEP_AUTO_PHASE ")["phase"])
            elif "GP050_STEP_FLOOR_TARGET " in line:
                r=values(line,"GP050_STEP_FLOOR_TARGET ")
                if target_stamp!=stamp or r["side"]=="0":
                    unmatched+=len(pending);pending=[];target_stamp=stamp
                pending.append(r)
            elif "GP050_STEP_BLEND " in line:blend=values(line,"GP050_STEP_BLEND ")
            elif "GP050_STEP_GAIT " in line:gait=values(line,"GP050_STEP_GAIT ")
            elif "GP050_STEP_FINAL_DELTA " in line:
                r=values(line,"GP050_STEP_FINAL_DELTA ")
                if "player" in r:
                    k=(r["player"],r["role"])
                    for name,v in (("blend",blend),("gait",gait)):
                        if v and v["render"]==r["render"] and v["native"]==r["native"]:r[name]=v
                    deltas[k].append(r)
                blend=gait=None
            elif "GP050_STEP_RENDER_FRAME " in line:
                r=values(line,"GP050_STEP_RENDER_FRAME ")
                if "player" not in r:current=None;continue
                k=(r["player"],r["role"])
                good=target_stamp==stamp and len(pending)==2 and {p["side"] for p in pending}=={"0","1"} and all(p["frame"]==r["frame"] for p in pending)
                if not good:unmatched+=len(pending);bad+=1
                current=dict(row=r,targets=pending if good else [],contacts={},stamp=stamp,phase=phase)
                pending=[];rows[k].append(current)
            elif "GP050_STEP_NATIVE_CONTACT " in line:
                r=values(line,"GP050_STEP_NATIVE_CONTACT ")
                if current and current["stamp"]==stamp and all(r.get(k)==current["row"].get(k) for k in ("player","role","frame")):
                    current["contacts"][r["bone"]]=r
        summary={}
        for k,rr in rows.items():
            contacts=[x for r in rr for x in r["contacts"].values() if x["hit"]=="1"]
            locks=[]
            for r in rr:
                for t in r["targets"]:
                    if t.get("locked")!="1":continue
                    c=r["contacts"].get("foot_l" if t["side"]=="0" else "foot_r")
                    if c and c["hit"]=="1":locks.append((r,t,c))
            lock_pairs=[(a,b) for a,b in zip(locks,locks[1:]) if 0<int(b[0]["row"]["frame"])-int(a[0]["row"]["frame"])<=4 and all(a[1][x]==b[1][x] for x in ("lock_id","lock_key","side"))]
            ds=[r for r in deltas[k] if r["active"]=="1"]
            large=[r for r in ds if float(r["max_deg"])>45 or float(r["max_cm"])>10]
            paired=[r for r in large if "blend" in r]
            summary["/".join(k)]=dict(rendered=len(rr),targetFrames=sum(len(r["targets"])==2 for r in rr),
                lockHits=len(locks),lockCorrect=sum(c["key"]==t["lock_key"] for _,t,c in locks),
                lockAbsGap=stats([abs(float(c["gap"])) for _,_,c in locks]),
                lockAdjacentX=stats([abs(float(a[2]["x"])-float(b[2]["x"])) for a,b in lock_pairs]),
                penetration={prefix:dict(hits=len(c),below5=sum(float(r["gap"])<-5 for r in c),depth=stats([max(0.,-float(r["gap"])) for r in c])) for prefix in ("foot_","ball_") for c in [[r for r in contacts if r["bone"].startswith(prefix)]]},
                activeLargeDeltas=len(large),largeDt=stats([float(r["dt"]) for r in large]),largeBlendPairs=len(paired),
                largeBaseDelta=stats([float(r["blend"]["base_delta_deg"]) for r in paired]),largeCorrectionDelta=stats([float(r["blend"]["correction_delta_deg"]) for r in paired]),
                gaitLean=stats([float(r["gait"]["final_lean"]) for r in ds if "gait" in r]))
        views[role]=dict(pawns=summary,unmatchedTargets=unmatched+len(pending),unmatchedRender=bad,omitted=omitted)
    return dict(status="OBSERVATION_ONLY",run=root.parent.parent.name,role=views,limits=["Native floor gaps are proxy bone/reference offsets, not forces.","Ordered same-engine-frame attribution only; ambiguous targets discarded.","No visual acceptance inference."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2,allow_nan=False))
