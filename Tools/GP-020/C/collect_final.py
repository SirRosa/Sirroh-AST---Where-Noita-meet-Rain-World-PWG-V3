from preflight import *
import math,re,statistics,datetime
def q(v):
    v=sorted(v)
    return dict(n=len(v),p50=v[int((len(v)-1)*.5)] if v else None,p95=v[int((len(v)-1)*.95)] if v else None,p99=v[int((len(v)-1)*.99)] if v else None,max=max(v,default=None))
def bounds(v):
    return [min(v),max(v)] if v else None
def vec(v):return [v[k] for k in ("x","y","z")]
def dist(a,b):return math.dist(vec(a),vec(b))
def t(s):return datetime.datetime.fromisoformat(s["utc"].replace("Z","+00:00")).timestamp()
def peer(s,id):return next((x for x in s["state"]["peers"] if x["player_id"]==id),None)
def dyn(s):return s["state"].get("dynamic2d",{})
def ast(s):return s["state"].get("native_ast",{})
def record_file(f):
    return dict(path=str(f.relative_to(P)),sha256=sha(f),bytes=f.stat().st_size)
def get_run(n):
    base=P/f"Saved/ChatGPT/PWGv3/GP-010/20261130-GP020C-MP{n:02}"
    out=base/"GP-010-F/regression-mp-1"
    host=base/"GP-010-B/roles/host/1"
    client=base/"GP-010-B/roles/client/1"
    result={"run_id":base.name,"summary":json.loads((out/"summary.json").read_text()) if (out/"summary.json").exists() else None,"phases":{},"native":{},"evidence":[]}
    all_pairs=[];dynamic_pairs=[]
    for f in sorted(out.glob("[0-9][0-9]-*.jsonl")):
        rows=[json.loads(l) for l in f.read_text().splitlines() if l.strip()]
        all_pairs+=rows
        dy=[r for r in rows if dyn(r["h"]).get("active") and dyn(r["c"]).get("active")]
        dynamic_pairs+=dy
        data={"n":len(rows),"roles":{},"objects":{}}
        for role in ("h","c"):
            ss=[r[role] for r in rows];p=[s["state"]["position_cm"] for s in ss]
            v=[s["state"]["velocity_cm_s"] for s in ss]
            a=[ast(s) for s in ss if ast(s)]
            pend=[s["state"]["native_pendulum"] for s in ss if "native_pendulum" in s["state"]]
            roledata={"root_x":bounds([x["x"] for x in p]),"root_z":bounds([x["z"] for x in p]),"max_root_y":max([abs(x["y"]) for x in p],default=None),"vx":bounds([x["x"] for x in v]),"vz":bounds([x["z"] for x in v]),"movement_modes":sorted({s["state"]["movement_state"] for s in ss}),"grounded_samples":sum(s["state"]["grounded"] for s in ss),"profiles":sorted({x.get("applied_profile","") for x in a}),"default_profiles":sorted({x.get("default_profile","") for x in a}),"ragdoll_states":sorted({x.get("ragdoll_state","") for x in a}),"sim_bones":bounds([x["sim_bones"] for x in a if "sim_bones" in x]),"max_bone_y":max([x["max_sim_bone_y"] for x in a if "max_sim_bone_y" in x],default=None),"min_bone_z":min([x["min_sim_bone_z"] for x in a if x.get("sim_bones",0)>0],default=None),"pelvis_z":bounds([x["pelvis"]["z"] for x in a if "pelvis" in x]),"pelvis_speed":bounds([math.hypot(*vec(x["pelvis_velocity"])) for x in a if "pelvis_velocity" in x]),"ragdoll_keys":sorted({k for x in a for k in x.get("ragdoll_keys",[])}),"control":sorted({x.get("physics_control","") for x in a}),"frame_ms":q([s["state"]["dynamic_frame_ms"] for s in ss if "dynamic_frame_ms" in s["state"]])}
            if pend:
                roledata["pendulum"]={"class":sorted({x["class"] for x in pend}),"n":len(pend),"constraints":sorted({x["constraints"] for x in pend}),"rod_length":bounds([x["rod_anchor_cm"] for x in pend if "rod_anchor_cm" in x]),"rod_x":bounds([x["rod"]["x"] for x in pend if "rod" in x]),"rod_y":bounds([x["rod"]["y"] for x in pend if "rod" in x]),"payload_x":bounds([x["payload"]["x"] for x in pend if "payload" in x]),"payload_y":bounds([x["payload"]["y"] for x in pend if "payload" in x]),"payload_z":bounds([x["payload"]["z"] for x in pend if "payload" in x]),"payload_speed":bounds([math.hypot(*vec(x["payload_v"])) for x in pend if "payload_v" in x]),"rod_sim":sorted({x["rod_sim"] for x in pend if "rod_sim" in x}),"payload_sim":sorted({x["payload_sim"] for x in pend if "payload_sim" in x})}
            data["roles"][role]=roledata
        for id in (21,22,23,24,25):
            obs=[o for r in rows for o in dyn(r["h"]).get("objects",[]) if o["id"]==id]
            if obs:data["objects"][str(id)]={"x":bounds([o["x"] for o in obs]),"z":bounds([o["z"] for o in obs]),"omega":max(abs(o["omega"]) for o in obs),"impulse":max(o["impulse_ns"] for o in obs),"y":max(abs(o["y"]) for o in obs)}
        data["peer_error_cm"]={}
        errs={"h":[],"c":[]};same=[];ping=[]
        for r in rows:
            h,c=r["h"],r["c"]
            if abs(t(h)-t(c))>.25:continue
            for role,s,other in (("h",h,c),("c",c,h)):
                p=peer(other,s["player_id"])
                if p:errs[role].append(dist(s["state"]["position_cm"],p["position_cm"]))
                if p and p.get("ping_ms") is not None:ping.append(p["ping_ms"])
            dh,dc=dyn(h),dyn(c)
            if dh.get("sequence")==dc.get("sequence") and dh.get("active") and dc.get("active"):
                for o in dh.get("objects",[]):
                    k=next((x for x in dc.get("objects",[]) if x["id"]==o["id"]),None)
                    if k:same.append(dist(o,k))
        data["peer_error_cm"]={r:q(e) for r,e in errs.items()};data["same_sequence_object_error_cm"]=q(same);data["ping_ms"]=q(ping)
        result["phases"][f.stem]=data
    for name,role in [("host",host),("client",client)]:
        f=role/"UE.log"
        if not f.exists():continue
        txt=f.read_text(encoding="utf-8",errors="replace")
        pairs=[]
        for m in re.finditer(r"GP020C_PAIR seq=(\d+) pawn=(\d+) other=(\d+) target=([-\d.]+) pre_vx=([-\d.]+) pre_vz=([-\d.]+) post_vx=([-\d.]+) post_vz=([-\d.]+) nx=([-\d.]+) nz=([-\d.]+) impulse=([-\d.]+) separation=([-\d.]+)",txt):
            ks=("seq","pawn","other","target","pre_vx","pre_vz","post_vx","post_vz","nx","nz","impulse","separation")
            row=dict(zip(ks,[int(x) if i<3 else float(x) for i,x in enumerate(m.groups())]));pairs.append(row)
        reverse=[x for x in pairs if 21<=x["other"]<=25 and abs(x["target"])<=.05 and x["impulse"]>.5 and abs(x["post_vx"]-x["pre_vx"])>.1 and (x["post_vx"]-x["pre_vx"])*x["nx"]>0]
        result["native"][name]={"solver_us":q([float(x) for x in re.findall(r"GP020C_WORLD_STEP seq=\d+ us=([\d.]+)",txt)]),"adapter_us":q([float(x) for x in re.findall(r"GP020_C_TICK [^\n]*? us=([\d.]+)",txt)]),"rollback_cm":q([float(x) for x in re.findall(r"GP020_ROLLBACK matched=1 frame=\d+ error_cm=([\d.]+)",txt)]),"unmatched_rollbacks":len(re.findall("GP020_ROLLBACK matched=0",txt)),"native_pair_n":len(pairs),"reverse_impact_n":len(reverse),"strongest_reverse":sorted(reverse,key=lambda x:-x["impulse"])[:5],"strongest_pairs":sorted(pairs,key=lambda x:-x["impulse"])[:6],"jump_edges":re.findall(r"GP020C_JUMP pawn=\d+ proposed_z=[\d.]+",txt),"suspend":re.findall(r"GP020C_SUSPEND[^\n]*",txt),"world_closed":"GP020C_WORLD_CLOSED" in txt,"native_spawn":"GP020C_NATIVE_PENDULUM" in txt,"errors":re.findall(r"[^\n]*GP020[^\n]*(?:DENY|RESOLVE_FAIL|denied)[^\n]*",txt)[-20:]}
        result["evidence"].append(record_file(f))
    for f in out.glob("*"):
        if f.is_file():result["evidence"].append(record_file(f))
    for f in (base/"GP-010-F/preprobes").glob("*/verified.json"):result["evidence"].append(record_file(f))
    for f in (base/"GP-010-F").glob("*.py"):result["evidence"].append(record_file(f))
    return result
report={"runs":[get_run(n) for n in (1,2,3)],"local_evidence":[record_file(f) for f in R.iterdir() if f.is_file() and (f.name.startswith("build-") or f.name.startswith("candidate-") or f.name.startswith("inspect-") or f.name.startswith("rollback-") or f.suffix==".json") and f.name!="C-Evidence.json"],"production_saves":guard()}
(R/"C-Evidence.json").write_text(json.dumps(report,indent=2))
for r in report["runs"]:
 print("RUN",r["run_id"],"summary",r["summary"])
 for k,v in r["phases"].items():
    print(k,"roles",[(r,a["root_x"],a["root_z"],a["max_root_y"],a["movement_modes"],a["profiles"],a["sim_bones"],a["max_bone_y"],a.get("pendulum")) for r,a in v["roles"].items()],"peer",v["peer_error_cm"],"same object",v["same_sequence_object_error_cm"])
 print("NATIVE",json.dumps(r["native"]))
print("EVIDENCE_SHA",sha(R/"C-Evidence.json"))
