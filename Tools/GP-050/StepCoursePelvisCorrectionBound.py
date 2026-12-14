"""Bound final pelvis correction by the actual local correction readback.
The bridge's correction set includes pelvis, not its ancestors. When the
render witness shares the exact pawn, native/render identity and stamp,
correction_cm bounds the pelvis translation relative to authored pose.
This cannot distinguish authored animation from mesh placement.
"""
import argparse,collections,json,statistics,math
from pathlib import Path
from StepCourseSprintEvidence import read_bound,fields,observe as sprint
from StepCoursePostureEvidence import matched_posture,VECTOR
from StepCourseContactEvidence import ENGINE

def observe(root):
    root=Path(root); omitted={};logs,identity=read_bound(root,omitted=omitted)
    owner=sprint(root)["localPlayerIds"]["host"]
    pairs=matched_posture(logs,owner)["witnesses"]
    indices={}
    for role,lines in logs.items():
        by=collections.defaultdict(list);blend=None;final=None
        for line in lines:
            if "Command Line:" in line:continue
            stamp=ENGINE.search(line)
            if not stamp:continue
            stamp=stamp[1]
            if "GP050_STEP_BLEND " in line:
                r=fields(line,"GP050_STEP_BLEND ")
                blend=(stamp,r);final=None
            elif "GP050_STEP_FINAL_DELTA " in line:
                r=fields(line,"GP050_STEP_FINAL_DELTA ")
                if blend and blend[0]==stamp and all(r.get(k)==blend[1].get(k) for k in ("native","render")) and r.get("active")=="1":
                    final=(stamp,r,blend[1])
                else:final=None
                blend=None
            elif "GP050_STEP_RENDER_FRAME " in line:
                r=fields(line,"GP050_STEP_RENDER_FRAME ")
                if final and final[0]==stamp and r.get("frame")==final[1].get("native") and all(r.get(k)==final[1].get(k) for k in ("player","role")) and r.get("visible")=="1":
                    v=VECTOR.search(line)
                    if v:
                        by[(r["player"],r["role"],int(r["frame"]))].append(dict(height=float(v[3])-float(v[6]),cm=float(final[2]["correction_cm"])))
                final=None;blend=None
        indices[role]=by
    witnesses=[];unknown=0
    for p in pairs:
        h=indices["host"].get((owner,"3",p["frame"]),[])
        c=indices["client"].get((owner,"1",p["frame"]),[])
        if len(h)!=1 or len(c)!=1:unknown+=1;continue
        h=h[0];c=c[0]
        if abs(h["height"]-p["hostPelvisActorZ"])>.01 or abs(c["height"]-p["proxyPelvisActorZ"])>.01:unknown+=1;continue
        # The skeletal component in this fixture is unit scale; reported
        # local translation magnitude is a bound only under that condition.
        # Do not infer scale from logs; report separate correction magnitudes.
        witnesses.append(dict(**p,hostLocalCorrectionMaxCm=h["cm"],proxyLocalCorrectionMaxCm=c["cm"],
            residualIfUnitScaleCm=max(0.,abs(p["difference"])-h["cm"]-c["cm"])))
    return dict(status="OBSERVATION_ONLY" if witnesses else "NO_MATCHED_CORRECTION_WITNESS",run=identity[0],source=identity[1],side=identity[2],matched=len(witnesses),unmatched=unknown,witnesses=witnesses,omitted=omitted,
        limits=["The exact final correction readback is sparse; no unmatched frame counted.",
        "Residual bound conditional on unit mesh/bone ancestor scale; scale was not logged.",
        "No causal separation of authored pose from mesh placement."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2))
