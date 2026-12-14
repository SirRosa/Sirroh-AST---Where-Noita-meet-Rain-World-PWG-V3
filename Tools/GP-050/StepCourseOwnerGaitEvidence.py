"""CP152+ owner-bound actual AnimBP gait observations, never final visual acceptance."""
import argparse, collections, hashlib, json, math, statistics
from pathlib import Path
from StepCourseSprintEvidence import read_bound, observe as sprint_observe, fields, PHASES
from StepCourseGaitSelectionEvidence import vals
TAG="GP050_STEP_GAIT_SELECTION "
def stand_alone(root):
    folder=root/"standalone/1"
    result=json.loads((folder/"result.json").read_bytes())
    a=json.loads((folder/"attempt.json").read_bytes())
    raw=(folder/"UE.log").read_bytes()
    if hashlib.sha256(raw).hexdigest()!=result["logSHA256"] or a["run"]!=root.parent.parent.name:raise ValueError("SP identity mismatch")
    lines=raw.decode("utf-8-sig",errors="replace").splitlines()
    players={vals(l,TAG)["player"] for l in lines if TAG in l and "Command Line:" not in l and vals(l,TAG)["role"]=="3" and int(vals(l,TAG)["player"])>=0}
    if len(players)!=1:raise ValueError("SP gait owner ambiguous")
    return {"standalone":lines},(a["run"],a["commit"],None),{"standalone":next(iter(players))}
def classify(r):
    speed=float(r["speed"]);vx=abs(float(r["vx"]))
    if not math.isfinite(speed) or not math.isfinite(vx) or speed<0:raise ValueError("invalid speed")
    if abs(speed-vx)>5:return None
    if speed<30:return "idle"
    return "30-100" if speed<=100 else "100-300" if speed<300 else "300+"
def observe(root):
    root=Path(root);omitted={}
    if (root/"standalone/1/result.json").is_file():logs,identity,owners=stand_alone(root)
    else:
        logs,identity=read_bound(root,omitted=omitted);owners=sprint_observe(root)["localPlayerIds"]
    hostframes=collections.defaultdict(list);present=collections.defaultdict(list);phase=0
    for line in logs.get("host",[]):
        if "Command Line:" in line:continue
        if "GP050_STEP_AUTO_PHASE " in line:phase=int(fields(line,"GP050_STEP_AUTO_PHASE ")["phase"])
        elif "GP020D32_COMMIT " in line:
            r=fields(line,"GP020D32_COMMIT ")
            if r.get("resim")=="0" and r.get("role")=="3" and r.get("player_id")==owners["host"]:
                hostframes[r["seed_frame"]].append((phase,r["seed_epoch"]))
    for line in logs.get("client",[]):
        if "Command Line:" in line or "GP050_STEP_REMOTE_PRESENT " not in line:continue
        r=fields(line,"GP050_STEP_REMOTE_PRESENT ")
        present[(r["player"],r["render"])].append(r)
    groups=collections.defaultdict(list);unknown=collections.Counter();dups=collections.Counter();seen=set()
    for role,lines in logs.items():
        phase=0;localrole="2" if role=="client" else "3"
        for line in lines:
            if "Command Line:" in line:continue
            if "GP050_STEP_AUTO_PHASE " in line:
                phase=int(fields(line,"GP050_STEP_AUTO_PHASE ")["phase"]);continue
            if TAG not in line:continue
            r=vals(line,TAG)
            player=r["player"];rr=r["role"];k=(role,player,rr,r["render"])
            if player==owners[role] and rr==localrole:
                view=role+"/local";ph=phase
            elif role=="client" and player==owners["host"] and rr=="1":
                view="client/host-proxy"
                ps=present.get((player,r["render"]),[])
                if len(ps)!=1 or ps[0]["frame"]!=r["native"]:unknown[view+"/publication"]+=1;continue
                hs=hostframes.get(r["native"],[])
                if len(hs)!=1:unknown[view+"/authority"]+=1;continue
                ph=hs[0][0]
            else:continue
            if k in seen:dups[view]+=1;continue
            seen.add(k)
            if ph not in PHASES:continue
            band=classify(r)
            if band is None:unknown[view+"/speed"]+=1;continue
            if band=="idle":continue
            groups[(view,"sprint" if ph>=7 else "walk",band)].append(dict(render=int(r["render"]),native=int(r["native"]),phase=ph,player=player,gait=r["gait"],speed=float(r["speed"]),lean=float(r["base_lean"])))
    if dups:raise ValueError("duplicate owner/render rows: "+repr(dups))
    out={}
    for k,q in sorted(groups.items()):
        out["/".join(k)]=dict(samples=len(q),gaits=dict(collections.Counter(r["gait"] for r in q)),medianLean=round(statistics.median(r["lean"] for r in q),3),witnesses=q)
    return dict(status="OBSERVATION_ONLY" if out else "NO_WITNESS",run=identity[0],source=identity[1],side=identity[2],owners=owners,unknown=dict(unknown),omitted=omitted,groups=out,
        limitations=["Local course phase only for matching local pawn; proxy phase requires exact render publication and unique host native frame.",
            "Samples are sparse; not every render or transition. No proof of natural animation or protected acceptance.",
            "Missing speed agreement or unique authority frame is unobserved, not PASS."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");p.add_argument("--full",action="store_true");a=p.parse_args();q=observe(a.roles)
    if not a.full:
        for v in q["groups"].values():v.pop("witnesses")
    print(json.dumps(q,indent=2,allow_nan=False))
