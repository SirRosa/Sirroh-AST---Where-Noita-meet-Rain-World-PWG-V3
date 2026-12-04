"""GP-020-C dynamic MP probe."""
import argparse, ctypes as C, ctypes.wintypes as W, os, msvcrt, json, time, subprocess, hashlib, uuid, traceback, re, statistics
from pathlib import Path
from datetime import datetime, timezone
from win import Windows, OwnedJob, Event, Key
from core import Input, require
# Fail before creating any run or launching UE if the capture dependency is absent.
from PIL import ImageGrab, ImageStat
ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--engine",type=Path,required=True)
ap.add_argument("--run",required=True)
ap.add_argument("--commit",required=True)
ap.add_argument("--dll-sha",required=True)
ap.add_argument("--mode",choices=("mp",),required=True)
ap.add_argument("--attempt",type=int,default=1)
ap.add_argument("--backend",choices=("D32",),required=True)
ap.add_argument("--h03-jump-trace",action="store_true",required=True)
a=ap.parse_args()
require(a.h03_jump_trace and a.attempt==1,"one explicit CP113 diagnostic attempt required")
require(a.run=="20261204-D13-CP04-H03Logout05","exact D13 run namespace")
require(a.commit=="e73ae38bc7a59c8de8d2fa1e9d8027bed8f9b17f" and a.dll_sha=="69a9e9a7188ed2db8fc7b2ffb5c68c1457435d66234f7ef688f930694455d901","exact CP05 compiled DLL required")
require(re.fullmatch(r"[0-9a-f]{64}",a.dll_sha) and a.dll_sha not in ("f856536d091da50178f15e524c78e8fe0552d2ed4feb86cb6ac9ad5d0b120dc7","b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690"),"new diagnostic DLL hash required")
require(re.fullmatch(r"[A-Za-z0-9_-]{1,80}",a.run),"run")
P=a.project.absolute()
R=P/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run/"GP-010-F"
BASE=R.parent/"GP-010-B"/"roles"
OUT=R/("regression-"+a.mode+"-"+str(a.attempt));OUT.mkdir(exist_ok=False)
EXE=a.engine/"Engine"/"Binaries"/"Win64"/"UnrealEditor.exe"
MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
DLL=P/"Plugins"/"AST_PWGv3"/"Binaries"/"Win64"/"UnrealEditor-AST_PWGv3.dll"
w=Windows();u=w.u;owned=[];events=[];results=[]
candidate=json.loads((R/"candidate.json").read_text())
before={x["path"]:x["sha256"].lower() for x in json.loads((R/"production-before.json").read_text())}
def guard():
    require(not (R/"resource.stop").exists(),"resource guard requested stop")
    now={str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
    require(len(before)==2 and now==before,"working-copy save drift")
def protected():
    require(all(w.shared_digest(P/k)==v for k,v in candidate.items()),"candidate drift")
def log(kind,**data):
    require(not {"kind","utc"}.intersection(data),"reserved event key");row=dict(kind=kind,utc=time.time(),**data);events.append(row)
    with (OUT/"events.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(row)+"\n")
    print(kind,json.dumps(data,ensure_ascii=True),flush=True)
def safe(path):
    for q in (path,*path.parents):
        if q.exists():require(not q.lstat().st_file_attributes&1024,"reparse")
def protect(path):
    path.mkdir(exist_ok=False)
    sid=subprocess.check_output(["powershell","-NoProfile","-NonInteractive","-Command","[Security.Principal.WindowsIdentity]::GetCurrent().User.Value"],text=True).strip()
    require(re.fullmatch(r"S-\d(-\d+)+",sid),"operator SID")
    subprocess.run(["icacls",str(path),"/inheritance:r","/grant:r",f"*{sid}:(OI)(CI)F","*S-1-5-18:(OI)(CI)F"],check=True,capture_output=True)
    env=dict(os.environ,D2_ACL_PATH=str(path))
    check=subprocess.check_output(["powershell","-NoProfile","-NonInteractive","-Command","$a=Get-Acl -LiteralPath $env:D2_ACL_PATH; if(!$a.AreAccessRulesProtected){exit 7}; $a.Access | ForEach-Object {$_.IdentityReference.Translate([Security.Principal.SecurityIdentifier]).Value}"],env=env,text=True).split()
    require(set(check)=={sid,"S-1-5-18"},"unexpected ACL")
k=C.WinDLL("kernel32",use_last_error=True)
k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE];k.CreateFileW.restype=W.HANDLE
k.CloseHandle.argtypes=[W.HANDLE];k.CloseHandle.restype=W.BOOL
def read_shared(path):
    h=k.CreateFileW(str(path),0x80000000,7,None,3,0x08000000,None)
    if h==C.c_void_p(-1).value:raise OSError(C.get_last_error(),"CreateFileW")
    try:fd=msvcrt.open_osfhandle(h,os.O_RDONLY|os.O_BINARY)
    except BaseException:k.CloseHandle(h);raise
    with os.fdopen(fd,"rb") as f:return json.loads(f.read())
def identity(q,s):
    require(all(s.get(key)==val for key,val in dict(pid=q["p"].pid,nonce=q["nonce"],role=q["role"],run_id=a.run,commit=a.commit,build_id=a.dll_sha,map=MAP).items()),"bridge identity mismatch")
def state(q):
    try:s=read_shared(q["bridge"]/"state.json")
    except (OSError,ValueError):return None
    identity(q,s)
    try:age=(datetime.now(timezone.utc)-datetime.fromisoformat(s["utc"].replace("Z","+00:00"))).total_seconds()
    except (ValueError,KeyError):return None
    return s if -.5<=age<=2 else None
def wait(q,predicate,seconds=60):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        guard();require(q["p"].poll() is None,"UE exited")
        s=state(q)
        if s and predicate(s):return s
        time.sleep(.09)
    raise RuntimeError("observation timeout "+q["role"])
def c_ready(q,s):
    if not (s["phase"]=="gameplay" and s["possessed"] and s["input_enabled"] and s["state"]["physical_probe"] and s["state"]["imc_active"] and s["state"]["legacy_actor_count"]==0):return False
    try:v=read_shared(q["bridge"]/"c-input-ready.json")
    except (OSError,ValueError):return False
    identity(q,v)
    if v["pawn_id"]!=s["pawn_id"]:return False
    require(v["kind"]=="c_input_ready" and Path(v["actual_saved_dir"])==q["root"]/"Saved" and Path(v["actual_user_dir"])==q["root"] and Path(v["actual_log"])==q["root"]/"UE.log","C ready paths")
    return True
def full(q,s):
    if not (s["phase"]=="gameplay" and s["possessed"] and s["input_enabled"] and s["state"]["fixture_ready"] and s["state"]["legacy_actor_count"]==0 and s["state"]["physical_probe"]):return False
    try:v=read_shared(q["bridge"]/"input-ready.json")
    except (OSError,ValueError):return False
    identity(q,v)
    if v["pawn_id"]!=s["pawn_id"] or v["ready_epoch"]!=s["ready_epoch"]:return False
    require(v["kind"]=="input_ready" and v["legacy_writers_active"] is False and Path(v["actual_saved_dir"])==q["root"]/"Saved" and Path(v["actual_user_dir"])==q["root"] and Path(v["actual_log"])==q["root"]/"UE.log","full ready paths")
    require({Path(x) for x in v["writer_paths"]}=={q["root"]/"Saved"/"SaveGames"},"writer paths")
    return True
def writer(q,label):
    s=wait(q,lambda s:c_ready(q,s) and s["state"]["fixture_ready"],40)
    protected();guard()
    native=(q["root"]/"UE.log").read_text(encoding="utf-8",errors="replace")
    require("PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED opt_in=1" in native,"DEC-015 evidence missing")
    matches=re.findall(r"PWGv3_PHYSICAL_PROBE ok=(\d+) bytes=(\d+) file=([^\r\n]+)",native)
    save_dir=q["root"]/"Saved"/"SaveGames";safe(save_dir)
    require(matches and all(ok=="1" and int(n)>0 and Path(path).parent==save_dir and not Path(path).exists() for ok,n,path in matches),"physical probe mismatch")
    require(save_dir.is_dir() and not list(save_dir.rglob("*.sav")),"legacy save detected")
    require(s["state"]["game_instance"]=="/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C" and not s["state"]["persistence_enabled"],"GI/persistence mismatch")
    require(not (q["root"]/"Saved"/"PWGv3Persistence").exists(),"persistence namespace")
    require(not (q["bridge"]/"input-ready.json").exists(),"unexpected early readiness")
    report=dict(version=1,pid=q["p"].pid,nonce=q["nonce"],run_id=a.run,role=q["role"],commit=a.commit,build_id=a.dll_sha,connection_id=s["player_id"],pawn_epoch=s["pawn_epoch"],ready_epoch=s["ready_epoch"],scope="D2_known_writers_observed",legacy_writers_active=False,writer_paths=[str(save_dir)])
    (OUT/(label+"-writer.json")).write_text(json.dumps(dict(report=report,physical_probes=matches,dec015=True,protected_files=len(candidate),production_saves_match=True),indent=2))
    dest=q["private"]/"writer-observation.json";tmp=q["private"]/"writer-observation.pending"
    require(not dest.exists() and not tmp.exists(),"writer observation occupied")
    with tmp.open("x",encoding="utf-8") as f:json.dump(report,f);f.flush();os.fsync(f.fileno())
    os.replace(tmp,dest)
    s=wait(q,lambda s:full(q,s),40)
    (OUT/(label+"-ready.json")).write_text(json.dumps(read_shared(q["bridge"]/"input-ready.json"),indent=2))
    log("writer_observed",role=q["role"],pid=q["p"].pid,pawn_epoch=s["pawn_epoch"],ready_epoch=s["ready_epoch"],fix=s["state"]["fix001"])
    return s
class LastInput(C.Structure):
    _fields_=[("cbSize",W.UINT),("dwTime",W.DWORD)]
def idle_ms():
    v=LastInput(C.sizeof(LastInput),0);require(u.GetLastInputInfo(C.byref(v)),"idle query")
    return (k.GetTickCount()-v.dwTime)&0xffffffff
def voice(phrase):
    require("'" not in phrase,"bad notice")
    script="""Add-Type -AssemblyName System.Speech; $s=New-Object System.Speech.Synthesis.SpeechSynthesizer; try{$v=$s.GetInstalledVoices()|Where-Object{$_.Enabled -and $_.VoiceInfo.Culture.Name -eq 'pl-PL'}|Sort-Object -Property @{Expression={$_.VoiceInfo.Name -notlike '*Paulina*'}}|Select-Object -First 1;if(!$v){throw 'No Polish voice'};$s.SelectVoice($v.VoiceInfo.Name);$s.Speak('"""+phrase+"""');Write-Output 'VOICE_COMPLETED'}finally{$s.Dispose()}"""
    q=subprocess.run(["powershell","-NoProfile","-NonInteractive","-WindowStyle","Hidden","-Command",script],capture_output=True,text=True,timeout=30)
    require(q.returncode==0 and "VOICE_COMPLETED" in q.stdout,"voice failed")
    log("desktop_notice",phrase=phrase,voice_completed=True)
def cmd(q,op,**fields):
    require(op in ("init","reset"),"only fixture setup/reset allowed")
    guard();q["seq"]+=1
    request=q["private"]/"request.json";tmp=q["private"]/"request.pending"
    require(not request.exists() and not tmp.exists(),"request occupied")
    data=dict(version=1,pid=q["p"].pid,seq=q["seq"],run_id=a.run,nonce=q["nonce"],op=op,**fields)
    with tmp.open("x",encoding="utf-8") as f:json.dump(data,f);f.flush();os.fsync(f.fileno())
    os.replace(tmp,request)
    deadline=time.monotonic()+45
    while time.monotonic()<deadline:
        guard();require(q["p"].poll() is None,"UE exited during command")
        try:v=read_shared(q["private"]/f"reply-{q['seq']}.json")
        except (OSError,ValueError):time.sleep(.1);continue
        require(v["seq"]==q["seq"] and v["pid"]==q["p"].pid and v["op"]==op,"reply identity mismatch")
        log("command",role=q["role"],op=op,reply=v);require(v["status"]=="PASS",str(v));return v
    raise RuntimeError("command timeout "+op)
def launch(role,attempt):
    guard();protected()
    root=BASE/role/str(attempt);safe(root)
    ev=R/"preprobes"/(role+"-"+str(attempt));v=json.loads((ev/"verified.json").read_text())
    require(v["exit"]==0 and v["dll_sha"]==a.dll_sha and Path(v["root"])==root,"preprobe mismatch")
    require(w.shared_digest(ev/"probe-synthetic.sav")==v["sha256"],"probe hash")
    require(not (root/"bridge").exists() and not (root/"d2-private").exists() and not list((root/"Saved"/"SaveGames").glob("*.sav")) and not (root/"Saved"/"PWGv3Persistence").exists(),"root not fresh")
    if role!="client":require(not w.busy(),"UE slot occupied")
    else:require(any(q["role"]=="host" and q["p"].poll() is None for q in owned),"no owned host")
    bridge=root/"bridge";bridge.mkdir();private=root/"d2-private";protect(private)
    nonce=uuid.uuid4().hex;dest=MAP+("?listen" if role=="host" else "") if role!="client" else "127.0.0.1:17785"
    width=880;height=540
    args=[str(EXE),str(P/"AST_V1_18.uproject"),dest,"-game","-UserDir="+str(root),"-PWGv3Harness","-PWGv3Sandbox","-PWGv3Physics2DDynamic","-PWGv3D32","-PWGv3D32Diagnostics","-PWGv3D32FixedNP","-PWGv3J1Terrain","-PWGv3J1WorldId=17","-PWGv3J1FloorBottom=2","-PWGv3J1FloorThickness=1","-PWGv3J3AttachedPilot","-PWGv3J1RemovalHalfCells=20","-PWGv3J3TerrainMP","-PWGv3J3PhaseTrace","-ini:NetworkPrediction:[/Script/NetworkPrediction.NetworkPredictionSettingsObject]:Settings=(PreferredTickingPolicy=Fixed,ReplicatedManagerClassOverride=None,FixedTickFrameRate=60,bForceEngineFixTickForcePhysics=True,SimulatedProxyNetworkLOD=Interpolated,FixedTickInterpolationBufferedMS=100,IndependentTickInterpolationBufferedMS=100,IndependentTickInterpolationMaxBufferedMS=250,FixedTickInputSendCount=6,IndependentTickInputSendCount=6,MaximumRemoteInputFaultLimit=6)","-PWGv3Fix001Diagnostic","-PWGv3D2WriterPilot","-PWGv3ExpectedSavedDir="+str(root/"Saved"),"-PWGv3Run="+a.run,"-PWGv3Role="+role,"-PWGv3Evidence="+str(bridge),"-PWGv3Nonce="+nonce,"-PWGv3Commit="+a.commit,"-PWGv3Build="+a.dll_sha,"-DisablePlugins=LudusAI","-windowed","-ResX="+str(width),"-ResY="+str(height),"-WinX="+("920" if role=="client" else "10"),"-WinY=40","-d3d12","-nosplash","-nosound","-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=256,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0,r.Lumen.DiffuseIndirect.Allow=0,r.Lumen.Reflections.Allow=0","-notraceserver","-trace=net,NetworkPrediction","-NetTrace=1","-tracefile="+str(root/"NPNet.utrace"),"-SCCProvider=None","-MULTIHOME=127.0.0.1","-Port=17785","-abslog="+str(root/"UE.log")]
    if role!="client":args+=["-PWGv3D2Pilot"]
    require(role in ("host","client") and args.count("-PWGv3J3AttachedPilot")==1 and "-PWGv3H03JumpTrace" not in args,"exact H03 attached launch scope")
    args+=["-PWGv3H03JumpTrace"]
    (root/"launch.json").write_text(json.dumps(args,indent=2))
    from ctypes import wintypes as W2
    class Perf(C.Structure):
        _fields_=[("cb",W2.DWORD)]+[(n,C.c_size_t) for n in ("CommitTotal","CommitLimit","CommitPeak","PhysicalTotal","PhysicalAvailable","SystemCache","KernelTotal","KernelPaged","KernelNonpaged","PageSize")]+[(n,W2.DWORD) for n in ("HandleCount","ProcessCount","ThreadCount")]
    m=Perf();m.cb=C.sizeof(m);require(C.windll.psapi.GetPerformanceInfo(C.byref(m),m.cb),"memory query")
    log("measured_admission",role=role,physical=m.PhysicalAvailable*m.PageSize,commit=(m.CommitLimit-m.CommitTotal)*m.PageSize)
    require((m.CommitLimit-m.CommitTotal)*m.PageSize>=4*1024**3,"insufficient commit headroom")
    si=subprocess.STARTUPINFO();si.dwFlags|=subprocess.STARTF_USESHOWWINDOW;si.wShowWindow=4
    with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P),startupinfo=si)
    q=dict(p=p,root=root,bridge=bridge,private=private,nonce=nonce,seq=0,attempt=attempt,role=role);owned.append(q);job.add(p)
    log("launch",role=role,pid=p.pid,attempt=attempt)
    q["initial"]=wait(q,lambda s:c_ready(q,s),150 if role=="client" else 100)
    require(q["initial"]["state"]["pawn_class"]=="/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C","wrong pawn class")
    return q
lease={"active":False,"previous":0,"previous_pid":0}
def claim_desktop():
    raise RuntimeError("DESKTOP denied")
    if lease["active"]:return
    guard()
    prev=w.foreground()
    lease.update(active=True,previous=prev,previous_pid=w.owner(prev))
    voice("GP zero dwadziescia D. Rozpoczynam krotka probe wejscia. Pusc klawiature i mysz.")
    end=time.monotonic()+25
    while time.monotonic()<end:
        guard()
        if idle_ms()>=1800:break
        time.sleep(.25)
    else:raise RuntimeError("operator input active; no injection")
    for key in ["F7","F8","F9","F10","F11","F12","A","D","SPACE","W","S","SHIFT","CTRL","ALT"]:w.pre_down(key)
    log("desktop_claim",previous_pid=lease["previous_pid"])
def release_desktop():
    if not lease["active"]:return
    for q in owned:
        if q.get("inp"):q["inp"].release()
    prev=lease["previous"];pid=lease["previous_pid"]
    # Restore the previously foregrounded window only if the current
    # foreground is still one of our UE instances. Never override user focus.
    if prev and pid and w.owner(prev)==pid and any(w.owner(w.foreground())==q["p"].pid for q in owned):
        u.SetForegroundWindow(prev)
    lease.update(active=False,previous=0,previous_pid=0)
    log("desktop_release")
    voice("GP zero dwadziescia D. Zwolnilem pulpit.")
def focus(q):
    raise RuntimeError("DESKTOP denied")
    claim_desktop()
    h=w.target(q["p"].pid);q["h"]=h
    require(w.owner(h)==q["p"].pid,"wrong HWND")
    if w.foreground()!=h:
        u.SetForegroundWindow(h)
        time.sleep(.2)
    if w.foreground()!=h:
        log("FOCUS_NEEDED",pid=q["p"].pid,hwnd=h,role=q["role"])
        voice("PrzeĹ‚Ä…cz proszÄ™ okno na otwarty edytor Unreal Engine.")
        end=time.monotonic()+90
        while time.monotonic()<end:
            guard();require(q["p"].poll() is None and w.owner(h)==q["p"].pid,"window lost")
            if w.foreground()==h and idle_ms()>=1500:break
            time.sleep(.15)
    require(w.foreground()==h and w.owner(h)==q["p"].pid,"focus unavailable")
    if "inp" not in q:
        end=time.monotonic()+3
        while idle_ms()<1000 and time.monotonic()<end:time.sleep(.1)
        require(idle_ms()>=1000,"input active")
    if "inp" not in q:q["inp"]=Input(w,q["p"],h,lambda e:log("input_event",event=e),guard)
    q["inp"].focus()
    # Actual captured and verified unobstructed client pixels before input.
    from PIL import ImageGrab,ImageStat
    x,y,cw,ch=w.rect(h);pts=[(cw//4,ch//4),(3*cw//4,3*ch//4),(cw//2,ch//2)]
    for px,py in pts:w.point(h,px,py)
    im=ImageGrab.grab(bbox=(x+cw//4,y+ch//4,x+3*cw//4,y+3*ch//4),all_screens=True).convert("L")
    for px,py in pts:w.point(h,px,py)
    require(ImageStat.Stat(im).extrema[0][1]>35 and ImageStat.Stat(im).stddev[0]>2,"no visible rendered frame")
    return q["inp"]
def capture(q,label):
    try:
        q["inp"].focus()
        w.capture(q["h"],OUT/(label+".png"))
        log("capture",label=label,pid=q["p"].pid)
    except Exception as e:
        q["inp"].focus();log("capture_failure",label=label,error=str(e))
# Win32 exact physical key mapping, not custom gameplay controls.
orig_vk=w.vk
def vk(code):
    keys={"CapsLock":0x14,"LeftShift":0xA0,"RightShift":0xA1,"LeftControl":0xA2,"RightControl":0xA3,"LeftAlt":0xA4,"RightAlt":0xA5}
    return keys[code] if code in keys else orig_vk(code)
w.vk=vk
orig_send=w.send
def send(code,down):
    if code=="LeftShift":
        event=Event();event.type=1;event.value.ki=Key(0,0x2a,8|(0 if down else 2),0,0)
        require(w.u.SendInput(1,C.byref(event),C.sizeof(event))==1,"Shift scancode rejected")
    else:orig_send(code,down)
w.send=send
def key_for(q,action):
    s=wait(q,lambda s:full(q,s))
    key=s["state"]["fix001"]["gait_keys"].get(action)
    require(key,"no keyboard mapping for "+action)
    w.vk(key);return key
def stationary(q):
    return wait(q,lambda s:full(q,s) and s["state"]["grounded"] and abs(s["state"]["velocity_cm_s"]["x"])<3,12)
def press(q,key):
    inp=focus(q);inp.hold([key],.12);time.sleep(.35)
def sample_move(q,label,direction,target,duration,modifier=None,expect_wall=False):
    inp=focus(q);b=stationary(q);samples=[];seq=b["seq"];started=time.monotonic();done=False;shot=False;consecutive=0
    key=direction;sign=1 if key=="D" else -1
    try:
        inp.emit(key,True);down=time.monotonic();modifier_down=False
        while time.monotonic()-down<duration:
            inp.focus();s=state(q)
            if modifier and not modifier_down and time.monotonic()-down>=.42:
                inp.emit(modifier,True);modifier_down=True
            if s and s["seq"]>seq:
                require(full(q,s) and s["pawn_id"]==b["pawn_id"],"lost full readiness while held")
                seq=s["seq"];v=s["state"];vel=sign*v["velocity_cm_s"]["x"]
                clearance=v.get("capsule_clearance_100cm_lift2cm",{}).get("plus_x" if sign>0 else "minus_x",{})
                row=dict(t=time.monotonic()-down,s=s);samples.append(row)
                near=target is not None and abs(vel-target)<=.05*target and v["grounded"] and not clearance.get("start_penetrating")
                consecutive=consecutive+1 if near else 0
                if near and not shot and consecutive>=2:
                    capture(q,label+"-during");shot=True
                if not expect_wall and target is not None and consecutive>=3:done=True;break
                if not expect_wall and clearance.get("blocked") and clearance.get("distance_cm",100)<45 and len(samples)>=4:break
            time.sleep(.025)
    finally:inp.release()
    z=stationary(q);capture(q,label+"-after")
    (OUT/(label+"-samples.json")).write_text(json.dumps(dict(before=b,after=z,samples=samples),indent=2))
    vels=[sign*x["s"]["state"]["velocity_cm_s"]["x"] for x in samples];peak=max(vels,default=0)
    plateau=[x for x in samples if target is not None and abs(sign*x["s"]["state"]["velocity_cm_s"]["x"]-target)<=.05*target and x["s"]["state"]["grounded"]]
    values=[x["s"]["state"]["fix001"] for x in plateau]
    max_y=max([abs(x["s"]["state"]["position_cm"]["y"]) for x in samples]+[abs(z["state"]["position_cm"]["y"])])
    rates=[]
    for first,last in zip(plateau,plateau[1:]):
        dt=last["t"]-first["t"]
        if dt>.03 and dt<.25:rates.append(sign*(last["s"]["state"]["position_cm"]["x"]-first["s"]["state"]["position_cm"]["x"])/dt)
    med=statistics.median([sign*x["s"]["state"]["velocity_cm_s"]["x"] for x in plateau]) if plateau else None
    result=dict(label=label,role=q["role"],target=target,peak=peak,plateau=len(plateau),median=med,dx=z["state"]["position_cm"]["x"]-b["state"]["position_cm"]["x"],max_y=max_y,gait=sorted(set(x["gait"] for x in values)),anim_gait=sorted(set(x["anim_gait"] for x in values)),override=sorted(set(x["MaxSpeedOverride"] for x in values)),cache=sorted(set(x["local_cache"] for x in values)),dx_dt_median=statistics.median(rates) if rates else None,after_velocity=z["state"]["velocity_cm_s"],start_x=b["state"]["position_cm"]["x"],end_x=z["state"]["position_cm"]["x"])
    if expect_wall:
        result["pass"]=max_y<=.01 and bool(samples) and any(x["s"]["state"].get("capsule_clearance_100cm_lift2cm",{}).get("plus_x" if sign>0 else "minus_x",{}).get("blocked") and abs(x["s"]["state"]["velocity_cm_s"]["x"])<3 for x in samples[-5:])
    elif target:
        gait={165:"NewEnumerator0",375:"NewEnumerator1",585:"NewEnumerator2"}[target]
        result["pass"]=len(plateau)>=3 and max_y<=.01 and result["gait"]==[gait] and result["anim_gait"]==[gait] and all(abs(float(x)-target)<=.05*target for x in result["override"]) and result["cache"]==["True"]
    else:result["pass"]=max_y<=.01 and abs(result["dx"])>15
    results.append(result);log("movement",**result);return result
def gait_pair(q,prefix,target,duration,modifier=None,first="D"):
    # Return toward the original clear section; measure both directions.
    second="A" if first=="D" else "D"
    d=sample_move(q,prefix+"-"+first,first,target,duration,modifier)
    aa=sample_move(q,prefix+"-"+second,second,target,duration,modifier)
    return d,aa
def walk_toggle(q):
    key=key_for(q,"IA_Walk");log("walk_key",role=q["role"],key=key);press(q,key)
def do_gaits(q,prefix,first="D"):
    s=stationary(q);log("gait_start",role=q["role"],fix=s["state"]["fix001"],x=s["state"]["position_cm"]["x"])
    # Native AST walk action is a toggle. No gait setters or speed overrides.
    gait_pair(q,prefix+"-run",375,1.35,first=first)
    walk_toggle(q)
    gait_pair(q,prefix+"-walk",165,1.8,first=first)
    walk_toggle(q)
    sprint=key_for(q,"IA_Sprint");log("sprint_key",role=q["role"],key=sprint)
    gait_pair(q,prefix+"-sprint",585,2.7,sprint,first=first)
def reset(host,roles,label,x=-1090,seed=847):
    old={q["p"].pid:state(q) for q in roles}
    cmd(host,"reset",seed=seed,x=x,z=115,scenario="GP010A_Control")
    for q in roles:
        prior=old[q["p"].pid]
        s=wait(q,lambda s:s.get("possessed") and s.get("state",{}).get("fixture_ready") and s.get("state",{}).get("grounded") and (prior is None or s["pawn_epoch"]>prior["pawn_epoch"]),45)
        if prior:require(s["player_id"]==prior["player_id"],"reset connection drift")
        writer(q,label+"-"+q["role"])
def jump_and_y(q):
    inp=focus(q);b=stationary(q);seq=b["seq"];samples=[]
    inp.hold(["SPACE"],.15)
    end=time.monotonic()+2
    while time.monotonic()<end:
        inp.focus();s=state(q)
        if s and s["seq"]>seq:samples.append(s);seq=s["seq"]
        time.sleep(.025)
    z=stationary(q)
    peak=max((s["state"]["position_cm"]["z"] for s in samples),default=0)-b["state"]["position_cm"]["z"]
    result=dict(label=q["role"]+"-jump-land",peak_z=peak,pass_=peak>40 and z["state"]["grounded"] and abs(z["state"]["position_cm"]["y"])<=.01)
    results.append(result);log("jump",**result)
    (OUT/(q["role"]+"-jump-samples.json")).write_text(json.dumps(samples,indent=2))
    for key in ["W","S"]:
        start=stationary(q);inp.hold([key],.45);end=stationary(q)
        result=dict(label=q["role"]+"-"+key,dy=end["state"]["position_cm"]["y"]-start["state"]["position_cm"]["y"],pass_=abs(end["state"]["position_cm"]["y"])<=.01)
        results.append(result);log("lane",**result)
def request_close(q):
    p=q["p"]
    if q.get("close_attempted"):
        return
    if p.poll() is not None:
        log("CLOSE_ALREADY_EXITED",role=q["role"],pid=p.pid,exit=p.returncode,count=0)
        q["close_attempted"]=True
        return
    # Bind one unique owned game HWND. Mark before the only WM_CLOSE call.
    h=w.target(p.pid)
    require(w.owner(h)==p.pid,"close HWND owner mismatch")
    q["close_attempted"]=True
    q["close_hwnd"]=int(h)
    ok=bool(u.PostMessageW(h,16,0,0))
    log("CLOSE_REQUEST",role=q["role"],pid=p.pid,hwnd=int(h),return_=ok,count=1)
    require(ok,"WM_CLOSE rejected; no retry")

def close(q):
    if q.get("inp"):q["inp"].release()
    p=q["p"]
    request_close(q)
    if p.poll() is None:
        try:p.wait(3 if (R/"resource.stop").exists() else 35)
        except subprocess.TimeoutExpired:raise RuntimeError("owned game did not close gracefully; no WM_CLOSE retry")
    if q.get("close_hwnd"):
        log("CLOSE_EXIT_OBSERVED",role=q["role"],pid=p.pid,hwnd=q["close_hwnd"],window_destroyed=not bool(u.IsWindow(q["close_hwnd"])),exit=p.returncode)
    q["closed"]=dict(role=q["role"],attempt=q["attempt"],pid=p.pid,exit=p.returncode,held=q.get("inp").held if q.get("inp") else [],ready_remains=(q["bridge"]/"input-ready.json").exists(),c_ready_remains=(q["bridge"]/"c-input-ready.json").exists(),role_saves=[str(x) for x in (q["root"]/"Saved"/"SaveGames").glob("*.sav")],persistence=(q["root"]/"Saved"/"PWGv3Persistence").exists())
    log("closed",**q["closed"])
    guard()
    require(p.returncode==0 and not any(q["closed"][k] for k in ("held","ready_remains","c_ready_remains","role_saves","persistence")),"unclean exit")

def peer(s,id):return next((x for x in s["state"]["peers"] if x["player_id"]==id),None)
def sp():
    q=launch("standalone",a.attempt);cmd(q,"init",world_id=uuid.uuid4().hex);reset(q,[q],"SP-initial")
    sprint=key_for(q,"IA_Sprint");gait_pair(q,"SP-sprint-retry",585,2.7,sprint)
    close(q)

def convergence(h,c,label):
    samples=[];begin=time.monotonic()
    while time.monotonic()-begin<1.0:
        hs,cs=state(h),state(c)
        if hs and cs and full(h,hs) and full(c,cs):
            from math import dist
            hremote=peer(cs,hs["player_id"]);cremote=peer(hs,cs["player_id"])
            if hremote and cremote:
                def xyz(p):return [p[k] for k in ("x","y","z")]
                herror=dist(xyz(hs["state"]["position_cm"]),xyz(hremote["position_cm"]))
                cerror=dist(xyz(cs["state"]["position_cm"]),xyz(cremote["position_cm"]))
                skew=abs((datetime.fromisoformat(hs["utc"].replace("Z","+00:00"))-datetime.fromisoformat(cs["utc"].replace("Z","+00:00"))).total_seconds())
                if skew<=.25:
                    samples.append(dict(t=time.monotonic()-begin,herror=herror,cerror=cerror,skew=skew,ping_ms=cremote.get("ping_ms"),hs=hs,cs=cs))
        time.sleep(.075)
    pairs=[x for x in samples if x["herror"]<=5 and x["cerror"]<=5]
    result=dict(label=label,pass_=bool(pairs),pairs=len(samples),within5=len(pairs),last_herror=samples[-1]["herror"] if samples else None,last_cerror=samples[-1]["cerror"] if samples else None,first_within5_s=pairs[0]["t"] if pairs else None)
    if samples:result["max_herror"]=max(x["herror"] for x in samples);result["max_cerror"]=max(x["cerror"] for x in samples)
    results.append(result);log("convergence",**result)
    (OUT/(label+".json")).write_text(json.dumps(samples,indent=2))
def route(q):
    inp=focus(q);b=stationary(q);seq=b["seq"];rows=[];start=time.monotonic();shot=False
    try:
        inp.emit("D",True)
        while time.monotonic()-start<7.5:
            inp.focus();s=state(q)
            if s and s["seq"]>seq:
                require(full(q,s) and s["pawn_id"]==b["pawn_id"],"route readiness lost")
                seq=s["seq"];p=s["state"]["position_cm"];v=s["state"]["velocity_cm_s"]
                rows.append(dict(t=time.monotonic()-start,s=s))
                if not shot and 220<p["x"]<450 and p["z"]>110:
                    capture(q,a.backend+"-route-slope");shot=True
                if len(rows)>=4 and all(x["s"]["state"]["position_cm"]["x"]>=1018 and abs(x["s"]["state"]["velocity_cm_s"]["x"])<3 for x in rows[-4:]):
                    capture(q,a.backend+"-route-wall");break
            time.sleep(.035)
    finally:inp.release()
    z=stationary(q)
    (OUT/(a.backend+"-route-samples.json")).write_text(json.dumps(dict(before=b,after=z,samples=rows),indent=2))
    peak=max((x["s"]["state"]["position_cm"]["z"] for x in rows),default=0)
    maxx=max((x["s"]["state"]["position_cm"]["x"] for x in rows),default=0)
    maxy=max((abs(x["s"]["state"]["position_cm"]["y"]) for x in rows),default=0)
    wall=sum(1 for x in rows if x["s"]["state"]["position_cm"]["x"]>=1018 and abs(x["s"]["state"]["velocity_cm_s"]["x"])<3)
    slope=any(230<x["s"]["state"]["position_cm"]["x"]<450 and x["s"]["state"]["position_cm"]["z"]>110 and x["s"]["state"]["grounded"] for x in rows)
    result=dict(label=a.backend+"-host-slope-drop-wall",pass_=slope and peak>=220 and 1018<=maxx<=1020.2 and wall>=3 and maxy<=.1 and z["state"]["grounded"],start_x=b["state"]["position_cm"]["x"],peak_z=peak,max_x=maxx,max_y=maxy,wall_samples=wall,slope=slope,end=z["state"]["position_cm"])
    results.append(result);log("route",**result)

def pdata(s):
    return s.get("state",{}).get("physics2d",{})
def probe_ready(q):
    return wait(q,lambda s:full(q,s) and pdata(s).get("clock_valid") and s["state"]["grounded"],20)
def check_query(s,phase):
    p=pdata(s)
    return bool(p.get("clock_valid") and p["revision"]==phase and p["floor"]["hit"] and p["floor"]["id"]==1
        and not p["positive_clearance"]["hit"] and p["negative_clearance"]["hit"]
        and .10<=p["negative_clearance"]["fraction"]<=.14
        and p["adjacent_handle_current"] and p["adjacent_ray"]["id"]==2
        and (p["removed_ray"]["hit"] and p["removed_ray"]["id"]==9 and p["old_handle_current"] and p["old_floor_current"]
            if phase==1 else not p["removed_ray"]["hit"] and not p["old_handle_current"] and not p["old_floor_current"]))
def qtile(v,p):
    return sorted(v)[int((len(v)-1)*p)] if v else None
def record(label,ok,**kw):
    v=dict(label=label,pass_=bool(ok),**kw);results.append(v);log("probe",**v)
def pair_samples(h,c,seconds,label,shot=False):
    begin=time.monotonic();last=(-1,-1);samples=[];seen=False
    while time.monotonic()-begin<seconds:
        guard();require(h["p"].poll() is None and c["p"].poll() is None,"UE exited during observation")
        hs,cs=state(h),state(c)
        if hs and cs and full(h,hs) and full(c,cs) and pdata(hs).get("clock_valid") and pdata(cs).get("clock_valid"):
            if hs["seq"]>last[0] and cs["seq"]>last[1]:
                last=(hs["seq"],cs["seq"])
                skew=abs((datetime.fromisoformat(hs["utc"].replace("Z","+00:00"))-datetime.fromisoformat(cs["utc"].replace("Z","+00:00"))).total_seconds())
                if skew<=.25:
                    from math import dist
                    hp=peer(cs,hs["player_id"]);cp=peer(hs,cs["player_id"])
                    if hp and cp:
                        def xyz(v):return [v[k] for k in ("x","y","z")]
                        samples.append(dict(t=time.monotonic()-begin,h=hs,c=cs,skew=skew,herror=dist(xyz(hs["state"]["position_cm"]),xyz(hp["position_cm"])),cerror=dist(xyz(cs["state"]["position_cm"]),xyz(cp["position_cm"])),ping_ms=cp.get("ping_ms")))
                        with (OUT/(label+".jsonl")).open("a",encoding="utf-8") as f:f.write(json.dumps(samples[-1])+"\n")
                        if shot and not seen and pdata(hs)["revision"]==2 and hs["state"]["position_cm"]["z"]>95:
                            focus(h);capture(h,a.backend+"-moving-support");seen=True
        time.sleep(.045)
    (OUT/(label+".json")).write_text(json.dumps(samples,indent=2))
    require(len(samples)>=30,"insufficient paired observations")
    return samples
def metrics(rows,label,cap):
    out={}
    for role,key in [("host","h"),("client","c")]:
        r=[x[key] for x in rows]
        p=[pdata(x) for x in r]
        frames=[x["frame_ms"] for x in p]
        queries=[x["query_us"] for x in p]
        stopped=[x["state"]["position_cm"] for x in r if pdata(x)["revision"]==3]
        drift=max((x["z"] for x in stopped),default=0)-min((x["z"] for x in stopped),default=0)
        out[role]=dict(n=len(r),frame_ms=[qtile(frames,k) for k in [.5,.95,.99]],query_us=[qtile(queries,k) for k in [.5,.95,.99]],actual_caps=sorted({x["state"]["physics_frame_cap"] for x in r}),max_y=max(abs(x["state"]["position_cm"]["y"]) for x in r),stopped_z_drift=drift,rollbacks=p[-1]["rollbacks"],matched_corrections=p[-1]["matched_corrections"],max_correction_cm=p[-1]["max_correction_cm"],resim_ticks=p[-1]["resim_ticks"])
    record(label,all(v["actual_caps"]==[cap] and v["max_y"]<=.1 for v in out.values()),cap=cap,roles=out)
    return out
def dyn(s):return s["state"].get("dynamic2d",{})
def ast(s):return s["state"].get("native_ast",{})
def observe(h,c,label,seconds,key=None,driver=None,hold=None,reference=False,shot=None,modifier=None):
    rows=[];last=(-1,-1);inp=focus(driver) if driver else None
    if key:
        require(driver is not None and full(driver,state(driver)),"input not fully ready")
    held=False;captured=False
    try:
        if key:inp.emit(key,True);held=True
        if modifier:inp.emit(modifier,True)
        begin=time.monotonic()
        while time.monotonic()-begin<seconds:
            guard()
            require(all(q["p"].poll() is None for q in (h,c)),"UE exited during probe")
            if inp and held:inp.focus()
            elapsed=time.monotonic()-begin
            if held and elapsed>=(hold if hold is not None else seconds):
                inp.emit(key,False);held=False
                if modifier:inp.emit(modifier,False)
                release_desktop()
                inp=None
            hs,cs=state(h),state(c)
            if hs and cs and (reference or (full(h,hs) and full(c,cs))) and (hs["seq"],cs["seq"])!=last:
                last=hs["seq"],cs["seq"];row=dict(t=elapsed,h=hs,c=cs);rows.append(row)
                with (OUT/(label+".jsonl")).open("a",encoding="utf-8") as f:f.write(json.dumps(row)+"\n")
                if shot and not captured and shot(row) and inp:
                    capture(driver,label+"-during");captured=True
            time.sleep(.025)
    finally:
        if inp:inp.release()
        release_desktop()
    require(bool(rows),"no samples "+label)
    log("observed",label=label,rows=len(rows),first={r:rows[0][r]["state"]["position_cm"] for r in ("h","c")},last={r:rows[-1][r]["state"]["position_cm"] for r in ("h","c")})
    return rows
def take(q,label):
    try:focus(q);capture(q,label)
    finally:release_desktop()
def wait_reference(q):
    return wait(q,lambda s:full(q,s) and dyn(s).get("native_reference") and not dyn(s).get("active"),12)
def background_activation(h,c,label):
    require(full(h,state(h)) and full(c,state(c)),"background activation readiness")
    hwnd=w.target(h["p"].pid)
    require(w.owner(hwnd)==h["p"].pid,"background HWND ownership")
    vk=w.vk("F9")
    scan=u.MapVirtualKeyW(vk,0)
    require(scan>0,"invalid F9 scan")
    old=w.foreground()
    log("background_F9_attempt",pid=h["p"].pid,hwnd=hwnd,foreground=old)
    require(u.PostMessageW(hwnd,0x100,vk,1|(scan<<16)),"owned F9 message failed")
    try:
        time.sleep(.15)
    finally:
        if w.owner(hwnd)==h["p"].pid:
            require(u.PostMessageW(hwnd,0x101,vk,1|(scan<<16)|(1<<30)|(1<<31)),"owned F9 release failed")
    rows=observe(h,c,label,3.0)
    active=any(dyn(r["h"]).get("active") for r in rows)
    log("background_F9_result",actual_activation=active,foreground_before=old,foreground_after=w.foreground())
    return active
def activate_pair(h,c,label):
    if not background_activation(h,c,label+"-background"):
        log("background_input_not_observed",fallback="legacy_foreground_only_now")
        rows=observe(h,c,label,3.0,"F9",h,hold=.12)
        require(any(dyn(r["h"]).get("active") for r in rows),"activation not observed after fallback")
    for q in (h,c):wait(q,lambda s:full(q,s) and dyn(s).get("active"),15)
def native_log(q):
    return (q["root"]/"UE.log").read_text(encoding="utf-8",errors="replace")
def until_log(q,pattern,limit=20):
    end=time.monotonic()+limit
    while time.monotonic()<end:
        guard()
        raw=native_log(q)
        hit=re.findall(pattern,raw)
        if hit:return hit[-1]
        require(q["p"].poll() is None,"UE exited before "+pattern)
        time.sleep(.12)
    raise RuntimeError("log timeout "+pattern)
def post(q,key,seconds=.1,stop=None):
    if key=="SPACE":
        require(q["role"]=="client","jump only client")
        guard(); h=w.target(q["p"].pid);require(w.owner(h)==q["p"].pid,"owned client HWND")
        # Operator explicitly permits foreground client for this changed-risk single jump.
        voice("H zero trzy. Za chwile pojedynczy skok klienta. Pusc klawiature i mysz.")
        time.sleep(2)
        require(idle_ms()>=1800,"operator input active; no jump")
        prev=w.foreground()
        lease.update(active=True,previous=prev,previous_pid=w.owner(prev))
        if w.foreground()!=h:
            u.SetForegroundWindow(h);time.sleep(.15)
        require(w.foreground()==h and w.owner(h)==q["p"].pid,"client foreground unavailable")
        s=state(q);require(s and full(q,s) and s["state"]["grounded"] and s["state"]["pawn_class"].endswith("BP_SirrohCharacter_C") and s["state"]["net_role"]=="ROLE_AutonomousProxy","client actual grounded pawn/role gate")
        raw=native_log(q)
        require("Load map complete /AST_PWGv3/Maps/L_PWGv3_Sandbox" in raw and "H03J_ACTION" in raw,"client live map/controller diagnostic gate")
        require("Game class is 'PWGv3SandboxGameMode'" in native_log(next(v for v in owned if v["role"]=="host")),"host game mode gate")
        # H03J_ACTION originates in APWGv3SandboxController::PostProcessInput; runtime receiver proof, exact class instance additionally checked via native close log.
        x,y,cw,ch=w.rect(h)
        def snap():
            require(w.foreground()==h and w.owner(h)==q["p"].pid,"client foreground changed")
            for px,py in ((cw//4,ch//4),(cw//2,ch//2),(3*cw//4,3*ch//4)):w.point(h,px,py)
            im=ImageGrab.grab(bbox=(x,y,x+cw,y+ch),all_screens=True)
            st=ImageStat.Stat(im.convert("L"));require(st.extrema[0][1]>35 and st.stddev[0]>2,"no visible rendered frame")
            return im,time.time()
        pre,pt=snap();pre.save(OUT/"H03-client-PRE.png");w.pre_down("SPACE")
        guard();require(w.foreground()==h,"client not active at keydown")
        require(idle_ms()>=1000,"operator input active before jump")
        t0=time.monotonic();w.send("SPACE",True);log("foreground_space_down",pid=q["p"].pid,hwnd=h,controller_method="APWGv3SandboxController::PostProcessInput",pawn_class=s["state"]["pawn_class"],grounded=s["state"]["grounded"],position=s["state"]["position_cm"],pre_utc=pt)
        try:
            im,it=snap()
            while time.monotonic()-t0<seconds:time.sleep(.005)
        finally:
            w.send("SPACE",False);log("foreground_space_up",pid=q["p"].pid,hwnd=h,hold_s=time.monotonic()-t0)
        im.save(OUT/"H03-client-INPUT.png")
        time.sleep(.20);po,pot=snap();po.save(OUT/"H03-client-POST.png")
        log("foreground_visual",pre_utc=pt,input_utc=it,post_utc=pot,pid=q["p"].pid,hwnd=h)
        release_desktop()
        return
    hwnd=w.target(q["p"].pid);require(w.owner(hwnd)==q["p"].pid,"owned window")
    vk=w.vk(key);scan=u.MapVirtualKeyW(vk,0)
    fg=w.foreground()
    require(u.PostMessageW(hwnd,0x100,vk,1|(scan<<16)),"background keydown")
    try:
        until=time.monotonic()+seconds
        while time.monotonic()<until:
            if stop and stop(state(q)):break
            require(q["p"].poll() is None,"UE exited while input")
            time.sleep(.04)
    finally:
        if w.owner(hwnd)==q["p"].pid:require(u.PostMessageW(hwnd,0x101,vk,1|(scan<<16)|(1<<30)|(1<<31)),"background keyup")
    log("background_native_key",key=key,foreground_unchanged=w.foreground()==fg)

def ng_clock(s,role,player):
    d=dyn(s)
    if d.get("active") is not True or d.get("authority") is not (role=="host"):return None
    n=d.get("np_global",{})
    roots=[v for v in d.get("actual_roots",[]) if v.get("player_id")==player and v.get("role")== (3 if role=="host" else 2)]
    if len(roots)!=1:return None
    p=roots[0];seed=p.get("np_pending_sync",{})
    if n.get("step_ms")!=16 or not isinstance(n.get("step_real_ms"),(int,float)) or abs(n["step_real_ms"]-1000/60)>.001:return None
    if not all(type(seed.get(k)) is int and seed[k]>0 for k in ("seed_epoch","seed_world_frame","seed_own_id")):return None
    if not all(type(n.get(k)) is int for k in ("pending_local_frame","server_frame_offset","confirmed_local_frame")):return None
    if not all(type(p.get(k)) is int for k in ("mover_last_tick_frame","np_view_frame")):return None
    return {"epoch":seed["seed_epoch"],"seed_frame":seed["seed_world_frame"],"own_id":seed["seed_own_id"],"native_frame":p["mover_last_tick_frame"],"view_frame":p["np_view_frame"],"pending_local_frame":n["pending_local_frame"],"server_frame_offset":n["server_frame_offset"],"confirmed_local_frame":n["confirmed_local_frame"],"step_ms":n["step_ms"],"step_real_ms":n["step_real_ms"]}
def ng_rows(raw,role,player):
    pattern=r"GP020D32_COMMIT player_id=(\d+) role=(\d+) native_frame=(\d+).*?resim=(\d+) x=([-\d.]+) y=([-\d.]+) z=([-\d.]+) vx=([-\d.]+) vz=([-\d.]+).*?seed_epoch=(\d+) seed_frame=(\d+)"
    return {(int(ep),int(f)):(int(n),float(x),float(y),float(z),float(vx),float(vz)) for pl,ro,n,rs,x,y,z,vx,vz,ep,f in re.findall(pattern,raw) if int(ro)==role and int(pl)==player and int(rs)==0 and int(ep)>0 and int(f)>0}
def ng_match(local,authority,epoch,min_frame,sign):
    return sorted(f for ep,f in set(local)&set(authority) if ep==epoch and f>min_frame and local[(ep,f)][0]==authority[(ep,f)][0] and sign*local[(ep,f)][4]>5 and sign*authority[(ep,f)][4]>5)
def ng_deny(raw):
    return [l for l in raw.splitlines() if "native_owner_incarnation" in l or re.search(r"\bstatus(?:=| )43\b",l,re.I)]
def ng_retirement(retired,epoch,host_rows,remote_rows):
    f=int(retired[0])
    return int(retired[2])==1 and any(e==epoch and n>f for e,n in host_rows) and not any(e==epoch and n>=f for e,n in remote_rows)

def ng_peer_position(s,native,guid,own,epoch,role,expected,limit=5.0):
    import math
    if type(guid) is not str or not re.fullmatch(r"[0-9A-Fa-f]{32}",guid):return None
    if type(native) is not int or type(own) is not int or type(epoch) is not int:return None
    matches=[p for p in s["state"].get("peers",[]) if p.get("player_id")==guid]
    roots=[p for p in dyn(s).get("actual_roots",[]) if p.get("player_id")==native and p.get("role")==role]
    if len(matches)!=1 or len(roots)!=1:return None
    p,r=matches[0],roots[0];v=p.get("position_cm",{});seed=r.get("mover_cached_sync",{})
    if p.get("net_role")!={1:"ROLE_SimulatedProxy",3:"ROLE_Authority"}[role]:return None
    if seed.get("seed_epoch")!=epoch or seed.get("seed_own_id")!=own:return None
    if not all(type(v.get(k)) in (float,int) and math.isfinite(v[k]) and type(r.get(k)) in (float,int) and math.isfinite(r[k]) and type(expected.get(k)) in (float,int) and math.isfinite(expected[k]) for k in ("x","y","z")):return None
    if math.dist([v[k] for k in ("x","y","z")],[r[k] for k in ("x","y","z")])>.05:return None
    error=math.dist([v[k] for k in ("x","y","z")],[expected[k] for k in ("x","y","z")])
    return {"actual":v,"expected":expected,"error_cm":error,"guid":guid,"native":native,"own":own,"epoch":epoch,"role":role,"seed_frame":seed.get("seed_world_frame")} if error<=limit else None


def cg_pair(h,c,pidH,pidC):
    # Same actual peer GUID, generation, native role and seed key as both
    # independently observed owned local players. Do not equate GUID to native ID.
    if not h or not c or h.get("role")!="host" or c.get("role")!="client":return None
    if not all(type(q.get("pawn_epoch")) is int and q["pawn_epoch"]>0 and q.get("pawn_id")==q.get("player_id","")+":"+str(q["pawn_epoch"]) for q in (h,c)):return None
    if h["player_id"]==c["player_id"] or pidH==pidC:return None
    hc=ng_clock(h,"host",pidH);cc=ng_clock(c,"client",pidC)
    if not hc or not cc or hc["epoch"]!=cc["epoch"] or hc["own_id"]==cc["own_id"]:return None
    receipts=[]
    for observer in (h,c):
        peers=observer["state"]["peers"];roots=dyn(observer)["actual_roots"]
        if len(peers)!=2 or len(roots)!=2:return None
        for member,native,clock in ((h,pidH,hc),(c,pidC,cc)):
            role=3 if observer is h else (1 if member is h else 2)
            v=[p for p in peers if p.get("player_id")==member["player_id"]]
            root=[r for r in roots if r.get("player_id")==native and r.get("role")==role]
            if len(v)!=1 or len(root)!=1:return None
            p,r=v[0],root[0];seed=r.get("mover_cached_sync",{})
            if p.get("pawn_epoch")!=member["pawn_epoch"] or p.get("net_role")!={1:"ROLE_SimulatedProxy",2:"ROLE_AutonomousProxy",3:"ROLE_Authority"}[role]:return None
            if seed.get("seed_epoch")!=clock["epoch"] or seed.get("seed_own_id")!=clock["own_id"]:return None
            import math
            pos=p.get("position_cm",{})
            if not all(type(pos.get(k)) in (int,float) and math.isfinite(pos[k]) and type(r.get(k)) in (int,float) and math.isfinite(r[k]) for k in ("x","y","z")):return None
            if math.dist([pos[k] for k in ("x","y","z")],[r[k] for k in ("x","y","z")])>.05:return None
            receipts.append({"observer":observer["role"],"native":native,"role":role,"generation":p["pawn_epoch"],"own":seed["seed_own_id"],"epoch":seed["seed_epoch"],"seed_frame":seed.get("seed_world_frame"),"position":pos})
    return receipts

def mp():
    import math,statistics
    from PIL import Image,ImageStat
    h=launch("host",a.attempt)
    cmd(h,"init",world_id=uuid.uuid4().hex)
    c=launch("client",a.attempt)
    wait(h,lambda s:peer(s,c["initial"]["player_id"]) is not None,45)
    cmd(h,"reset",seed=847,x=-440,z=126,scenario="GP010A_Control")
    hs=writer(h,"H-host-preactive");cs=writer(c,"H-client-preactive")
    (OUT/"H-preactive-pair.json").write_text(json.dumps({"host":hs,"client":cs},indent=2))
    for q,s,x in ((h,hs,-440),(c,cs,-240)):
        v=s["state"]
        require(v["capsule_radius_cm"]==30 and v["capsule_half_height_cm"]==86,"actual scaled capsule changed")
        require(abs(v["position_cm"]["x"]-x)<=1 and abs(v["position_cm"]["z"]-126)<=1,"native preactive pose differs")
    t0=time.monotonic()
    post(h,"F9")
    ready=until_log(h,r"J3H_READY player=(\d+) epoch=(\d+) protocol=5",30)
    agree=until_log(c,r"J3H_CLIENT_AGREEMENT epoch=(\d+) player=(\d+) protocol=5",15)
    require(ready==(agree[1],agree[0]),"actual agreement identity")
    finalized=until_log(h,r"J3H_FINALIZED frame=(\d+) epoch=(\d+)",30)
    require(finalized[1]==ready[1] and int(finalized[0])>0,"actual finalized epoch/frame")
    serial=until_log(h,r"J3_SERVER_TRANSFER[^\r\n]*tx=1 serial=(\d+)[^\r\n]*snapshot=1",15)
    until_log(c,r"J3_CUTOVER_PRESENTED serial="+serial+r" tx=1 ",15)
    until_log(h,r"J3_SERVER_CLIENT_INSTALLED player=\d+ tx=1 serial="+serial+r"\b",15)
    hd=until_log(h,r"J3_SERVER_CONTENT tx=1 digest=([0-9a-f]{64})",5)
    cd=until_log(c,r"J3_CLIENT_CONTENT tx=1 digest=([0-9a-f]{64})",5)
    require(hd==cd,"actual tx1 content mismatch")
    raw,packed,envelope=map(int,until_log(h,r"J3_INITIAL_FIELD_PACK tx=1 raw=(\d+) packed=(\d+) envelope=(\d+)",5))
    cp,cr=map(int,until_log(c,r"J3_INITIAL_FIELD_UNPACK tx=1 packed=(\d+) raw=(\d+)",5))
    parts,bs=map(int,until_log(h,r"J3_SERVER_TRANSFER[^\r\n]*tx=1 serial="+serial+r" parts=(\d+) bytes=(\d+) snapshot=1",5))
    require(envelope==1 and raw==cr and packed==cp==bs and 0<packed<raw and parts==(packed+16383)//16384,"actual attached initial packing/transfer mismatch")
    record("R07_PACKED_TX1",True,raw=raw,packed=packed,parts=parts,digest=hd,serial=int(serial),elapsed_s=time.monotonic()-t0,scope="actual pack/unpack, content and ACK; application payload not wire bytes; no encode-only timer")

    archive_re=r"J3H_NP_ARCHIVE loading=(\d+) epoch=(\d+) frame=(\d+) geometry=(\d+) own=(\d+) raw=(\d+) packed=(\d+) codec=(\d+)"
    # Gate real first NP5 save/load on the same exact owner/epoch/frame before
    # taking any gameplay action. Diagnostic observations are not admission.
    def archive_rows(q,loading):
        return [tuple(map(int,m)) for m in re.findall(archive_re,native_log(q)) if int(m[0])==loading]
    archive_pair=None;deadline=time.monotonic()+20
    while time.monotonic()<deadline:
        saves=archive_rows(h,0);loads=archive_rows(c,1)
        valid={m[1:]:m for m in saves if m[1]==int(ready[1]) and m[4]==2 and m[7]==1 and m[5]>0 and m[6]>0}
        archive_pair=next(((valid[m[1:]],m) for m in loads if m[1:] in valid),None)
        if archive_pair:break
        time.sleep(.09)
    (OUT/"H-archive-prealign.json").write_text(json.dumps({"saves":saves,"loads":loads,"matched":archive_pair},indent=2))
    require(archive_pair is not None,"actual NP5 matching host save/client load missing")
    until_log(c,r"J3_NP_DESERIALIZED epoch="+str(archive_pair[1][1])+r" frame=\d+ geometry=\d+ own=2 bytes=\d+",5)
    until_log(c,r"J3_NP_RECEIPT_TX tx=1 frame=\d+",10)
    record("H01_NP5_ARCHIVE",True,matched=archive_pair,host_saves=len(saves),client_loads=len(loads),scope="matching actual save/load and AP receipt; complete alignment separately required")
    until_log(c,r"J3_CUTOVER_NP_ALIGNED tx=1 frame=\d+",20)
    until_log(h,r"J3_AUTHORITY_RECEIPT[^\r\n]*tx=1[^\r\n]*interactive=1",15)
    pidC=int(ready[0]);ep=int(ready[1])
    ids={int(i) for i in re.findall(r"J3_AUTHORITY_RECEIPT player=(\d+) frame=",native_log(h))}
    require(pidC in ids and len(ids)==2,"actual native member identity")
    pidH=next(i for i in ids if i!=pidC)
    sh=wait(h,lambda s:full(h,s) and ng_clock(s,"host",pidH) is not None,10)
    sc=wait(c,lambda s:full(c,s) and ng_clock(s,"client",pidC) is not None,10)
    end=time.monotonic()+8;pair=None
    while time.monotonic()<end:
        sh,sc=state(h),state(c);pair=cg_pair(sh,sc,pidH,pidC)
        if pair:break
        time.sleep(.09)
    (OUT/"H-aligned-pair.json").write_text(json.dumps({"host":sh,"client":sc,"observations":pair},indent=2))
    require(pair,"actual role/generation/seed observations unavailable")
    hc=ng_clock(sh,"host",pidH);cc=ng_clock(sc,"client",pidC)
    require(hc["epoch"]==cc["epoch"]==ep and hc["own_id"]!=cc["own_id"],"native clock/owner mismatch")
    record("H01_AGREEMENT_ALIGN",True,ready=ready,agreement=agree,finalized=finalized,serial=serial,digest=hd,host_player=pidH,client_player=pidC,host_clock=hc,client_clock=cc,elapsed_s=time.monotonic()-t0,scope="native negotiation and matching role/clock evidence; neutral prepublication/NP5 first seed separately reviewed")
    until_log(c,r"J3H_CLIENT_PREDICT epoch="+str(ep)+r" frame=\d+",15)
    ph=until_log(h,r"J3H_HOST_PRESENT frame=(\d+) group=(\d+)",15)
    pc=until_log(c,r"J3H_CLIENT_PRESENT frame=(\d+) group=(\d+)",15)
    require(ph[1]==pc[1],"presentation group mismatch")
    # CP109: H01 initial gate above is admission only, not a repeated test.
    # Skip already observed H02 capture and old blind H03 actions.
    from h03_route import run_route
    run_route(h=h,c=c,pidH=pidH,pidC=pidC,hc=hc,cc=cc,ep=ep,OUT=OUT,
              guard=guard,state=state,full=full,ng_clock=ng_clock,
              native_log=native_log,post=post,record=record)
    require(any(x["label"]=="H03_CP109_CONTACT_OBSERVATIONS" and x["pass_"] for x in results),"H03 actual contact gate failed")
    # H03 completed. Use the already proven H4 close/host-only observer, with fresh same pair.
    end=time.monotonic()+8;pair=None
    while time.monotonic()<end:
        sh,sc=state(h),state(c);pair=cg_pair(sh,sc,pidH,pidC)
        if pair and full(h,sh) and full(c,sc) and ng_clock(sh,"host",pidH)["epoch"]==ep:break
        pair=None;time.sleep(.09)
    if not pair:
        log("LOGOUT_NOT_RUN",reason="fresh exact pair unavailable after H03")
        request_close(c);request_close(h);close(c);close(h)
        return
    # A single real client-only close, after the exact native pair is ready.
    initial=sh; expected=(sh["pid"],sh["player_id"],sh["pawn_id"],sh["pawn_epoch"],sh["ready_epoch"])
    c_initial=sc
    require(h["p"].poll() is None and c["p"].poll() is None,"pair no longer live")
    require("Game class is 'PWGv3SandboxGameMode'" in native_log(h),"host game mode")
    require("Load map complete /AST_PWGv3/Maps/L_PWGv3_Sandbox" in native_log(c),"client map")
    ch=w.target(c["p"].pid);require(w.owner(ch)==c["p"].pid,"client HWND owner")
    log("client_only_close_requested",host_pid=h["p"].pid,client_pid=c["p"].pid,client_hwnd=ch,epoch=ep,host_player=pidH,client_player=pidC,host_pawn=sh["pawn_id"],client_pawn=sc["pawn_id"])
    # Normal WM_CLOSE; no forced kill as logout evidence.
    request_close(c)
    rows=[];last=-1;deadline=time.monotonic()+35
    def capture_host():
        nonlocal last
        st=state(h)
        if st and st["seq"]>last:
            last=st["seq"]
            rows.append(st)
    while c["p"].poll() is None and time.monotonic()<deadline:
        guard()
        if h["p"].poll() is None:capture_host()
        time.sleep(.09)
    require(c["p"].poll() is not None,"client normal close timed out")
    close(c)
    log("client_exit_observed",exit=c["p"].returncode,host_exit=h["p"].poll())
    # Observe the existing host, with fresh bridge states and native output.
    end=time.monotonic()+6
    while h["p"].poll() is None and time.monotonic()<end:
        guard();capture_host();time.sleep(.09)
    native=native_log(h)
    epoch_rows=[l for l in native.splitlines() if "J3H_LOGOUT_CLEANUP_CONFIRMED " in l or "J3H_LOGOUT_CAPTURED " in l]
    require(len(epoch_rows)==2 and all(re.search(r"\bepoch="+str(ep)+r"\b",l) for l in epoch_rows),"same domain epoch not proven")
    flags={name:len(re.findall(pattern,native)) for name,pattern in {
      "capture":r"J3H_LOGOUT_CAPTURED ",
      "cleanup":r"J3H_LOGOUT_CLEANUP_CONFIRMED ",
      "hostonly":r"J3_MEMBERSHIP_HOST_ONLY ",
      "seed_cleared":r"GP020D32_HOSTONLY_SEED_CLEARED ",
      "denial":r"J3H_LOGOUT_DENY "}.items()}
    def one(st):
        d=dyn(st);rs=d.get("actual_roots",[]);members=st["state"].get("peers",[])
        if (st["pid"],st["player_id"],st["pawn_id"],st["pawn_epoch"],st["ready_epoch"])!=expected:return None
        if not d.get("active") or len(rs)!=1 or rs[0].get("player_id")!=pidH or rs[0].get("role")!=3:return None
        if len(members)!=1 or members[0].get("player_id")!=st["player_id"]:return None
        rr=rs[0];pending=rr.get("np_pending_sync")
        if not isinstance(pending,dict) or not all(k in pending for k in ("x","y","z")) or any(k.startswith("seed_") for k in pending):return None
        return st
    accepted=[st for st in rows if one(st)]
    # Only after confirmed seed-free singleton and live host, one background D pulse.
    moved=[];motion=None
    if len(accepted)>=2 and flags["cleanup"]==1 and flags["hostonly"]==1 and flags["denial"]==0 and h["p"].poll() is None:
        b=accepted[-1];x=b["state"]["position_cm"]["x"]
        post(h,"D",.30)
        end=time.monotonic()+2
        while h["p"].poll() is None and time.monotonic()<end:
            guard();capture_host();time.sleep(.09)
        moved=[st for st in rows if st["seq"]>b["seq"] and one(st)]
        motion=max((abs(st["state"]["position_cm"]["x"]-x) for st in moved),default=0)
    accepted=[st for st in rows if one(st)]
    frames=[dyn(st)["actual_roots"][0].get("mover_last_tick_frame") for st in accepted]
    advance=len(set(f for f in frames if isinstance(f,int)))>=2
    verdict=flags["capture"]==flags["cleanup"]==flags["hostonly"]==1 and flags["seed_cleared"]>=1 and flags["denial"]==0 and len(accepted)>=2 and advance and h["p"].poll() is None
    data=dict(initial=initial,client_initial=c_initial,rows=rows,flags=flags,seed_free_singleton_rows=len(accepted),native_frames=frames,host_exit_before_cleanup=h["p"].poll(),client_exit=c["p"].returncode,local_motion_cm=motion)
    (OUT/"logout-observations.json").write_text(json.dumps(data,indent=2))
    record("H4_HOSTONLY_CONTINUITY",verdict,flags=flags,seed_free_singleton_rows=len(accepted),native_frames=frames,host_pid=h["p"].pid,client_pid=c["p"].pid,host_exit=h["p"].poll(),client_exit=c["p"].returncode,local_motion_cm=motion)
    record("H4_NATIVE_MOVE",motion is not None and motion>5,local_motion_cm=motion)
    require(verdict,"HostOnly native continuity not proven")
    require(motion is not None and motion>5,"host native movement not proven")
    close(h)
    record("H03_OWNED_CLOSE",True,scope="normal cleanup after real client-only logout")



guard();protected();require(w.shared_digest(DLL)==a.dll_sha and not w.busy(),"DLL mismatch or UE slot occupied")
class ObservedJob:
    def add(self,p): pass
    def close(self):
        require(all(q["p"].poll() is not None for q in owned),"owned game still running; restoration blocked")
job=ObservedJob();failure=None
try:mp()
except BaseException as e:
    failure=str(e)
    for q in owned:
        try:(OUT/(q["role"]+"-failure-state.json")).write_text(json.dumps(state(q),indent=2))
        except Exception as e2:log("failure_state_unavailable",role=q["role"],error=str(e2))
    log("failure",error=failure,traceback=traceback.format_exc())
finally:
    for q in reversed(owned):
        if "closed" not in q:
            try:close(q)
            except Exception as e:log("close_failure",error=str(e));failure=failure or str(e)
    release_desktop()
    job.close()
    if (R/"resource.stop").exists():
        log("resource_stop_observed")
    else:guard();protected()
    summary=dict(mode=a.mode,commit=a.commit,build=a.dll_sha,results=results,closed=[q.get("closed") for q in owned],production_saves_match=True,protected_files=len(candidate),failure=failure)
    (OUT/"summary.json").write_text(json.dumps(summary,indent=2));log("final",**summary)

if failure:raise SystemExit(2)