"""Digest-bound CP146+ remote clearance and route-identity observation.
No pose/contact acceptance inferred from absent data.
"""
import argparse,collections,hashlib,json,re
from pathlib import Path
ROW=re.compile(r"\b([a-z_]+)=([^\s]+)")
def fields(line,tag):return dict(ROW.findall(line.split(tag,1)[1]))
def observe(root):
    root=Path(root); receipt=json.loads((root/"result.json").read_bytes()); logs={}
    for role,info in receipt["role"].items():
        raw=(root/role/"1/UE.log").read_bytes()
        if hashlib.sha256(raw).hexdigest()!=info["logSHA256"]:raise ValueError(role+" log mismatch")
        logs[role]=raw.decode("utf-8-sig",errors="replace").splitlines()
    hostFrames=collections.defaultdict(list);phase=0
    for l in logs["host"]:
        if "Command Line:" in l:continue
        if "GP050_STEP_AUTO_PHASE " in l:phase=int(fields(l,"GP050_STEP_AUTO_PHASE ")["phase"])
        elif "GP020D32_COMMIT " in l:
            r=fields(l,"GP020D32_COMMIT ")
            if r.get("role")=="3" and r.get("resim")=="0":
                hostFrames[(r["player_id"],r["seed_frame"])].append(phase)
    present={};deltas={};solves=collections.defaultdict(list);witness=collections.defaultdict(list);draws=[]
    def key(r):return(r["player"],r["render"],r["native"])
    for l in logs["client"]:
        if "Command Line:" in l:continue
        if "GP050_STEP_REMOTE_PRESENT " in l:
            r=fields(l,"GP050_STEP_REMOTE_PRESENT ");present[(r["player"],r["render"],r["frame"])]=r
        elif "GP050_STEP_REMOTE_CLEARANCE " in l:
            r=fields(l,"GP050_STEP_REMOTE_CLEARANCE ");solves[key(r)].append(r)
        elif "GP050_STEP_REMOTE_CLEARANCE_WITNESS " in l:
            r=fields(l,"GP050_STEP_REMOTE_CLEARANCE_WITNESS ");witness[key(r)].append(r)
        elif "GP050_STEP_FINAL_DELTA " in l:
            r=fields(l,"GP050_STEP_FINAL_DELTA ")
            if "player" in r:deltas[key(r)]=r
        elif "GP050_STEP_TEMPORAL_DRAW " in l:
            r=fields(l,"GP050_STEP_TEMPORAL_DRAW ")
            if r.get("role")=="1" and r.get("saved")=="1":draws.append(r)
    incomplete=[];gaps=[];bad=0;valid=0;positive=0;failed=0
    for k in sorted(set(solves)|set(witness)):
        q=solves[k];w=witness[k];delta=deltas.get(k);pub=present.get(k)
        if not pub or pub["floor_only"]!="1" or not delta or delta["active"]!="1" or delta["stance"]!="None" or delta["role"]!="1" or \
           len(q)!=2 or {r["side"] for r in q}!={"0","1"} or len(w)!=4 or {r["bone"] for r in w}!={"foot_l","foot_r","ball_l","ball_r"} or \
           any(r["role"]!="1" for r in q+w):
            incomplete.append(k);continue
        valid+=1;positive+=sum(float(r["lift"])>.25 for r in q);failed+=sum(r["solved"]!="1" for r in q)
        for r in w:
            if r["hit"]=="1":
                gap=float(r["gap"]);gaps.append(gap);bad+=gap < -5
    route={}
    for r in draws:
        frame=r["draw"];k=[k for k in deltas if k[0]==r["player"] and k[1]==frame]
        confirmed=False;actual=None
        if len(k)==1:
            d=deltas[k[0]];p=present.get(k[0]);h=hostFrames.get((r["player"],d["native"]),[])
            if d["active"]=="1" and p and p["generation"]==r["generation"] and len(h)==1:
                actual=h[0];confirmed=actual==int(r["phase"])
        route[r["file"].rsplit("/",1)[-1]]=dict(label=int(r["phase"]),actualHostPhase=actual,confirmed=confirmed)
    return dict(status="OBSERVATION_ONLY",run=root.parent.parent.name,validClearanceFrames=valid,incompleteClearanceFrames=len(incomplete),
        positiveLifts=positive,failedSolves=failed,actualFloorHits=len(gaps),penetrationOver5=bad,maxDepth=max([0.]+[-x for x in gaps]),
        remoteDraws=len(route),remoteRouteConfirmed=sum(r["confirmed"] for r in route.values()),remoteRoute=route,
        limitations=["Current log frame correlation, not GPU bone draw identity.","Inactive/missing frames are unobserved, not PASS.",
            "Only single-epoch isolated route trials; native frame identity does not attest byte identity."])
if __name__=="__main__":
    a=argparse.ArgumentParser();a.add_argument("roles");print(json.dumps(observe(a.parse_args().roles),indent=2,allow_nan=False))
