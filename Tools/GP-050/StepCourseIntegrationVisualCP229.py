"""One native staged MP pair; no editor/desktop input or persistence.
Read-only preflight by default. Launch only on explicit --auto with actual
successful cook receipt and exact package, source, resource and save checks.
"""
import argparse,datetime as dt,hashlib,json,re,shutil,socket,subprocess,time,uuid
from pathlib import Path
import StepCourseMP as M
import StepCoursePackagedLaunch as PL
import StepCourseRuntimeCompetition as RC
from StepCourseDirectPair import BAD,native_lines,observed
from StepCourseProductStartupCP228 import presentation_ready
SP=M.SP

def preflight(name="CP209"):
    r=M.preflight(PL.build_checkpoint(name))
    stage,evidence=PL.candidate(name)
    package=PL.receipt(stage,evidence)
    project=Path(package["project"]);exe=Path(package["exe"])
    M.need(shutil.disk_usage(project).free>20*1024**3,"stage disk reserve")
    return r,package,project,exe

def launch(r,package,project,exe,side,name="CP209",motion_matching=False,post_off=False):
    M.need(not motion_matching and not post_off,"Authored-input trial requires enabled post-process")
    # Exact current-package ordinary admitted pair; no full route or restart.
    M.need(name=="CP229" and side==128 and r["commit"]==r["nativeBuildSource"] and package["exeSHA256"]!="a22e055dfdefc192fa53fab42d1bddc3b0f90671b5bce921675df2d3b4eb773c","exact receipt-bound visual-witness candidate/profile")
    bound_rig=False
    floor_location=name=="CP214"
    readback=name in ("CP212","CP213")
    stage,evidence=PL.candidate(name)
    M.need(not PL.conflicts(),"active game/build")
    M.need(RC.enough_memory(RC.memory(),True),"initial memory reserve")
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as probe:probe.bind(("127.0.0.1",M.PORT))
    run=dt.datetime.now().strftime("%Y%m%d")+"-GP050-MP-CP229-VISUALWITNESS-"+uuid.uuid4().hex[:12]
    root=project/"Saved/ChatGPT/PWGv3/GP-010"/run/"GP-010-B/roles"
    SP.safe(root);root.mkdir(parents=True,exist_ok=False)
    roles={};reason=None;finished=False;start=time.monotonic();end=start+500
    next_scan=start;scans=0;unresolved=[];seen=set();low=None;minimum=RC.memory()
    watch=[*(stage/f for f in package["files"]),*(M.P/f for f in r["pins"]),*(M.P/f for f in r["assets"])]
    if name in ("CP187","CP188","CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP229"):watch.extend((M.P/"Config/DefaultGame.ini",M.P/PL.INSTANCE))
    if name in ("CP188","CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP229"):watch.extend(M.P/path for path in package["runtimeAssets"])
    baseline=RC.stamp(watch)
    def guard(force=False,launching=False):
        nonlocal next_scan,scans,low,minimum
        now=time.monotonic();M.need(now<end,"native staged pair deadline")
        if force or now>=next_scan:
            next_scan=now+1.5;scans+=1
            owned={q["proc"].pid:q["root"] for q in roles.values()}
            sample=RC.memory();minimum={k:min(minimum[k],sample[k]) for k in sample}
            ok,low=RC.memory_pressure(sample,now,low,launching)
            M.need(ok,"hard or sustained memory pressure "+repr(sample))
            M.need(shutil.disk_usage(project).free>20*1024**3,"disk reserve reached")
            M.need(RC.stamp(watch)==baseline,"package/source/asset metadata changed")
            M.need(SP.protected()==SP.PROTECTED,"source protected saves changed")
            candidates=[(n,p) for n,p in PL.conflicts() if int(p) not in owned]
            if candidates:
                rows=RC.classify_runtime(candidates,owned,SP.PROJECT,SP.E)
                hard=[q for q in rows if q["blocking"]]
                for q in rows:
                    k=(q["pid"],q["kind"])
                    if q.get("uncertain") and k not in seen:seen.add(k);unresolved.append(q)
                with (root/"slot-observations.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(rows)+"\n")
                M.need(not hard,"actual competing workload "+repr(hard))
        M.need(all(q["proc"].poll() is None for q in roles.values()),"native staged game exited")
    def start_role(role):
        guard(True,True)
        directory=root/role/"1";SP.safe(directory)
        (directory/"Saved/SaveGames").mkdir(parents=True,exist_ok=False);(directory/"bridge").mkdir()
        nonce=uuid.uuid4().hex
        args=M.argv(role,directory,run,nonce,r,side,True,True,False,False)
        args=[a.replace("-PWGv3Build="+r["dllSHA256"],"-PWGv3Build="+package["exeSHA256"]) for a in args]
        args=PL.transform(args,project,exe,directory)
        args.extend(("-unattended","-PWGv3GP050MutationVisualEvidence"))
        # Never force debug view modes in a package without the matching cooked shaders.
        # CP211 corrects source input only. Never enable rejected phase sync.
        flag="-PWGv3GP040NativeAstVisual"
        M.need(not any(a.startswith("-ExecCmds=") or a in ("-PWGv3GP050PhaseSync","-PWGv3GP050ProxyDirectionalInput","-PWGv3GP050WarpReadback","-PWGv3GP050ProxyGroundLocation","-PWGv3GP050BoundFootRigInit","-PWGv3GP040NativeAstVisual","-PWGv3GP050ContourWorldCook") for a in args),"unexpected trial flag")
        # Use normal NP11 contour defaults; the light is local to the diagnostic camera.
        M.need("-PWGv3GP040FieldPerf" not in args,"unexpected field perf flag")
        args.append("-PWGv3GP040FieldPerf")
        if motion_matching:
            M.need("-PWGv3GP050StepCourseMotionMatching" not in args,"unexpected branch trial flag")
            args.append("-PWGv3GP050StepCourseMotionMatching")
        M.need("-PWGv3GP050StepCourseAuto" in args and "-PWGv3J3TerrainMP" in args and "-PWGv3GP050StepCourseMutation" in args and "-PWGv3GP050StepCourseMutationOnly" in args,"wrong gameplay scope")
        SP.write(directory/"launch.json",args)
        with (directory/"stdout.log").open("xb") as f:
            p=subprocess.Popen(args,cwd=project,stdout=f,stderr=subprocess.STDOUT)
        roles[role]=dict(proc=p,root=directory)
        SP.write(directory/"attempt.json",dict(pid=p.pid,run=run,nonce=nonce,commit=r["commit"],side=side,interpolation_ms=100,net_rate=100000,source_foot_off=False,motion_matching=motion_matching,source_postprocess_off=False,phase_sync=False,directional_input=False,warp_readback=readback,floor_location=floor_location,bound_rig_init=False,native_ast_contour=False,contour_world_cook=False,mutation_only=True,field_perf=True))
        print("PACKAGED_GAME",role,p.pid,str(directory),flush=True)
    try:
        start_role("host")
        while True:
            guard();ls=native_lines(roles["host"]["root"]/"UE.log")
            M.need(not any(any(x in l for x in BAD+("PWGv3_GATE_DENIED",)) for l in ls),"host native fault")
            if observed(ls,"D2_INITIALIZED enabled=0"):break
            time.sleep(.5)
        start_role("client");phases={};completed_since=None
        while True:
            guard();ls={k:native_lines(q["root"]/"UE.log") for k,q in roles.items()}
            for role,lines in ls.items():
                M.need(not any(any(x in l for x in BAD+("PWGv3_GATE_DENIED","PWGv3_CLIENT_GATE_DENIED")) for l in lines),role+" native fault")
                rows=[m.group(1) for l in lines if (m:=re.search(r"GP050_STEP_AUTO_PHASE phase=(\d+)",l))]
                if rows and phases.get(role)!=rows[-1]:phases[role]=rows[-1];print("NATIVE_PHASE",role,rows[-1],flush=True)
            if all(observed(l,"GP050_STEP_MUTATION_ONLY_READY") and observed(l,"GP050_STEP_MP_MUTATION_RESULT complete=1 tx=2") for l in ls.values()):
                if completed_since is None:completed_since=time.monotonic()
                if all(observed(l,"GP040_AST_QUERY_RETIRE tx=1 ") and presentation_ready(l) for l in ls.values()) and all(all((q["root"]/"Saved/ChatGPT/StepCourseAuto"/f).is_file() for f in ("phase-02-pre-mutation-ready.png","phase-16-post-mutation-motion.png")) for q in roles.values()):
                    finished=True;break
                if time.monotonic()-completed_since>=10.:raise RuntimeError("retirement/presentation/capture missing")
            time.sleep(.5)
    except Exception as exc:reason=str(exc);print("PACKAGED_STOP",reason,flush=True)
    finally:
        for q in reversed(list(roles.values())):
            p=q["proc"]
            if p.poll() is None:p.terminate()
            p.wait(timeout=30)
        raw={}
        for role,q in roles.items():
            f=q["root"]/"UE.log";b=f.read_bytes() if f.is_file() else b""
            raw[role]=dict(pid=q["proc"].pid,exit=q["proc"].returncode,logSHA256=hashlib.sha256(b).hexdigest(),logBytes=len(b))
        protected=SP.protected()==SP.PROTECTED
        try:unchanged=PL.receipt(stage,evidence)==package and M.preflight(PL.build_checkpoint(name))==r
        except Exception as exc:unchanged=False;reason=reason or str(exc)
        receipt=dict(run=run,source=r["commit"],build=package["exeSHA256"],side=side,motionMatching=motion_matching,sourcePostProcessOff=False,phaseSync=False,directionalInput=False,warpReadback=readback,floorLocation=floor_location,boundRigInit=False,nativeAstContour=False,contourWorldCook=False,defaultContour=True,mutationOnly=True,fieldPerf=True,visualWitness=True,
            status="MUTATION_MARKERS_OBSERVED" if finished and not reason and protected and unchanged else "INCOMPLETE",
            reason=reason,protectedUnchanged=protected,buildUnchanged=unchanged,
            slotObservation="DOTNET_UNCERTAINTY" if unresolved else ("INCOMPLETE" if reason else "NO_OBSERVED_CONFLICT"),
            runtimeMode="PACKAGED_RESOURCE_AWARE",minimumMemory=minimum,
            unresolvedTransients=unresolved,role=raw,slotScans=scans,
            shutdown="owned native processes after observations; not graceful exit evidence")
        SP.write(root/"direct-receipt.json",receipt);print(json.dumps(receipt),flush=True)
    return 0 if receipt["status"] =="MUTATION_MARKERS_OBSERVED" else 1

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--auto",action="store_true");p.add_argument("--side",type=int,choices=(128,256),default=128);p.add_argument("--candidate",choices=PL.CANDIDATES,default="CP229");p.add_argument("--motion-matching",action="store_true");p.add_argument("--post-off",action="store_true");a=p.parse_args()
    r,pkg,project,exe=preflight(a.candidate);print("PACKAGED PREFLIGHT PASS",project,PL.conflicts(),flush=True)
    M.need(a.candidate=="CP229" and not a.motion_matching and not a.post_off,"fixed authored branch only")
    if a.auto:raise SystemExit(launch(r,pkg,project,exe,a.side,a.candidate,a.motion_matching,a.post_off))
