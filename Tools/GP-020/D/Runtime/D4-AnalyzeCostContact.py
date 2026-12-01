"""Read-only GP-020 D4 cost and contact analysis on completed scoped run.
Outputs JSON. No engine/project mutation; no fabricated wire or CPU totals.
"""
import argparse, collections, datetime as dt, json, math, pathlib, re
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=pathlib.Path,required=True)
ap.add_argument("--run",required=True)
a=ap.parse_args()
p=a.root
run=p/a.run
roles=p.parent/"GP-010"/a.run/"GP-010-B"/"roles"
froot=p.parent/"GP-010"/a.run/"GP-010-F"
def stats(xs):
    xs=sorted(xs)
    if not xs:return {"n":0}
    return dict(n=len(xs),median=xs[(len(xs)-1)//2],p95=xs[math.ceil(.95*len(xs))-1],max=xs[-1],sum=sum(xs))
def vals(line):
    return dict(re.findall(r"(\w+)=([-+\w.]+)",line))
def number(v,k,typ=int):return typ(v[k])
def logtime(line):
    m=re.match(r"\[(\d{4}\.\d{2}\.\d{2}-\d{2}\.\d{2}\.\d{2}:\d+)\]",line)
    return dt.datetime.strptime(m.group(1),"%Y.%m.%d-%H.%M.%S:%f").replace(tzinfo=dt.timezone.utc).timestamp() if m else None
def utc(s):return dt.datetime.fromisoformat(s.replace("Z","+00:00")).timestamp()
def dyn(s):return s["state"]["dynamic2d"]
logs={}
for role in ("host","client"):
    lines=(roles/role/"1"/"UE.log").read_text(encoding="utf-8-sig",errors="replace").splitlines()
    tags=collections.defaultdict(list)
    for line in lines:
        for tag in ("GP020D4_RECONCILE","GP020D4_COST","GP020D32_COMMIT","GP020D32_PAIR","GP020D4_PREINPUT","GP020D32_PREDICT_CACHE","GP020D32_COMMON"):
            if tag+" " in line:
                v=vals(line);v["_time"]=logtime(line);tags[tag].append(v)
                break
    logs[role]=tags
    logs[role]["interp_ensures"]=[line for line in lines if "Ensure condition failed: ToFrame == INDEX_NONE" in line]
    logs[role]["denials"]=[line for line in lines if re.search(r"GP020(?:D32)?_DENY|GP020D32_RESOLVE_DENY|GP020_RESOLVE_FAIL",line)]
mp=(run/"mp.stdout").read_text(encoding="utf-8-sig",errors="replace").splitlines()
final=next((json.loads(x[6:]) for x in reversed(mp) if x.startswith("final ")),{})
out={"run":a.run,"tested_commit":final.get("commit"),"build":final.get("build"),"failure":final.get("failure"),"results":[{k:v for k,v in x.items() if k not in ("host","client")} for x in final.get("results",[])],"preinput":logs["client"]["GP020D4_PREINPUT"],"denials":{r:len(logs[r]["denials"]) for r in logs},"interp_ensures":{r:len(logs[r]["interp_ensures"]) for r in logs},"epoch":{},"phases":{}}
for ep in sorted({int(x["epoch"]) for x in logs["client"]["GP020D4_RECONCILE"] if "epoch" in x}):
    rec=[x for x in logs["client"]["GP020D4_RECONCILE"] if int(x["epoch"])==ep]
    pred=[x for x in logs["client"]["GP020D4_COST"] if x.get("phase")=="predict" and int(x["epoch"])==ep]
    host=[x for x in logs["host"]["GP020D4_COST"] if int(x["epoch"])==ep]
    com=[x for x in logs["client"]["GP020D32_COMMIT"] if int(x.get("seed_epoch",-1))==ep and int(x["role"])==2]
    cache=[x for x in logs["client"]["GP020D32_PREDICT_CACHE"] if int(x["epoch"])==ep]
    out["epoch"][ep]=dict(reconcile=dict(n=len(rec),old=sum(int(x["old"]) for x in rec),actual=sum(int(x["actual"]) for x in rec),eligible=sum(int(x["eligible"]) for x in rec),masks=dict(collections.Counter(x["mask"] for x in rec)),neutral_stamp=sum(int(x["neutral_stamp"]) for x in rec)),prediction=dict(rows=len(pred),resim=sum(int(x["resim"]) for x in pred),align=dict(collections.Counter(x["align"] for x in pred)),align_us=stats([float(x["align_us"]) for x in pred]),step_us=stats([float(x["step_us"]) for x in pred])),domain_step_us=stats([float(x["us"]) for x in host if x["phase"]=="domain_step"]),publish_us=stats([float(x["us"]) for x in host if x["phase"]=="publish"]),ap_commits=len(com),cache_last=cache[-1] if cache else None)
# Same epoch/player/native output frame; don't compare AP resim to remote SP view.
hc={(x["seed_epoch"],x["player_id"],x["native_frame"]):x for x in logs["host"]["GP020D32_COMMIT"] if x["role"]=="3"}
aprows=collections.defaultdict(list)
for x in logs["client"]["GP020D32_COMMIT"]:
    if x["role"]=="2":aprows[(x["seed_epoch"],x["player_id"],x["native_frame"])].append(x)
def dist(a,b):return math.dist([float(a[k]) for k in ("x","y","z")],[float(b[k]) for k in ("x","y","z")])
for label in ("02-before-disconnect","05-post-reset","06-post-reset-contact","07-post-reset-release","06-host-remote-motion","07-host-release","09-client-opposes-host","10-client-release"):
    paths=list(froot.rglob(label+".jsonl"))
    if len(paths)!=1:
        out["phases"][label]={"files":len(paths)};continue
    rows=[json.loads(x) for x in paths[0].read_text(encoding="utf-8-sig").splitlines()]
    if len(rows)<2:continue
    begin,end=utc(rows[0]["c"]["utc"]),utc(rows[-1]["c"]["utc"])
    phase={"observations":len(rows),"duration_s":end-begin}
    for key in ("h","c"):
        v=[dyn(row[key]) for row in rows]
        m=[x for x in v if "net_in_total_bytes" in x and "net_out_total_bytes" in x]
        if len(m)>1:
            duration=m[-1]["np_observation_monotonic_s"]-m[0]["np_observation_monotonic_s"]
            if duration>0 and all(y[k]>=x[k] for x,y in zip(m,m[1:]) for k in ("net_in_total_bytes","net_out_total_bytes")):
                phase[key+"_net"]=dict(duration_s=duration,in_bytes=m[-1]["net_in_total_bytes"]-m[0]["net_in_total_bytes"],out_bytes=m[-1]["net_out_total_bytes"]-m[0]["net_out_total_bytes"])
    host_native=[];sp_age=[];sp_wall_error=[];sp_seed_gap=[];sp_view_seed_mismatch=[];sp_seed_pose_error=[];sp_visual_root_gap=[];sp_seed_reverse=0;sp_prev={};sp_ring_overrun=[];sp_wall_rows=[]
    for row in rows:
        h,c=dyn(row["h"]),dyn(row["c"])
        hg={str(x["player_id"]):x for x in h.get("actual_roots",[])}
        for x in c.get("actual_roots",[]):
            y=hg.get(str(x["player_id"]))
            if not y:continue
            if x["role"]==1:
                skew=abs(utc(row["h"]["utc"])-utc(row["c"]["utc"]))
                if skew<=.25:
                    sp_wall_error.append(dist(x,y))
                    sp_wall_rows.append(dict(t=row["t"],skew_s=skew,authority_x=y["x"],remote_x=x["x"],error_cm=dist(x,y)))
                if all(k in x for k in ("visual_x","visual_y","visual_z")):
                    sp_visual_root_gap.append(math.dist([x[k] for k in ("x","y","z")],[x["visual_"+k] for k in ("x","y","z")]))
                interp=c.get("np_global",{}).get("interp_to_frame",-1)
                vf=y.get("np_view_frame",-1)
                if interp>=0 and vf>=interp:sp_age.append(vf-interp)
                hs=y.get("np_pending_sync",{});cs=x.get("np_presentation_sync",{})
                if hs.get("seed_epoch")==cs.get("seed_epoch") and "seed_world_frame" in hs and "seed_world_frame" in cs:
                    gap=hs["seed_world_frame"]-cs["seed_world_frame"]
                    sp_seed_gap.append(gap)
                    # The authority receipt maps its world frame to global native frame.
                    # SP view and payload seed are separate clocks; do not infer true age from view alone.
                    if vf>=0 and x.get("np_view_frame",-1)>=0:
                        origin=vf-hs["seed_world_frame"]
                        native=origin+cs["seed_world_frame"]
                        sp_view_seed_mismatch.append(native-x["np_view_frame"])
                        key=(str(cs["seed_epoch"]),str(x["player_id"]),str(native))
                        if key in hc and hc[key]["seed_frame"]==str(cs["seed_world_frame"]):
                            sp_seed_pose_error.append(dist(cs,hc[key]))
                    pid=str(x["player_id"])
                    old=sp_prev.get(pid)
                    if old and old[0]==cs["seed_epoch"] and cs["seed_world_frame"]<old[1]:sp_seed_reverse+=1
                    sp_prev[pid]=(cs["seed_epoch"],cs["seed_world_frame"])
                recv=c.get("np_global",{}).get("latest_recv_sp_global_frame",-1)
                if recv>=0 and interp>=0:sp_ring_overrun.append(recv-interp)
            if x["role"]==2:
                v=x.get("np_pending_sync",{})
                if "seed_epoch" in v and "np_view_frame" in x:host_native.append((str(v["seed_epoch"]),str(x["player_id"]),int(x["np_view_frame"])))
    ids=set((ep,pid) for ep,pid,_ in host_native)
    errs=[];first=[];nonresim=[]
    if host_native:
        lo=min(x[2] for x in host_native);hi=max(x[2] for x in host_native)
        for k,vs in aprows.items():
            if k[:2] not in ids or not lo<=int(k[2])<=hi or k not in hc:continue
            vs=[v for v in vs if v["seed_frame"]==hc[k]["seed_frame"] and v["base_ms"]==hc[k]["base_ms"]]
            if not vs:continue
            errs.append(dist(vs[-1],hc[k]));first.append(dist(vs[0],hc[k]))
            nr=[v for v in vs if v["resim"]=="0"]
            if nr:nonresim.append(dist(nr[-1],hc[k]))
    phase.update(ap_same_native_last_cm=stats(errs),ap_same_native_first_cm=stats(first),ap_same_native_nonresim_cm=stats(nonresim),sp_wall_time_root_error_cm=stats(sp_wall_error),sp_observed_nonnegative_native_frame_gap=stats(sp_age),sp_presentation_seed_world_frame_gap=stats(sp_seed_gap),sp_payload_native_minus_view_frames=stats(sp_view_seed_mismatch),sp_seed_matched_pose_error_cm=stats(sp_seed_pose_error),sp_visual_root_gap_cm=stats(sp_visual_root_gap),sp_seed_reverse_count=sp_seed_reverse,sp_latest_recv_minus_interp_frames=stats(sp_ring_overrun),sp_wall_rows=sp_wall_rows)
    rec=[x for x in logs["client"]["GP020D4_RECONCILE"] if x["_time"] is not None and begin<=x["_time"]<=end]
    phase["reconcile"]=dict(n=len(rec),old=sum(int(x["old"]) for x in rec),actual=sum(int(x["actual"]) for x in rec),eligible=sum(int(x["eligible"]) for x in rec),masks=dict(collections.Counter(x["mask"] for x in rec)))
    pred=[x for x in logs["client"]["GP020D4_COST"] if x.get("phase")=="predict" and x["_time"] is not None and begin<=x["_time"]<=end]
    total_pred_us=sum(float(x["align_us"])+float(x["step_us"]) for x in pred)
    phase["prediction"]=dict(rows=len(pred),resim=sum(int(x["resim"]) for x in pred),reseed=sum(x["align"]=="2" for x in pred),restore=sum(x["align"]=="1" for x in pred),alignment_and_step_total_us=total_pred_us,alignment_and_step_ms_per_observed_second=total_pred_us/1000/(end-begin) if end>begin else None,unique_native_frames=len({(x["epoch"],x["native"]) for x in pred}))
    hb,he=utc(rows[0]["h"]["utc"]),utc(rows[-1]["h"]["utc"])
    hcst=[x for x in logs["host"]["GP020D4_COST"] if x["_time"] is not None and hb<=x["_time"]<=he]
    phase["host_domain_step_us"]=stats([float(x["us"]) for x in hcst if x["phase"]=="domain_step"])
    phase["host_publish_us"]=stats([float(x["us"]) for x in hcst if x["phase"]=="publish"])
    pairs=collections.defaultdict(list)
    for x in logs["host"]["GP020D32_PAIR"]:
        if x["_time"] is not None and begin<=x["_time"]<=end and int(x["points"])>0:
            pairs[x["epoch"]+":"+x["a"]+":"+x["b"]].append(x)
    phase["authority_contact_pairs"]={k:dict(rows=len(v),impulse_ns_max=max(float(x["impulse_ns"]) for x in v),min_sep_cm=min(float(x["min_sep_cm"]) for x in v)) for k,v in pairs.items()}
    out["phases"][label]=phase
print(json.dumps(out,indent=2))
