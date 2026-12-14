"""Resource-aware R3 observation; original strict runner remains unchanged.
Independent CP37 passage observer and append-only raw state/slot evidence.
No strict exclusive-slot claim, Tx5, ACL changes, desktop input or original save writes.
"""
import argparse, datetime as dt, json, shutil, socket, subprocess, sys, time, uuid
from pathlib import Path
import R3Capture as C
from R3PassageArchiveWitness import witness as archive_witness
import R3Manual as R  # constants only: never invoke the old operator runner
import StepCourseMP as M
import StepCoursePackagedLaunch as PL
import StepCourseRuntimeCompetition as RC
from StepCourseDirectPair import BAD,native_lines
SP=M.SP
CHECKPOINT="CP185"
ROLES=("host","client")
PORT=17785
def need(ok,msg):
    if not ok: raise RuntimeError(msg)

def preflight(package_name=None):
    r=M.preflight(PL.build_checkpoint(package_name) if package_name else CHECKPOINT)
    e=C.observer(R.O)
    for p in (R.ORIGINAL,R.STARTUP,Path("D:/PWGT"),M.ROOT):SP.safe(p)
    for name,pin in e.PREFIX.items():
        p=R.ORIGINAL/name;SP.safe(p)
        need(p.is_file() and SP.sha(p)==pin,"source archive pin "+name)
    need(SP.sha(R.STARTUP)=="5d79b732ffbe34226acc2cce2fa5219615f3d04a908d4c9a0b2f29861b2b607d","startup spec pin")
    spec=R.STARTUP.read_text(encoding="utf-8-sig").strip()
    need(bytes.fromhex(spec.split(",")[6])==(R.ORIGINAL/"4.manifest").read_bytes(),"startup spec/archive mismatch")
    return r,e,spec

def argv(role,directory,run,nonce,r,spec,wal):
    a=[
        str(SP.EXE),str(SP.PROJECT),R.MAP+"?listen" if role=="host" else "127.0.0.1:"+str(PORT),
        "-game","-UserDir="+str(directory),"-PWGv3Harness","-PWGv3Sandbox","-PWGv3Physics2DDynamic","-PWGv3D32",
        "-PWGv3D32Diagnostics","-PWGv3D32FixedNP","-PWGv3D2WriterPilot","-PWGv3GP050ManualR3",
        "-PWGv3Scenario=GP010A_Control","-PWGv3Seed=847",
        "-ini:NetworkPrediction:[/Script/NetworkPrediction.NetworkPredictionSettingsObject]:Settings=(PreferredTickingPolicy=Fixed,ReplicatedManagerClassOverride=None,FixedTickFrameRate=60,bForceEngineFixTickForcePhysics=True,SimulatedProxyNetworkLOD=Interpolated,FixedTickInterpolationBufferedMS=100,IndependentTickInterpolationBufferedMS=100,IndependentTickInterpolationMaxBufferedMS=250,FixedTickInputSendCount=6,IndependentTickInputSendCount=6,MaximumRemoteInputFaultLimit=6)",
        "-PWGv3ExpectedSavedDir="+str(directory/"Saved"),"-PWGv3Run="+run,"-PWGv3Role="+role,
        "-PWGv3Evidence="+str(directory/"bridge"),"-PWGv3Nonce="+nonce,"-PWGv3Commit="+r["commit"],
        "-PWGv3Build="+r["dllSHA256"],"-abslog="+str(directory/"UE.log"),
        "-DisablePlugins=LudusAI","-windowed","-d3d11","-nosplash","-nosound","-SCCProvider=None","-notraceserver",
        "-MULTIHOME=127.0.0.1","-Port="+str(PORT),"-ResX=880","-ResY=540","-WinY=40","-WinX="+("10" if role=="host" else "920"),
        "-PWGv3GP050Tool","-PWGv3GP050Product","-PWGv3GP040FieldPerf","-PWGv3GP040CapabilityMetrics",
        "-PWGv3GP040GroundWitness","-PWGv3GP040GroundMotor","-PWGv3GP040CatchMotor","-PWGv3GP040CatchPresentation",
        "-PWGv3GP040Capture","-PWGv3GP040CatchIngress","-PWGv3GP040NativeAstInput","-PWGv3GP040NativeAstVisual",
        "-PWGv3GP040NativeAstDrop","-PWGv3GP040TraversalNP","-PWGv3GP040NP9NativeTest",
        "-PWGv3J1Terrain","-PWGv3J1WorldId=17","-PWGv3J1FloorBottom=2","-PWGv3J1FloorThickness=1",
        "-PWGv3J1RemovalHalfCells=12","-PWGv3J3TerrainMP","-PWGv3J3PhaseTrace","-PWGv3GP031ScaledSide=128",
        "-PWGv3GP040RigWitness","-PWGv3GP040IKTrace","-PWGv3GP050R3PairDormant","-PWGv3GP050R3PairLive",
        "-PWGv3GP050R3PassageAuto",
        "-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=512,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0"]
    a+=(["-PWGv3GP031F5Root="+str(wal.parent),"-PWGv3GP050R3Dormant="+spec] if role=="host" else
        ["-PWGv3CombatRigSlicedStartup","-PWGv3CombatPrewarmPilot","-PWGv3GP050R3Client="+spec])
    if r.get("nativeMultiprocessPair"):a.append("-Multiprocess")
    need("-PWGv3D2Pilot" not in a and "-PWGv3Persistence" not in a and "-PWGv3GP050StepCourseAuto" not in a,"forbidden fixture mode")
    return a

def start(r,e,spec,package_name=None):
    stage=package=project=exe=None
    build=r["dllSHA256"]
    if package_name:
        stage,package_evidence=PL.candidate(package_name)
        package=PL.receipt(stage,package_evidence)
        project,exe=PL.layout(stage)
        build=package["exeSHA256"]
        need(RC.enough_memory(RC.memory(),True),"initial memory reserve")
    conflict_scan=PL.conflicts if package else SP.conflicts
    need(not conflict_scan(),"active game/build")
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as p:p.bind(("127.0.0.1",PORT))
    run=dt.datetime.now().strftime("%Y%m%d")+"-GP050-R3-PASSAGE-"+uuid.uuid4().hex[:12]
    out=Path("D:/PWGT")/run
    root=(project/"Saved/ChatGPT/PWGv3/GP-010" if package else M.ROOT)/run/"GP-010-B/roles"
    wal=out/"F5-Isolated/TerrainJournal"
    for p in (out,root,wal):SP.safe(p);need(not p.exists(),"existing run path")
    wal.mkdir(parents=True,exist_ok=False)
    for name,pin in e.PREFIX.items():
        with (R.ORIGINAL/name).open("rb") as src,(wal/name).open("xb") as dst:shutil.copyfileobj(src,dst)
        need(SP.sha(wal/name)==pin,"isolated archive copy pin "+name)
    roles={};collector=None;reason=None;capture=None
    evidence=out/"passage-evidence";end=time.monotonic()+500;next_slot=0
    minimum=RC.memory() if package else None;low=None
    scans=0;uncertainty=[];seen=set();raw_last={};raw_count={}
    watched=[R.ORIGINAL/n for n in e.PREFIX]
    if package:
        watched.extend(stage/f for f in package["files"])
        watched.extend(M.P/f for f in r["pins"])
        watched.extend(M.P/f for f in r["assets"])
        watched.extend((M.P/"Config/DefaultGame.ini",M.P/PL.INSTANCE))
        watched.extend(M.P/f for f in package.get("runtimeAssets",{}))
    initial=RC.stamp(watched)
    def guard(force=False):
        nonlocal next_slot,minimum,low,scans
        now=time.monotonic()
        if force or now>=next_slot:
            next_slot=now+2;scans+=1
            owned={q["proc"].pid:q["root"] for q in roles.values()}
            conflicts=M.conflicting(roles,conflict_scan())
            rows=RC.classify_runtime(conflicts,owned,SP.PROJECT,SP.E)
            for q in rows:
                k=(q["pid"],q["kind"])
                if q.get("uncertain") and k not in seen:
                    seen.add(k);uncertainty.append(q)
            if rows:
                with (out/"slot-observations.jsonl").open("a",encoding="utf-8") as f:
                    f.write(json.dumps(dict(utc=dt.datetime.now(dt.timezone.utc).isoformat(),rows=rows))+"\n")
            hard=[q for q in rows if q["blocking"]]
            need(not hard,"actual competing workload "+repr(hard))
            need(RC.stamp(watched)==initial,"archive/source/package changed")
            need(SP.protected()==SP.PROTECTED,"protected saves changed")
            if package:
                sample=RC.memory();minimum={k:min(minimum[k],sample[k]) for k in sample}
                ok,low=RC.memory_pressure(sample,now,low,force)
                need(ok,"hard or sustained memory pressure")
                need(shutil.disk_usage(project).free>20*1024**3,"stage disk reserve")
        need(now<end,"native passage deadline")
        need(all(q["proc"].poll() is None for q in roles.values()),"game exited")
    def record_states():
        # Raw diagnostic stream is supplementary, never a CP37 witness by itself.
        # Append immediately so even interrupted captures retain observed frames.
        for role,q in roles.items():
            try:s=C.read_state(q["root"]/"bridge/state.json")
            except OSError:continue
            if not s or s.get("pid")!=q["proc"].pid or s.get("run_id")!=run or s.get("role")!=role:continue
            seq=s.get("seq")
            if not isinstance(seq,int) or seq<=raw_last.get(role,-1):continue
            with (out/(role+"-raw-states.jsonl")).open("a",encoding="utf-8") as f:
                f.write(json.dumps(s,separators=(",",":"),allow_nan=False)+"\n")
            raw_last[role]=seq;raw_count[role]=raw_count.get(role,0)+1
    try:
        for role in ROLES:
            guard(True)
            directory=root/role/"1";SP.safe(directory)
            (directory/"Saved/SaveGames").mkdir(parents=True,exist_ok=False)
            (directory/"bridge").mkdir();nonce=uuid.uuid4().hex
            args=argv(role,directory,run,nonce,r,spec,wal)
            if package:
                args=[a.replace("-PWGv3Build="+r["dllSHA256"],"-PWGv3Build="+build) for a in args]
                args=PL.transform(args,project,exe,directory)+["-unattended"]
            SP.write(directory/"launch.json",args)
            with (directory/"stdout.log").open("xb") as f:proc=subprocess.Popen(args,cwd=project if package else M.P,stdout=f,stderr=subprocess.STDOUT)
            roles[role]=dict(proc=proc,root=directory)
            SP.write(directory/"attempt.json",dict(pid=proc.pid,run=run,nonce=nonce,commit=r["commit"],side=128))
            print("LAUNCHED",role,proc.pid,flush=True)
            if role=="host":
                while "D2_INITIALIZED enabled=0" not in M.log(roles[role]):
                    guard()
                    need(not any(any(x in l for x in BAD+("PWGv3_GATE_DENIED",)) for l in native_lines(directory/"UE.log")),"host native fault")
                    time.sleep(.5)
        collector=subprocess.Popen([sys.executable,str(M.P/"Tools/GP-050/R3Capture.py"),
            "--host",str(roles["host"]["root"]),"--client",str(roles["client"]["root"]),
            "--observer",str(R.O),"--out",str(evidence),"--run",run,"--source",r["commit"],
            "--build",build,"--seconds","500","--passage-only"])
        while collector.poll() is None:
            record_states()
            guard()
            if package:
                for role,q in roles.items():
                    need(not any(any(x in l for x in BAD+("PWGv3_GATE_DENIED","PWGv3_CLIENT_GATE_DENIED")) for l in native_lines(q["root"]/"UE.log")),role+" native fault")
            time.sleep(.25)
        need(collector.poll()==0,"strict passage observer did not accept")
        capture=json.loads((evidence/"passage-capture.json").read_bytes())
        need(capture["status"]=="PASSAGE_CAPTURE_ONLY" and capture["scope"]=="NATIVE_PASSAGE_ONLY","capture scope")
    except Exception as exc:
        reason=str(exc);print("FAULT",reason,flush=True)
    finally:
        if collector is not None and collector.poll() is None:collector.terminate();collector.wait(timeout=10)
        # Exact owned process cleanup, same as ordinary MP; not a graceful exit proof.
        for q in reversed(list(roles.values())):
            if q["proc"].poll() is None:q["proc"].terminate()
            q["proc"].wait(timeout=30)
        logs={}
        for role,q in roles.items():
            p=q["root"]/"UE.log"
            raw=p.read_bytes() if p.is_file() else b""
            logs[role]=dict(pid=q["proc"].pid,exit=q["proc"].returncode,sha256=__import__("hashlib").sha256(raw).hexdigest(),
                mutation=bool(e.marked(raw.decode("utf-8-sig",errors="replace"),"GP050_D1_ACCEPT")))
        original=all(SP.sha(R.ORIGINAL/n)==h for n,h in e.PREFIX.items())
        archive=archive_witness(wal,e.PREFIX)
        isolated=archive["prefixUnchanged"]
        protected=SP.protected()==SP.PROTECTED
        unchanged=True
        if package:
            try:unchanged=PL.receipt(stage,package_evidence)==package and M.preflight(PL.build_checkpoint(package_name))==r
            except Exception as exc:unchanged=False;reason=reason or str(exc)
        complete=not reason and capture is not None and len(logs)==2 and not any(q["mutation"] for q in logs.values()) and original and isolated and protected and unchanged
        evidence_hashes={p.name:SP.sha(p) for p in out.glob("*.jsonl")}
        if evidence.is_dir():
            evidence_hashes.update({"passage-evidence/"+p.name:SP.sha(p) for p in evidence.iterdir() if p.is_file()})
        result=dict(status="RESOURCE_AWARE_PASSAGE_OBSERVED" if complete else "INCOMPLETE",reason=reason,run=run,source=r["commit"],build=build,
            slotObservation="DOTNET_UNCERTAINTY" if uncertainty else "NO_OBSERVED_CONFLICT",
            runtimeMode="RESOURCE_AWARE_OBSERVATION_ONLY",slotScans=scans,unresolvedTransients=uncertainty,
            rawStateCounts=raw_count,evidenceSHA256=evidence_hashes,
            packagedCandidate=package_name,packageUnchanged=unchanged,minimumMemory=minimum,
            protectedUnchanged=protected,archiveOriginalUnchanged=original,archiveIsolatedUnchanged=isolated,archiveWitness=archive,roles=logs,
            note="No strict slot claim; Tx5 and full CP37/R3 NOT_RUN; owned cleanup not graceful exit evidence.")
        SP.write(out/"result.json",result);print(json.dumps(result),flush=True)
    return 0 if complete else 1

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--auto",action="store_true");p.add_argument("--packaged",choices=("CP190","CP192"),default="CP192");a=p.parse_args()
    r,e,spec=preflight(a.packaged)
    if a.packaged:PL.receipt(*PL.candidate(a.packaged))
    print("R3 PASSAGE PLAN: exact build, archive prefix and startup spec verified; conflicts",PL.conflicts() if a.packaged else SP.conflicts(),flush=True)
    if a.auto:raise SystemExit(start(r,e,spec,a.packaged))
