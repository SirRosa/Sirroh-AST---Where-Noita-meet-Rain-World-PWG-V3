"""CP124 SP step course. Default read-only preflight. --start is manual.
--auto runs the scoped in-process UE test driver; no desktop input, ACL edits,
private D2 commands, persistence, or build.
"""
import argparse, csv, hashlib, io, json, re, shutil, stat, subprocess, time, uuid
from pathlib import Path
from datetime import datetime

P=Path("D:/PWG")
E=Path("D:/0 Sirro/UE 5.8.1/UE_5.8/Engine")
BACK=P/"Docs/Backups/GP050-MAIN8-CP124"
ROOT=P/"Saved/ChatGPT/PWGv3/GP-010"
EXE=E/"Binaries/Win64/UnrealEditor.exe"
PROJECT=P/"AST_V1_18.uproject"
DLL=P/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll"
GAME=P/"Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll"
SOURCE="0a09ea0995b3b15ab7865f6ba4ab9d35c835e7f2"
S="Plugins/AST_PWGv3/Source/AST_PWGv3/"
PINS={
 S+"Private/Physics2D/GP020Topology/AuthorityReceipt32.h":"bf59b080bd4cb3d9f0a16ff64573dc0846a012bb",
 S+"Private/Physics2D/GP020Terrain/J3ClientDomain32.h":"bdf15d8c42ea4a7577499b777744ba3e4357940f",
 S+"Private/Physics2D/PWGv3MoverPhysics2D.h":"da3255f1c671392e9d1231b3a6f02d80e42f067b",
 "Tools/GP-050/StepGaitAnalysis.py":"4806eac36057b4fc61e77d462eb593c7bbdb9952",
 S+"Private/Physics2D/GP020D32/ContinuousWalk32.inl":"b0cfa22c84af3ffe4ef71cce29e679ae71e605c9",
 S+"Private/Physics2D/GP020D32/World32.h":"a42ed3da8f72d32a917bc673952cd0a213f13821",
 "Tools/GP-050/StepCourseSpeedIntentTests.cpp":"ef543ce1e42eaf1cea76ec516f44c55597fe2736",
 "Tools/GP-050/StepCourseRouteTests.cpp":"a8cc14a90e3252338ccfc440d93f3e146c9614e1",
 S+"Private/Physics2D/PWGv3DynamicPlayground.cpp":"e15386ebf79c4a1f2274d1fee0938194c51a53a9",
 S+"Private/Physics2D/PWGv3DynamicPlayground.h":"7ffba687ce7be0668f6923829a2121a1595ffde7",
 S+"Public/Physics2D/PWGv3ContinuousStepPresentation.h":"0c5177a57cfa052ac544639e2cff3ec30c0a6662",
 "Source/Sirroh_Reimagineg_v3/Private/Locomotion/PWGStepLegBinding.h":"51cae5c84fbe055b6a9eee602e7e60b5b1e73c7e",
 "Tools/GP-050/StepCoursePresentationTests.cpp":"ab152966f735fb93d8c999c216e2f5aa7c4171ad",
 "Tools/GP-050/StepCourseAnalysis.py":"02eb970281e10b7b6e33590c940c8c03628f66ed",
 S+"Public/WorldField/GP050/StepCourse.h":"778757e50e7d68c29427e40ebc7d0ef1ae83d37d",
 "Tools/GP-050/StepCourseTests.cpp":"f73f65b9fcd3faad304fb669374b17c93dc43abb",
 S+"Private/Physics2D/GP020D32/Runtime32.inl":"21c6c1e58dccfe5d6e8eb10c9ab43742df117b7e",
 S+"Private/Physics2D/GP020Terrain/J2ViewportUE.h":"d00e621cc08751932a54738e24ce3dbe968ee2e4",
 S+"Private/Physics2D/GP020Terrain/JointRuntime32.h":"de171f4656d0074c4020dcfb77c5b17ceabd0fcf",
 S+"Private/Instrumentation/ManualR3Witness.cpp":"de5eede83d337bbe8b06ecfec56f6dcd5c3f4290",
 S+"Private/Instrumentation/ManualR3Witness.h":"3bdf3972e1d3f19f76e4941a3824a50695619971",
 S+"Private/Persistence/PWGv3D2Runtime.cpp":"31ae81ce6de8309836849182ffbcb8091d5b0b72",
 S+"Private/PWGv3SandboxGameMode.cpp":"914a9c90606aa7aa40e2df0ed1629f8814bd84c8",
 S+"Public/PWGv3SandboxGameMode.h":"de3211d2c69da43f803cdb44db4c41755db23f69",
 "Source/Sirroh_Reimagineg_v3/Private/Character/SirrohPoseBridgeComponent.cpp":"431a07af38db2da799e40d45b30779b93b5f694c",
 "Source/Sirroh_Reimagineg_v3/Public/Character/SirrohPoseBridgeComponent.h":"65242ae3dc6024a07a2ae13f08017d7a9c2697ed",
 "Source/Sirroh_Reimagineg_v3/Private/Locomotion/PWGStepFloorTarget.h":"88c6d64ba66cf689efb15d7ca6091d7b362d912a",
 "Tools/GP-050/StepFloorTargetTests.cpp":"423af7b9d7f19ba83dd3d129bb95a0d4a2b0a449",
 "Source/Sirroh_Reimagineg_v3/Private/Locomotion/PWGStepPoseSolver.h":"2bdcfd2035129091a632d8ceaf398877d284a3e2",
 "Source/Sirroh_Reimagineg_v3/Private/Locomotion/PWGStepPoseSolver.cpp":"3eda6810190d1e3e6cc8a16ed773ae917b7e5afa",
 "Source/Sirroh_Reimagineg_v3/Private/Locomotion/PWGStepPoseContinuity.h":"66b02fcfb45b2048df09f41dcf793b270046d620",
 "Source/Sirroh_Reimagineg_v3/Private/Locomotion/PWGStepCorrectionTiming.h":"b47f6c7ee072a79a31353849186095cfbdac8cfc",
 "Source/Sirroh_Reimagineg_v3/Private/Locomotion/PWGStepPoseContinuityTests.cpp":"2f7385a9884c5f646b57c41df0c611803b553e7d",
 "Tools/GP-050/StepCorrectionTimingTests.cpp":"8a79db21f8736c55f69b3024a9b7a6b03b07a126",
}
PROTECTED={
 "Saved/SaveGames/PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68",
 "Saved/SaveGames/SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513",
}
def need(ok,msg):
    if not ok: raise RuntimeError(msg)
def safe(p):
    for x in (p,*p.parents):
        if x.exists():
            need(not x.is_symlink() and not x.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT,"Reparse: "+str(x))
def sha(p):
    safe(p)
    h=hashlib.sha256()
    with p.open("rb") as f:
        for chunk in iter(lambda:f.read(1024*1024),b""): h.update(chunk)
    return h.hexdigest()
def blob(p):
    safe(p)
    b=p.read_bytes()
    return hashlib.sha1(("blob "+str(len(b))+"\0").encode()+b).hexdigest()
def protected():
    return {f.relative_to(P).as_posix():sha(f) for n in ("Saved/SaveGames","Saved/PWGv3Persistence") for f in (P/n).rglob("*") if f.is_file()}
def conflicts():
    raw=subprocess.check_output(["tasklist.exe","/FO","CSV","/NH"],text=True,errors="replace")
    rx=re.compile(r"^(Kingdom.*|Unreal.*|AutomationTool|Uba.*|ShaderCompile.*|MSBuild|cl|link|dotnet)\.exe$",re.I)
    return [(r[0],r[1]) for r in csv.reader(io.StringIO(raw)) if len(r)>=2 and rx.fullmatch(r[0])]
def write(p,x):
    with p.open("x",encoding="utf-8") as f: json.dump(x,f,indent=2,allow_nan=False)
def preflight():
    for p in (EXE,PROJECT,DLL,GAME,ROOT,BACK): safe(p)
    need(all(blob(P/f)==v for f,v in PINS.items()),"CP124 source mismatch")
    need(protected()==PROTECTED,"Original save state changed")
    need(shutil.disk_usage(P).free>20*1024**3,"Disk below 20 GiB")
    r=json.loads((BACK/"build-CP124.json").read_bytes())
    log=BACK/"UBT-CP124.log"
    need(r["commit"]==SOURCE and r["exit"]==0 and sha(log)==r["logSHA256"] and b"Result: Succeeded" in log.read_bytes(),"No verified UBT")
    need(sha(DLL)==r["dllSHA256"] and sha(GAME)==r["gameSHA256"],"DLL mismatch")
    need(json.loads((DLL.parent/"UnrealEditor.modules").read_bytes())["BuildId"]==json.loads((GAME.parent/"UnrealEditor.modules").read_bytes())["BuildId"],"Module build IDs differ")
    return r
def argv(directory,run,nonce,build):
    return [str(EXE),str(PROJECT),"/AST_PWGv3/Maps/L_PWGv3_Sandbox","-game","-UserDir="+str(directory),
        "-PWGv3Harness","-PWGv3Sandbox","-PWGv3Physics2DDynamic","-PWGv3D32","-PWGv3D32Diagnostics","-PWGv3D32FixedNP","-PWGv3D2WriterPilot",
        "-PWGv3Scenario=GP010A_Control","-PWGv3Seed=847","-PWGv3J1Terrain","-PWGv3J1WorldId=17","-PWGv3J1FloorBottom=2","-PWGv3J1FloorThickness=1","-PWGv3J1RemovalHalfCells=12",
        "-PWGv3GP050ContinuousStepSP","-PWGv3GP050ContinuousStepMode","-PWGv3GP050StepCourse","-PWGv3GP050FloorPose","-PWGv3GP050StepCourseCloseup",
        "-PWGv3ExpectedSavedDir="+str(directory/"Saved"),"-PWGv3Evidence="+str(directory/"bridge"),"-PWGv3Run="+run,"-PWGv3Role=standalone","-PWGv3Nonce="+nonce,"-PWGv3Commit="+SOURCE,"-PWGv3Build="+build,"-abslog="+str(directory/"UE.log"),
        "-ini:NetworkPrediction:[/Script/NetworkPrediction.NetworkPredictionSettingsObject]:Settings=(PreferredTickingPolicy=Fixed,ReplicatedManagerClassOverride=None,FixedTickFrameRate=60,bForceEngineFixTickForcePhysics=True,SimulatedProxyNetworkLOD=Interpolated,FixedTickInterpolationBufferedMS=100,IndependentTickInterpolationBufferedMS=100,IndependentTickInterpolationMaxBufferedMS=250,FixedTickInputSendCount=6,IndependentTickInputSendCount=6,MaximumRemoteInputFaultLimit=6)",
        "-DisablePlugins=LudusAI","-windowed","-d3d11","-nosplash","-nosound","-SCCProvider=None","-notraceserver","-ResX=1280","-ResY=720"]
def blend_summary(s):
    # Observations from the actual rendered lower-body corrections. These
    # are not an automatic visual/foot-contact acceptance verdict.
    rows=[]
    for line in s.splitlines():
        if "GP050_STEP_BLEND render=" not in line: continue
        row=dict(re.findall(r"([a-z_]+)=([-\d.]+)",line))
        if all(k in row for k in ("render","candidate","previous","neutral","dt","base_delta_deg","output_delta_deg","output_delta_cm","correction_delta_deg","correction_delta_cm")):
            rows.append(row)
    if not rows: return dict(samples=0)
    return dict(samples=len(rows),
        entered=sum(r["candidate"]=="1" and r["previous"]=="0" for r in rows),
        released=sum(r["candidate"]=="0" and r["previous"]=="1" for r in rows),
        neutral=sum(r["neutral"]=="1" for r in rows),
        **{k:max(float(r[k]) for r in rows) for k in ("base_delta_deg","output_delta_deg","output_delta_cm","correction_delta_deg","correction_delta_cm")})
def start(r,auto=False):
    need(not conflicts(),"Conflicting game/build: "+repr(conflicts()))
    run=datetime.now().strftime("%Y%m%d")+"-GP050-SP-CP124-"+uuid.uuid4().hex[:12]
    directory=ROOT/run/"GP-010-B/roles/standalone/1"
    safe(directory)
    (directory/"Saved/SaveGames").mkdir(parents=True,exist_ok=False)
    (directory/"bridge").mkdir()
    nonce=uuid.uuid4().hex
    args=argv(directory,run,nonce,r["dllSHA256"])
    if auto: args.append("-PWGv3GP050StepCourseAuto")
    write(directory/"launch.json",args)
    with (directory/"stdout.log").open("xb") as f:
        proc=subprocess.Popen(args,cwd=P,stdout=f,stderr=subprocess.STDOUT)
    write(directory/"attempt.json",dict(pid=proc.pid,run=run,nonce=nonce,commit=SOURCE,build=r,auto=auto))
    print("PID:",proc.pid,"Evidence:",directory,flush=True)
    print("Native course autopilot; no desktop input." if auto else "Wait for native writer readiness; then press F9 once. Wait for COURSE INTERACTIVE before moving. No jump/F10. Close normally.",flush=True)
    log=directory/"UE.log"
    ready=False
    admitted=False
    begin=time.monotonic()
    while proc.poll() is None:
        if not admitted and log.is_file():
            s=log.read_text(encoding="utf-8-sig",errors="replace")
            if not ready and "GP050_STEP_COURSE_NATIVE_WRITER " in s and "D2_WRITER_OBSERVATION accepted=1" in s:
                ready=True
                print("Writer ready." if auto else "Writer ready. F9 once.",flush=True)
            if ready and re.search(r"J2_VIEWPORT_OBSERVED result=1 .*tx=1 ",s) and re.search(r"J1_AUTHORITY_RECEIPT [^\n]*interactive=1",s):
                admitted=True
                print("COURSE INTERACTIVE; native test running." if auto else "COURSE INTERACTIVE. Walk left/right, then run. No jump.",flush=True)
        elapsed=time.monotonic()-begin
        if (not ready and elapsed>500) or (auto and elapsed>500+230):
            print("Deadline reached; no retry.",flush=True)
            if auto: proc.terminate() # only this exact owned Popen fixture
            break
        time.sleep(1)
    exitcode=proc.wait()
    s=log.read_text(encoding="utf-8-sig",errors="replace") if log.is_file() else ""
    marks={m:s.count(m) for m in ("GP050_STEP_COURSE_READY","GP050_STEP_COURSE_DISPLAY","GP031_VIEWPORT_ASYNC","GP050_STEP_BLEND","GP050_STEP_AUTO_RESULT","GP050_STEP_AUTO_ROUTE","GP050_STEP_POSE_REJECT","GP050_STEP_CONTINUITY_CONFLICT","GP050_STEP_RENDER_FRAME","GP050_STEP_RENDER_CONTACT","GP050_STEP_RENDER_READBACK","GP050_STEP_NATIVE_CONTACT","GP050_STEP_LEG_BIND","GP050_STEP_CONTACT_PROJECT","GP050_STEP_FINAL_DELTA","GP050_STEP_PREPLANT","GP050_STEP_DRIVE_INTENT","GP050_STEP_AUTO_ACTION","GP050_STEP_FLOOR_TARGET","GP050_STEP_AUTO_CLOSEUP","GP050_STEP_FLOOR_GUARD","GP050_STEP_GAIT render=","GP050_STEP_GAIT_FIELDS","GP050_STEP_LOCOMOTION_MODE")}
    faults=[l for l in s.splitlines() if "Command Line:" not in l and any(m in l for m in ("Fatal error:","Ensure condition failed:","GP050_STEP_COURSE_NATIVE_WRITER_DENIED","J1_DENY","GP020C_ACTIVATION_REFUSED","GP050_STEP_AUTO_RESULT complete=0"))]
    interactive=bool(re.search(r"J1_AUTHORITY_RECEIPT [^\n]*interactive=1",s))
    pixelAccepted=bool(re.search(r"J2_VIEWPORT_OBSERVED result=1 .*tx=1 ",s))
    protectedUnchanged=protected()==PROTECTED
    engineExitRequests=re.findall(r"FPlatformMisc::RequestExitWithStatus\([^\n]*\)",s)
    autoRows=[dict(re.findall(r"(\w+)=([^\s]+)",l)) for l in s.splitlines() if "GP050_STEP_AUTO_ROUTE phase=" in l]
    autoComplete=bool(re.search(r"GP050_STEP_AUTO_RESULT complete=1 phase=10",s)) and [a.get("phase") for a in autoRows]==["3","5","7","9"]
    complete=exitcode==0 and ready and interactive and pixelAccepted and not faults and protectedUnchanged and (not auto or autoComplete)
    status="OBSERVATION_ONLY" if complete else ("FAULT" if faults or exitcode!=0 or not protectedUnchanged else "INCOMPLETE")
    write(directory/"result.json",dict(status=status,exit=exitcode,engineExitRequests=engineExitRequests,writerReady=ready,interactive=interactive,pixelAccepted=pixelAccepted,marks=marks,blend=blend_summary(s),autoComplete=autoComplete,autoRoutes=autoRows,faults=faults,protectedUnchanged=protectedUnchanged,logSHA256=sha(log) if log.is_file() else None))
    print(status,"; manual acceptance and telemetry analysis required.",marks,flush=True)
    return 0 if complete else 1
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    mode=p.add_mutually_exclusive_group()
    mode.add_argument("--start",action="store_true")
    mode.add_argument("--auto",action="store_true")
    a=p.parse_args()
    receipt=preflight()
    print("CP124 pins and build verified; conflicts:",conflicts(),flush=True)
    if a.start or a.auto: raise SystemExit(start(receipt,a.auto))
    print("Read-only preflight; gameplay NOT_RUN.",flush=True)