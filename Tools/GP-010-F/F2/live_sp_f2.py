"""F2 physical SP ephemeral HUD pilot. Reuses pinned B Win/Input and D2 share-delete oracle.
No direct reset/Save/Load calls, no B2 approval, no foreign foreground activation.
"""
import argparse, ctypes as C, ctypes.wintypes as W, os, msvcrt, json, time, subprocess, hashlib, uuid, traceback, re
from pathlib import Path
from datetime import datetime, timezone
from win import Windows, OwnedJob
from core import Input, require
ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--engine",type=Path,required=True)
ap.add_argument("--run",required=True)
ap.add_argument("--commit",required=True)
ap.add_argument("--dll-sha",required=True)
ap.add_argument("--attempt",type=int,required=True)
ap.add_argument("--diagnose-input",action="store_true")
ap.add_argument("--rollback-only",action="store_true")
a=ap.parse_args()
require(re.fullmatch(r"[A-Za-z0-9_-]{1,80}",a.run) and 1<=a.attempt<=99,"bad run/attempt")
P=a.project.absolute()
R=P/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run/"GP-010-F"
root=R.parent/"GP-010-B"/"roles"/"standalone"/str(a.attempt)
EXE=a.engine/"Engine"/"Binaries"/"Win64"/"UnrealEditor.exe"
MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
DLL=P/"Plugins"/"AST_PWGv3"/"Binaries"/"Win64"/"UnrealEditor-AST_PWGv3.dll"
w=Windows();u=w.u
before={x["path"]:x["sha256"].lower() for x in json.loads((R/"production-before.json").read_text(encoding="utf-8-sig"))}
def hashes():
    return {str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
last_guard=0
def guard(force=False):
    global last_guard
    if force or time.monotonic()-last_guard>.5:
        require(len(before)==3 and hashes()==before,"production save drift")
        last_guard=time.monotonic()
guard(True)
require(w.shared_digest(DLL)==a.dll_sha and not w.busy(),"DLL mismatch or UE slot occupied")
ev=R/"preprobes"/("standalone-"+str(a.attempt));v=json.loads((ev/"verified.json").read_text())
require(v["exit"]==0 and v["dll_sha"]==a.dll_sha and Path(v["root"])==root,"preprobe mismatch")
require(w.shared_digest(ev/"probe-synthetic.sav")==v["sha256"],"probe hash mismatch")
for q in (root,*root.parents):require(not q.lstat().st_file_attributes&1024,"reparse")
require(not (root/"bridge").exists() and not (root/"Saved"/"PWGv3Persistence").exists(),"not fresh")
require(not list((root/"Saved"/"SaveGames").glob("*.sav")),"unexpected role save")
out=R/("sp-ephemeral-"+str(a.attempt));out.mkdir(exist_ok=False)
bridge=root/"bridge";bridge.mkdir()
nonce=uuid.uuid4().hex;events=[]
def log(kind,**data):
    row=dict(kind=kind,utc=time.time(),t=time.monotonic(),**data);events.append(row)
    with (out/"events.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(row)+"\n")
    print(kind,json.dumps(data,ensure_ascii=True),flush=True)
k=C.WinDLL("kernel32",use_last_error=True)
k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE]
k.CreateFileW.restype=W.HANDLE
k.CloseHandle.argtypes=[W.HANDLE];k.CloseHandle.restype=W.BOOL
def read_shared(path):
    h=k.CreateFileW(str(path),0x80000000,7,None,3,0x08000000,None)
    if h==C.c_void_p(-1).value:raise OSError(C.get_last_error(),"CreateFileW")
    try:fd=msvcrt.open_osfhandle(h,os.O_RDONLY|os.O_BINARY)
    except BaseException:k.CloseHandle(h);raise
    with os.fdopen(fd,"rb") as f:return json.loads(f.read())
class LastInput(C.Structure):
    _fields_=[("cbSize",W.UINT),("dwTime",W.DWORD)]
def idle_ms():
    li=LastInput(C.sizeof(LastInput),0)
    require(u.GetLastInputInfo(C.byref(li)),"GetLastInputInfo")
    return (k.GetTickCount()-li.dwTime)&0xffffffff
def voice():
    s="""Add-Type -AssemblyName System.Speech; $s=New-Object System.Speech.Synthesis.SpeechSynthesizer; try{$v=$s.GetInstalledVoices()|Where-Object{$_.Enabled -and $_.VoiceInfo.Culture.Name -eq 'pl-PL'}|Sort-Object -Property @{Expression={$_.VoiceInfo.Name -notlike '*Paulina*'}}|Select-Object -First 1;if(!$v){throw 'No Polish voice'};$s.SelectVoice($v.VoiceInfo.Name);$s.Speak('Zadanie F dwa. Teraz uruchamiam test Unreal. Puść klawiaturę i mysz.');Write-Output 'VOICE_COMPLETED'}finally{$s.Dispose()}"""
    q=subprocess.run(["powershell","-NoProfile","-NonInteractive","-WindowStyle","Hidden","-Command",s],capture_output=True,text=True,timeout=30)
    require(q.returncode==0 and "VOICE_COMPLETED" in q.stdout,"voice failed")
    log("desktop_request",voice_completed=True)
    end=time.monotonic()+25
    while time.monotonic()<end:
        guard()
        if idle_ms()>=1800:break
        time.sleep(.25)
    else:raise RuntimeError("user input still active; launch not attempted")
    for key in ["F8","A","D","W","S","SPACE","MOUSE_LEFT","MOUSE_RIGHT","CTRL","SHIFT","ALT"]:w.pre_down(key)
def pos(s):return s["state"]["position_cm"]
def blocks(s):
    return sorted(tuple(b["position_cm"][k] for k in ("x","y","z"))+tuple(b["scale"][k] for k in ("x","y","z")) for b in s["state"]["fixture_blocks"])
def panel(s):return s["state"]["panel"]
def state():
    try:s=read_shared(bridge/"state.json")
    except (OSError,ValueError):return None
    require(all(s.get(key)==val for key,val in dict(pid=p.pid,nonce=nonce,role="standalone",run_id=a.run,commit=a.commit,build_id=a.dll_sha,map=MAP).items()),"bridge identity mismatch")
    try:age=(datetime.now(timezone.utc)-datetime.fromisoformat(s["utc"].replace("Z","+00:00"))).total_seconds()
    except ValueError:return None
    return s if -.5<=age<=2 else None
def wait(predicate,seconds=15):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        guard();require(p.poll() is None,"UE exited")
        s=state()
        if s and predicate(s):return s
        time.sleep(.09)
    raise RuntimeError("observation timeout")
def ready(s):
    return s.get("phase")=="gameplay" and s["possessed"] and s["input_enabled"] and s["state"]["physical_probe"] and s["state"]["fixture_ready"]
def save_state(label,s):
    (out/(label+".json")).write_text(json.dumps(s,indent=2))
    return s
def capture(label):
    inp.focus()
    from PIL import ImageGrab
    rect=w.rect(h)
    x,y,cw,ch=rect
    # Maximize may leave a 1px DWM edge or taskbar overlay. Crop only
    # actual verified client interior, retain exact screen coordinates.
    # Try a bounded trim of OS frame/taskbar edges, retaining the panel.
    for left,top,right,bottom in [(12,12,12,12),(12,12,24,64),(16,16,40,80)]:
        pts=[(left,top),(cw-right-1,top),(left,ch-bottom-1),(cw-right-1,ch-bottom-1),(cw//2,ch//2)]
        try:
            for a,b in pts:w.point(h,a,b)
        except RuntimeError:
            continue
        break
    else:
        # Capture failure is not permission to send unsafe input. Individual
        # input coordinates still have their full PID/HWND/foreground guards.
        inp.focus()
        log("capture_failure",label=label,reason="no verified unobstructed client crop")
        return False
    bbox=(x+left,y+top,x+cw-right,y+ch-bottom)
    im=ImageGrab.grab(bbox=bbox,all_screens=True)
    inp.focus()
    require(w.rect(h)==rect,"capture geometry changed")
    for a,b in pts:w.point(h,a,b)
    dest=out/(label+".png")
    require(not dest.exists(),"capture exists")
    im.save(dest)
    log("capture",label=label,pid=p.pid,hwnd=h,rect=rect,bbox=bbox,method="guarded interior desktop crop")
def toggle(want,label):
    old=wait(lambda s:s["state"]["panel_open"]!=want)
    inp.hold(["F8"],.07)
    s=wait(lambda s:s["state"]["panel_open"]==want and (want or ready(s)))
    save_state(label,s);capture(label)
    require(s["input_enabled"]!=want,"panel input gate mismatch")
    if want:
        require(not (bridge/"input-ready.json").exists(),"stale full-ready")
    log("panel",open=want,epoch=s["ready_epoch"],input_enabled=s["input_enabled"])
    return s
def click(key,x,y,label,pred=lambda s:True,screen=True):
    old=wait(lambda s:s["state"]["panel_open"])
    seq=panel(old)["click_sequence"]
    _,_,cw,ch=w.rect(h);scale=min(1.,cw/500.,ch/700.)
    inp.focus();w.move(h,round(x*scale),round(y*scale));time.sleep(.12)
    inp.hold(["MOUSE_LEFT"],.07)
    s=wait(lambda s:s["state"]["panel_open"] and panel(s)["click_sequence"]>seq and panel(s)["last_click"]==key and pred(s),seconds=30)
    save_state(label,s)
    if screen:capture(label)
    log("click",label=label,key=key,sequence=panel(s)["click_sequence"],status=panel(s)["status"],seed=s["seed"],scenario=s["scenario"],epoch=s["ready_epoch"],pawn_epoch=s["pawn_epoch"])
    return s
def grounded_ready(s):
    return ready(s) and s["state"]["grounded"]
def probe_move(label,key,duration=2.5):
    b=wait(grounded_ready);save_state(label+"-before",b)
    samples=[];last_seq=b["seq"]
    # Do not involve ReMCP or remote polling between down/up. Capture
    # every new locally published sample during actual wall-clock hold.
    started=time.monotonic()
    try:
        inp.emit(key,True)
        down=time.monotonic()
        while time.monotonic()-down<duration:
            inp.focus()
            q=state()
            if q and q["seq"]>last_seq:
                samples.append({"t":time.monotonic()-down,"key_down":True,"sample":q})
                last_seq=q["seq"]
            time.sleep(.025)
        inp.emit(key,False)
        released=time.monotonic()
    finally:inp.release()
    end=time.monotonic()+.8
    while time.monotonic()<end:
        inp.focus()
        q=state()
        if q and q["seq"]>last_seq:
            samples.append({"t":time.monotonic()-down,"key_down":False,"sample":q});last_seq=q["seq"]
        time.sleep(.025)
    z=wait(lambda s:grounded_ready(s) and s["seq"]>b["seq"]);save_state(label+"-after",z)
    samples.append({"t":time.monotonic()-down,"key_down":False,"sample":z})
    (out/(label+"-samples.json")).write_text(json.dumps(samples,indent=2))
    capture(label)
    during=[x for x in samples if x["key_down"]]
    require(len(during)>=8,"insufficient distinct input-period samples")
    dx=max(abs(pos(x["sample"])["x"]-pos(b)["x"]) for x in samples)
    dy=max(abs(pos(x["sample"])["y"]) for x in samples)
    log("movement_probe",label=label,key=key,dx=dx,y_max=dy,hold_s=released-down,samples=len(during),
        clearance_before=b["state"].get("capsule_clearance_100cm_lift2cm"),
        before=pos(b),after=pos(z),pawn_epoch=z["pawn_epoch"],ready_epoch=z["ready_epoch"],observed=dx>10 and dy<=1)
    return dx>10 and dy<=1
def move(label):
    if not probe_move(label+"-d","D"):
        require(probe_move(label+"-a","A"),"no observed X/Z gameplay either direction")
    log("actual_move",label=label)
def reset(label,expected_count):
    b=wait(lambda s:s["state"]["panel_open"])
    save_state(label+"-before",b)
    s=click("Reset",90,272,label,lambda s:s["ready_epoch"]==b["ready_epoch"]+1 and s["state"]["fixture_ready"])
    require(s["seed"]==panel(s)["seed"] and s["scenario"]==panel(s)["scenario"],"effective draft mismatch")
    require(s["pawn_epoch"]==b["pawn_epoch"]+1 and s["player_id"]==b["player_id"] and s["possessed"],"possession/epoch mismatch")
    require(s["state"]["fixture_count"]==expected_count and len(blocks(s))==expected_count and all(z["active"] and z["usable_mesh"] for z in s["state"]["fixture_blocks"]),"fixture observation mismatch")
    require(s["state"]["fixture_handler_count"]==s["state"]["fixture_timer_count"]==0,"F resource growth")
    require(abs(pos(s)["x"]-panel(s)["start_x"])<=1 and abs(pos(s)["y"])<=1,"actual start X/Y")
    require(not set(z["actor"] for z in b["state"]["fixture_blocks"])&set(z["actor"] for z in s["state"]["fixture_blocks"]),"old fixture actors retained")
    require(not (root/"Saved"/"PWGv3Persistence").exists(),"ephemeral namespace created")
    toggle(False,label+"-closed");move(label+"-gameplay");toggle(True,label+"-reopen")
    return s
def rollback_check(second):
    # Real blocked capsule: the climb overlay contains a low block near
    # X=-435. At X=-410 and Z=115 the capsule intersects it.
    if panel(wait(lambda s:s["state"]["panel_open"]))["start_z"]==165:
        click("ZMinus",390,162,"rollback-z",lambda s:panel(s)["start_z"]==115)
    for i in range(10):
        click("XPlus",450,140,"rollback-x-"+str(i+1),lambda s,i=i:panel(s)["start_x"]==-910+50*(i+1),screen=False)
    b=wait(lambda s:s["state"]["panel_open"] and s["state"]["fixture_ready"] and s["state"]["grounded"])
    save_state("rollback-before",b)
    bad=click("Reset",90,272,"rollback-failure",lambda s:not s["state"]["fixture_ready"] and "APPLY_FAILED" in panel(s)["status"])
    require(bad["ready_epoch"]==b["ready_epoch"] and blocks(bad)==blocks(b),"failed reset did not restore old geometry/epoch")
    require(bad["possessed"] and bad["player_id"]==b["player_id"] and all(abs(pos(bad)[ax]-pos(b)[ax])<=1 for ax in ("x","y","z")),"rollback did not restore player")
    require(not (bridge/"input-ready.json").exists(),"rollback left stale readiness")
    for i in range(10):
        click("XMinus",390,140,"recover-x-"+str(i+1),lambda s,i=i:panel(s)["start_x"]==-410-50*(i+1),screen=False)
    recovery=reset("rollback-recovery",4)
    require(blocks(recovery)==blocks(second),"recovery geometry mismatch")
    toggle(False,"final-gameplay")
p=None;job=OwnedJob();inp=None;h=None;failure=None
try:
    work=W.RECT();require(u.SystemParametersInfoW(48,0,C.byref(work),0),"work area")
    width=work.right-work.left;height=work.bottom-work.top
    require(width>=800 and height>=600,"unsupported screen")
    args=[str(EXE),str(P/"AST_V1_18.uproject"),MAP,"-game","-UserDir="+str(root),
        "-PWGv3Harness","-PWGv3Sandbox","-PWGv3F2CollisionProbe","-PWGv3ExpectedSavedDir="+str(root/"Saved"),
        "-PWGv3Run="+a.run,"-PWGv3Role=standalone","-PWGv3Evidence="+str(bridge),"-PWGv3Nonce="+nonce,
        "-PWGv3Commit="+a.commit,"-PWGv3Build="+a.dll_sha,"-PWGv3Seed=847","-PWGv3Scenario=GP010A_Control",
        "-DisablePlugins=LudusAI","-windowed","-ResX="+str(width-32),"-ResY="+str(height-64),
        "-WinX="+str(work.left+8),"-WinY="+str(work.top+8),"-d3d12","-nosplash","-nosound","-SCCProvider=None",
        "-MULTIHOME=127.0.0.1","-abslog="+str(root/"UE.log")]
    (root/"launch.json").write_text(json.dumps(args,indent=2))
    from PIL import ImageGrab # preflight dependency before requesting desktop
    voice()
    with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
    job.add(p);log("launch",pid=p.pid,mode="ephemeral",pilot=False,work_area=[work.left,work.top,work.right,work.bottom])
    s=wait(ready,240);save_state("automatic-start",s)
    require(s["seed"]==847 and s["scenario"]=="GP010A_Control" and not s["state"]["persistence_enabled"],"automatic startup mismatch")
    require(s["state"]["fixture_count"]==2,"initial overlay count")
    # A process, a visible HWND, a progressing world and a rendered
    # nonblack client image are separate observations. Wait for the first
    # three to stabilize before activation, and require the fourth before
    # any physical test input. Do not treat bridge readiness as a frame.
    u.IsIconic.argtypes=[W.HWND];u.IsIconic.restype=W.BOOL
    u.IsHungAppWindow.argtypes=[W.HWND];u.IsHungAppWindow.restype=W.BOOL
    dwm=C.WinDLL("dwmapi")
    dwm.DwmGetWindowAttribute.argtypes=[W.HWND,W.DWORD,W.LPVOID,W.DWORD]
    dwm.DwmGetWindowAttribute.restype=C.c_long
    def eligible():
        hs=w.windows(p.pid)
        if len(hs)!=1:return None
        hh=hs[0]
        if w.owner(hh)!=p.pid or u.IsIconic(hh) or u.IsHungAppWindow(hh):return None
        cloak=W.DWORD()
        if dwm.DwmGetWindowAttribute(hh,14,C.byref(cloak),C.sizeof(cloak))==0 and cloak.value:return None
        try:x,y,cw,ch=w.rect(hh)
        except RuntimeError:return None
        if cw<800 or ch<600:return None
        if x+cw<=work.left or x>=work.right or y+ch<=work.top or y>=work.bottom:return None
        return hh
    def rendered(hh):
        # Read only a verified unobstructed central region of our own HWND.
        from PIL import ImageStat
        x,y,cw,ch=w.rect(hh)
        l,t,r,b=cw//4,ch//4,3*cw//4,3*ch//4
        try:
            for px,py in [(l,t),(r-1,t),(l,b-1),(r-1,b-1),(cw//2,ch//2)]:w.point(hh,px,py)
        except RuntimeError:return False
        im=ImageGrab.grab(bbox=(x+l,y+t,x+r,y+b),all_screens=True).convert("L")
        try:
            for px,py in [(l,t),(r-1,t),(l,b-1),(r-1,b-1),(cw//2,ch//2)]:w.point(hh,px,py)
        except RuntimeError:return False
        st=ImageStat.Stat(im)
        return st.extrema[0][1]>35 and st.stddev[0]>2.0
    end=time.monotonic()+120;stable=None;since=0;last_seq=-1;progress=0
    while time.monotonic()<end:
        guard();require(p.poll() is None,"UE exited during window readiness")
        hh=eligible();ss=state()
        if hh and ss and ready(ss):
            if hh!=stable:stable=hh;since=time.monotonic();last_seq=-1;progress=0
            if ss["seq"]>last_seq:progress+=1;last_seq=ss["seq"]
            if time.monotonic()-since>=12 and progress>=6:
                h=hh;break
        else:stable=None;progress=0
        time.sleep(.25)
    require(h is not None and w.owner(h)==p.pid,"no stable responsive game HWND")
    log("window_ready",pid=p.pid,hwnd=h,rect=w.rect(h),world_samples=progress,rendered_visible=rendered(h))
    # The user has supplied actual foreground activation in prior attempts.
    # Do not claim or attempt automatic activation in this SP run.
    log("foreground_observation",already_foreground=w.foreground()==h,activation_source="external_or_os_not_attributed")
    if w.foreground()!=h:
        log("focus_request",pid=p.pid,hwnd=h,title="AST_V1_18 (64-bit Development PCD3D_SM6)")
        phrase="Zadanie F dwa. Okno Unreal jest gotowe technicznie. Gdy zobaczysz faktyczną grę, kliknij jej okno i puść mysz oraz klawiaturę."
        script="""Add-Type -AssemblyName System.Speech; $s=New-Object System.Speech.Synthesis.SpeechSynthesizer; try{$v=$s.GetInstalledVoices()|Where-Object{$_.Enabled -and $_.VoiceInfo.Culture.Name -eq 'pl-PL'}|Sort-Object -Property @{Expression={$_.VoiceInfo.Name -notlike '*Paulina*'}}|Select-Object -First 1;if(!$v){throw 'No Polish voice'};$s.SelectVoice($v.VoiceInfo.Name);$s.Speak('"""+phrase+"""');Write-Output 'VOICE_COMPLETED'}finally{$s.Dispose()}"""
        q=subprocess.run(["powershell","-NoProfile","-NonInteractive","-WindowStyle","Hidden","-Command",script],capture_output=True,text=True,timeout=30)
        require(q.returncode==0 and "VOICE_COMPLETED" in q.stdout,"focus notice failed")
        end=time.monotonic()+90
        while time.monotonic()<end:
            guard();require(p.poll() is None and w.owner(h)==p.pid,"owned window lost")
            if w.foreground()==h and idle_ms()>=1500:break
            time.sleep(.15)
    require(w.foreground()==h and w.owner(h)==p.pid and idle_ms()>=1500,"owned window not foreground/idle; no input")
    u.ShowWindow(h,3)
    time.sleep(.5)
    require(w.foreground()==h and w.owner(h)==p.pid and u.IsZoomed(h),"SP maximize/focus failed")
    # Wait for actual nonblack pixels after maximize, not merely an HWND.
    end=time.monotonic()+90
    while time.monotonic()<end:
        guard();require(p.poll() is None and w.owner(h)==p.pid,"owned window lost")
        if w.foreground()==h and eligible()==h and rendered(h) and idle_ms()>=1500:break
        time.sleep(.5)
    else:raise RuntimeError("actual visible game frame/focus not confirmed; no input")
    log("window",pid=p.pid,hwnd=h,rect=w.rect(h),dpi=u.GetDpiForWindow(h),maximized=True,rendered_visible=True)
    inp=Input(w,p,h,lambda e:log("input_event",event=e),guard)
    capture("initial-gameplay")
    if a.rollback_only:
        toggle(True,"rollback-setup-panel")
        click("SeedPlus",397,96,"rollback-seed",lambda s:panel(s)["seed"]==848)
        click("XPlus",450,140,"rollback-start-x",lambda s:panel(s)["start_x"]==-910)
        click("Scenario",440,118,"rollback-scenario",lambda s:panel(s)["scenario"]=="GP010F_Climb")
        second=reset("rollback-setup-climb",4)
        rollback_check(second)
    elif a.diagnose_input:
        # Explicit settled interval after actual frame and possession.
        time.sleep(3)
        b1=probe_move("baseline-d","D")
        b2=probe_move("baseline-a","A")
        toggle(True,"plain-open");toggle(False,"plain-close")
        p1=probe_move("after-panel-d","D")
        p2=probe_move("after-panel-a","A")
        toggle(True,"reset-panel")
        click("SeedPlus",397,96,"diagnostic-seed",lambda s:panel(s)["seed"]==848)
        old=wait(lambda s:s["state"]["panel_open"] and s["state"]["fixture_ready"])
        rst=click("Reset",90,272,"diagnostic-reset",lambda s:s["ready_epoch"]==old["ready_epoch"]+1 and s["state"]["fixture_ready"])
        require(rst["pawn_epoch"]==old["pawn_epoch"]+1 and rst["seed"]==848,"diagnostic reset")
        toggle(False,"reset-close")
        r1=probe_move("after-reset-d","D")
        r2=probe_move("after-reset-a","A")
        toggle(True,"changed-position-panel")
        click("XPlus",450,140,"changed-start-x",lambda s:panel(s)["start_x"]==-910)
        click("ZPlus",450,162,"changed-start-z",lambda s:panel(s)["start_z"]==165)
        old=wait(lambda s:s["state"]["panel_open"] and s["state"]["fixture_ready"])
        click("Reset",90,272,"changed-position-reset",lambda s:s["ready_epoch"]==old["ready_epoch"]+1 and s["state"]["fixture_ready"])
        toggle(False,"changed-position-close")
        x1=probe_move("changed-position-d","D")
        x2=probe_move("changed-position-a","A")
        log("movement_differential",baseline=[b1,b2],after_panel=[p1,p2],after_reset=[r1,r2],changed_start=[x1,x2])
        require((b1 or b2) and (p1 or p2) and (r1 or r2) and (x1 or x2),"physical movement differential failed")
    else:
        time.sleep(3)
        require(probe_move("baseline-d","D") and probe_move("baseline-a","A"),"initial physical input failed")
        toggle(True,"plain-open");toggle(False,"plain-close")
        require(probe_move("after-panel-d","D") and probe_move("after-panel-a","A"),"plain close physical input failed")
        toggle(True,"panel-open")
        click("Save",240,272,"ephemeral-save-denied",lambda s:"DISABLED" in panel(s)["status"])
        click("Load",402,272,"ephemeral-load-denied",lambda s:"DISABLED" in panel(s)["status"])
        click("Mode",442,250,"desired-persistence",lambda s:panel(s)["desired_persistence"] and not s["state"]["persistence_enabled"])
        click("Mode",442,250,"desired-ephemeral",lambda s:not panel(s)["desired_persistence"])
        click("SeedPlus",397,96,"seed-848",lambda s:panel(s)["seed"]==848)
        click("XPlus",450,140,"start-x",lambda s:panel(s)["start_x"]==-910)
        click("ZPlus",450,162,"start-z",lambda s:panel(s)["start_z"]==165)
        click("DepthPlus",450,184,"depth",lambda s:panel(s)["depth"]==100)
        click("Profile",440,206,"profile",lambda s:panel(s)["profile"]==1)
        first=reset("control-1",2);require(blocks(first)!=blocks(s),"seed did not change actual geometry")
        for i in (2,3):require(blocks(reset("control-"+str(i),2))==blocks(first),"nondeterministic control geometry")
        click("Scenario",440,118,"scenario-climb",lambda s:panel(s)["scenario"]=="GP010F_Climb")
        second=reset("climb-1",4);require(blocks(first)!=blocks(second),"scenario did not change geometry")
        for i in (2,3):require(blocks(reset("climb-"+str(i),4))==blocks(second),"nondeterministic climb geometry")
        rollback_check(second)
except BaseException as e:
    failure=str(e);log("failure",error=failure,traceback=traceback.format_exc())
finally:
    if inp:
        try:inp.release()
        except Exception as e:log("release_failure",error=str(e))
    if p and p.poll() is None:
        w.close(p)
        try:p.wait(35)
        except subprocess.TimeoutExpired:log("forced_stop",pid=p.pid);p.kill();p.wait(10)
    job.close()
    guard(True)
    summary=dict(failure=failure,commit=a.commit,build=a.dll_sha,production_saves_match=hashes()==before,
        pid=p.pid if p else None,exit=p.returncode if p else None,held=inp.held if inp else [],
        ready_remains=(bridge/"input-ready.json").exists(),c_ready_remains=(bridge/"c-input-ready.json").exists(),
        role_saves=[str(x) for x in (root/"Saved"/"SaveGames").glob("*.sav")],
        persistence_namespace=(root/"Saved"/"PWGv3Persistence").exists(),events=len(events))
    (out/"summary.json").write_text(json.dumps(summary,indent=2));log("final",**summary)
if failure:raise SystemExit(2)
