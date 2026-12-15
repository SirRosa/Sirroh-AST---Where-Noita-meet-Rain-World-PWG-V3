"""Isolated NP11 MP course. No desktop automation, private commands, or saves.
Read-only preflight by default. --auto starts exactly one owned host/AP pair.
The game drives its existing Enhanced Input actions; runner only observes.
"""
import argparse, csv, hashlib, io, json, re, shutil, socket, subprocess, time, uuid
from pathlib import Path
from datetime import datetime
import StepCourseManual as SP
from StepCourseMPMonitor import Monitor
P=SP.P; E=SP.E; ROOT=SP.ROOT; DLL=SP.DLL; GAME=SP.GAME
BUILDS={"CP128":P/"Docs/Backups/GP050-MAIN9-CP128","CP133":P/"Docs/Backups/GP050-MAIN9-CP132","CP135":P/"Docs/Backups/GP050-MAIN9-CP135","CP136":P/"Docs/Backups/GP050-MAIN9-CP136","CP137":P/"Docs/Backups/GP050-MAIN9-CP137","CP138":P/"Docs/Backups/GP050-MAIN9-CP138","CP139":P/"Docs/Backups/GP050-MAIN9-CP139","CP140":P/"Docs/Backups/GP050-MAIN9-CP140","CP141":P/"Docs/Backups/GP050-MAIN9-CP141","CP143":P/"Docs/Backups/GP050-MAIN9-CP143","CP144":P/"Docs/Backups/GP050-MAIN9-CP144","CP145":P/"Docs/Backups/GP050-MAIN9-CP145","CP146":P/"Docs/Backups/GP050-MAIN9-CP146","CP148":P/"Docs/Backups/GP050-MAIN10-CP148","CP149":P/"Docs/Backups/GP050-MAIN10-CP149","CP151":P/"Docs/Backups/GP050-MAIN10-CP151","CP152":P/"Docs/Backups/GP050-MAIN10-CP152","CP153":P/"Docs/Backups/GP050-MAIN10-CP153","CP154-NET":P/"Docs/Backups/GP050-MAIN10-CP154-NET","CP155-NET":P/"Docs/Backups/GP050-MAIN10-CP155-NET","CP156":P/"Docs/Backups/GP050-MAIN10-CP156","CP157":P/"Docs/Backups/GP050-MAIN10-CP157","CP158":P/"Docs/Backups/GP050-MAIN10-CP158","CP159":P/"Docs/Backups/GP050-MAIN10-CP159","CP160":P/"Docs/Backups/GP050-MAIN10-CP160","CP161":P/"Docs/Backups/GP050-MAIN10-CP161","CP162":P/"Docs/Backups/GP050-MAIN10-CP162","CP163":P/"Docs/Backups/GP050-MAIN10-CP163","CP167":P/"Docs/Backups/GP050-MAIN10-CP167","CP168":P/"Docs/Backups/GP050-MAIN10-CP168","CP169":P/"Docs/Backups/GP050-MAIN10-CP169","CP170":P/"Docs/Backups/GP050-MAIN11-CP170","CP171":P/"Docs/Backups/GP050-MAIN11-CP171","CP172":P/"Docs/Backups/GP050-MAIN11-CP172","CP173":P/"Docs/Backups/GP050-MAIN11-CP173","CP174":P/"Docs/Backups/GP050-MAIN11-CP174","CP175":P/"Docs/Backups/GP050-MAIN11-CP175","CP177":P/"Docs/Backups/GP050-MAIN11-CP177","CP182":P/"Docs/Backups/GP050-MAIN11-CP182","CP183":P/"Docs/Backups/GP050-MAIN11-CP183","CP184":P/"Docs/Backups/GP050-MAIN11-CP184","CP185":P/"Docs/Backups/GP050-MAIN11-CP185"}
BUILDS["CP189"]=P/"Docs/Backups/GP050-MAIN12-CP189"
BUILDS["CP190"]=P/"Docs/Backups/GP050-MAIN12-CP190"
BUILDS["CP192"]=P/"Docs/Backups/GP050-MAIN12-CP192"
BUILDS["CP193"]=P/"Docs/Backups/GP050-MAIN12-CP193"
BUILDS["CP195"]=P/"Docs/Backups/GP050-MAIN12-CP195"
BUILDS["CP196"]=P/"Docs/Backups/GP050-MAIN12-CP196"
BUILDS["CP197"]=P/"Docs/Backups/GP050-MAIN12-CP197"
BUILDS["CP198"]=P/"Docs/Backups/GP050-MAIN12-CP198"
BUILDS["CP199"]=P/"Docs/Backups/GP050-MAIN12-CP199"
BUILDS["CP200"]=P/"Docs/Backups/GP050-MAIN12-CP200"
BUILDS["CP203"]=P/"Docs/Backups/GP050-MAIN12-CP203"
BUILDS["CP208"]=P/"Docs/Backups/GP050-MAIN13-CP207"
BUILDS["CP209"]=P/"Docs/Backups/GP050-MAIN13-CP209"
BUILDS["CP211"]=P/"Docs/Backups/GP050-MAIN13-CP211"
BUILDS["CP212"]=P/"Docs/Backups/GP050-MAIN13-CP212"
BUILDS["CP213"]=P/"Docs/Backups/GP050-MAIN13-CP213"
BUILDS["CP214"]=P/"Docs/Backups/GP050-MAIN13-CP214"
BUILDS["CP215"]=P/"Docs/Backups/GP050-MAIN13-CP215"
BUILDS["CP218"]=P/"Docs/Backups/GP050-MAIN13-CP218"
BUILDS["CP222"]=P/"Docs/Backups/GP050-MAIN13-CP222"
BUILDS["CP224"]=P/"Docs/Backups/GP050-MAIN13-CP224"
BUILDS["CP225"]=P/"Docs/Backups/GP050-MAIN13-CP225"
BUILDS["CP226"]=P/"Docs/Backups/GP050-MAIN14-CP226"
BUILDS["CP227"]=P/"Docs/Backups/GP050-MAIN14-CP227"
BUILDS["CP229"]=P/"Docs/Backups/GP050-MAIN14-CP229"
PORT=17786
def need(ok,msg):
    if not ok: raise RuntimeError(msg)
def preflight(checkpoint):
    back=BUILDS[checkpoint]
    for x in (SP.EXE,SP.PROJECT,DLL,GAME,ROOT,back): SP.safe(x)
    r=json.loads((back/("build-"+checkpoint+".json")).read_bytes())
    log=back/("UBT-"+checkpoint+("b" if checkpoint in ("CP139","CP146","CP153") else "")+".log")
    need(r["exit"]==0 and SP.sha(log)==r["logSHA256"] and b"Result: Succeeded" in log.read_bytes(),"No verified UBT")
    need(SP.sha(DLL)==r["dllSHA256"] and SP.sha(GAME)==r["gameSHA256"],"DLL mismatch")
    need(len(r["pins"])>=34 and all(SP.blob(P/f)==v for f,v in r["pins"].items()),"source mismatch")
    if checkpoint in ("CP151","CP152","CP153","CP154-NET","CP155-NET","CP156","CP157","CP158","CP159","CP160","CP161","CP162","CP163","CP167","CP168","CP169","CP170","CP171","CP172","CP173","CP174","CP175","CP177","CP182","CP183","CP184","CP185"):
        need(len(r.get("assets",{}))==(6 if checkpoint in ("CP156","CP157","CP158","CP159","CP160","CP161","CP162","CP163","CP167","CP168","CP169","CP170","CP171","CP172","CP173","CP174","CP175","CP177","CP182","CP183","CP184","CP185") else 5) and all(SP.sha(P/f)==v for f,v in r["assets"].items()),"CP151 asset mismatch")
    if checkpoint in ("CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP200","CP203","CP208","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229"):
        need(len(r.get("assets",{}))==6 and all(SP.sha(P/f)==v for f,v in r["assets"].items()),"CP189 asset mismatch")
    if r.get("nativeMultiprocessPair"):
        sdk=back/"AutoSDKInfo.txt";SP.safe(sdk)
        need(r.get("sdkExit")==0 and SP.sha(sdk)==r.get("sdkSHA256") and "##PlatformValidate: Win64 VALID " in sdk.read_text(errors="replace") and "Result: Succeeded" in sdk.read_text(errors="replace"),"native Win64 SDK receipt mismatch")
    need(SP.protected()==SP.PROTECTED,"original saves changed")
    need(shutil.disk_usage(P).free>20*1024**3,"disk below 20 GiB")
    need(json.loads((DLL.parent/"UnrealEditor.modules").read_bytes())["BuildId"]==json.loads((GAME.parent/"UnrealEditor.modules").read_bytes())["BuildId"],"module IDs differ")
    return r
def log(q):
    p=q["root"]/"UE.log"
    return p.read_text(encoding="utf-8-sig",errors="replace") if p.is_file() else ""
def argv(role,root,run,nonce,r,side,mutation,mutation_only,closeup,temporal,interpolation_ms=100,net_rate=100000):
    a=SP.argv(root,run,nonce,r["dllSHA256"])
    if interpolation_ms!=100:
        need(temporal and not mutation and interpolation_ms in (150,200),"interpolation experiment requires ordinary temporal fixture")
        need(sum("FixedTickInterpolationBufferedMS=100," in x for x in a)==1,"missing exact NP buffer baseline")
        a=[x.replace("FixedTickInterpolationBufferedMS=100,","FixedTickInterpolationBufferedMS="+str(interpolation_ms)+",") for x in a]
    if net_rate!=100000:
        need(net_rate==200000 and temporal and not mutation,"scoped loopback rate trial only")
        a+=["-ini:Engine:[/Script/Engine.Player]:ConfiguredInternetSpeed=200000","-ini:Engine:[/Script/Engine.Player]:ConfiguredLanSpeed=200000","-ini:Engine:[/Script/OnlineSubsystemUtils.IpNetDriver]:MaxClientRate=200000","-ini:Engine:[/Script/OnlineSubsystemUtils.IpNetDriver]:MaxInternetClientRate=200000"]
    a[2]="/AST_PWGv3/Maps/L_PWGv3_Sandbox?listen" if role=="host" else "127.0.0.1:"+str(PORT)
    a=[x for x in a if x not in ("-PWGv3GP050ContinuousStepSP","-PWGv3GP050StepCourseCloseup") and not x.startswith(("-PWGv3Role=","-PWGv3Commit=","-ResX=","-ResY="))]
    return a+["-PWGv3Role="+role,"-PWGv3Commit="+r["commit"],"-PWGv3GP050ContinuousStepMP",
      "-PWGv3J3TerrainMP","-PWGv3GP031ScaledSide="+str(side),"-PWGv3GP031DiagnosticScene","-PWGv3J3PhaseTrace",
      "-PWGv3GP050StepCourseAuto","-MULTIHOME=127.0.0.1","-Port="+str(PORT),
      "-ResX=1280","-ResY=720","-WinY=40","-WinX="+("10" if role=="host" else "920"),
      "-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=512"]+(
      ["-ini:Engine:[SystemSettings]:r.Streaming.LimitPoolSizeToVRAM=1","-ini:Engine:[SystemSettings]:r.ScreenPercentage=100","-ini:Engine:[SystemSettings]:r.ShadowQuality=0"] if r.get("renderOverrideCorrected") else [])+(
      ["-PWGv3CombatRigSlicedStartup","-PWGv3CombatPrewarmPilot"] if role=="client" else [])+(
      ["-Multiprocess"] if r.get("nativeMultiprocessPair") or (role=="client" and r.get("nativeMultiprocessClient")) else [])+(
      ["-PWGv3GP050StepCourseSourceFootOff"] if r.get("sourceFootOff") else [])+(
      ["-PWGv3GP050StepCourseMotionMatching"] if r.get("motionMatching") else [])+(
      ["-PWGv3GP050StepCourseMutation"]+(["-PWGv3GP050StepCourseMutationOnly"] if mutation_only else ["-PWGv3GP050StepCourseCloseup"]) if mutation else [])+(["-PWGv3GP050StepCourseCloseup"] if closeup and not mutation else [])+(["-PWGv3GP050StepCourseTemporal"] if temporal else [])
def source_foot_observe(s):
    trials=[];moving=[];malformed=0
    for line in s.splitlines():
        if "Command Line:" in line:continue
        if "GP050_SOURCE_FOOT_TRIAL " in line:
            m=re.search(r"GP050_SOURCE_FOOT_TRIAL before=(-?\d+) actual=(-?\d+) net=(\d+)",line)
            if m:trials.append(m.groups())
            else:malformed+=1
        if "GP050_STEP_GAIT_SELECTION render=" not in line:continue
        v=dict(re.findall(r"(\w+)=([^\s]+)",line.split("GP050_STEP_GAIT_SELECTION ",1)[1]))
        try:
            player=int(v["player"]);native=int(v["native"]);speed=float(v["speed"])
            if not (0<=speed<float("inf")):raise ValueError("invalid speed")
        except (ValueError,KeyError):
            malformed+=1;continue
        if player>=0 and native>0 and speed>=30:moving.append(v.get("foot_mode","missing"))
    return dict(sourceFootTrials=trials,sourceFootMoving=len(moving),sourceFootUnexpected=sum(v!="0" for v in moving),sourceFootMalformed=malformed)

def locomotion_branch_observe(s):
    trials=[];selected={}
    moving=[]
    for line in s.splitlines():
        if "Command Line:" in line:continue
        if "GP050_LOCOMOTION_BRANCH_TRIAL " in line:
            m=re.search(r"GP050_LOCOMOTION_BRANCH_TRIAL before=(-?\d+) actual=(-?\d+) net=(\d+)",line)
            if m:trials.append(m.groups())
        for tag in ("GP050_STEP_SELECTED ","GP050_STEP_GAIT_SELECTION "):
            if tag not in line:continue
            v=dict(re.findall(r"(\w+)=([^\s]+)",line.split(tag,1)[1]))
            try:key=tuple(int(v[k]) for k in ("player","role","render","native"))
            except (KeyError,ValueError):continue
            if tag=="GP050_STEP_SELECTED ":
                if key in selected:selected[key]=None
                else:selected[key]=v
            else:
                try:
                    if key[0]>=0 and key[3]>0 and float(v["speed"])>=30:moving.append(key)
                except (KeyError,ValueError):pass
    actual=[selected.get(k) for k in moving]
    return dict(branchTrials=trials,branchMoving=len(moving),
        branchMM=sum(v is not None and v.get("setup")=="0" for v in actual),
        branchSelected=sum(v is not None and v.get("setup")=="0" and
            v.get("anim","missing") not in ("none","missing","unavailable") for v in actual))

def conflicting(roles, observed):
    own={str(q["proc"].pid) for q in roles.values()}
    return [(name,pid) for name,pid in observed if pid not in own]

def start(r,side,checkpoint,mutation,mutation_only,closeup,temporal,interpolation_ms=100,net_rate=100000):
    need(not SP.conflicts(),"conflict: "+repr(SP.conflicts()))
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as probe: probe.bind(("127.0.0.1",PORT))
    run=datetime.now().strftime("%Y%m%d")+"-GP050-MP-"+checkpoint+"-"+uuid.uuid4().hex[:12]
    root=ROOT/run/"GP-010-B/roles"
    SP.safe(root);roles={};reason=None;records={}
    if r.get("nativeMultiprocessPair"):
        root.mkdir(parents=True,exist_ok=False)
        SP.write(root/"sdk-preflight.json",dict(sha256=r["sdkSHA256"],exit=r["sdkExit"],platform="Win64"))
    begin=time.monotonic(); deadline=begin+500
    next_slot=begin;active=False
    def check_slot(force=False):
        nonlocal next_slot
        now=time.monotonic()
        if force or now>=next_slot:
            next_slot=now+2.0
            conflicts=conflicting(roles,SP.conflicts())
            if conflicts:
                from StepCourseConflictWitness import classify
                owned={}  # No process exemptions: native secondary-instance mode handles shared SDK setup.
                original=conflicts
                conflicts,receipts=classify(original,owned,SP.PROJECT,SP.E)
                with (root/"slot-observations.jsonl").open("a",encoding="utf-8") as f:
                    f.write(json.dumps(dict(observed=original,rejected=conflicts,provenance=receipts))+"\n")
                if conflicts:SP.write(root/"conflict.json",dict(conflicts=conflicts,provenance=receipts))
            need(not conflicts,"unexpected game/build: "+repr(conflicts))
    try:
        for role in ("host","client"):
            check_slot(force=True)
            if role=="client" and r.get("nativeMultiprocessClient") and not r.get("nativeMultiprocessPair"):
                sdk=roles["host"]["root"]/"Saved/Logs/AutoSDKInfo.txt"
                need(sdk.is_file() and "Result: Succeeded" in sdk.read_text(errors="replace"),"host SDK status receipt missing")
                SP.write(root/"host-sdk-receipt.json",dict(sha256=SP.sha(sdk),status="SUCCEEDED"))
            directory=root/role/"1"
            (directory/"Saved/SaveGames").mkdir(parents=True,exist_ok=False)
            (directory/"bridge").mkdir()
            nonce=uuid.uuid4().hex
            args=argv(role,directory,run,nonce,r,side,mutation,mutation_only,closeup,temporal,interpolation_ms,net_rate)
            SP.write(directory/"launch.json",args)
            with (directory/"stdout.log").open("xb") as f:
                proc=subprocess.Popen(args,cwd=P,stdout=f,stderr=subprocess.STDOUT)
            roles[role]=dict(proc=proc,root=directory,monitor=Monitor(directory/"UE.log"))
            SP.write(directory/"attempt.json",dict(pid=proc.pid,run=run,nonce=nonce,commit=r["commit"],side=side,interpolation_ms=interpolation_ms,net_rate=net_rate,source_foot_off=bool(r.get("sourceFootOff"))))
            print("LAUNCHED",role,proc.pid,directory,flush=True)
            if role=="host":
                while True:
                    check_slot()
                    state=roles["host"]["monitor"].poll()
                    need(not state.bad,"host "+repr(list(state.bad)))
                    if state.seen["initialized"]:break
                    need(proc.poll() is None and time.monotonic()<deadline,"host startup failed/timeout")
                    time.sleep(.5)
        active=False;last={}
        while True:
            check_slot()
            states={k:q["monitor"].poll() for k,q in roles.items()}
            for role,state in states.items():
                if state.phase and state.phase!=last.get(role):
                    last[role]=state.phase;print("PHASE",role,state.phase,flush=True)
                need(not state.bad,role+" "+repr(list(state.bad)))
            route_done=all(s.seen["mutation_only" if mutation_only else "routes"] for s in states.values())
            if route_done and (not mutation or all(s.seen["mutation"] for s in states.values())):break
            need(all(q["proc"].poll() is None for q in roles.values()),"game exited before paired result")
            if not active and all(s.seen["interactive"] for s in states.values()):
                active=True;deadline=time.monotonic()+(420 if mutation else 300)
                print("BOTH_INTERACTIVE",flush=True)
            need(time.monotonic()<deadline,"startup/route deadline")
            time.sleep(.5)
    except Exception as e:
        reason=str(e);print("FAULT",reason,flush=True)
    finally:
        # Only the two exact Popen processes created by this invocation.
        # MP driver deliberately holds the pair open until both receipts.
        for q in reversed(list(roles.values())):
            proc=q["proc"]
            if proc.poll() is None: proc.terminate()
            proc.wait(timeout=30)
        # Parse and hash one identical final byte snapshot, after all owned writers stop.
        for role,q in roles.items():
            p=q["root"]/"UE.log"
            raw=p.read_bytes() if p.is_file() else None
            s=raw.decode("utf-8-sig",errors="replace") if raw is not None else ""
            routes=[dict(re.findall(r"(\w+)=([^\s]+)",l)) for l in s.splitlines() if "GP050_STEP_AUTO_ROUTE phase=" in l]
            foot=source_foot_observe(s) if r.get("sourceFootOff") else dict(sourceFootTrials=[],sourceFootMoving=0,sourceFootUnexpected=0,sourceFootMalformed=0)
            branch=locomotion_branch_observe(s) if r.get("motionMatching") else {}
            records[role]=dict(routes=routes,**foot,**branch,writer="GP050_STEP_COURSE_NATIVE_WRITER" in s,
              pixels=bool(re.search(r"J2_VIEWPORT_OBSERVED result=1 .*tx=1 ",s)),
              protocol="GP040_NP_AGREED epoch=" in s and "protocol=11" in s,
              active=("GP050_STEP_MUTATION_ONLY_READY" if mutation_only else "GP050_STEP_AUTO_RESULT complete=1 phase=10") in s,
              terrainViewRestored="GP050_STEP_MUTATION_TERRAIN_VIEW restored=1 skeletal=1" in s,
              remoteFloorOnly=len(re.findall(r"GP050_STEP_REMOTE_PRESENT .*?floor_only=1",s)),
              temporalDraws=len(re.findall(r"GP050_STEP_TEMPORAL_DRAW .*?saved=1 ",s)),
              mutation="GP050_STEP_MP_MUTATION_RESULT complete=1 tx=2" in s,
              pixels2=bool(re.search(r"J2_VIEWPORT_OBSERVED result=1 .*tx=2 ",s)),
              supportInvalidated="J2_SUPPORT_AFTER old_tx=1 tx=2" in s and "old_lease_rejected=1 old_feature_rejected=1 native_key_retired=1 no_stale_ground=1 current_controls=1 next_revision=1" in s,
              archives=s.count("J3H_NP_ARCHIVE"),apSupport=s.count("GP050_STEP_MP_AP_SUPPORT"),
              hostSupport=s.count("GP050_STEP_LOCOMOTION_MODE"),render=s.count("GP050_STEP_RENDER_FRAME"),
              fault=s.count("GP050_STEP_POSE_REJECT"),netOverflow=s.count("FBitWriter overflowed"),exit=q["proc"].returncode,
              logSHA256=hashlib.sha256(raw).hexdigest() if raw is not None else None)
        unchanged=SP.protected()==SP.PROTECTED
        complete=not reason and len(records)==2 and all(r["active"] and r["writer"] and r["pixels"] and len(r["routes"])==(0 if mutation_only else 4) and not r["netOverflow"] for r in records.values()) and records["host"]["protocol"] and unchanged
        if mutation:complete=complete and all(r["mutation"] and r["pixels2"] for r in records.values()) and records["host"]["supportInvalidated"]
        if mutation_only:complete=complete and records["client"]["terrainViewRestored"]
        if closeup:complete=complete and records["client"]["remoteFloorOnly"]>0
        if r.get("sourceFootOff"):
            complete=complete and all(any(t[:2]==("1","0") for t in q["sourceFootTrials"]) and all(t[1]=="0" for t in q["sourceFootTrials"]) and q["sourceFootMoving"]>0 and q["sourceFootUnexpected"]==0 and q["sourceFootMalformed"]==0 for q in records.values())
        if r.get("motionMatching"):
            complete=complete and all(any(t[:2]==("1","0") for t in q["branchTrials"]) and
                all(t[1]=="0" for t in q["branchTrials"]) and q["branchMoving"]>0 and
                q["branchMM"]==q["branchMoving"] and q["branchSelected"]>0 for q in records.values())
        result=dict(motion_matching=bool(r.get("motionMatching")),scope="MUTATION_ONLY" if mutation_only else ("TEMPORAL" if temporal else ("VISUAL_DELTA" if closeup else "COURSE")),status="OBSERVATION_ONLY" if complete else "INCOMPLETE",reason=reason,protectedUnchanged=unchanged,interpolation_ms=interpolation_ms,net_rate=net_rate,source_foot_off=bool(r.get("sourceFootOff")),role=records,shutdown="owned processes after receipts; not graceful-exit proof")
        if root.exists():SP.write(root/"result.json",result)
        print(json.dumps(result),flush=True)
    return 0 if complete else 1
if __name__=="__main__":
    a=argparse.ArgumentParser();a.add_argument("--auto",action="store_true");a.add_argument("--side",type=int,choices=(128,256),default=128);a.add_argument("--checkpoint",choices=tuple(BUILDS),default="CP128")
    a.add_argument("--mutation",action="store_true")
    a.add_argument("--mutation-only",action="store_true")
    a.add_argument("--closeup",action="store_true")
    a.add_argument("--temporal",action="store_true")
    a.add_argument("--interpolation-ms",type=int,choices=(100,150,200),default=100)
    a.add_argument("--net-rate",type=int,choices=(100000,200000),default=100000)
    a.add_argument("--source-foot-off",action="store_true")
    a.add_argument("--motion-matching",action="store_true")
    args=a.parse_args()
    need(not args.motion_matching or (args.checkpoint in ("CP177","CP182","CP183","CP184","CP185") and args.temporal and args.closeup and not args.mutation and not args.source_foot_off and args.interpolation_ms==100 and args.net_rate==100000),"MM branch trial requires exact CP177 ordinary temporal fixture")
    need(not args.mutation or args.checkpoint in ("CP136","CP137","CP139","CP143"),"mutation requires verified mutation build")
    need(not args.mutation_only or (args.mutation and args.checkpoint in ("CP137","CP139","CP143")),"mutation-only requires verified mutation build")
    need(not args.closeup or (args.checkpoint in ("CP138","CP139","CP140","CP141","CP144","CP145","CP146","CP148","CP149","CP151","CP152","CP153","CP154-NET","CP155-NET","CP156","CP157","CP158","CP159","CP160","CP161","CP162","CP163","CP167","CP168","CP169","CP170","CP171","CP172","CP173","CP174","CP175","CP177","CP182","CP183","CP184","CP185") and not args.mutation),"closeup delta requires verified presentation build")
    need(not args.temporal or (args.checkpoint in ("CP141","CP144","CP145","CP146","CP148","CP149","CP151","CP152","CP153","CP154-NET","CP155-NET","CP156","CP157","CP158","CP159","CP160","CP161","CP162","CP163","CP167","CP168","CP169","CP170","CP171","CP172","CP173","CP174","CP175","CP177","CP182","CP183","CP184","CP185") and args.closeup and not args.mutation),"temporal requires verified temporal build")
    need(args.interpolation_ms==100 or (args.checkpoint=="CP149" and args.temporal and not args.mutation),"buffer delta only on CP149 ordinary temporal trial")
    need(args.net_rate==100000 or (args.checkpoint=="CP155-NET" and args.temporal and args.interpolation_ms==100 and not args.mutation),"net rate variant requires exact isolated temporal trial")
    need(not args.source_foot_off or (args.checkpoint in ("CP169","CP170") and args.temporal and not args.mutation and args.net_rate==100000 and args.interpolation_ms==100),"source foot isolation requires CP169/CP170 ordinary temporal fixture")
    r=preflight(args.checkpoint);r["sourceFootOff"]=args.source_foot_off;r["motionMatching"]=args.motion_matching;print(args.checkpoint,"pins and build verified; conflicts:",SP.conflicts(),flush=True)
    if args.auto:raise SystemExit(start(r,args.side,args.checkpoint,args.mutation,args.mutation_only,args.closeup,args.temporal,args.interpolation_ms,args.net_rate))
