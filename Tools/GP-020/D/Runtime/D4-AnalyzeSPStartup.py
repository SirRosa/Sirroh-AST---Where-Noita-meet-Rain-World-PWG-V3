"""Read-only startup trace and matched moving-SP evidence; no inferred packet ordering."""
import argparse, pathlib, re, json, statistics, math, collections, datetime
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=pathlib.Path,required=True)
ap.add_argument("--run",required=True)
a=ap.parse_args()
p=a.root;run=p/a.run;f=p.parent/"GP-010"/a.run
def fields(line):
    return dict(re.findall(r"(\w+)=([-+\w.]+)",line))
def stats(v):
    v=sorted(v)
    return dict(n=len(v),median=statistics.median(v),p95=v[math.ceil(.95*len(v))-1],max=max(v),min=min(v)) if v else {"n":0}
def compact(x):
    return {k:x[k] for k in ("row","tick","phase","mono","world_s","real_dt","dt","pending","offset","confirmed","latest_ap","latest_sp","interp","gap","ready","ready_epoch") if k in x}
out={"run":a.run,"roles":{}}
for role in ("host","client"):
    path=f/"GP-010-B"/"roles"/role/"1"
    lines=(path/"UE.log").read_text(encoding="utf-8-sig",errors="replace").splitlines()
    launch=json.loads((path/"launch.json").read_text())
    rows=[];views=collections.defaultdict(list);ensures=[];ahead=[]
    for n,line in enumerate(lines,1):
        if "GP020D4_SPTRACE " in line:
            v=fields(line);v["line"]=n;rows.append(v)
        elif "GP020D4_SPVIEW " in line:
            v=fields(line);views[v["row"]].append(v)
        elif "Ensure condition failed: ToFrame == INDEX_NONE" in line:ensures.append(n)
        elif "RollbackFrame " in line and " AHEAD of PendingFrame" in line:ahead.append(n)
    def first(pred):return next((r for r in rows if pred(r)),None)
    events={}
    for name,pred in [
        ("first_ap",lambda r:int(r["latest_ap"])>=0),("first_sp",lambda r:int(r["latest_sp"])>=0),
        ("cursor_started",lambda r:int(r["interp"])>=0),("first_gap_ge64",lambda r:int(r["gap"])>=64),
        ("offset_established",lambda r:int(r["offset"])!=0),("first_local_frame",lambda r:int(r["pending"])>0),
        ("first_ready",lambda r:int(r["ready"])==1)]:
        row=first(pred)
        events[name]=None if row is None else dict(state=compact(row),line=row["line"],views=views[row["row"]])
    intervals=[]
    for prev,r in zip(rows,rows[1:]):
        if int(prev["interp"])>=0 and int(r["interp"])>=0:
            gd=int(r["gap"])-int(prev["gap"])
            if gd>=16:
                intervals.append(dict(before=compact(prev),after=compact(r),gap_delta=gd,latest_delta=max(int(r["latest_sp"]),int(r["latest_ap"]))-max(int(prev["latest_sp"]),int(prev["latest_ap"])),interp_delta=int(r["interp"])-int(prev["interp"]),mono_delta=float(r["mono"])-float(prev["mono"]),lines=[prev["line"],r["line"]]))
    near=[]
    for n in ensures:
        before=[x for x in rows if x["line"]<n][-3:];after=[x for x in rows if x["line"]>n][:3]
        near.append(dict(line=n,message=lines[n-1],before=[dict(line=r["line"],**compact(r)) for r in before],after=[dict(line=r["line"],**compact(r)) for r in after]))
    out["roles"][role]=dict(trace_flag="-PWGv3D4SPStartupTrace" in launch,prediction_flag="-PWGv3D4IdleStampReconcile" in launch,rows=len(rows),views=sum(map(len,views.values())),events=events,ensure_count=len(ensures),rollback_ahead_count=len(ahead),first_rollback_ahead=[lines[n-1] for n in ahead[:4]],gap_stats=stats([int(r["gap"]) for r in rows if int(r["gap"])>=0]),large_gaps=intervals,ensure_boundaries=near,last=compact(rows[-1]) if rows else None)
phases={}
for label in ("02-before-disconnect","06-host-remote-motion","07-host-release"):
    files=list((f/"GP-010-F").rglob(label+".jsonl"))
    if len(files)!=1:continue
    roots=[];gaps=[];payload=[];clock=[];skew=[]
    rr=[json.loads(line) for line in files[0].read_text(encoding="utf-8-sig").splitlines()]
    for row in rr:
        def utc(x):return datetime.datetime.fromisoformat(x.replace("Z","+00:00")).timestamp()
        s=abs(utc(row["h"]["utc"])-utc(row["c"]["utc"]))
        h=row["h"]["state"]["dynamic2d"];c=row["c"]["state"]["dynamic2d"];n=c.get("np_global",{})
        if "latest_recv_sp_global_frame" in n and n.get("interp_to_frame",-1)>=0:gaps.append(n["latest_recv_sp_global_frame"]-n["interp_to_frame"])
        for x in c.get("actual_roots",[]):
            if x["role"]!=1:continue
            y=next((v for v in h["actual_roots"] if v["player_id"]==x["player_id"]),None)
            if not y:continue
            if s<=.25:
                roots.append(math.dist([x[k] for k in ("x","y","z")],[y[k] for k in ("x","y","z")]))
                skew.append(s)
            hs=y.get("np_pending_sync",{});cs=x.get("np_presentation_sync",{})
            if hs.get("seed_epoch")==cs.get("seed_epoch") and "seed_world_frame" in hs and "seed_world_frame" in cs:
                gap=hs["seed_world_frame"]-cs["seed_world_frame"];payload.append(gap)
                if y.get("np_view_frame",-1)>=0 and x.get("np_view_frame",-1)>=0:clock.append(y["np_view_frame"]-gap-x["np_view_frame"])
    phases[label]={"observations":len(rr),"paired_sp_cm":stats(roots),"utc_skew_s":stats(skew),"recv_sp_cursor_gap":stats(gaps),"payload_seed_gap":stats(payload),"payload_native_minus_view":stats(clock)}
out["phases"]=phases
mp=(run/"mp.stdout").read_text(encoding="utf-8-sig",errors="replace").splitlines()
final=next((json.loads(x[6:]) for x in reversed(mp) if x.startswith("final ")),{})
out["final"]={k:final.get(k) for k in ("commit","build","failure","production_saves_match","protected_files")}
out["gate"]="FAIL_SP_TRANSIENT" if phases.get("06-host-remote-motion",{}).get("paired_sp_cm",{}).get("n",0) and (phases["06-host-remote-motion"]["paired_sp_cm"]["p95"]>25 or phases["06-host-remote-motion"]["paired_sp_cm"]["max"]>50) else "NO_FAIL_OBSERVED_OR_INSUFFICIENT"
print(json.dumps(out,indent=2))
