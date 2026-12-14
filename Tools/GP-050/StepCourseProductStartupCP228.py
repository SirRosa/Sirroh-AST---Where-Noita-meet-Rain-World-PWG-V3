"""One native staged MP pair; no editor/desktop input or persistence.
Read-only preflight by default. Launch only on explicit --auto with actual
successful cook receipt and exact package, source, resource and save checks.
"""
import argparse,datetime as dt,hashlib,json,re,shutil,socket,subprocess,time,uuid
from pathlib import Path
import StepCourseMP as M
import R3PackagedObserved as B
import StepCoursePackagedLaunch as PL
import StepCourseRuntimeCompetition as RC
from StepCourseDirectPair import BAD,native_lines,observed
SP=M.SP

def presentation_ready(lines):
    body={};packs={}
    for line in lines:
        m=re.search(r"GP050_STARTUP_VISUAL_READY player=(\d+) role=(\d+) render=(\d+) previous_bone=(\d+) bone=(\d+)",line)
        if m:
            player,role,frame,prev,bone=map(int,m.groups())
            if player>0 and frame==bone and bone!=prev:body[player]=(role,frame)
        m=re.search(r"GP050_STARTUP_BACKPACK_READY player=(\d+) render=(\d+)",line)
        if m:packs[int(m[1])]=int(m[2])
    return len(body)==2 and all(packs.get(p)==v[1] for p,v in body.items())

def prefix_files_unchanged(wal,original,expected):
    """F5Journal::filesKnown permits its own writer lock, never an unknown record."""
    try:
        SP.safe(wal);SP.safe(original)
        allowed=set(expected)
        entries=list(wal.iterdir())
        for q in entries:
            SP.safe(q)
            if q.is_symlink() or not q.is_file():return False
        actual={q.name for q in entries}
        if actual-allowed not in (set(),{".writer.lock"}) or not allowed<=actual:return False
        lock=wal/".writer.lock"
        if ".writer.lock" in actual and lock.stat().st_size!=0:return False
        return all(SP.sha(wal/f)==h and SP.sha(original/f)==h for f,h in expected.items())
    except (OSError,RuntimeError,ValueError):
        return False

def startup_observed(lines):
    return (observed(lines,"GP050_CONTOUR_DEFAULT tx=4 np=9 explicit_native=1 explicit_cook=0")
            and observed(lines,"GP050_CONTOUR_PROBE tx=4 component_hit=1 world_hit=1 exact_component=1")
            and presentation_ready(lines)
            and not any(re.search(r"GP050_R3_AUTO_PHASE phase=[2-9]\b",line)
                        or "GP050_R3_AUTO_SUCCESSOR_INPUT" in line for line in lines))

def preflight(name="CP209"):
    r,e,spec=B.preflight(name)
    stage,evidence=PL.candidate(name)
    package=PL.receipt(stage,evidence)
    project=Path(package["project"]);exe=Path(package["exe"])
    M.need(shutil.disk_usage(project).free>20*1024**3,"stage disk reserve")
    return r,package,project,exe,e,spec

def launch(r,package,project,exe,side,name,e,spec,motion_matching=False,post_off=False):
    M.need(not motion_matching and not post_off,"Authored-input trial requires enabled post-process")
    targeted=True  # narrow default activation gate, no full route replay
    M.need(name=="CP227" and side==128,"exact NP9 product startup fixture")
    bound_rig=False
    floor_location=name=="CP214"
    readback=name in ("CP212","CP213")
    stage,evidence=PL.candidate(name)
    M.need(not PL.conflicts(),"active game/build")
    M.need(RC.enough_memory(RC.memory(),True),"initial memory reserve")
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as probe:probe.bind(("127.0.0.1",B.PORT))
    run=dt.datetime.now().strftime("%Y%m%d")+"-GP050-MP-CP227-PRODUCTQUERY-"+uuid.uuid4().hex[:12]
    root=project/"Saved/ChatGPT/PWGv3/GP-010"/run/"GP-010-B/roles"
    SP.safe(root);root.mkdir(parents=True,exist_ok=False)
    wal=Path("D:/PWGT")/run/"F5-Isolated/TerrainJournal";SP.safe(wal);wal.mkdir(parents=True,exist_ok=False)
    for f,h in e.PREFIX.items():
        with (B.R.ORIGINAL/f).open("rb") as src,(wal/f).open("xb") as dst:shutil.copyfileobj(src,dst)
        M.need(SP.sha(wal/f)==h,"isolated startup prefix mismatch")
    roles={};reason=None;finished=False;start=time.monotonic();end=start+500
    next_scan=start;scans=0;unresolved=[];seen=set();low=None;minimum=RC.memory()
    watch=[*(stage/f for f in package["files"]),*(M.P/f for f in r["pins"]),*(M.P/f for f in r["assets"])]
    if name in ("CP187","CP188","CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP224","CP227"):watch.extend((M.P/"Config/DefaultGame.ini",M.P/PL.INSTANCE))
    if name in ("CP188","CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP224","CP227"):watch.extend(M.P/path for path in package["runtimeAssets"])
    watch.extend(B.R.ORIGINAL/f for f in e.PREFIX)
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
        args=B.argv(role,directory,run,nonce,r,spec,wal)
        args=[a.replace("-PWGv3Build="+r["dllSHA256"],"-PWGv3Build="+package["exeSHA256"]) for a in args]
        args=PL.transform(args,project,exe,directory)
        args.append("-unattended")
        # Never force debug view modes in a package without the matching cooked shaders.
        # CP211 corrects source input only. Never enable rejected phase sync.
        M.need(not any(a.startswith("-ExecCmds=") or a in ("-PWGv3GP050PhaseSync","-PWGv3GP050ProxyDirectionalInput","-PWGv3GP050WarpReadback","-PWGv3GP050ProxyGroundLocation","-PWGv3GP050BoundFootRigInit","-PWGv3GP050ContourWorldCook","-PWGv3GP050R3FullAuto","-PWGv3GP050StepCourseAuto") for a in args),"unexpected trial flag")
        if motion_matching:
            M.need("-PWGv3GP050StepCourseMotionMatching" not in args,"unexpected branch trial flag")
            args.append("-PWGv3GP050StepCourseMotionMatching")
        M.need("-PWGv3GP050Product" in args and "-PWGv3GP040NativeAstVisual" in args and "-PWGv3GP050R3PassageAuto" in args and "-PWGv3J3TerrainMP" in args,"wrong product startup scope")
        SP.write(directory/"launch.json",args)
        with (directory/"stdout.log").open("xb") as f:
            p=subprocess.Popen(args,cwd=project,stdout=f,stderr=subprocess.STDOUT)
        roles[role]=dict(proc=p,root=directory)
        SP.write(directory/"attempt.json",dict(pid=p.pid,run=run,nonce=nonce,commit=r["commit"],side=side,interpolation_ms=100,net_rate=100000,source_foot_off=False,motion_matching=motion_matching,source_postprocess_off=False,phase_sync=not targeted,directional_input=False,warp_readback=readback,floor_location=floor_location,bound_rig_init=False,native_ast_contour=False,contour_world_cook=False,default_contour=True))
        print("PACKAGED_GAME",role,p.pid,str(directory),flush=True)
    try:
        start_role("host")
        while True:
            guard();ls=native_lines(roles["host"]["root"]/"UE.log")
            M.need(not any(any(x in l for x in BAD+("PWGv3_GATE_DENIED",)) for l in ls),"host native fault")
            if observed(ls,"D2_INITIALIZED enabled=0"):break
            time.sleep(.5)
        start_role("client");phases={}
        while True:
            guard();ls={k:native_lines(q["root"]/"UE.log") for k,q in roles.items()}
            for role,lines in ls.items():
                M.need(not any(any(x in l for x in BAD+("PWGv3_GATE_DENIED","PWGv3_CLIENT_GATE_DENIED")) for l in lines),role+" native fault")
                rows=[m.group(1) for l in lines if (m:=re.search(r"GP050_STEP_AUTO_PHASE phase=(\d+)",l))]
                if rows and phases.get(role)!=rows[-1]:phases[role]=rows[-1];print("NATIVE_PHASE",role,rows[-1],flush=True)
            # Stop at the initial product gate, before any passage or new mutation.
            M.need(not any(re.search(r"GP050_R3_AUTO_PHASE phase=[2-9]\b",line) or "GP050_R3_AUTO_SUCCESSOR_INPUT" in line for lines in ls.values() for line in lines),"startup scope exceeded")
            if all(startup_observed(l) for l in ls.values()):
                finished=True;break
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
        prefix_unchanged=prefix_files_unchanged(wal,B.R.ORIGINAL,e.PREFIX)
        if not prefix_unchanged:reason=reason or "isolated journal changed"
        try:unchanged=PL.receipt(stage,evidence)==package and M.preflight(PL.build_checkpoint(name))==r
        except Exception as exc:unchanged=False;reason=reason or str(exc)
        receipt=dict(run=run,source=r["commit"],build=package["exeSHA256"],side=side,motionMatching=motion_matching,sourcePostProcessOff=False,phaseSync=not targeted,directionalInput=False,warpReadback=readback,floorLocation=floor_location,boundRigInit=False,nativeAstContour=True,contourWorldCook=False,defaultContour=True,productStartup=True,
            status="PRODUCT_QUERY_STARTUP_OBSERVED" if finished and not reason and protected and unchanged else "INCOMPLETE",
            reason=reason,protectedUnchanged=protected,buildUnchanged=unchanged,prefixUnchanged=prefix_unchanged,
            slotObservation="DOTNET_UNCERTAINTY" if unresolved else ("INCOMPLETE" if reason else "NO_OBSERVED_CONFLICT"),
            runtimeMode="PACKAGED_RESOURCE_AWARE",minimumMemory=minimum,
            unresolvedTransients=unresolved,role=raw,slotScans=scans,
            shutdown="owned native processes after observations; not graceful exit evidence")
        SP.write(root/"direct-receipt.json",receipt);print(json.dumps(receipt),flush=True)
    return 0 if receipt["status"] =="PRODUCT_QUERY_STARTUP_OBSERVED" else 1

def observe_existing(root,name="CP227"):
    """Read-only independent reassessment of the exact saved startup trial."""
    root=Path(root);SP.safe(root)
    r,e,_=B.preflight(name);stage,evidence=PL.candidate(name);package=PL.receipt(stage,evidence)
    raw=json.loads((root/"direct-receipt.json").read_bytes())
    M.need(raw["source"]==r["commit"] and raw["build"]==package["exeSHA256"] and raw["side"]==128 and raw["productStartup"],"receipt identity mismatch")
    M.need(raw["protectedUnchanged"] and raw["buildUnchanged"] and not raw["unresolvedTransients"],"raw runtime guard failure")
    M.need(raw["status"]=="PRODUCT_QUERY_STARTUP_OBSERVED" or (raw["status"]=="INCOMPLETE" and raw["reason"]=="isolated journal changed"),"unrelated raw failure")
    expected_root=Path(package["project"])/"Saved/ChatGPT/PWGv3/GP-010"/raw["run"]/"GP-010-B/roles"
    M.need(root.resolve()==expected_root.resolve(),"unexpected evidence root")
    wal=Path("D:/PWGT")/raw["run"]/"F5-Isolated/TerrainJournal"
    M.need(prefix_files_unchanged(wal,B.R.ORIGINAL,e.PREFIX) and SP.protected()==SP.PROTECTED,"journal/protected mismatch")
    for role in ("host","client"):
        f=root/role/"1/UE.log";b=f.read_bytes()
        M.need(len(b)==raw["role"][role]["logBytes"] and hashlib.sha256(b).hexdigest()==raw["role"][role]["logSHA256"],"log mismatch "+role)
        lines=native_lines(f)
        M.need(startup_observed(lines),"startup witness missing "+role)
        M.need(not any(any(x in l for x in BAD+("PWGv3_GATE_DENIED","PWGv3_CLIENT_GATE_DENIED")) for l in lines),role+" native fault")
    return dict(status="PRODUCT_QUERY_STARTUP_OBSERVED_REVIEW",run=raw["run"],source=raw["source"],build=raw["build"],originalStatus=raw["status"],originalReason=raw["reason"],prefixUnchanged=True,writerLockBytes=(wal/".writer.lock").stat().st_size if (wal/".writer.lock").exists() else None,protectedUnchanged=True,slotScans=raw["slotScans"],logs=raw["role"])

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--observe");p.add_argument("--auto",action="store_true");p.add_argument("--side",type=int,choices=(128,256),default=128);p.add_argument("--candidate",choices=PL.CANDIDATES,default="CP227");p.add_argument("--motion-matching",action="store_true");p.add_argument("--post-off",action="store_true");a=p.parse_args()
    if a.observe:
        M.need(not a.auto and a.candidate=="CP227","observe-only scope")
        print(json.dumps(observe_existing(a.observe,a.candidate)));raise SystemExit(0)
    r,pkg,project,exe,e,spec=preflight(a.candidate);print("PACKAGED PREFLIGHT PASS",project,PL.conflicts(),flush=True)
    M.need(a.candidate=="CP227" and not a.motion_matching and not a.post_off,"fixed authored branch only")
    if a.auto:raise SystemExit(launch(r,pkg,project,exe,a.side,a.candidate,e,spec,a.motion_matching,a.post_off))
