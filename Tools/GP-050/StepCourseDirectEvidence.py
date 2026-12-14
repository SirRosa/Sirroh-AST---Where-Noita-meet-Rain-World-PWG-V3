"""Independent reader of direct native -game receipts and exact final logs.
No game launch/input, no runtime acceptance from synthetic data, no log edits.
Writes compatible derived result only once; raw direct receipt stays intact.
"""
import argparse,collections,hashlib,json,re,statistics
from pathlib import Path
from StepCourseSprintEvidence import fields
from StepCourseAuthoredStateEvidence import observe as authored
from StepCourseContactEvidence import observe as contacts
from StepCourseMPMonitor import BAD

def need(ok,msg):
    if not ok:raise ValueError(msg)
def verify_role(root,role,receipt,identity):
    folder=root/role/"1";attempt=json.loads((folder/"attempt.json").read_bytes())
    raw=(folder/"UE.log").read_bytes() if (folder/"UE.log").exists() else b""
    pin=receipt["role"][role]
    need(hashlib.sha256(raw).hexdigest()==pin["logSHA256"] and len(raw)==pin["logBytes"],role+" exact log mismatch")
    need(attempt["pid"]==pin["pid"] and (attempt["run"],attempt["commit"],attempt["side"])==identity,role+" identity mismatch")
    # Never use an incomplete last native record as proof.
    observed=raw if raw.endswith((b"\n",b"\r")) else raw[:raw.rfind(b"\n")+1]
    ls=[l for l in observed.decode("utf-8-sig",errors="replace").splitlines() if "Command Line:" not in l]
    def marker(s):return any(s in l for l in ls)
    rows=[fields(l,"GP050_STEP_AUTO_ROUTE ") for l in ls if "GP050_STEP_AUTO_ROUTE phase=" in l]
    clips=[fields(l,"GP050_STEP_SELECTED ") for l in ls if "GP050_STEP_SELECTED render=" in l]
    active=collections.Counter()
    for c in clips:
        setup=c.get("setup","missing")
        clip=c.get("blend_anim","missing") if setup=="1" else c.get("anim","missing")
        active[(setup,clip)]+=1
    return dict(logSHA256=pin["logSHA256"],exit=pin["exit"],routes=rows,
        writer=marker("GP050_STEP_COURSE_NATIVE_WRITER"),
        pixels=any(re.search(r"J2_VIEWPORT_OBSERVED result=1 .*tx=1 ",l) for l in ls),
        protocol=any("GP040_NP_AGREED epoch=" in l and "protocol=11" in l for l in ls),
        active=marker("GP050_STEP_AUTO_RESULT complete=1 phase=10"),
        remoteFloorOnly=sum("GP050_STEP_REMOTE_PRESENT " in l and "floor_only=1" in l for l in ls),
        temporalDraws=sum("GP050_STEP_TEMPORAL_DRAW " in l and "saved=1 " in l for l in ls),
        fault=sum("GP050_STEP_POSE_REJECT" in l for l in ls),
        netOverflow=sum("FBitWriter overflowed" in l for l in ls),
        nativeFaults=sum(any(x in l for x in BAD) for l in ls),
        selectionSummary=[dict(setup=k[0],clip=k[1],n=v) for k,v in sorted(active.items())]),ls

def compare_clips(logs,witnesses):
    indexed=collections.defaultdict(list)
    for role,ls in logs.items():
        for l in ls:
            if "GP050_STEP_SELECTED render=" not in l:continue
            r=fields(l,"GP050_STEP_SELECTED ")
            if not all(k in r for k in ("player","role","render","native")):continue
            indexed[(role,r["player"],r["role"],int(r["render"]),int(r["native"]))].append(r)
    grouped=collections.defaultdict(list);missing=collections.Counter()
    for w in witnesses:
        role=w["view"].split("/")[0];rr="1" if w["view"]=="client/host-proxy" else "3"
        rs=indexed[(role,w["player"],rr,w["render"],w["native"])]
        if len(rs)!=1:missing["non_unique"]+=1;continue
        r=rs[0];setup=r.get("setup","missing")
        clip=r.get("blend_anim","missing") if setup=="1" else r.get("anim","missing")
        state=r.get("state","missing") if setup=="1" else r.get("database","missing")
        if clip in ("missing","none","unavailable"):missing["clip"]+=1
        if state in ("missing","none","unavailable"):missing["state_or_database"]+=1
        band="slow" if w["speed"]<120 else "run" if w["speed"]<300 else "fast"
        key=(w["view"],str(w["phase"]),band,w["gait"],w["stance"],w["movement_state"],w["movement_mode"],w["foot_mode"])
        grouped[key].append((setup,clip,state,w["source_pelvis_actor_z"]))
    def med(rows):return round(statistics.median(q[3] for q in rows),3)
    def by_clip(rows):
        out=collections.defaultdict(list)
        for q in rows:out[q[:2]].append(q)
        return out
    def dist(groups):
        return [dict(setup=k[0],clip=k[1],n=len(v),medianPelvis=med(v),
                     states=sorted(set(x[2] for x in v))) for k,v in sorted(groups.items())]
    result={}
    for k,h in sorted(grouped.items()):
        if k[0]!="host/local":continue
        p=grouped.get(("client/host-proxy",*k[1:]),[])
        if min(len(h),len(p))<2:continue
        hg,pg=by_clip(h),by_clip(p)
        overlap=[dict(setup=key[0],clip=key[1],hostN=len(hg[key]),proxyN=len(pg[key]),
            proxyMinusHost=round(med(pg[key])-med(hg[key]),3))
            for key in sorted(set(hg)&set(pg)) if key[1] not in ("missing","none","unavailable")]
        result["/".join(k[1:])]=dict(hostN=len(h),proxyN=len(p),
            proxyMinusHost=round(med(p)-med(h),3),host=dist(hg),proxy=dist(pg),sharedClips=overlap)
    return dict(groups=result,missing=dict(missing),limits="Exact owner/frame clips, no same animation time or same chooser state claim when unavailable.")

def observe(root):
    root=Path(root);r=json.loads((root/"direct-receipt.json").read_bytes())
    identity=(r["run"],r["source"],r["side"])
    need(identity[0]==root.parent.parent.name and identity[2] in (128,256),"run identity")
    need(set(r["role"])<={"host","client"},"unknown role")
    roles={};logs={}
    for role in r["role"]:roles[role],logs[role]=verify_role(root,role,r,identity)
    complete=r["status"]=="NATIVE_ROUTE_MARKERS_OBSERVED" and r["protectedUnchanged"] and r.get("buildUnchanged") is True and not r["reason"] and set(roles)=={"host","client"}
    complete=complete and all(q["active"] and q["writer"] and q["pixels"] and len(q["routes"])==4 and not q["netOverflow"] and not q["nativeFaults"] and not q["fault"] for q in roles.values())
    if complete:complete=roles["host"]["protocol"] and roles["client"]["remoteFloorOnly"]>0
    status=("OBSERVATION_ONLY_UNVERIFIED_SLOT" if r.get("unresolvedTransients") else "OBSERVATION_ONLY") if complete else "INCOMPLETE"
    result=dict(scope="DIRECT_NATIVE_TEMPORAL",status=status,
        reason=r["reason"],protectedUnchanged=r["protectedUnchanged"],role=roles,
        buildUnchanged=r.get("buildUnchanged"),slotObservation=r.get("slotObservation"),
        runtimeMode=r.get("runtimeMode"),minimumMemory=r.get("minimumMemory"),
        unresolvedTransientCount=len(r.get("unresolvedTransients",[])),
        directReceiptSHA256=hashlib.sha256((root/"direct-receipt.json").read_bytes()).hexdigest(),
        shutdown=r["shutdown"])
    p=root/"result.json"
    if p.exists():need(json.loads(p.read_bytes())==result,"derived result differs")
    else:
        with p.open("x",encoding="utf-8") as f:json.dump(result,f,indent=2,allow_nan=False)
    report=dict(result=result)
    if set(roles)=={"host","client"} and all(q["active"] for q in roles.values()):
        a=authored(root)
        report["authored"]=dict(witnesses=len(a["witnesses"]),missing=a["missing"])
        report["clips"]=compare_clips(logs,a["witnesses"])
        c=contacts(root);v=[z for t in c["role"].values() for a0 in t["pawns"].values() for z in a0["penetration"].values()]
        report["contacts"]=dict(hits=sum(z["hits"] for z in v),below5=sum(z["below5"] for z in v))
    return report
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("roles");a=p.parse_args()
    print(json.dumps(observe(a.roles),indent=2,allow_nan=False))
