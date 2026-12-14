"""Read-only source-pose association with independent same-render publication.

StepFrame is a terrain-correction identity, not an animation evaluation identity.
Never substitute it for the authenticated publication frame. This observes the
source pose at the render of a publication; it does not prove equal clip time,
blend weights, source animation evaluation time or terrain contact.
"""
import argparse, collections, json, math, statistics
from pathlib import Path
from StepCourseSprintEvidence import read_bound, observe as sprint, fields, PHASES

def associate(logs, host_owner):
    authority=collections.defaultdict(list)
    publications=collections.defaultdict(list)
    poses=collections.defaultdict(list)
    clips=collections.defaultdict(list)
    rejected=collections.Counter()
    for side, lines in logs.items():
        phase=0
        for line in lines:
            if "Command Line:" in line: continue
            if "GP050_STEP_AUTO_PHASE " in line:
                phase=int(fields(line,"GP050_STEP_AUTO_PHASE ")["phase"])
            elif side=="host" and "GP020D32_COMMIT " in line:
                r=fields(line,"GP020D32_COMMIT ")
                if r.get("player_id")==host_owner and r.get("role")=="3" and r.get("resim")=="0":
                    authority[r["seed_frame"]].append((phase,r))
            elif side=="client" and "GP050_STEP_REMOTE_PRESENT " in line:
                r=fields(line,"GP050_STEP_REMOTE_PRESENT ")
                if r.get("player")==host_owner:
                    publications[r["render"]].append(r)
            elif "GP050_STEP_GAIT_SELECTION render=" in line:
                r=fields(line,"GP050_STEP_GAIT_SELECTION ")
                if r.get("player")==host_owner and r.get("role")==("3" if side=="host" else "1"):
                    poses[(side,r["render"])].append((phase,r))
            elif "GP050_STEP_SELECTED render=" in line:
                r=fields(line,"GP050_STEP_SELECTED ")
                if r.get("player")==host_owner and r.get("role")==("3" if side=="host" else "1"):
                    clips[(side,r["render"])].append(r)
    rows=[]
    for (side,render),v in sorted(poses.items()):
        if len(v)!=1 or len(clips[(side,render)])!=1:
            rejected["non_unique_pose_or_clip"]+=1; continue
        phase,r=v[0]; clip=clips[(side,render)][0]
        if clip["native"]!=r["native"]:
            rejected["pose_clip_identity"]+=1; continue
        pub=None
        if side=="client":
            q=publications[render]
            if len(q)!=1:
                rejected["non_unique_publication"]+=1; continue
            pub=q[0]; frame=pub["frame"]
            if int(pub["generation"])<=0:
                rejected["invalid_generation"]+=1; continue
        else: frame=r["native"]
        a=authority[frame]
        if len(a)!=1:
            rejected["non_unique_authority"]+=1; continue
        ph,h=a[0]
        if ph not in PHASES or (side=="host" and phase!=ph):
            rejected["phase"]+=1; continue
        if pub and abs(float(pub["x"])-float(h["x"]))>1.0:
            rejected["publication_position"]+=1; continue
        speed,vx,hvx=(float(r["speed"]),float(r["vx"]),float(h["vx"]))
        pelvis=float(r["source_pelvis_actor_z"])
        if not all(math.isfinite(x) for x in (speed,vx,hvx,pelvis)) or speed<30 or abs(vx-hvx)>5 or abs(speed-abs(vx))>5:
            rejected["speed"]+=1; continue
        setup=clip.get("setup"); asset=clip.get("blend_anim" if setup=="1" else "anim")
        state=tuple(r.get(k,"missing") for k in ("gait","stance","movement_state","movement_mode","foot_mode"))
        if setup not in ("0","1") or asset in (None,"missing","none","unavailable") or any(x in ("missing","unavailable") for x in state):
            rejected["state_or_asset"]+=1; continue
        rows.append(dict(side=side,render=int(render),frame=int(frame),stepFrame=int(r["native"]),
            phase=ph,epoch=int(h["seed_epoch"]),generation=int(pub["generation"]) if pub else None,
            speed=speed,pelvis=pelvis,setup=setup,clip=asset,state=list(state)))
    return rows,dict(rejected)

def summarize(rows):
    groups=collections.defaultdict(list)
    for r in rows:
        k=(r["phase"],r["state"][0],r["state"][-1],r["side"])
        groups[k].append(r["pelvis"])
    return [{"phase":k[0],"gait":k[1],"footMode":k[2],"side":k[3],
             "n":len(v),"median":round(statistics.median(v),4)} for k,v in sorted(groups.items())]

def observe(root):
    root=Path(root); omitted={}
    receipt=json.loads((root/"result.json").read_bytes())
    if not receipt["status"].startswith("OBSERVATION_ONLY") or not receipt["protectedUnchanged"] or not receipt["buildUnchanged"]:
        raise ValueError("not a completed pinned observation")
    logs,identity=read_bound(root,omitted=omitted)
    owner=sprint(root)["localPlayerIds"]["host"]
    rows,rejected=associate(logs,owner)
    return dict(run=identity[0],source=identity[1],side=identity[2],owner=owner,
        status="OBSERVATION_ONLY",rows=len(rows),rejected=rejected,omitted=omitted,
        staleStepFrame=sum(r["side"]=="client" and r["stepFrame"]!=r["frame"] for r in rows),
        groups=summarize(rows),limitations="Same-render publication association, not equal animation playback time, causal A/B, or contact acceptance.")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("roles",nargs="+");a=p.parse_args()
    print(json.dumps([observe(r) for r in a.roles],indent=2,allow_nan=False))
