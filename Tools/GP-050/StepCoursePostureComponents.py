"""CP159+ owner/phase-bound decomposition of the actual pelvis discrepancy.
The source/visual offset, authored pelvis and IK contribution are separate.
No attribution from unmatched proxy samples, no automatic animation PASS.
"""
import argparse,collections,json,statistics,math
from pathlib import Path
from StepCourseSprintEvidence import read_bound,fields
from StepCourseOwnerGaitEvidence import observe as gait
KEYS=("source_mesh_actor_z","visual_mesh_actor_z","base_pelvis_actor_z","composed_pelvis_actor_z","capsule_half")
def decompose(r):
    if not all(k in r for k in KEYS):return None
    d={k:float(r[k]) for k in KEYS}
    if not all(math.isfinite(x) for x in d.values()) or d["capsule_half"]<=0:return None
    d["authored_pelvis_mesh_z"]=d["base_pelvis_actor_z"]-d["visual_mesh_actor_z"]
    d["compose_delta_z"]=d["composed_pelvis_actor_z"]-d["base_pelvis_actor_z"]
    d["visual_source_delta_z"]=d["visual_mesh_actor_z"]-d["source_mesh_actor_z"]
    return d
def observe(root):
    root=Path(root);logs,identity=read_bound(root);g=gait(root)
    assert (g["run"],g["source"],g["side"])==identity
    rows=collections.defaultdict(list)
    for role,lines in logs.items():
        for l in lines:
            if "Command Line:" in l or "GP050_STEP_GAIT_SELECTION " not in l:continue
            r=fields(l,"GP050_STEP_GAIT_SELECTION ")
            if all(k in r for k in ("player","render","native")):
                rows[(role,r["player"],int(r["render"]),int(r["native"]))].append(r)
    groups=collections.defaultdict(list);unknown=0
    for name,q in g["groups"].items():
        view,intent,_=name.rsplit("/",2)
        if view not in ("host/local","client/host-proxy"):continue
        role=view.split("/")[0]
        for w in q["witnesses"]:
            candidates=rows[(role,w["player"],w["render"],w["native"])]
            if len(candidates)!=1:unknown+=1;continue
            d=decompose(candidates[0])
            if d is None:unknown+=1;continue
            speed=w["speed"];band="slow" if speed<120 else "run" if speed<300 else "fast"
            groups[(view,str(w["phase"]),band,w["gait"])].append(d)
    out={}
    for k,q in sorted(groups.items()):
        out["/".join(k)]=dict(n=len(q),median={key:round(statistics.median(r[key] for r in q),3) for key in q[0]})
    paired={}
    for k in groups:
        if k[0]!="host/local":continue
        proxy=("client/host-proxy",*k[1:])
        if proxy not in groups:continue
        a=out["/".join(k)];b=out["/".join(proxy)]
        paired["/".join(k[1:])]=dict(host=a["n"],proxy=b["n"],proxyMinusHost={key:round(b["median"][key]-a["median"][key],3) for key in a["median"]})
    return dict(status="OBSERVATION_ONLY" if out else "NO_COMPONENT_WITNESS",run=identity[0],source=identity[1],side=identity[2],unknown=unknown,groups=out,comparablePhaseSpeedGait=paired,
        limits=["Same owner, host-authority phase, speed band and observed gait; not identical render frames.","Separate medians may not sum exactly; only individual rows are a decomposition.","Sparse observations do not establish causal mechanism or acceptance."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2))
