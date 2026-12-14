"""Actual owner/authority-bound CP168 source animation state witness.
No missing property is replaced by a default; earlier logs cannot pass.
Separate source pelvis, copy, transform and composition; group by recorded
state, not by an inferred stance from the capsule or movement speed.
"""
import argparse,collections,json,math,statistics
from pathlib import Path
from StepCourseSprintEvidence import read_bound,fields
from StepCourseOwnerGaitEvidence import observe as gait
from StepCoursePostureComponents import decompose
STATE=("stance","movement_state","movement_mode","foot_mode")
NUM=("source_pelvis_actor_z","base_root_local_z")
def source(r):
    d=decompose(r)
    if d is None or any(k not in r for k in (*STATE,*NUM)):return None
    d.update({k:float(r[k]) for k in NUM})
    if not all(math.isfinite(x) for x in d.values()):return None
    d["copy_delta_z"]=d["base_pelvis_actor_z"]-d["source_pelvis_actor_z"]
    return d,{k:r[k] for k in STATE}
def stats(a):
    return dict(n=len(a),minimum=round(min(a),3),median=round(statistics.median(a),3),maximum=round(max(a),3))
def observe(root):
    root=Path(root);logs,identity=read_bound(root);g=gait(root)
    if (g["run"],g["source"],g["side"])!=identity:raise ValueError("identity mismatch")
    rows=collections.defaultdict(list)
    for role,ls in logs.items():
        for l in ls:
            if "Command Line:" in l or "GP050_STEP_GAIT_SELECTION render=" not in l:continue
            r=fields(l,"GP050_STEP_GAIT_SELECTION ")
            if all(k in r for k in ("player","render","native")):
                rows[(role,r["player"],int(r["render"]),int(r["native"]))].append(r)
    grouped=collections.defaultdict(list);missing=collections.Counter();witnesses=[]
    for group,q in g["groups"].items():
        view=group.rsplit("/",2)[0]
        if view not in ("host/local","client/host-proxy"):continue
        role=view.split("/")[0]
        for w in q["witnesses"]:
            candidates=rows[(role,w["player"],w["render"],w["native"])]
            if len(candidates)!=1:missing["non_unique"]+=1;continue
            r=candidates[0];value=source(r)
            if value is None:missing["absent_fields"]+=1;continue
            d,state=value
            for k,v in state.items():
                if v in ("missing","unavailable"):missing[k]+=1
            speed=w["speed"];band="slow" if speed<120 else "run" if speed<300 else "fast"
            key=(view,str(w["phase"]),band,w["gait"],*(state[k] for k in STATE))
            grouped[key].append(d)
            witnesses.append(dict(view=view,**w,**state,**d))
    summary={"/".join(k):{n:stats([r[n] for r in a]) for n in a[0]} for k,a in sorted(grouped.items())}
    return dict(status="OBSERVATION_ONLY" if witnesses else "NO_NEW_STATE_WITNESS",run=identity[0],source=identity[1],side=identity[2],missing=dict(missing),gaitUnknown=g["unknown"],groups=summary,witnesses=witnesses,
        limits=["Exact owner and remote publication matching inherited from gait evidence.",
        "Same phase/speed band is not the same animation phase; no automatic causality.",
        "Missing properties are unavailable, never inferred from capsule or gait."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");p.add_argument("--full",action="store_true");a=p.parse_args();q=observe(a.roles)
    if not a.full:q.pop("witnesses")
    print(json.dumps(q,indent=2,allow_nan=False))
