"""Isolated native R3 passage-only run, never full CP37 acceptance.
Default is read-only preflight. --auto explicitly starts one owned host/AP pair.
No ACL changes, desktop input, private D2 commands, F10 or original save writes.
"""
import argparse, datetime as dt, json, shutil, socket, subprocess, sys, time, uuid
from pathlib import Path
import R3Capture as C
import R3Manual as R  # constants only: never invoke the old operator runner
import StepCourseMP as M
SP=M.SP
CHECKPOINT="CP177"
ROLES=("host","client")
PORT=17785
def need(ok,msg):
    if not ok: raise RuntimeError(msg)

def preflight():
    r=M.preflight(CHECKPOINT)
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

def start(r,e,spec):
    need(not SP.conflicts(),"active game/build")
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as p:p.bind(("127.0.0.1",PORT))
    run=dt.datetime.now().strftime("%Y%m%d")+"-GP050-R3-PASSAGE-"+uuid.uuid4().hex[:12]
    out=Path("D:/PWGT")/run;root=M.ROOT/run/"GP-010-B/roles";wal=out/"F5-Isolated/TerrainJournal"
    for p in (out,root,wal):SP.safe(p);need(not p.exists(),"existing run path")
    wal.mkdir(parents=True,exist_ok=False)
    for name,pin in e.PREFIX.items():
        with (R.ORIGINAL/name).open("rb") as src,(wal/name).open("xb") as dst:shutil.copyfileobj(src,dst)
        need(SP.sha(wal/name)==pin,"isolated archive copy pin "+name)
    roles={};collector=None;reason=None;capture=None
    evidence=out/"passage-evidence";end=time.monotonic()+500;next_slot=0
    def guard(force=False):
        nonlocal next_slot
        now=time.monotonic()
        if force or now>=next_slot:
            next_slot=now+2
            conflicts=M.conflicting(roles,SP.conflicts())
            need(not conflicts,"unexpected game/build "+repr(conflicts))
        need(now<end,"native passage deadline")
        need(all(q["proc"].poll() is None for q in roles.values()),"game exited")
    try:
        for role in ROLES:
            guard(True)
            directory=root/role/"1";SP.safe(directory)
            (directory/"Saved/SaveGames").mkdir(parents=True,exist_ok=False)
            (directory/"bridge").mkdir();nonce=uuid.uuid4().hex
            args=argv(role,directory,run,nonce,r,spec,wal)
            SP.write(directory/"launch.json",args)
            with (directory/"stdout.log").open("xb") as f:proc=subprocess.Popen(args,cwd=M.P,stdout=f,stderr=subprocess.STDOUT)
            roles[role]=dict(proc=proc,root=directory)
            SP.write(directory/"attempt.json",dict(pid=proc.pid,run=run,nonce=nonce,commit=r["commit"],side=128))
            print("LAUNCHED",role,proc.pid,flush=True)
            if role=="host":
                while "D2_INITIALIZED enabled=0" not in M.log(roles[role]):
                    guard();time.sleep(.5)
        collector=subprocess.Popen([sys.executable,str(M.P/"Tools/GP-050/R3Capture.py"),
            "--host",str(roles["host"]["root"]),"--client",str(roles["client"]["root"]),
            "--observer",str(R.O),"--out",str(evidence),"--run",run,"--source",r["commit"],
            "--build",r["dllSHA256"],"--seconds","500","--passage-only"])
        while collector.poll() is None:guard();time.sleep(.25)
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
        isolated={p.name:SP.sha(p) for p in wal.iterdir() if p.is_file()}==e.PREFIX
        protected=SP.protected()==SP.PROTECTED
        complete=not reason and capture is not None and len(logs)==2 and not any(q["mutation"] for q in logs.values()) and original and isolated and protected
        result=dict(status="PASSAGE_ONLY_OBSERVED" if complete else "INCOMPLETE",reason=reason,run=run,source=r["commit"],build=r["dllSHA256"],
            protectedUnchanged=protected,archiveOriginalUnchanged=original,archiveIsolatedUnchanged=isolated,roles=logs,
            note="Tx5 and full CP37/R3 NOT_RUN; owned cleanup not graceful exit evidence.")
        SP.write(out/"result.json",result);print(json.dumps(result),flush=True)
    return 0 if complete else 1

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--auto",action="store_true");a=p.parse_args()
    r,e,spec=preflight()
    print("R3 PASSAGE PLAN: exact build, archive prefix and startup spec verified; conflicts",SP.conflicts(),flush=True)
    if a.auto:raise SystemExit(start(r,e,spec))
