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
ap.add_argument("--backend",choices=("C",),required=True)
a=ap.parse_args()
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
    now={str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
    require(len(before)==3 and now==before,"production save drift")
def protected():
    require(all(w.shared_digest(P/k)==v for k,v in candidate.items()),"candidate drift")
def log(kind,**data):
    row=dict(kind=kind,utc=time.time(),**data);events.append(row)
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
    s=wait(q,lambda s:c_ready(q,s) and s["state"]["fixture_ready"] and s["state"]["grounded"],90)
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
    width=920 if a.mode=="mp" else 1280;height=720
    args=[str(EXE),str(P/"AST_V1_18.uproject"),dest,"-game","-UserDir="+str(root),"-PWGv3Harness","-PWGv3Sandbox","-PWGv3Physics2DDynamic","-PWGv3Fix001Diagnostic","-PWGv3D2WriterPilot","-PWGv3ExpectedSavedDir="+str(root/"Saved"),"-PWGv3Run="+a.run,"-PWGv3Role="+role,"-PWGv3Evidence="+str(bridge),"-PWGv3Nonce="+nonce,"-PWGv3Commit="+a.commit,"-PWGv3Build="+a.dll_sha,"-DisablePlugins=LudusAI","-windowed","-ResX="+str(width),"-ResY="+str(height),"-WinX="+("960" if role=="client" else "10"),"-WinY=40","-d3d12","-nosplash","-nosound","-SCCProvider=None","-MULTIHOME=127.0.0.1","-Port=17785","-abslog="+str(root/"UE.log")]
    if role!="client":args+=["-PWGv3D2Pilot"]
    (root/"launch.json").write_text(json.dumps(args,indent=2))
    if not owned:
        voice("GP zero dwadzieścia C. Uruchamiam test fizyki dwa D. Puść klawiaturę i mysz.")
        end=time.monotonic()+25
        while time.monotonic()<end:
            guard()
            if idle_ms()>=1800:break
            time.sleep(.25)
        else:raise RuntimeError("user input active; no launch")
        for key in ["F7","F8","F9","F10","F11","F12","A","D","SPACE","W","S","SHIFT","CTRL","ALT"]:w.pre_down(key)
    with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
    q=dict(p=p,root=root,bridge=bridge,private=private,nonce=nonce,seq=0,attempt=attempt,role=role);owned.append(q);job.add(p)
    log("launch",role=role,pid=p.pid,attempt=attempt)
    q["initial"]=wait(q,lambda s:c_ready(q,s),240)
    require(q["initial"]["state"]["pawn_class"]=="/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C","wrong pawn class")
    return q
def focus(q):
    h=w.target(q["p"].pid);q["h"]=h
    require(w.owner(h)==q["p"].pid,"wrong HWND")
    if w.foreground()!=h:
        u.SetForegroundWindow(h)
        time.sleep(.2)
    if w.foreground()!=h:
        log("FOCUS_NEEDED",pid=q["p"].pid,hwnd=h,role=q["role"]);voice("GP zero dwadzieścia C. Przełącz proszę okno "+q["role"])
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
def close(q):
    if q.get("inp"):q["inp"].release()
    p=q["p"]
    if p.poll() is None:
        w.close(p)
        try:p.wait(35)
        except subprocess.TimeoutExpired:log("forced_stop",pid=p.pid);p.kill();p.wait(10)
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
def observe(h,c,label,seconds,key=None,driver=None,hold=None,reference=False,shot=None):
    rows=[];last=(-1,-1);inp=focus(driver) if driver else None
    if key:
        require(driver is not None and full(driver,state(driver)),"input not fully ready")
    held=False;captured=False
    try:
        if key:inp.emit(key,True);held=True
        begin=time.monotonic()
        while time.monotonic()-begin<seconds:
            guard()
            require(all(q["p"].poll() is None for q in (h,c)),"UE exited during probe")
            if inp:inp.focus()
            elapsed=time.monotonic()-begin
            if held and elapsed>=(hold if hold is not None else seconds):
                inp.emit(key,False);held=False
            hs,cs=state(h),state(c)
            if hs and cs and (reference or (full(h,hs) and full(c,cs))) and (hs["seq"],cs["seq"])!=last:
                last=hs["seq"],cs["seq"];row=dict(t=elapsed,h=hs,c=cs);rows.append(row)
                with (OUT/(label+".jsonl")).open("a",encoding="utf-8") as f:f.write(json.dumps(row)+"\n")
                if shot and not captured and shot(row) and inp:
                    capture(driver,label+"-during");captured=True
            time.sleep(.025)
    finally:
        if inp:inp.release()
    require(bool(rows),"no samples "+label)
    log("observed",label=label,rows=len(rows),first={r:rows[0][r]["state"]["position_cm"] for r in ("h","c")},last={r:rows[-1][r]["state"]["position_cm"] for r in ("h","c")})
    return rows
def take(q,label):
    focus(q);capture(q,label)
def wait_reference(q):
    return wait(q,lambda s:full(q,s) and dyn(s).get("native_reference") and not dyn(s).get("active"),12)
def mp():
    h=launch("host",a.attempt);cmd(h,"init",world_id=uuid.uuid4().hex)
    reset(h,[h],"MP-host-initial",x=-1090)
    log("loopback",endpoints=w.loopback(h["p"].pid,17785))
    c=launch("client",a.attempt)
    wait(h,lambda s:peer(s,c["initial"]["player_id"]) is not None,30)
    reset(h,[h,c],"MP-reset",x=-1090,seed=848)
    for q in (h,c):stationary(q)
    take(h,"before-reverse-impact")
    rows=observe(h,c,"01-reverse-impact",4.0,"F9",h,hold=.12,shot=lambda r:dyn(r["h"]).get("active") and any(o["id"]==25 and abs(o["x"]-r["h"]["state"]["position_cm"]["x"])<160 for o in dyn(r["h"]).get("objects",[])))
    require(any(dyn(r["h"]).get("active") for r in rows),"activation not observed")
    for q in (h,c):wait(q,lambda s:full(q,s) and dyn(s).get("active"),10)
    take(h,"reverse-after-host")
    rows+=observe(h,c,"02-dynamic-settle",3.0)
    # Jump on host's current position with native keyboard. Sample after key-down.
    rows+=observe(h,c,"03-host-jump",3.5,"SPACE",h,hold=.14,shot=lambda r:not r["h"]["state"]["grounded"])
    take(h,"host-after-jump")
    # Representative client normal input and correction under shared dynamic world.
    rows+=observe(h,c,"04-client-move",1.3,"D",c,hold=.55)
    rows+=observe(h,c,"05-dynamic-final",4.0)
    take(c,"client-final-dynamic")
    samples=[r for r in rows if dyn(r["h"]).get("active") and dyn(r["c"]).get("active")]
    for role in ("h","c"):
        ss=[r[role]["state"] for r in samples]
        record("dynamic-plane-"+role,bool(ss) and all(abs(s["position_cm"]["y"])<=.1 for s in ss),max_y=max(abs(s["position_cm"]["y"]) for s in ss))
    # Explicitly destroy the only dynamic world before native reference. No
    # native pendulum bodies exist during the solver test; no dual authority.
    press(h,"F11")
    for q in (h,c):wait_reference(q)
    reset(h,[h,c],"native-reset",x=-1090,seed=849)
    for q in (h,c):wait_reference(q)
    # Actual native POIPendulum actor and its real payload/constraints.
    observe(h,c,"06-native-pendulum",5.2,"F12",h,hold=.12,reference=True,shot=lambda r:"native_pendulum" in r["h"]["state"] and r["h"]["state"]["native_pendulum"].get("rod_sim"))
    take(c,"native-pendulum-client")
    # Distinct native physical-animation profile; not a planar solver pass.
    before={q["role"]:ast(state(q)) for q in (h,c)}
    log("native_profiles_before",profiles=before)
    for q in (h,c):
        if ast(state(q)).get("applied_profile")!="PhysicalAnimation":
            press(q,"F7")
    observe(h,c,"07-native-active-profile",3.0,reference=True)
    take(h,"native-active-profile")
    # Approach the real swinging payload with the existing pawn and D action.
    observe(h,c,"08-native-active-contact",4.0,"D",c,hold=1.55,reference=True,shot=lambda r:abs(r["c"]["state"]["position_cm"]["x"]+620)<150)
    take(c,"native-active-after")
    # Revert only if profile is actually selected; don't force native states.
    for q in (h,c):
        s=state(q)
        if s and full(q,s) and ast(s).get("default_profile")=="PhysicalAnimation":press(q,"F7")
    observe(h,c,"09-native-pre-ragdoll",2.0,reference=True)
    # Native IA_TriggerRagdoll must be bound and mapped; never invent input.
    ss=state(h);keys=ast(ss).get("ragdoll_keys",[])
    if keys and full(h,ss):
        key=keys[0]
        if len(key)==1:key=key.upper()
        try:w.vk(key)
        except RuntimeError:log("ragdoll_unmapped",keys=keys)
        else:
            log("native_ragdoll_input",key=key)
            observe(h,c,"10-native-ragdoll",12.0,key,h,hold=.14,reference=True,shot=lambda r:r["h"]["state"]["movement_state"].lower()=="ragdoll" or ast(r["h"]).get("applied_profile")=="Ragdoll")
            take(h,"native-ragdoll-after")
            ss=state(h)
            if ss and full(h,ss) and ss["state"]["grounded"]:
                observe(h,c,"11-native-recovery",1.8,"D",h,hold=.4,reference=True)
    else:log("ragdoll_unavailable",keys=keys)
    close(c);close(h)
guard();protected();require(w.shared_digest(DLL)==a.dll_sha and not w.busy(),"DLL mismatch or UE slot occupied")
job=OwnedJob();failure=None
try:mp()
except BaseException as e:failure=str(e);log("failure",error=failure,traceback=traceback.format_exc())
finally:
    for q in reversed(owned):
        if "closed" not in q:
            try:close(q)
            except Exception as e:log("close_failure",error=str(e));failure=failure or str(e)
    job.close()
    guard();protected()
    summary=dict(mode=a.mode,commit=a.commit,build=a.dll_sha,results=results,closed=[q.get("closed") for q in owned],production_saves_match=True,protected_files=len(candidate),failure=failure)
    (OUT/"summary.json").write_text(json.dumps(summary,indent=2));log("final",**summary)
    if owned:voice("GP zero dwadzieścia C. Zwolniłem pulpit. Możesz korzystać z komputera.")
if failure:raise SystemExit(2)
