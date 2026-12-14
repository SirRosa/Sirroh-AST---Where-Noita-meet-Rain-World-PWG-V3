"""Digest-bound same-pawn authored state and final pelvis observations.
Legacy gait-field rows have no owner; only associate immediately preceding
owner-bound selection with the exact render and engine stamp.
"""
import argparse,collections,json,re,statistics
from pathlib import Path
from StepCourseSprintEvidence import read_bound,fields,PHASES,observe as sprint_observe
from StepCourseContactEvidence import ENGINE
VECTOR=re.compile(r"pelvis=X=([-0-9.]+) Y=([-0-9.]+) Z=([-0-9.]+) actor=X=([-0-9.]+) Y=([-0-9.]+) Z=([-0-9.]+)")
def stats(q):
    return dict(n=len(q),min=round(min(q),3),median=round(statistics.median(q),3),max=round(max(q),3)) if q else None
def matched_posture(logs,owner):
    native=collections.defaultdict(list);host=collections.defaultdict(list);proxy=collections.defaultdict(list);pub=collections.defaultdict(list)
    phase=0
    for line in logs["host"]:
        if "Command Line:" in line:continue
        if "GP050_STEP_AUTO_PHASE " in line:phase=int(fields(line,"GP050_STEP_AUTO_PHASE ")["phase"])
        elif "GP020D32_COMMIT " in line:
            q=fields(line,"GP020D32_COMMIT ")
            if q.get("player_id")==owner and q.get("role")=="3" and q.get("resim")=="0" and "seed_frame" in q:
                native[q["seed_frame"]].append((phase,q))
        elif "GP050_STEP_RENDER_FRAME " in line:
            q=fields(line,"GP050_STEP_RENDER_FRAME ");v=VECTOR.search(line)
            if q.get("player")==owner and q.get("role")=="3" and q.get("visible")=="1" and v:
                host[q["frame"]].append(tuple(map(float,v.groups())))
    for line in logs["client"]:
        if "Command Line:" in line:continue
        e=ENGINE.search(line)
        if not e:continue
        if "GP050_STEP_REMOTE_PRESENT " in line:
            q=fields(line,"GP050_STEP_REMOTE_PRESENT ")
            if q.get("player")==owner:pub[(q["frame"],e[1])].append(q)
        elif "GP050_STEP_RENDER_FRAME " in line:
            q=fields(line,"GP050_STEP_RENDER_FRAME ");v=VECTOR.search(line)
            if q.get("player")==owner and q.get("role")=="1" and q.get("visible")=="1" and v:
                ps=pub.get((q["frame"],e[1]),[])
                if len(ps)==1:proxy[q["frame"]].append((tuple(map(float,v.groups())),ps[0]))
    pairs=[];unknown=collections.Counter()
    for f,rows in proxy.items():
        h=host.get(f,[]);n=native.get(f,[])
        if len(rows)!=1 or len(h)!=1 or len(n)!=1:unknown["non_unique"]+=1;continue
        phase,q=n[0]
        if phase not in PHASES or abs(float(q["vx"]))<30:continue
        c,p=rows[0];a=h[0]
        dx=abs(a[3]-c[3]);dz=abs(a[5]-c[5])
        if dx>5 or dz>2:unknown["root_mismatch"]+=1;continue
        ah=a[2]-a[5];ch=c[2]-c[5]
        pairs.append(dict(frame=int(f),phase=phase,hostPelvisActorZ=round(ah,4),proxyPelvisActorZ=round(ch,4),difference=round(ch-ah,4),rootDx=round(dx,4),rootDz=round(dz,4),generation=p["generation"]))
    return dict(player=owner,pairs=len(pairs),difference=stats([p["difference"] for p in pairs]),below20=sum(p["difference"]<-20 for p in pairs),unknown=dict(unknown),witnesses=pairs)
def observe(root):
    omitted={};logs,identity=read_bound(root,omitted=omitted);out={}
    for role,lines in logs.items():
        modes=collections.defaultdict(list);pelvis=collections.defaultdict(list)
        previous=None;phase=0;unknown=0;components=collections.defaultdict(list);guards=[];guard_stamp=None;paired_gaps=collections.defaultdict(list);targets=[];target_stamp=None;shifts=collections.defaultdict(list);paired_height=collections.defaultdict(list)
        for line in lines:
            if "Command Line:" in line:continue
            eng=ENGINE.search(line)
            if not eng:previous=None;continue
            if "GP050_STEP_AUTO_PHASE " in line:phase=int(fields(line,"GP050_STEP_AUTO_PHASE ")["phase"])
            if "GP050_STEP_GAIT_SELECTION " in line:
                r=fields(line,"GP050_STEP_GAIT_SELECTION ")
                previous=(eng[1],r)
                needed=("source_mesh_actor_z","visual_mesh_actor_z","base_pelvis_actor_z","composed_pelvis_actor_z","capsule_half")
                if phase in PHASES and float(r["speed"])>=30 and all(k in r for k in needed):
                    vals={k:float(r[k]) for k in needed}
                    vals["compose_delta_z"]=vals["composed_pelvis_actor_z"]-vals["base_pelvis_actor_z"]
                    vals["authored_pelvis_mesh_z"]=vals["base_pelvis_actor_z"]-vals["visual_mesh_actor_z"]
                    components[(r["player"],r["role"])].append(vals)
                continue
            if "GP050_STEP_GAIT_FIELDS " in line and previous:
                s,r=previous;f=dict(re.findall(r"\b([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)",line.split("GP050_STEP_GAIT_FIELDS ",1)[1]))
                if s==eng[1] and f.get("render")==r.get("render") and f.get("Gait")==r.get("gait") and f.get("Speed2D")==r.get("speed") and phase in PHASES and float(r["speed"])>=30:
                    modes[(r["player"],r["role"])].append((f["MovementMode"],float(r["speed"]),float(r["base_lean"]),float(r["final_lean"])))
                elif phase in PHASES and float(r["speed"])>=30:unknown+=1
            previous=None
            if "GP050_STEP_FLOOR_GUARD " in line:
                r=fields(line,"GP050_STEP_FLOOR_GUARD ")
                if guard_stamp!=eng[1] or r.get("side")=="0":guards=[];guard_stamp=eng[1]
                guards.append(r)
            if "GP050_STEP_FINAL_DELTA " in line:
                r=fields(line,"GP050_STEP_FINAL_DELTA ")
                if phase in PHASES and guard_stamp==eng[1] and len(guards)==2 and {g.get("side") for g in guards}=={"0","1"} and "player" in r and "role" in r and all(g.get("render")==r.get("render") and g.get("native")==r.get("native") for g in guards):
                    paired_gaps[(r["player"],r["role"])].append(tuple(float(g["ankle_gap"]) for g in guards))
                guards=[]
            if "GP050_STEP_FLOOR_TARGET " in line:
                r=fields(line,"GP050_STEP_FLOOR_TARGET ")
                if target_stamp!=eng[1] or r.get("side")=="0":targets=[];target_stamp=eng[1]
                targets.append(r)
            if "GP050_STEP_RENDER_FRAME " in line:
                r=fields(line,"GP050_STEP_RENDER_FRAME ");v=VECTOR.search(line)
                if v and r.get("visible")=="1" and "player" in r and "role" in r and phase in PHASES:
                    k=(r["player"],r["role"]);height=float(v[3])-float(v[6]);pelvis[k].append(height)
                    if target_stamp==eng[1] and len(targets)==2 and {t.get("side") for t in targets}=={"0","1"} and all(t.get("frame")==r.get("frame") for t in targets) and targets[0]["pelvis_shift"]==targets[1]["pelvis_shift"]:
                        shifts[k].append(float(targets[0]["pelvis_shift"]));paired_height[k].append(height)
                targets=[];guards=[]
        out[role]=dict(pawns={"/".join(k):dict(modeSamples=len(modes[k]),modes=dict(collections.Counter(x[0] for x in modes[k])),baseLean=stats([x[2] for x in modes[k]]),finalLean=stats([x[3] for x in modes[k]]),pelvisRelativeZ=stats(pelvis[k]),matchedCandidateShift=stats(shifts[k]),matchedFinalHeight=stats(paired_height[k]),pairedGuardSamples=len(paired_gaps[k]),guardAnkleGaps=stats([g for pair in paired_gaps[k] for g in pair]),bothBelow20=sum(max(pair)<-20 for pair in paired_gaps[k]),componentSamples=len(components[k]),components={name:stats([x[name] for x in components[k]]) for name in components[k][0]} if components[k] else {}) for k in sorted(set(modes)|set(pelvis)|set(components)|set(paired_gaps))},unknown=unknown)
    return dict(status="OBSERVATION_ONLY",run=identity[0],source=identity[1],side=identity[2],role=out,omitted=omitted,matchedPosture=matched_posture(logs,sprint_observe(root)['localPlayerIds']['host']),
      limits=["Pelvis relative to actor, not authored pelvis or mesh offset.","Gait fields associated only to immediately preceding matching owner selection; sparse samples.","Local phase during moving route, not exact host phase for remote proxy.","Guard samples are after continuity blending but before final per-leg floor projection; two sides matched to same exact final-delta identity."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2))
