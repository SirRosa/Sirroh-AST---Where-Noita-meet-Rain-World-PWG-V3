"""CP109 SP step course. Default read-only preflight. --start is operator-only.
No automated input, ACL edits, private D2 commands, persistence, or build.
"""
import argparse, csv, hashlib, io, json, re, shutil, stat, subprocess, time, uuid
from pathlib import Path
from datetime import datetime

P=Path("D:/PWG")
E=Path("D:/0 Sirro/UE 5.8.1/UE_5.8/Engine")
BACK=P/"Docs/Backups/GP050-MAIN8-CP109"
ROOT=P/"Saved/ChatGPT/PWGv3/GP-010"
EXE=E/"Binaries/Win64/UnrealEditor.exe"
PROJECT=P/"AST_V1_18.uproject"
DLL=P/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll"
GAME=P/"Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll"
SOURCE="861dbf710237eb095a27030b0e61f5bdbaafaf69"
S="Plugins/AST_PWGv3/Source/AST_PWGv3/"
PINS={
 S+"Public/WorldField/GP050/StepCourse.h":"778757e50e7d68c29427e40ebc7d0ef1ae83d37d",
 "Tools/GP-050/StepCourseTests.cpp":"f73f65b9fcd3faad304fb669374b17c93dc43abb",
 S+"Private/Physics2D/GP020D32/Runtime32.inl":"e77e51dbfc861a9c3331774dd6aa6e240009cecb",
 S+"Private/Physics2D/GP020Terrain/J2ViewportUE.h":"d00e621cc08751932a54738e24ce3dbe968ee2e4",
 S+"Private/Physics2D/GP020Terrain/JointRuntime32.h":"3d29ea4a8637e339d5407537c2352e385bc12540",
 S+"Private/Instrumentation/ManualR3Witness.cpp":"de5eede83d337bbe8b06ecfec56f6dcd5c3f4290",
 S+"Private/Instrumentation/ManualR3Witness.h":"3bdf3972e1d3f19f76e4941a3824a50695619971",
 S+"Private/Persistence/PWGv3D2Runtime.cpp":"31ae81ce6de8309836849182ffbcb8091d5b0b72",
 S+"Private/PWGv3SandboxGameMode.cpp":"58cb3e0128e15ae7c67f9c978be2ce5781f9d0cb",
 "Source/Sirroh_Reimagineg_v3/Private/Character/SirrohPoseBridgeComponent.cpp":"e25d42534d2e9383b1c52bbe6c28a8c99a3cac69",
 "Source/Sirroh_Reimagineg_v3/Public/Character/SirrohPoseBridgeComponent.h":"f29faf77253bda03962ad92a568781c7bd87aa8e",
 "Source/Sirroh_Reimagineg_v3/Private/Locomotion/PWGStepPoseContinuity.h":"b29b9a901a15d5860d2001b9f2313a707615871e",
 "Source/Sirroh_Reimagineg_v3/Private/Locomotion/PWGStepCorrectionTiming.h":"b47f6c7ee072a79a31353849186095cfbdac8cfc",
 "Source/Sirroh_Reimagineg_v3/Private/Locomotion/PWGStepPoseContinuityTests.cpp":"f8d45e420186c7ea707bb69aceef920fb601178f",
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
    need(all(blob(P/f)==v for f,v in PINS.items()),"CP109 source mismatch")
    need(protected()==PROTECTED,"Original save state changed")
    need(shutil.disk_usage(P).free>20*1024**3,"Disk below 20 GiB")
    r=json.loads((BACK/"build-CP109.json").read_bytes())
    log=BACK/"UBT-CP109-final.log"
    need(r["commit"]==SOURCE and r["exit"]==0 and sha(log)==r["logSHA256"] and b"Result: Succeeded" in log.read_bytes(),"No verified UBT")
    need(sha(DLL)==r["dllSHA256"] and sha(GAME)==r["gameSHA256"],"DLL mismatch")
    need(json.loads((DLL.parent/"UnrealEditor.modules").read_bytes())["BuildId"]==json.loads((GAME.parent/"UnrealEditor.modules").read_bytes())["BuildId"],"Module build IDs differ")
    return r
def argv(directory,run,nonce,build):
    return [str(EXE),str(PROJECT),"/AST_PWGv3/Maps/L_PWGv3_Sandbox","-game","-UserDir="+str(directory),
        "-PWGv3Harness","-PWGv3Sandbox","-PWGv3Physics2DDynamic","-PWGv3D32","-PWGv3D32Diagnostics","-PWGv3D32FixedNP","-PWGv3D2WriterPilot",
        "-PWGv3Scenario=GP010A_Control","-PWGv3Seed=847","-PWGv3J1Terrain","-PWGv3J1WorldId=17","-PWGv3J1FloorBottom=2","-PWGv3J1FloorThickness=1","-PWGv3J1RemovalHalfCells=12",
        "-PWGv3GP050ContinuousStepSP","-PWGv3GP050StepCourse",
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
def start(r):
    need(not conflicts(),"Conflicting game/build: "+repr(conflicts()))
    run=datetime.now().strftime("%Y%m%d")+"-GP050-SP-CP109-"+uuid.uuid4().hex[:12]
    directory=ROOT/run/"GP-010-B/roles/standalone/1"
    safe(directory)
    (directory/"Saved/SaveGames").mkdir(parents=True,exist_ok=False)
    (directory/"bridge").mkdir()
    nonce=uuid.uuid4().hex
    args=argv(directory,run,nonce,r["dllSHA256"])
    write(directory/"launch.json",args)
    with (directory/"stdout.log").open("xb") as f:
        proc=subprocess.Popen(args,cwd=P,stdout=f,stderr=subprocess.STDOUT)
    write(directory/"attempt.json",dict(pid=proc.pid,run=run,nonce=nonce,commit=SOURCE,build=r))
    print("PID:",proc.pid,"Evidence:",directory,flush=True)
    print("Wait for native writer readiness; then press F9 once. Wait for COURSE INTERACTIVE before moving. No jump/F10. Close normally.",flush=True)
    log=directory/"UE.log"
    ready=False
    admitted=False
    begin=time.monotonic()
    while proc.poll() is None:
        if not admitted and log.is_file():
            s=log.read_text(encoding="utf-8-sig",errors="replace")
            if not ready and "GP050_STEP_COURSE_NATIVE_WRITER " in s and "D2_WRITER_OBSERVATION accepted=1" in s:
                ready=True
                print("Writer ready. F9 once.",flush=True)
            if ready and re.search(r"J2_VIEWPORT_OBSERVED result=1 .*tx=1 ",s) and re.search(r"J1_AUTHORITY_RECEIPT [^\n]*interactive=1",s):
                admitted=True
                print("COURSE INTERACTIVE. Walk left/right, then run. No jump.",flush=True)
        if not ready and time.monotonic()-begin>500:
            print("Startup not ready within 500s. Close normally; do not retry automatically.",flush=True)
            break
        time.sleep(1)
    exitcode=proc.wait()
    s=log.read_text(encoding="utf-8-sig",errors="replace") if log.is_file() else ""
    marks={m:s.count(m) for m in ("GP050_STEP_COURSE_READY","GP050_STEP_COURSE_DISPLAY","GP031_VIEWPORT_ASYNC","GP050_STEP_BLEND","GP050_STEP_POSE_REJECT","GP050_STEP_CONTINUITY_CONFLICT","GP050_STEP_RENDER_FRAME","GP050_STEP_RENDER_CONTACT","GP050_STEP_RENDER_READBACK")}
    faults=[l for l in s.splitlines() if "Command Line:" not in l and any(m in l for m in ("Fatal error:","Ensure condition failed:","GP050_STEP_COURSE_NATIVE_WRITER_DENIED","J1_DENY","GP020C_ACTIVATION_REFUSED"))]
    interactive=bool(re.search(r"J1_AUTHORITY_RECEIPT [^\n]*interactive=1",s))
    pixelAccepted=bool(re.search(r"J2_VIEWPORT_OBSERVED result=1 .*tx=1 ",s))
    protectedUnchanged=protected()==PROTECTED
    engineExitRequests=re.findall(r"FPlatformMisc::RequestExitWithStatus\([^\n]*\)",s)
    complete=exitcode==0 and ready and interactive and pixelAccepted and not faults and protectedUnchanged
    status="OBSERVATION_ONLY" if complete else ("FAULT" if faults or exitcode!=0 or not protectedUnchanged else "INCOMPLETE")
    write(directory/"result.json",dict(status=status,exit=exitcode,engineExitRequests=engineExitRequests,writerReady=ready,interactive=interactive,pixelAccepted=pixelAccepted,marks=marks,blend=blend_summary(s),faults=faults,protectedUnchanged=protectedUnchanged,logSHA256=sha(log) if log.is_file() else None))
    print(status,"; manual acceptance and telemetry analysis required.",marks,flush=True)
    return 0 if complete else 1
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--start",action="store_true")
    a=p.parse_args()
    receipt=preflight()
    print("CP109 pins and build verified; conflicts:",conflicts(),flush=True)
    if a.start: raise SystemExit(start(receipt))
    print("Read-only preflight; gameplay NOT_RUN.",flush=True)
