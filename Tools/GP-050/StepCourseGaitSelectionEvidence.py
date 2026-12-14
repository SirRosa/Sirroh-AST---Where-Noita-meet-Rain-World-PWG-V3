"""Digest-bound SP actual authored gait selection; not a natural-motion PASS.
Read the logged AnimBP variables and matching composed pose sample in the
same engine render. Do not equate sprint input with its visual selection.
"""
import argparse, collections, hashlib, json, math, re, statistics
from pathlib import Path
ROW=re.compile(r"\b([A-Za-z0-9_]+)=([^\s]+)")
def vals(line,tag):return dict(ROW.findall(line.split(tag,1)[1]))
def observe(root):
    root=Path(root);folder=root/"standalone/1"
    result=json.loads((folder/"result.json").read_bytes())
    attempt=json.loads((folder/"attempt.json").read_bytes())
    raw=(folder/"UE.log").read_bytes()
    if hashlib.sha256(raw).hexdigest()!=result["logSHA256"]:raise ValueError("log digest mismatch")
    if attempt["run"]!=root.parent.parent.name:raise ValueError("attempt identity")
    phase=0; poses=collections.defaultdict(list); fields=collections.defaultdict(list)
    for line in raw.decode("utf-8-sig",errors="replace").splitlines():
        if "Command Line:" in line:continue
        if "GP050_STEP_AUTO_PHASE " in line:phase=int(vals(line,"GP050_STEP_AUTO_PHASE ")["phase"])
        elif "GP050_STEP_GAIT render=" in line:
            q=vals(line,"GP050_STEP_GAIT ");poses[q["render"]].append((phase,q))
        elif "GP050_STEP_GAIT_FIELDS render=" in line:
            q=vals(line,"GP050_STEP_GAIT_FIELDS ");fields[q["render"]].append((phase,q))
    groups=collections.defaultdict(list);unknown=0
    for render,rows in fields.items():
        p=poses.get(render,[])
        if len(rows)!=1 or len(p)!=1 or p[0][0]!=rows[0][0]:unknown+=1;continue
        phase,r=rows[0];_,v=p[0]
        if phase not in (3,5,7,9):continue
        if v["class"]!="SandboxCharacter_Mover_ABP_C":raise ValueError("unexpected animation class")
        speed=float(r["Speed2D"]);vx=abs(float(v["vx"]))
        if not math.isfinite(speed) or not math.isfinite(vx) or speed<0:raise ValueError("invalid speed")
        if abs(speed-vx)>5:unknown+=1;continue
        if speed<30:continue
        band="30-100" if speed<=100 else "100-300" if speed<300 else "300+"
        groups[("sprint" if phase>=7 else "walk",band)].append(dict(render=int(render),phase=phase,speed=speed,gait=r["Gait"],baseLean=float(v["base_lean"]),finalLean=float(v["final_lean"])))
    out={}
    for (intent,band),q in sorted(groups.items()):
        out[intent+"/"+band]=dict(samples=len(q),gaits=dict(collections.Counter(r["gait"] for r in q)),medianBaseLean=round(statistics.median(r["baseLean"] for r in q),3),maxBaseFinalLeanDelta=round(max(abs(r["baseLean"]-r["finalLean"]) for r in q),4),witnesses=q)
    return dict(status="OBSERVATION_ONLY",run=attempt["run"],source=attempt["commit"],routeReceipts=result["autoRoutes"],unknown=unknown,groups=out,
        limitations=["Sampled animation variable every 60 render frames, not a continuous record.",
        "Gait enum values correspond to the existing authored graph; NewEnumerator2 is original sprint selection.",
        "Threshold and speed agreement are sampled; circling and other legitimate selection rules can demote high-speed sprint.",
        "No final animation quality or MP claim from SP."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");p.add_argument("--full",action="store_true");a=p.parse_args();q=observe(a.roles)
    if not a.full:
        for v in q["groups"].values():v.pop("witnesses")
    print(json.dumps(q,indent=2,allow_nan=False))
