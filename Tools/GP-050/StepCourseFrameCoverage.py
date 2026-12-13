"""Read-only render-frame coverage from actual digest-bound NP11 logs.
Do not infer contact PASS for missing frames, or exact screenshot render IDs
from the screenshot request log. The native contact witness is subsampled.
"""
import argparse, collections, datetime, hashlib, json, math, re, statistics
from pathlib import Path
ROW=re.compile(r"\b([a-z_]+)=([^\s]+)")
ENGINE=re.compile(r"^\[([^]]+)\]\[\s*(\d+)\]")
def fields(line,tag):
    return dict(ROW.findall(line.split(tag,1)[1]))
def distribution(xs):
    if not xs:return {"n":0}
    xs=sorted(xs)
    return dict(n=len(xs),median=round(statistics.median(xs),5),
        p95=round(xs[math.ceil(.95*len(xs))-1],5),max=round(xs[-1],5))
def observe(root):
    root=Path(root)
    result=json.loads((root/"result.json").read_bytes());out={}
    for role,receipt in result["role"].items():
        raw=(root/role/"1/UE.log").read_bytes()
        if hashlib.sha256(raw).hexdigest()!=receipt["logSHA256"]:
            raise ValueError(role+" log mismatch")
        phase=0;gait=None;rows={};remote={};held={};clearance=collections.defaultdict(list);requests=[];duplicates=0
        for line in raw.decode("utf-8-sig",errors="replace").splitlines():
            if "Command Line:" in line:continue
            eng=ENGINE.search(line)
            if not eng:continue
            if "GP050_STEP_AUTO_PHASE " in line:phase=int(fields(line,"GP050_STEP_AUTO_PHASE ")["phase"])
            elif "GP050_STEP_REMOTE_PRESENT " in line:
                r=fields(line,"GP050_STEP_REMOTE_PRESENT ")
                remote[(int(r["render"]),r["player"])]=r
            elif "GP050_STEP_HELD_FLOOR " in line:
                r=fields(line,"GP050_STEP_HELD_FLOOR ")
                held[(int(r["render"]),r["player"])]=r
            elif "GP050_STEP_MP_CLEARANCE " in line:
                r=fields(line,"GP050_STEP_MP_CLEARANCE ")
                # Legacy clearance rows have no player/role: never guess.
                if "player" in r and "role" in r:clearance[(int(r["render"]),r["player"],r["role"])].append(r)
            elif "GP050_STEP_GAIT " in line:gait=fields(line,"GP050_STEP_GAIT ")
            elif "GP050_STEP_FINAL_DELTA " in line:
                r=fields(line,"GP050_STEP_FINAL_DELTA ")
                if not all(k in r for k in ("player","role","render")):gait=None;continue
                k=(int(r["render"]),r["player"],r["role"])
                if k in rows:duplicates+=1;gait=None;continue
                r.update(phase=phase,engine=int(eng[2]),utc=eng[1])
                if gait and gait.get("render")==r["render"] and gait.get("native")==r["native"] and gait.get("active")==r["active"]:
                    r["gait"]=gait
                gait=None;rows[k]=r
            elif "GP050_STEP_AUTO_CAPTURE " in line:
                r=fields(line,"GP050_STEP_AUTO_CAPTURE ")
                requests.append(dict(utc=eng[1],engine=int(eng[2]),phase=r.get("phase"),file=Path(r["file"]).name))
        pawns=collections.defaultdict(list)
        for k,r in rows.items():pawns[k[1:]].append((k,r))
        summary={}
        for owner,pairs in pawns.items():
            samples=sorted(pairs);active=[r for k,r in samples if r["active"]=="1"]
            moving=[r for k,r in samples if abs(float(r.get("gait",{}).get("vx",0)))>5.]
            floor=[(k,r) for k,r in samples if remote.get(k[:2],{}).get("floor_only")=="1"]
            held_rows=[(k,r,held[k[:2]]) for k,r in samples if k[:2] in held and k[2]=="2"]
            cr=[x for k,r in samples for x in clearance.get(k,[])]
            # Count contiguous *render* frames with no active correction;
            # not all such frames need correction (idle/flight also occur).
            run=largest=0;prev=None
            for k,r in samples:
                if r["active"]=="0":
                    run=run+1 if prev is not None and k[0]==prev+1 else 1
                    largest=max(largest,run)
                else:run=0
                prev=k[0]
            summary["/".join(owner)]=dict(adjacentRenderRows=len(samples),active=len(active),
                inactive=len(samples)-len(active),longestInactive=largest,
                movingGaitSamples=len(moving),movingActive=sum(r["active"]=="1" for r in moving),
                floorOnlyPublished=len(floor),floorOnlyApplied=sum(r["active"]=="1" for k,r in floor),
                heldFloorPublished=len(held_rows),heldFloorApplied=sum(r["active"]=="1" and r["native"]==h["frame"] for k,r,h in held_rows),
                heldFloorDistinctNative=len({h["frame"] for k,r,h in held_rows}),heldTicks=distribution([int(h["held_ticks"]) for k,r,h in held_rows]),
                explicitClearance=len(cr),clearanceSolved=sum(x["solved"]=="1" for x in cr),
                clearanceOver12=sum(float(x["residual"])>12 for x in cr),
                clearanceOver12Solved=sum(float(x["residual"])>12 and x["solved"]=="1" for x in cr),
                activeAngle=distribution([float(r["max_deg"]) for r in active]),
                inactiveAngle=distribution([float(r["max_deg"]) for k,r in samples if r["active"]=="0"]))
        for req in requests:
            # UTC log order only: request adjacent to the same engine frame.
            # Do NOT equate engine counter with the native or render counter.
            req["nearbyDelta"]=[dict(player=k[1],role=k[2],render=k[0],native=r["native"],active=r["active"])
                for k,r in rows.items() if abs((r["engine"]-req["engine"]+500)%1000-500)<=1 and
                abs((datetime.datetime.strptime(r["utc"],"%Y.%m.%d-%H.%M.%S:%f")-
                     datetime.datetime.strptime(req["utc"],"%Y.%m.%d-%H.%M.%S:%f")).total_seconds())<.3]
        out[role]=dict(pawns=summary,duplicateRenderRows=duplicates,screenshotRequests=requests)
    return dict(status="OBSERVATION_ONLY",run=root.parent.parent.name,role=out,
        limitations=["Inactive includes legitimate idle/flight; not a defect count.",
        "Gait samples are only attributed to immediate matching final-delta rows.",
        "Screenshot request adjacency is not actual screenshot draw identity.",
        "No contact/visual acceptance inferred from unobserved frames."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2,allow_nan=False))
