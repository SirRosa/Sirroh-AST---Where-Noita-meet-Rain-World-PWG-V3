"""CP202: read-only same-owner, same-native-frame, same-selected-clip pose witness.
No source/receipt edits, no runtime PASS. Host seed and client publication are
verified independently. The selected asset is not an animation-time witness.
"""
import argparse,collections,json,math,statistics
from pathlib import Path
from StepCourseAuthoredStateEvidence import observe as authored
from StepCourseSprintEvidence import read_bound,fields,PHASES

STATE=("gait","stance","movement_state","movement_mode","foot_mode")
NUM=("source_pelvis_actor_z","authored_pelvis_mesh_z","base_root_local_z",
     "copy_delta_z","compose_delta_z","source_mesh_actor_z","capsule_half")
ABSENT={"missing","unavailable","none",""}
def index_logs(logs):
    idx=collections.defaultdict(list);authority=collections.defaultdict(list);present=collections.defaultdict(list)
    for role,ls in logs.items():
        phase=0
        for line in ls:
            if "Command Line:" in line:continue
            if "GP050_STEP_AUTO_PHASE " in line:
                phase=int(fields(line,"GP050_STEP_AUTO_PHASE ")["phase"])
            elif "GP050_STEP_SELECTED render=" in line:
                r=fields(line,"GP050_STEP_SELECTED ")
                idx[(role,r["player"],r["role"],int(r["render"]),int(r["native"]))].append(r)
            elif role=="host" and "GP020D32_COMMIT " in line:
                r=fields(line,"GP020D32_COMMIT ")
                if r.get("resim")=="0" and r.get("role")=="3":
                    authority[(r["player_id"],int(r["seed_frame"]))].append((phase,r))
            elif role=="client" and "GP050_STEP_REMOTE_PRESENT " in line:
                r=fields(line,"GP050_STEP_REMOTE_PRESENT ")
                present[(r["player"],int(r["render"]))].append(r)
    return idx,authority,present
def clip(r):
    s=r.get("setup","missing")
    c=r.get("blend_anim","missing") if s=="1" else r.get("anim","missing") if s=="0" else "missing"
    return (s,c) if c not in ABSENT else None
def match(witnesses,logs,max_speed_difference=1.0):
    idx,authority,present=index_logs(logs)
    grouped=collections.defaultdict(list);rejected=collections.Counter();pairs=[]
    for w in witnesses:
        grouped[(w["view"],w["player"],w["native"])].append(w)
    for (view,player,native),hs in sorted(grouped.items()):
        if view!="host/local":continue
        ps=grouped.get(("client/host-proxy",player,native),[])
        if not ps:continue
        if len(hs)!=1 or len(ps)!=1:rejected["ambiguous_pose"]+=1;continue
        h,p=hs[0],ps[0];auth=authority[(player,native)];pub=present[(player,p["render"])]
        if len(auth)!=1 or len(pub)!=1 or int(pub[0]["frame"])!=native:
            rejected["publication_or_authority"]+=1;continue
        phase,r=auth[0]
        if phase not in PHASES or h["phase"]!=phase or p["phase"]!=phase:
            rejected["phase"]+=1;continue
        if any(h.get(k,"missing") in ABSENT or h[k]!=p.get(k) for k in STATE):
            rejected["state"]+=1;continue
        if not all(math.isfinite(float(w[k])) for w in (h,p) for k in (*NUM,"speed")):
            rejected["nonfinite"]+=1;continue
        if min(h["speed"],p["speed"])<30 or abs(h["speed"]-p["speed"])>max_speed_difference:
            rejected["speed"]+=1;continue
        a=idx[("host",player,"3",h["render"],native)];b=idx[("client",player,"1",p["render"],native)]
        if len(a)!=1 or len(b)!=1 or clip(a[0]) is None or clip(a[0])!=clip(b[0]):
            rejected["clip"]+=1;continue
        pairs.append(dict(player=player,native=native,authorityEpoch=int(r["seed_epoch"]),
            publicationGeneration=int(pub[0]["generation"]),phase=phase,hostRender=h["render"],proxyRender=p["render"],
            setup=clip(a[0])[0],selectedClip=clip(a[0])[1],state={k:h[k] for k in STATE},
            hostSpeed=h["speed"],proxySpeed=p["speed"],
            authorityX=float(r["x"]),publishedX=float(pub[0]["x"]),
            delta={k:round(p[k]-h[k],6) for k in NUM}))
    return dict(pairs=pairs,rejected=dict(rejected),n=len(pairs),
        medianPelvisDelta=round(statistics.median(x["delta"]["source_pelvis_actor_z"] for x in pairs),6) if pairs else None)
def observe(root):
    root=Path(root);receipt=json.loads((root/"result.json").read_bytes())
    if not receipt["status"].startswith("OBSERVATION_ONLY") or not receipt["protectedUnchanged"] or not receipt.get("buildUnchanged"):
        raise ValueError("not a completed, pinned observation")
    omitted={};logs,identity=read_bound(root,omitted=omitted);a=authored(root)
    if (a["run"],a["source"],a["side"])!=identity:raise ValueError("identity mismatch")
    q=match(a["witnesses"],logs)
    return dict(status="OBSERVATION_ONLY" if q["n"] else "NO_EXACT_POSE_WITNESS",
        run=identity[0],source=identity[1],side=identity[2],omitted=omitted,**q,
        limitations=["Same authority seed and selected asset are not equal animation playback time or blend weights.",
        "Publication generation and authority epoch are separate identities.",
        "No causal or visual acceptance from this comparison."])
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("roles",nargs="+");a=p.parse_args()
    print(json.dumps([observe(r) for r in a.roles],indent=2,allow_nan=False))
