"""C20 actual legacy moving-support session; human input only, passive observer.
Original map/game mode/player start. No sandbox, native physics flag, or spawn override.
"""
import ctypes as C, ctypes.wintypes as W, hashlib, json, pathlib, os, re, shutil, stat, subprocess, sys, time, traceback, msvcrt
P=pathlib.Path
p=P("D:/PWG")
report=P("D:/0 Sirro/Reports/GP-040-A/CP706")
previous=report.parent/"CP703"
assert sys.argv[1:] in (["off"],["on"])
mode=sys.argv[1]
source="5227e431ff52dc8c2b67f91e9b830a44e6383b58"
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def blob(f):
    b=f.read_bytes();return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
def safe(f):
    for x in (f,*f.parents):
        if x.exists():assert not x.is_symlink() and not x.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT,str(x)
def census():
    cmd="$p=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\\.exe$|^link\\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance')}); Write-Output $p.Count"
    return int(subprocess.check_output(["powershell","-NoProfile","-NonInteractive","-Command",cmd],text=True,timeout=25).strip())
pins=json.loads((previous/"build-pins.json").read_text(encoding="utf-8-sig"))
assert pins["source"]==source and pins["exit"]==0
dll=p/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll"
game=p/"Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll"
asset=p/"Content/Levels/RagdollLevel.umap"
assert sha(asset)=="cf418907f350a5c60ba8ef50300d854fccebce79804690da9e599f95c7556234"
for k,v in pins["blobs"].items():assert blob(p/"Plugins/AST_PWGv3/Source/AST_PWGv3"/k)==v,k
assert sha(previous/"build-r1.log")==pins["logSHA256"]
protected={"Saved/SaveGames/PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68","Saved/SaveGames/SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513"}
def saves():
    return {f.relative_to(p).as_posix():sha(f) for k in ("Saved/SaveGames","Saved/PWGv3Persistence") for f in (p/k).rglob("*") if f.is_file()}
def guard():
    assert saves()==protected,"protected saves changed"
    assert sha(dll)==pins["dllSHA256"] and sha(game)==pins["gameSHA256"],"build changed"
    assert sha(asset)=="cf418907f350a5c60ba8ef50300d854fccebce79804690da9e599f95c7556234","map changed"
    assert shutil.disk_usage(p).free>=20*1024**3,"disk reserve"
guard();assert census()==0,"UE/BUILD occupied"
root=p/"Saved/ChatGPT/PWGv3/GP-040"/("CP706-LEGACY-MOTION-"+mode.upper()+"-R01")
out=report/("legacy-motion-"+mode+"-r01")
safe(root);safe(out);root.mkdir(parents=True,exist_ok=False);out.mkdir(exist_ok=False)
(root/"Saved/SaveGames").mkdir(parents=True)
log=root/"UE.log"
args=["D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe",str(p/"AST_V1_18.uproject"),"/Game/Levels/RagdollLevel","-game","-UserDir="+str(root),"-abslog="+str(log),"-NoAnalytics","-NoLiveCoding","-ini:Engine:[HTTP]:bEnableHttp=False","-DisablePlugins=LudusAI","-windowed","-ResX=880","-ResY=540","-WinX=10","-WinY=40","-d3d12","-nosplash","-nosound","-SCCProvider=None","-PWGv3GP040LegacyGameplayWitness"]
if mode=="on":args.append("-PWGv3GP040NativeAstInput")
assert not any("Sandbox" in a or "PWGv3Physics2D" in a or "PWGv3D32" in a for a in args)
(out/"launch.json").write_text(json.dumps(args,indent=2))
# Share-read existing log without altering it.
k=C.WinDLL("kernel32",use_last_error=True)
k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE];k.CreateFileW.restype=W.HANDLE
k.CloseHandle.argtypes=[W.HANDLE];k.CloseHandle.restype=W.BOOL
def raw():
    h=k.CreateFileW(str(log),0x80000000,7,None,3,0x08000000,None)
    if h==C.c_void_p(-1).value:return b""
    try:fd=msvcrt.open_osfhandle(h,os.O_RDONLY|os.O_BINARY)
    except BaseException:k.CloseHandle(h);raise
    with os.fdopen(fd,"rb") as f:return f.read()
u=C.WinDLL("user32",use_last_error=True)
u.GetWindowThreadProcessId.argtypes=[W.HWND,C.POINTER(W.DWORD)];u.GetWindowThreadProcessId.restype=W.DWORD
u.PostMessageW.argtypes=[W.HWND,W.UINT,W.WPARAM,W.LPARAM];u.PostMessageW.restype=W.BOOL
u.IsWindowVisible.argtypes=[W.HWND];u.IsWindowVisible.restype=W.BOOL
u.GetWindowTextW.argtypes=[W.HWND,W.LPWSTR,C.c_int]
CB=C.WINFUNCTYPE(W.BOOL,W.HWND,W.LPARAM);u.EnumWindows.argtypes=[CB,W.LPARAM];u.EnumWindows.restype=W.BOOL
def close_owned(proc):
    wins=[]
    @CB
    def cb(hwnd,lparam):
        pid=W.DWORD();u.GetWindowThreadProcessId(hwnd,C.byref(pid))
        if pid.value==proc.pid and u.IsWindowVisible(hwnd):
            t=C.create_unicode_buffer(512);u.GetWindowTextW(hwnd,t,512)
            if t.value.startswith("AST_V1_18 (64-bit Development"):wins.append(hwnd)
        return True
    assert u.EnumWindows(cb,0)
    assert len(wins)==1,("close target uncertain",wins)
    assert u.PostMessageW(wins[0],0x10,0,0)
def evidence(data):
    lines=data.decode("utf-8-sig",errors="replace").splitlines()
    samples=[l for l in lines if "GP040_LEGACY_SAMPLE " in l and "possessed=1" in l and "sync=1" in l]
    return lines,samples
target=":PersistentLevel.BP_PhysicsObstacle_MovingPlatform_C_0."
status="NOT_RUN";reason=None;proc=None;verdict={}
try:
    with (out/"stdout.log").open("wb") as f:proc=subprocess.Popen(args,cwd=str(p),stdout=f,stderr=subprocess.STDOUT)
    print("LEGACY_MOTION_LAUNCH",mode,proc.pid,flush=True)
    deadline=time.monotonic()+500
    while time.monotonic()<deadline:
        guard();assert proc.poll() is None,"UE exited during startup"
        lines,samples=evidence(raw())
        if len(samples)>=20:
            assert all("map=/Game/Levels/RagdollLevel" in l and "native_owned=0" in l and "native_installed=0" in l for l in samples),"wrong actual map/owner"
            hooks=[l for l in lines if "GP040_AST_HOOKS installed=" in l]
            assert bool(any("installed=1" in l for l in hooks))==(mode=="on"),hooks
            verdict={"sampleCount":len(samples),"first":samples[0],"last":samples[-1],"hooks":hooks,"bpc":[l for l in lines if "GP040_AST_BPC_ENTRY " in l][-10:],"anim":[l for l in lines if "GP040_LEGACY_ANIM " in l][-8:],"ik":[l for l in lines if "GP040_LEGACY_IK " in l][-4:]}
            status="LEGACY_POSSESSED";break
        time.sleep(1)
    if status=="NOT_RUN":raise RuntimeError("no actual possessed original BPC+Mover sample before startup deadline")
    candidates=[l for l in lines if "GP040_LEGACY_CANDIDATE " in l and target in l]
    verdict["targetCandidates"]=candidates
    if not candidates:
        status="TARGET_NOT_OBSERVED";reason="exact original moving platform has no observed colliding primitive in this run"
    else:
        def target_base(line):
            m=re.search(r"\bbase=([^\s]+)",line)
            return bool(m and target in m[1])
        print("MANUAL_READY",mode,proc.pid,"Original moving platform; inspect candidate component positions below.",flush=True)
        for l in candidates:print(l,flush=True)
        print("Operator only: reach that platform, stand still through motion, move relative to it, then jump/detach. One attempt. No input will be sent.",flush=True)
        deadline=time.monotonic()+120
        attached=False
        last_target=None
        while time.monotonic()<deadline:
            assert proc.poll() is None,"UE exited during manual observation"
            lines,samples=evidence(raw())
            assert all("map=/Game/Levels/RagdollLevel" in l and "native_owned=0" in l and "native_installed=0" in l for l in samples),"legacy ownership or map changed"
            active=[l for l in samples if target_base(l)]
            if active:
                attached=True;last_target=active[-1]
                if not target_base(samples[-1]):
                    # Retain actual post-detach samples, not an inferred release.
                    time.sleep(1.0);break
            if any("GP040_LEGACY_WITNESS_LIMIT " in l for l in lines):break
            time.sleep(.5)
        verdict["targetBaseObserved"]=attached
        verdict["lastTargetSample"]=last_target
        status="LEGACY_MOTION_CAPTURED" if attached else "NOT_RUN_MANUAL"
        if not attached:reason="no actual target movement-base sample; do not infer support from candidate inventory"
except Exception as e:
    reason=str(e);status="FAIL_RUNTIME" if proc else "NOT_RUN";print(traceback.format_exc(),flush=True)
finally:
    if proc and proc.poll() is None:
        try:close_owned(proc);proc.wait(timeout=45)
        except Exception as e:reason=(reason or "")+"; close: "+str(e)
    data=raw();(out/"UE.log").write_bytes(data)
    lines,samples=evidence(data)
    bad=[l for l in lines if "Ensure condition failed:" in l or "Fatal error:" in l or "Assertion failed:" in l]
    # Only reduce newly captured actual logs. Existing D parser remains the
    # authority for captured/current clocks and exact consecutive samples.
    if proc and data:
        try:
            parser=p/"Tools/GP-040/analyze-legacy-based-motion.py"
            reduced=subprocess.run([sys.executable,str(parser),str(out/"UE.log")],capture_output=True,check=True,timeout=60)
            (out/"legacy-reduced.json").write_bytes(reduced.stdout)
            a=json.loads(reduced.stdout)[0]
            rr=[s for s in a["records"] if target in (s.get("base") or "")]
            intervals=[s["interval"] for s in rr if "interval" in s]
            moving=[i for i in intervals if i["base_translation_cm"]>.01 or (i["base_rotation_deg"] is not None and i["base_rotation_deg"]>.01)]
            transitions=[t for t in a["observed_base_transitions"] if target in t["before"][0] or target in t["after"][0]]
            verdict["actualBasedMotion"]=dict(targetSamples=len(rr),targetBases=sorted({s["base"] for s in rr}),targetBones=sorted({s.get("base_bone") or "none" for s in rr}),intervals=len(intervals),moving=len(moving),neutralMoving=sum(i["cached_neutral_endpoints"] for i in moving),activeInputSamples=sum(s.get("cached_command_neutral") is False for s in rr),relativeMotionIntervals=sum(i["relative_motion_cm"]>.01 for i in intervals),maxTranslation=max((i["base_translation_cm"] for i in intervals),default=None),maxRotation=max((i["base_rotation_deg"] for i in intervals if i["base_rotation_deg"] is not None),default=None),transitions=transitions,originalTraversalSamples=sum(s.get("doing")=="1" for s in a["records"]),witnessLimit=a["witness_limit_markers"],malformed=a["malformed_markers"],reducedSHA256=sha(out/"legacy-reduced.json"))
            if status=="LEGACY_MOTION_CAPTURED":
                if moving and not a["malformed_markers"]:
                    status="LEGACY_ACTUAL_BASE_MOTION_OBSERVED_SCOPED"
                else:
                    status="LEGACY_MOTION_INCOMPLETE";reason="target support observed but actual moving intervals missing or malformed"
        except Exception as e:
            verdict["reducerError"]=str(e)
            if status=="LEGACY_MOTION_CAPTURED":status="LEGACY_MOTION_INCOMPLETE";reason="actual reduction unavailable"
    saved=saves()==protected
    result=dict(mode=mode,status=status,reason=reason,source=source,dll=pins["dllSHA256"],map_sha256=sha(asset),pid=proc.pid if proc else None,exit=proc.poll() if proc else None,slotReleased=bool(proc and proc.poll() is not None and census()==0),protectedSavesUnchanged=saved,inputsUnchanged=sha(dll)==pins["dllSHA256"] and sha(game)==pins["gameSHA256"],logSHA256=sha(out/"UE.log"),isolatedSaves=[str(f.relative_to(root)) for f in (root/"Saved/SaveGames").rglob("*") if f.is_file()],faults=bad,verdict=verdict,manualGameplay="Human input only; actual motion scoped if observed. No full legacy or visual acceptance.")
    (out/"result.json").write_text(json.dumps(result,indent=2))
    print("LEGACY_MOTION_RESULT",status,reason,result["exit"],saved,result["slotReleased"],flush=True)
    if not(status in ("LEGACY_ACTUAL_BASE_MOTION_OBSERVED_SCOPED","NOT_RUN_MANUAL") and result["exit"]==0 and saved and result["slotReleased"] and result["inputsUnchanged"] and not bad):sys.exit(2)
