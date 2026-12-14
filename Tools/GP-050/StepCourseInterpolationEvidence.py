"""Digest-bound interpolation starvation observations for ordinary MP.
No gameplay acceptance, no inference for unobserved frames. NetworkPrediction
faults are process-wide; proximity is correlation, not per-pawn attribution.
"""
import argparse, collections, datetime, json, re
from pathlib import Path
from StepCourseSprintEvidence import read_bound, observe as sprint_observe, fields, STAMP, PHASES

FAULT="Invalid interpolation frames. Copying old content forward"
def stamp(line):
    m=STAMP.match(line)
    return datetime.datetime.strptime(m[1],"%Y.%m.%d-%H.%M.%S:%f") if m else None

def observe(root):
    omitted={}
    root=Path(root);logs,identity=read_bound(root,omitted=omitted)
    result=json.loads((root/"result.json").read_bytes())
    # The fixture records both the launched and logged options. A variant
    # without these exact receipts is not accepted as a controlled trial.
    option=re.compile(r"\bFixedTickInterpolationBufferedMS=(\d+),")
    opts={}
    for role,lines in logs.items():
        folder=root/role/"1"
        argv=json.loads((folder/"launch.json").read_bytes())
        q=[int(x) for a in argv for x in option.findall(a)]
        if len(q)!=1 or q[0] not in (100,150,200):raise ValueError("invalid launched buffer: "+role)
        logged={int(x) for l in lines if "Command Line:" in l or "Metadata set : commandline=" in l for x in option.findall(l)}
        if logged!={q[0]}:raise ValueError("logged buffer mismatch: "+role)
        a=json.loads((folder/"attempt.json").read_bytes())
        if a.get("interpolation_ms",100)!=q[0] or result.get("interpolation_ms",100)!=q[0]:
            raise ValueError("receipt buffer mismatch: "+role)
        opts[role]=q[0]
    if len(set(opts.values()))!=1:raise ValueError("different paired options")
    owner=sprint_observe(root)["localPlayerIds"]["host"]
    native=collections.defaultdict(list);phase=0
    for line in logs["host"]:
        if "Command Line:" in line:continue
        if "GP050_STEP_AUTO_PHASE " in line:phase=int(fields(line,"GP050_STEP_AUTO_PHASE ")["phase"])
        elif "GP020D32_COMMIT " in line:
            r=fields(line,"GP020D32_COMMIT ")
            if r.get("player_id")==owner and r.get("resim")=="0" and r.get("role")=="3":
                native[r["seed_frame"]].append((phase,r))
    pub=collections.defaultdict(list);faults=[];draws=set()
    for line in logs["client"]:
        if "Command Line:" in line:continue
        t=stamp(line)
        if t is None:continue
        if FAULT in line:faults.append(t)
        elif "GP050_STEP_TEMPORAL_DRAW " in line:
            r=fields(line,"GP050_STEP_TEMPORAL_DRAW ")
            if r.get("saved")=="1":draws.add(int(r["draw"]))
        elif "GP050_STEP_REMOTE_PRESENT " in line:
            r=fields(line,"GP050_STEP_REMOTE_PRESENT ")
            if r["player"]==owner:pub[(r["generation"],int(r["render"]))].append((r,t))
    by=collections.defaultdict(list)
    for (gen,render),q in sorted(pub.items()):
        if len(q)!=1:continue
        r,t=q[0];auth=native.get(r["frame"],[])
        if len(auth)!=1:continue
        phase,h=auth[0]
        if phase not in PHASES or abs(float(h["vx"]))<30:continue
        by[(gen,h["seed_epoch"],phase)].append((render,int(r["frame"]),float(r["x"]),t))
    held=near=draw=other=otherNear=0;worst=0.;heldTime=0.;maxJump=0.;following=[]
    for q in by.values():
        run=0.;wasHold=False
        for a,b in zip(q,q[1:]):
            dt=(b[3]-a[3]).total_seconds()
            if b[0]!=a[0]+1 or b[1]<a[1] or not 0<dt<=.5:
                run=0.;wasHold=False;continue
            close=any(abs((b[3]-f).total_seconds())<=.075 for f in faults)
            dx=abs(b[2]-a[2]);isHold=dx<=.25 and b[1]==a[1]
            if isHold:
                held+=1;near+=int(close);draw+=int(any(abs(b[0]-x)<=2 for x in draws))
                run+=dt;heldTime+=dt;worst=max(worst,run)
            else:
                other+=1;otherNear+=int(close)
                if wasHold:following.append(dict(render=b[0],dx_cm=round(dx,4),dt_s=round(dt,4),nativeAdvance=b[1]-a[1]))
                run=0.
            maxJump=max(maxJump,dx)
            wasHold=isHold
    return dict(status="OBSERVATION_ONLY",run=identity[0],source=identity[1],side=identity[2],buffer_ms=opts["client"],
        omitted=omitted,interpolationFaults=len(faults),matchedAdjacentIntervals=held+other,heldSameNative=held,
        heldNearFault75ms=near,otherNearFault75ms=otherNear,otherIntervals=other,
        heldNearCapture2frames=draw,heldSeconds=round(heldTime,4),longestHoldSeconds=round(worst,4),
        maximumAdjacentXJumpCm=round(maxJump,4),afterHold=following,
        limitations=["Process-wide NP errors, not an actor-specific causal receipt.",
          "Only adjacent accepted proxy render rows, matched to moving authoritative host frames.",
          "Capture overhead and different test builds/load confound comparisons; no production setting approval."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles")
    print(json.dumps(observe(p.parse_args().roles),indent=2,allow_nan=False))
