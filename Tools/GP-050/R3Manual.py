"""Operator-launched R3 test. No input simulation, private D2 commands or ACL changes.
Default is read-only preflight; --start validates or builds the pinned candidate then launches the games
only on the operator's explicit request and a free machine.
"""
import argparse
import csv
import datetime as dt
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import time
import uuid

sys.dont_write_bytecode = True
import R3Capture as C

P = Path("D:/PWG")
E = Path("D:/0 Sirro/UE 5.8.1/UE_5.8/Engine")
O = Path("D:/0 Sirro/Reports/GP-050-MAIN/CP12")
SRC = P / "Plugins/AST_PWGv3/Source/AST_PWGv3"
DLL = P / "Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll"
GAME = P / "Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll"
OLD = P / "Docs/Backups/GP050-MAIN5-CP87"
BACK = P / "Docs/Backups/GP050-MAIN7-CP100"
SOURCE = "7e4aaaec42358aa57b9caee2ecbfdc815b940cab"
RUN = "20261213-GP050-R3-MAIN7-G"
OUT = Path("D:/PWGT") / RUN
ROOT = P / "Saved/ChatGPT/PWGv3/GP-010" / RUN / "GP-010-B/roles"
WAL = OUT / "F5-Isolated/TerrainJournal"
ORIGINAL = Path("D:/PWGT/20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-K/F5-Isolated/TerrainJournal")
EXE = E / "Binaries/Win64/UnrealEditor.exe"
DOTNET = E / "Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe"
UBT = E / "Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll"
PROJECT = P / "AST_V1_18.uproject"
STARTUP = O / "CP26-Startup-182-30359/trusted-startup-spec.txt"
MAP = "/AST_PWGv3/Maps/L_PWGv3_Sandbox"
ROLES = ("host", "client")
DELTA = {
    "Private/Physics2D/GP020D32/World32.h": "9eb276cc01278840f35519233bab2cdad5060074ca8ba91f54ab62b92c32c616",
    "Private/Physics2D/GP020D32/Runtime32.inl": "e62ad346b08e368600bda650759a0b8dcde464a91eb8c858e4a4964116e04ce0",
    "Private/Physics2D/GP020Terrain/J3ReplicaDomain32.h": "eabc203ffeb73d643558957950f7a9884998be1aa520262324439ce2544c3ac0",
    "Private/Physics2D/GP020Terrain/J3ReplicaUE.h": "ac741b1e521905b71b2a0aa7b19ef2e930e6f27df0734fe97be7b7db9d7a885b",
    "Private/AST_PWGv3.cpp": "699a855453529ef3483c9371031740d5d19623a836ff4967ae5e7c53f448975f",
    "Private/Instrumentation/ManualR3Witness.cpp": "e6433978380b1cdeb6593f59a8690211cc16274cea4e1cd04d6b5a717709c801",
    "Private/Instrumentation/ManualR3Witness.h": "76ffad5852593eb887f4095cd7dc20aebe43c7cb020547f8fc87362e895eb120",
    "Private/PWGv3SandboxGameMode.cpp": "bf2ec993bddae385020cebfe6d8e384b81a8e061c5ae0aafa0dc0b88851d372b",
    "Private/Persistence/PWGv3D2Runtime.cpp": "c00849e19fa6c538ff3f4c35eb1725a66dfb598a3e2234e57f2c1612b08188a1",
}
PROTECTED = {
    "Saved/SaveGames/PWGv2_asd.sav": "e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68",
    "Saved/SaveGames/SirrohCharacter.sav": "7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513",
}

def need(ok, reason):
    if not ok:
        raise RuntimeError(reason)

def sha(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()

def safe(p):
    for x in (p, *p.parents):
        if x.exists():
            need(not x.is_symlink() and not x.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT,
                 "reparse path: " + str(x))

def load(p):
    return json.loads(p.read_bytes())

def write(p, data):
    with p.open("x", encoding="utf-8") as f:
        json.dump(data, f, indent=2, allow_nan=False)
        f.write("\n")

def source_pins():
    return {f.relative_to(SRC).as_posix(): sha(f) for f in SRC.rglob("*") if f.is_file()}

def protected():
    return {f.relative_to(P).as_posix(): sha(f) for ns in ("Saved/SaveGames", "Saved/PWGv3Persistence")
            for f in (P / ns).rglob("*") if f.is_file()}

def conflicts():
    raw = subprocess.check_output(["tasklist.exe", "/FO", "CSV", "/NH"], text=True, errors="replace")
    rx = re.compile(r"^(Kingdom.*|Unreal.*|AutomationTool|Uba.*|ShaderCompile.*|MSBuild|cl|link|dotnet)\.exe$", re.I)
    return [(row[0], row[1]) for row in csv.reader(io.StringIO(raw)) if len(row) >= 2 and rx.fullmatch(row[0])]

def slot(build_only=False):
    p = conflicts()
    if build_only:
        p = [(name,pid) for name,pid in p if not name.lower().startswith('kingdom')]
    need(not p, "Active game/build: " + repr(p))

def preflight():
    e = C.observer(O)
    for f in (EXE, DOTNET, UBT, PROJECT, STARTUP, DLL, GAME, WAL, ORIGINAL, ROOT):
        safe(f)
    need(all(f.is_file() for f in (EXE, DOTNET, UBT, PROJECT, STARTUP, DLL, GAME)), "missing engine/build inputs")
    need(sha(OLD / "source-physical.json") == "57e3e51882e63c3346d60c039d844b327ed89f11c4d4554b5075e0c7ac0b5097", "CP88 source manifest")
    expect = load(OLD / "source-physical.json")
    expect.update(DELTA)
    need(source_pins() == expect, "unexpected source change")
    need(protected() == PROTECTED, "actual original saves changed; investigate before launch")
    need({f.name: sha(f) for f in WAL.iterdir() if f.is_file()} == e.PREFIX, "isolated archive not pristine")
    need(all(sha(ORIGINAL / n) == h for n,h in e.PREFIX.items()), "original archive changed")
    need(sha(STARTUP) == "5d79b732ffbe34226acc2cce2fa5219615f3d04a908d4c9a0b2f29861b2b607d", "startup receipt changed")
    spec = STARTUP.read_text(encoding="utf-8-sig").strip()
    need(bytes.fromhex(spec.split(",")[6]) == (WAL / "4.manifest").read_bytes(), "startup receipt mismatch")
    need(not ROOT.exists() and not (OUT / "manual-attempt.json").exists(), "run already attempted")
    need(shutil.disk_usage(P).free > 20 * 1024**3, "less than 20 GiB free")
    return e, spec, expect

def argv(role, directory, nonce, build, spec):
    return [
        str(EXE), str(PROJECT), MAP+"?listen" if role=="host" else "127.0.0.1:17785",
        "-game", "-UserDir="+str(directory),
        "-PWGv3Harness", "-PWGv3Sandbox", "-PWGv3Physics2DDynamic", "-PWGv3D32",
        "-PWGv3D32Diagnostics", "-PWGv3D32FixedNP", "-PWGv3D2WriterPilot",
        "-PWGv3GP050ManualR3", "-PWGv3Scenario=GP010A_Control", "-PWGv3Seed=847",
        "-ini:NetworkPrediction:[/Script/NetworkPrediction.NetworkPredictionSettingsObject]:Settings=(PreferredTickingPolicy=Fixed,ReplicatedManagerClassOverride=None,FixedTickFrameRate=60,bForceEngineFixTickForcePhysics=True,SimulatedProxyNetworkLOD=Interpolated,FixedTickInterpolationBufferedMS=100,IndependentTickInterpolationBufferedMS=100,IndependentTickInterpolationMaxBufferedMS=250,FixedTickInputSendCount=6,IndependentTickInputSendCount=6,MaximumRemoteInputFaultLimit=6)",
        "-PWGv3ExpectedSavedDir="+str(directory/"Saved"), "-PWGv3Run="+RUN,
        "-PWGv3Role="+role, "-PWGv3Evidence="+str(directory/"bridge"), "-PWGv3Nonce="+nonce,
        "-PWGv3Commit="+SOURCE, "-PWGv3Build="+build, "-abslog="+str(directory/"UE.log"),
        "-DisablePlugins=LudusAI", "-windowed", "-d3d11", "-nosplash", "-nosound",
        "-SCCProvider=None", "-notraceserver", "-MULTIHOME=127.0.0.1", "-Port=17785",
        "-ResX=880", "-ResY=540", "-WinY=40", "-WinX="+("10" if role=="host" else "920"),
        "-PWGv3GP050Tool", "-PWGv3GP050Product", "-PWGv3GP040FieldPerf",
        "-PWGv3GP040CapabilityMetrics", "-PWGv3GP040GroundWitness", "-PWGv3GP040GroundMotor",
        "-PWGv3GP040CatchMotor", "-PWGv3GP040CatchPresentation", "-PWGv3GP040Capture",
        "-PWGv3GP040CatchIngress", "-PWGv3GP040NativeAstInput", "-PWGv3GP040NativeAstVisual",
        "-PWGv3GP040NativeAstDrop", "-PWGv3GP040TraversalNP", "-PWGv3GP040NP9NativeTest",
        "-PWGv3J1Terrain", "-PWGv3J1WorldId=17", "-PWGv3J1FloorBottom=2",
        "-PWGv3J1FloorThickness=1", "-PWGv3J1RemovalHalfCells=12", "-PWGv3J3TerrainMP",
        "-PWGv3J3PhaseTrace", "-PWGv3GP031ScaledSide=128", "-PWGv3GP040RigWitness",
        "-PWGv3GP040IKTrace", "-PWGv3GP050R3PairDormant", "-PWGv3GP050R3PairLive",
        "-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=512,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0",
    ] + (["-PWGv3GP031F5Root="+str(WAL.parent), "-PWGv3GP050R3Dormant="+spec] if role=="host"
         else ["-PWGv3CombatRigSlicedStartup", "-PWGv3CombatPrewarmPilot", "-PWGv3GP050R3Client="+spec])

def ensure_build(expect):
    receipt=BACK/"build-CP100.json"
    if receipt.exists():
        return prepare_build(expect)
    slot(build_only=True)
    old=load(P/"Docs/Backups/GP050-MAIN7-CP98/build-CP98.json")
    need(sha(DLL)==old["dllSHA256"] and sha(GAME)==old["gameSHA256"],"unexpected prebuild DLL")
    tag=uuid.uuid4().hex
    binary_backup=BACK/("prebuild-"+tag)
    binary_backup.mkdir(exist_ok=False)
    for f in (DLL,GAME,DLL.parent/"UnrealEditor.modules",GAME.parent/"UnrealEditor.modules"):
        dest=binary_backup/(("plugin-" if f.parent==DLL.parent else "game-")+f.name)
        shutil.copyfile(f,dest)
        need(sha(dest)==sha(f),"backup mismatch")
    log=BACK/("UBT-CP100-"+tag+".log")
    print("BUILD CP100: actual compilation, no game before PASS",flush=True)
    env=dict(os.environ,PWGV3_BOX2D_VERSION="3.2.0")
    result=subprocess.run([str(DOTNET),str(UBT),"AST_V1_18Editor","Win64","Development",
                           "-Project="+str(PROJECT),"-WaitMutex","-NoHotReloadFromIDE","-Log="+str(log)],
                          cwd=P,env=env)
    need(result.returncode==0 and log.is_file() and b"Result: Succeeded" in log.read_bytes(),"UBT failed: "+str(log))
    need(source_pins()==expect and protected()==PROTECTED,"source or saves changed during build")
    build=sha(DLL)
    need(build!=old["dllSHA256"],"candidate not rebuilt")
    need(load(DLL.parent/"UnrealEditor.modules")["BuildId"]==load(GAME.parent/"UnrealEditor.modules")["BuildId"],"module BuildId mismatch")
    write(receipt,dict(exit=0,commit=SOURCE,dllSHA256=build,gameSHA256=sha(GAME),
                       logName=log.name,logSHA256=sha(log),scaledSide=128))
    return prepare_build(expect)

def prepare_build(expect):
    r=load(BACK/"build-CP100.json")
    need(re.fullmatch(r"UBT-CP100(?:-final|-[0-9a-f]{32})?\.log",r["logName"]),"build log name")
    log=BACK/r["logName"]
    need(r["exit"]==0 and r["commit"]==SOURCE and r["logSHA256"]==sha(log) and
         b"Result: Succeeded" in log.read_bytes(), "verified CP100 build missing")
    need(r["dllSHA256"]==sha(DLL) and r["gameSHA256"]==sha(GAME), "compiled DLL pins changed")
    need(source_pins()==expect and protected()==PROTECTED, "source or original saves changed")
    need(load(DLL.parent/"UnrealEditor.modules")["BuildId"]==load(GAME.parent/"UnrealEditor.modules")["BuildId"], "module BuildId mismatch")
    return r["dllSHA256"]

def inputs():
    # Physical inputs relevant to this specific run; no source or save rewriting.
    paths = [PROJECT,DLL,GAME,P/"Config/DefaultEngine.ini",
             P/"Plugins/AST_PWGv3/Content/Maps/L_PWGv3_Sandbox.umap",
             P/"Plugins/AST_ParkourSystem/Content/Character/Animation/Rigs/CR_ParkourIK.uasset",
             P/"Content/Blueprints/SandboxCharacter_Mover_ABP.uasset",
             P/"Content/Blueprints/ControlRigs/CR_Biped_FootPlacement.uasset"]
    return dict(source=source_pins(),files={str(x):sha(x) for x in paths})

def log(q):
    try:
        return C.shared_bytes(q["root"]/"UE.log").decode("utf-8-sig",errors="replace")
    except FileNotFoundError:
        return ""

def wait(fn, end, roles):
    while end is None or time.monotonic()<end:
        need(all(q["proc"].poll() is None for q in roles.values()), "game exited during startup/test")
        x=fn()
        if x:
            return x
        time.sleep(.15)
    raise RuntimeError("native readiness/test timeout")

def full_ready(q, build, e):
    s=C.read_state(q["root"]/"bridge/state.json")
    r=C.read_state(q["root"]/"bridge/input-ready.json")
    if not s or not r:
        return False
    expected=dict(pid=q["proc"].pid,nonce=q["nonce"],role=q["role"],run_id=RUN,commit=SOURCE,build_id=build)
    need(all(s.get(k)==v and r.get(k)==v for k,v in expected.items()), "input-ready scope")
    v=s["state"]
    return (C.fresh(s,dt.datetime.now(dt.timezone.utc),e.stamp) and s["seed"]==847 and
            s["scenario"]=="GP010A_Control" and s["phase"]=="gameplay" and s["possessed"] and s["input_enabled"]
            and v["fixture_ready"] and not v["persistence_enabled"] and v["physical_probe"]
            and v["imc_active"] and v["legacy_actor_count"]==0 and r["kind"]=="input_ready"
            and not r["legacy_writers_active"] and
            all(r.get(k)==s.get(k) for k in ("pawn_id","pawn_epoch","player_id","ready_epoch"))
            and "GP050_MANUAL_R3_NATIVE_WRITER " in log(q)
            and "D2_WRITER_OBSERVATION accepted=1 legacy_active=0" in log(q))

def observe_walk(e,roles,build,evidence):
    """Observe the actual operator's locomotion, not another terrain mutation.
    Full-rate native commits stay in UE.log. Compact live samples preserve
    movement mode and ground truth without a fixed operator-time limit.
    """
    def ready():
        h=e.marked(log(roles["host"]),"GP050_R3_PAIR_ACTIVE",epoch=2,tx=4)
        c=e.marked(log(roles["client"]),"GP050_R3_AP_ACTIVE",epoch=2,tx=4)
        if not h or not c:return None
        need(len(h)==len(c)==1 and h[0][0]<=c[0][0],"actual live grant chronology")
        states={r:C.read_state(q["root"]/"bridge/state.json") for r,q in roles.items()}
        now=dt.datetime.now(dt.timezone.utc)
        if not all(s and C.fresh(s,now,e.stamp) and e.stamp(s["utc"])>c[0][0] and s["state"]["dynamic2d"]["active"] for s in states.values()):
            return None
        session=states["host"]["state"]["session_id"];world=states["host"]["state"]["world_id"]
        # Transient native readiness is not a failure or operator deadline.
        # Exact identity pins are verified before any live sample is accepted.
        try:
            expected=e.scope(states,{r:{"pid":q["proc"].pid} for r,q in roles.items()},RUN,SOURCE,build,session,world)
            binding=e.proof_helper("I1-native-identity.py")["bind"]({r:e.compact(s,r) for r,s in states.items()},states["host"],states["client"])
            for r,s in states.items():
                e.checked_state(s,r,expected,binding,session,world,c[0][0],dt.datetime.max.replace(tzinfo=dt.timezone.utc))
        except (e.InvalidEvidence,KeyError,ValueError,RuntimeError,AssertionError):
            return None
        return states,expected,binding,c[0][0]
    print("\nHOST = left. CLIENT = right. Press F9 ONCE on host.",flush=True)
    states,expected,binding,after=wait(ready,None,roles)
    evidence.mkdir(exist_ok=False)
    for r,s in states.items():write(evidence/(r+"-ready.json"),{"state":s})
    print("READY: Walk left and right across the uneven lower floor in both windows.",flush=True)
    print("Test walking out of the notches WITHOUT jump. No F10 required. Close both windows when finished.",flush=True)
    last={};counts={r:0 for r in ROLES};bounds={};ikCounts={r:0 for r in ROLES};surfaceHits={r:0 for r in ROLES}
    with (evidence/"host-walk.jsonl").open("x",encoding="utf-8") as host, (evidence/"client-walk.jsonl").open("x",encoding="utf-8") as client:
        files=dict(host=host,client=client)
        while all(q["proc"].poll() is None for q in roles.values()):
            now=dt.datetime.now(dt.timezone.utc)
            for r,q in roles.items():
                s=C.read_state(q["root"]/"bridge/state.json")
                if not s or not C.fresh(s,now,e.stamp) or e.stamp(s["utc"])<=after:continue
                if r in last and s["seq"]<=last[r]["seq"]:continue
                immutable=("version","pid","run_id","role","nonce","map","commit","build_id")
                need(all(s.get(k)==expected[r][k] for k in immutable),"walking process identity changed")
                if s["phase"]!="gameplay" or not s["possessed"] or not s["input_enabled"]:continue
                need(all(s.get(k)==v for k,v in expected[r].items()),"walking sample scope changed: "+repr([k for k,v in expected[r].items() if s.get(k)!=v]))
                v=s["state"];d=v["dynamic2d"]
                if not d["active"]:continue
                need(all(v[k]==states[r]["state"][k] for k in ("session_id","world_id")),"walking world changed")
                roots=[{k:x[k] for k in ("player_id","role","x","z","vx","vz","mover_last_tick_frame")} for x in d["actual_roots"]]
                need({x["player_id"] for x in roots}=={x["native"] for x in binding.values()},"walking native roster changed")
                sample=dict(seq=s["seq"],utc=s["utc"],pid=s["pid"],position=v["position_cm"],velocity=v["velocity_cm_s"],
                            grounded=v["grounded"],mode=v["movement_state"],half=v["capsule_half_height_cm"],
                            nativeSequence=d["sequence"],roots=roots,walkingIK=v.get("walking_ik",{}))
                ik=sample["walkingIK"]
                if ik.get("cvar_mode")==2 and ik.get("anim_mode")==2:ikCounts[r]+=1
                surfaceHits[r]+=sum(bool(ik.get(b,{}).get("pwg_surface")) for b in ("foot_l","foot_r","ball_l","ball_r"))
                files[r].write(json.dumps(sample,separators=(",",":"),allow_nan=False)+"\n")
                files[r].flush()
                counts[r]+=1;last[r]=s
                x,z=v["position_cm"]["x"],v["position_cm"]["z"]
                bound=bounds.setdefault(r,[x,x,z,z])
                bound[:]=[min(bound[0],x),max(bound[1],x),min(bound[2],z),max(bound[3],z)]
            time.sleep(.15)
    for r,s in last.items():write(evidence/(r+"-last.json"),{"state":s})
    need(all(counts.values()),"no actual paired walking samples")
    return dict(status="STEP_WALK_OBSERVED",counts=counts,boundsCm=bounds,nativeBindings=binding,actualMode2Samples=ikCounts,pwgFootTraceHits=surfaceHits,
                note="Raw native commits and observed states; operator acceptance still required.")

def start(e,spec,expect,walk_only=False):
    slot()
    build=ensure_build(expect)
    snapshot=inputs()
    slot()
    write(OUT/"manual-attempt.json",dict(status="START_REQUESTED_BY_LOCAL_OPERATOR",utc=dt.datetime.now(dt.timezone.utc).isoformat(),source=SOURCE,test="STEP_WALK" if walk_only else "R3"))
    write(OUT/"manual-build.json",load(BACK/"build-CP100.json"))
    write(OUT/"manual-inputs.json",snapshot)
    roles={}
    reason=None
    capture=None
    observation=None
    collector=None
    evidence=OUT/"manual-evidence"
    try:
        deadline=None  # operator-controlled session; no launcher stopwatch
        for role in ROLES:
            active=conflicts()
            allowed={str(q["proc"].pid) for q in roles.values()}
            need(all(pid in allowed for _,pid in active), "unexpected concurrent process: "+repr(active))
            directory=ROOT/role/"1"
            safe(directory)
            (directory/"Saved/SaveGames").mkdir(parents=True,exist_ok=False)
            (directory/"bridge").mkdir()
            nonce=uuid.uuid4().hex
            args=argv(role,directory,nonce,build,spec)
            if walk_only:args.append("-PWGv3GP050StepWalk")
            write(directory/"launch.json",args)
            with (directory/"stdout.log").open("xb") as f:
                proc=subprocess.Popen(args,cwd=P,stdout=f,stderr=subprocess.STDOUT)
            roles[role]=dict(role=role,root=directory,proc=proc,nonce=nonce)
            print("LAUNCHED",role,proc.pid,flush=True)
            if role=="host":
                wait(lambda:"D2_INITIALIZED enabled=0" in log(roles["host"]),deadline,roles)
        wait(lambda:all(full_ready(q,build,e) for q in roles.values()),deadline,roles)
        if walk_only:
            observation=observe_walk(e,roles,build,evidence)
        else:
            collector=subprocess.Popen([sys.executable,str(P/"Tools/GP-050/R3Capture.py"),
                "--host",str(roles["host"]["root"]),"--client",str(roles["client"]["root"]),
                "--observer",str(O),"--out",str(evidence),"--run",RUN,
                "--source",SOURCE,"--build",build,"--seconds","0"])
            print("\nHOST = left. CLIENT = right. Press F9 ONCE on host.",flush=True)
            print("Wait for collector READY. Walk both players through the old opening, land and stop.",flush=True)
            print("Then press F10 ONCE on CLIENT only. Compare the new hole on both windows.",flush=True)
            while collector.poll() is None:
                if any(q["proc"].poll() is not None for q in roles.values()):
                    raise RuntimeError("game exited before passage completed")
                time.sleep(.2)
            need(collector.poll()==0, "passage collector did not validate both crossings")
            capture=load(evidence/"passage-capture.json")
            need(capture["status"]=="PASSAGE_CAPTURE_ONLY","passage capture incomplete")
            def successor():
                h=log(roles["host"]); c=log(roles["client"])
                return (e.marked(h,"GP050_F5_PUBLISHED",tx=5) and
                        e.marked(c,"GP050_TOOL_OUTCOME",seq=1,status=1,request=4,tx=5) and
                        all((WAL/("5."+s)).is_file() for s in ("record","commit","manifest")))
            wait(successor,None,roles)
            print("Tx5 publication and client ACK observed. Inspect both windows; close both normally (Alt+F4).",flush=True)
    except Exception as exc:
        reason=str(exc)
        print("TEST NOT ACCEPTED:",reason,flush=True)
        if roles:
            print("Close only these PWG game windows normally. No processes will be killed.",flush=True)
    finally:
        if collector is not None and collector.poll() is None:
            # Only the passive collector created by this script, never a game.
            collector.terminate()
            collector.wait(timeout=10)
        if roles:
            while any(q["proc"].poll() is None for q in roles.values()):
                time.sleep(.25)
            evidence.mkdir(exist_ok=True)
            result=dict(status="R3_MANUAL_NOT_ACCEPTED",reason=reason,run=RUN,commit=SOURCE,
                        build=load(OUT/"manual-build.json"),roles={},verdict={},
                        slotReleased=all(q["proc"].poll() is not None for q in roles.values()),
                        protectedSavesUnchanged=protected()==PROTECTED,inputsUnchanged=inputs()==snapshot)
            for role,q in roles.items():
                dest=evidence/(role+"-UE.log")
                try:
                    raw=C.shared_bytes(q["root"]/"UE.log")
                except FileNotFoundError:
                    raw=b""
                    result["reason"]="Missing actual UE log: "+role
                    reason=result["reason"]
                with dest.open("xb") as f:f.write(raw)
                faults=[line for line in raw.decode("utf-8-sig",errors="replace").splitlines()
                        if "Command Line:" not in line and any(b in line for b in
                        ("Ensure condition failed:","Fatal error:","GP050_R3_DORMANT_DENY","GP050_R3_NEUTRAL_DENY",
                         "J1_DENY","J3_CLIENT_CLOSED","GP020D32_RESOLVE_DENY","GP020C_ACTIVATION_REFUSED"))]
                result["roles"][role]=dict(pid=q["proc"].pid,exit=q["proc"].poll(),faults=faults,logSHA256=sha(dest))
            result["archiveOriginalUnchanged"]=all(sha(ORIGINAL/n)==h for n,h in e.PREFIX.items())
            result["archivePrefixUnchanged"]=all(sha(WAL/n)==h for n,h in e.PREFIX.items())
            if capture:
                result["verdict"]={k:capture[k] for k in ("nativeBindings","r3EvidenceSHA256")}
            candidate=evidence/"runtime-result.json"
            if walk_only:
                result["status"]="STEP_WALK_NOT_OBSERVED"
                if observation:
                    result["verdict"]=observation
                if (not reason and observation and result["slotReleased"] and result["protectedSavesUnchanged"]
                    and result["inputsUnchanged"] and result["archiveOriginalUnchanged"] and result["archivePrefixUnchanged"]
                    and set(roles)==set(ROLES) and all(q["exit"]==0 and not q["faults"] for q in result["roles"].values())):
                    result["status"]="STEP_WALK_MANUAL_OBSERVED"
                write(candidate,result)
                print("Evidence:",evidence,flush=True)
                return 0 if result["status"]=="STEP_WALK_MANUAL_OBSERVED" else 1
            if (not reason and capture and result["slotReleased"] and result["protectedSavesUnchanged"]
                and result["inputsUnchanged"] and result["archiveOriginalUnchanged"] and result["archivePrefixUnchanged"]
                and set(roles)==set(ROLES) and all(q["exit"]==0 and not q["faults"] for q in result["roles"].values())):
                # The independent oracle requires this candidate status as an
                # input; only retain it if the full independent audit succeeds.
                validation=evidence/"audit-candidate"
                validation.mkdir(exist_ok=False)
                for name in ("host-UE.log","client-UE.log","host-ready.json","client-ready.json",
                             "host-passage-states.jsonl","client-passage-states.jsonl"):
                    shutil.copyfile(evidence/name,validation/name)
                draft=dict(result,status="R3_RUNTIME_PASSAGE_TX5_SCOPED")
                write(validation/"runtime-result.json",draft)
                try:
                    audited=e.audit(validation,WAL,SOURCE,build)
                    write(evidence/"independent-audit.json",audited)
                except Exception as exc:
                    result["reason"]="Independent audit failed: "+str(exc)
                    print(result["reason"],flush=True)
                else:
                    result["status"]="R3_RUNTIME_PASSAGE_TX5_SCOPED"
                    print("FULL R3 PASS_SCOPED (independent audit).",flush=True)
                write(candidate,result)
            else:
                write(candidate,result)
            print("Evidence:",evidence,flush=True)
            return 0 if result["status"]=="R3_RUNTIME_PASSAGE_TX5_SCOPED" else 1
        return 1

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    modes=p.add_mutually_exclusive_group()
    modes.add_argument("--start",action="store_true")
    modes.add_argument("--start-walk",action="store_true")
    modes.add_argument("--build-only",action="store_true")
    args=p.parse_args()
    e,spec,expect=preflight()
    print("Preflight: exact source, isolated archive, original saves and engine paths OK.",flush=True)
    print("Current conflicting processes:",conflicts(),flush=True)
    if args.build_only:
        print("UBT PASS:",ensure_build(expect),flush=True)
        sys.exit(0)
    if args.start or args.start_walk:
        sys.exit(start(e,spec,expect,walk_only=args.start_walk))
    for role in ROLES:
        a=argv(role,ROOT/role/"1","0"*32,"0"*64,spec)
        need("-PWGv3D2Pilot" not in a and "-PWGv3Persistence" not in a,"private command/persistence enabled")
        need(("-PWGv3GP050R3PairLive" in a) and ("-PWGv3GP050ManualR3" in a),"manual flags missing")
        need(any(x.startswith("-PWGv3GP031F5Root=") for x in a)==(role=="host"),"host-only F5 root")
    inputs()
    if (BACK/"build-CP100.json").exists():
        prepare_build(expect)
        print("PLAN_VALIDATED; UBT PASS; actual gameplay NOT_RUN. No launch or ACL change.",flush=True)
    else:
        print("PLAN_VALIDATED; UBT NOT_RUN; actual gameplay NOT_RUN. No launch or ACL change.",flush=True)
