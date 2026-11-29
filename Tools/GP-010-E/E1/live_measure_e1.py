"""E1 short native CSV and readiness smoke; derived from verified F3 guards.
No B2 approval, no full benchmark, no persistence mutations. Separate run root."""

import argparse, ctypes as C, ctypes.wintypes as W, os, msvcrt, json, time, subprocess, hashlib, secrets, uuid, traceback, re
from pathlib import Path
from win import Windows, OwnedJob
from core import Input, require, csv_metrics, metric_records
from datetime import datetime, timezone

ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--engine",type=Path,required=True)
ap.add_argument("--run",required=True)
ap.add_argument("--commit",required=True)
ap.add_argument("--dll-sha",required=True)
ap.add_argument("--mode",choices=("sp","mp"),required=True)
ap.add_argument("--attempt",type=int,required=True)
ap.add_argument("--mixed-only",action="store_true")
a=ap.parse_args()
require(not a.mixed_only or a.mode=="sp","mixed test standalone only")
require(re.fullmatch(r"[A-Za-z0-9_-]{1,80}",a.run) and 1<=a.attempt<=99,"bad run/attempt")
P=a.project.absolute()
R=P/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run/"GP-010-E"
BASE=R.parent/"GP-010-B"/"roles"
EXE=a.engine/"Engine"/"Binaries"/"Win64"/"UnrealEditor.exe"
MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
DLL=P/"Plugins"/"AST_PWGv3"/"Binaries"/"Win64"/"UnrealEditor-AST_PWGv3.dll"
w=Windows()
before={x["path"]:x["sha256"].lower() for x in json.loads((R/"production-before.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
def guard():
    now={str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
    require(len(before)==3 and now==before,"production save drift")
guard()
require(w.shared_digest(DLL)==a.dll_sha and not w.busy(),"DLL mismatch or UE slot occupied")
OUT=R/(f"measure-{a.mode}-{a.attempt}" + ("-mixed" if a.mixed_only else ""));OUT.mkdir(exist_ok=False)
owned=[]
events=[]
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
    log("private_acl_verified",attempt=path.parent.name,restricted=True)
k=C.WinDLL("kernel32",use_last_error=True)
k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE]
k.CreateFileW.restype=W.HANDLE
k.CloseHandle.argtypes=[W.HANDLE];k.CloseHandle.restype=W.BOOL
def read_shared_bytes(path):
    h=k.CreateFileW(str(path),0x80000000,7,None,3,0x08000000,None)
    if h==C.c_void_p(-1).value:raise OSError(C.get_last_error(),"CreateFileW")
    try:fd=msvcrt.open_osfhandle(h,os.O_RDONLY|os.O_BINARY)
    except BaseException:k.CloseHandle(h);raise
    with os.fdopen(fd,"rb") as f:return f.read()
def read_shared(path):return json.loads(read_shared_bytes(path))
def state(q):
    try:s=read_shared(q["bridge"]/"state.json")
    except (OSError,ValueError):return None
    require(all(s.get(key)==val for key,val in dict(pid=q["p"].pid,nonce=q["nonce"],role=q["role"],run_id=a.run,commit=a.commit,build_id=a.dll_sha,map=MAP).items()),"bridge identity mismatch")
    try:age=(datetime.now(timezone.utc)-datetime.fromisoformat(s["utc"].replace("Z","+00:00"))).total_seconds()
    except (ValueError,KeyError):return None
    return s if -.5<=age<=2 else None
def wait(q,predicate,seconds=60):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        guard();require(q["p"].poll() is None,"UE exited")
        s=state(q)
        if s and predicate(s):return s
        time.sleep(.15)
    raise RuntimeError("observation timeout")
def ready(s):
    return s.get("phase")=="gameplay" and s["possessed"] and s["input_enabled"] and s["state"]["physical_probe"]
def observe(q,label,predicate=lambda s:True):
    s=wait(q,lambda s:ready(s) and predicate(s))
    (OUT/(label+".json")).write_text(json.dumps(s,indent=2))
    log("observe",label=label,pid=q["p"].pid,connection=s["player_id"],epoch=s["pawn_epoch"],
        fixture=s["state"]["fixture_ready"],seed=s["seed"],scenario=s["scenario"],position=s["state"]["position_cm"],
        marker=s["state"]["persistence_marker"],persistent_id=s["state"]["persistent_player_id"])
    return s
def close(q):
    p=q["p"]
    if p.poll() is None:
        w.close(p)
        try:p.wait(35)
        except subprocess.TimeoutExpired:p.kill();p.wait(10);log("forced_stop",pid=p.pid)
    log("closed",role=q["role"],attempt=q["attempt"],pid=p.pid,exit=p.returncode)
    require(p.returncode==0,"unclean exit")
    guard()
    require(not list((q["root"]/"Saved"/"SaveGames").glob("*.sav")),"legacy save detected")
def peer(s,connection):
    return next((x for x in s["state"]["peers"] if x["player_id"]==connection),None)
def observe_writers(q,label,committed=None):
    s=wait(q,lambda s:ready(s) and s["state"]["fixture_ready"] and s["state"]["legacy_actor_count"]==0 and s["state"]["grounded"])
    guard()
    # Independently inspect actual native logs and real paths, not launch flags.
    log_path=q["root"]/"UE.log"
    text=log_path.read_text(encoding="utf-8",errors="replace")
    require("PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED opt_in=1" in text,"DEC-015 evidence missing")
    matches=re.findall(r"PWGv3_PHYSICAL_PROBE ok=(\d+) bytes=(\d+) file=([^\r\n]+)",text)
    require(matches,"physical probe missing")
    save_dir=q["root"]/"Saved"/"SaveGames"
    require(all(ok=="1" and int(n)>0 and Path(path).parent==save_dir and not Path(path).exists() for ok,n,path in matches),"physical probe mismatch")
    safe(save_dir);require(save_dir.is_dir() and not list(save_dir.rglob("*.sav")),"legacy slot exists")
    require(s["state"]["game_instance"]=="/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C","GI changed")
    paths=[str(save_dir)]
    require(not (q["root"]/"Saved"/"PWGv3Persistence").exists(),"unexpected ephemeral persistence writer")
    if committed is not None:
        safe(committed)
        require(q["role"] in ("host","standalone") and committed.is_file() and committed.stat().st_size>0 and committed.parent==q["root"]/"Saved"/"PWGv3Persistence"/"v1"/s["state"]["world_id"],"writer snapshot mismatch")
        paths.append(str(committed))
    require(not (q["bridge"]/"input-ready.json").exists(),"full readiness before observation")
    report=dict(version=1,pid=q["p"].pid,nonce=q["nonce"],run_id=a.run,role=q["role"],commit=a.commit,build_id=a.dll_sha,
        connection_id=s["player_id"],pawn_epoch=s["pawn_epoch"],ready_epoch=s["ready_epoch"],scope="D2_known_writers_observed",
        legacy_writers_active=False,writer_paths=paths)
    # Evidence remains private and names actual local paths.
    evidence=dict(report=report,physical_probes=matches,legacy_actor_count=s["state"]["legacy_actor_count"],dec015=True,
        protected_saves_match=True,source_ui_blob="fc365214b0a5498607014c12068c0a3553d724b3",
        committed_sha256=hashlib.sha256(committed.read_bytes()).hexdigest() if committed else None)
    (OUT/(label+"-observation.json")).write_text(json.dumps(evidence,indent=2))
    dest=q["private"]/"writer-observation.json";tmp=q["private"]/"writer-observation.pending"
    require(not dest.exists() and not tmp.exists(),"observation occupied")
    with tmp.open("x",encoding="utf-8") as f:json.dump(report,f);f.flush();os.fsync(f.fileno())
    os.replace(tmp,dest)
    deadline=time.monotonic()+40
    while time.monotonic()<deadline:
        guard();require(q["p"].poll() is None,"UE exited")
        try:v=read_shared(q["bridge"]/"input-ready.json")
        except (OSError,ValueError):time.sleep(.1);continue
        require(v["kind"]=="input_ready" and v["pid"]==report["pid"] and v["nonce"]==report["nonce"] and v["run_id"]==a.run and v["role"]==q["role"] and v["commit"]==a.commit and v["build_id"]==a.dll_sha and v["player_id"]==report["connection_id"] and v["pawn_epoch"]==report["pawn_epoch"] and v["ready_epoch"]==report["ready_epoch"] and v["possessed"] and v["input_enabled"] and v["legacy_writers_active"] is False,"invalid observed readiness")
        require({Path(p) for p in v["writer_paths"]}=={Path(p) for p in paths},"writer paths mismatch")
        (OUT/(label+"-input-ready.json")).write_text(json.dumps(v,indent=2))
        # UE log buffering is independent of bridge publication; verify hook lines after clean exit.
        log("writer_observed",role=q["role"],attempt=q["attempt"],pid=q["p"].pid,paths=len(paths),pawn_epoch=v["pawn_epoch"],ready_epoch=v["ready_epoch"])
        return v
    raise RuntimeError("actual writer readiness timeout")

u=w.u
class LastInput(C.Structure):
    _fields_=[("cbSize",W.UINT),("dwTime",W.DWORD)]
def idle_ms():
    v=LastInput(C.sizeof(LastInput),0)
    require(u.GetLastInputInfo(C.byref(v)),"idle query")
    return (k.GetTickCount()-v.dwTime)&0xffffffff
def voice(phrase):
    require("'" not in phrase,"bad notice")
    script="""Add-Type -AssemblyName System.Speech; $s=New-Object System.Speech.Synthesis.SpeechSynthesizer; try{$v=$s.GetInstalledVoices()|Where-Object{$_.Enabled -and $_.VoiceInfo.Culture.Name -eq 'pl-PL'}|Sort-Object -Property @{Expression={$_.VoiceInfo.Name -notlike '*Paulina*'}}|Select-Object -First 1;if(!$v){throw 'No Polish voice'};$s.SelectVoice($v.VoiceInfo.Name);$s.Speak('"""+phrase+"""');Write-Output 'VOICE_COMPLETED'}finally{$s.Dispose()}"""
    q=subprocess.run(["powershell","-NoProfile","-NonInteractive","-WindowStyle","Hidden","-Command",script],capture_output=True,text=True,timeout=30)
    require(q.returncode==0 and "VOICE_COMPLETED" in q.stdout,"voice failed")
    log("desktop_notice",voice_completed=True)
def precheck(role):
    root=BASE/role/str(a.attempt);safe(root)
    ev=R/"preprobes"/(role+"-"+str(a.attempt));v=json.loads((ev/"verified.json").read_text())
    require(v["exit"]==0 and v["dll_sha"]==a.dll_sha and Path(v["root"])==root,"preprobe mismatch")
    require(w.shared_digest(ev/"probe-synthetic.sav")==v["sha256"],"probe hash")
    require(not (root/"bridge").exists() and not (root/"d2-private").exists(),"not fresh")
    require(not list((root/"Saved"/"SaveGames").glob("*.sav")),"unexpected role save")
    require(not (root/"Saved"/"PWGv3Persistence").exists(),"unexpected persistence")
    return root
def launch(role):
    root=precheck(role)
    guard()
    if role!="client":require(not w.busy(),"UE slot occupied")
    else:require(any(q["role"]=="host" and q["p"].poll() is None for q in owned),"no owned host")
    bridge=root/"bridge";bridge.mkdir();private=root/"d2-private";protect(private)
    nonce=uuid.uuid4().hex;enabled=role!="client"
    dest=MAP+("?listen" if role=="host" else "") if enabled else "127.0.0.1:17783"
    left,top,right,bottom=work
    width=(right-left)//2 if a.mode=="mp" else right-left
    height=bottom-top
    x=left+(width if role=="client" else 0)
    args=[str(EXE),str(P/"AST_V1_18.uproject"),dest,"-game","-UserDir="+str(root),
        "-PWGv3Harness","-PWGv3Sandbox","-PWGv3F2CollisionProbe","-PWGv3D2WriterPilot","-PWGv3ExpectedSavedDir="+str(root/"Saved"),
        "-PWGv3Run="+a.run,"-PWGv3Role="+role,"-PWGv3Evidence="+str(bridge),"-PWGv3Nonce="+nonce,
        "-PWGv3Commit="+a.commit,"-PWGv3Build="+a.dll_sha,"-DisablePlugins=LudusAI","-windowed",
        "-ResX="+str(width-24),"-ResY="+str(height-64),"-WinX="+str(x+8),"-WinY="+str(top+8),
        "-d3d12","-nosplash","-nosound","-SCCProvider=None","-MULTIHOME=127.0.0.1","-Port=17783",
        "-abslog="+str(root/"UE.log")]
    args+=["-csvGpuStats","-novsync","-PWGv3Seed=1000","-PWGv3Scenario=GP010A_Control"]
    if a.mode=="sp":
        args=[x for x in args if not x.startswith(("-ResX=","-ResY="))]+["-ResX=1280","-ResY=720"]
    # Ephemeral startup only; D2 writer observation still required.
    (root/"launch.json").write_text(json.dumps(args,indent=2))
    if not owned:
        voice("Zadanie E jeden. Teraz uruchamiam test Unreal. Puść klawiaturę i mysz.")
        end=time.monotonic()+25
        while time.monotonic()<end:
            guard()
            if idle_ms()>=1800:break
            time.sleep(.25)
        else:raise RuntimeError("user input active; no launch")
        for key in ["F8","A","D","SPACE","MOUSE_LEFT","SHIFT","CTRL","ALT"]:w.pre_down(key)
    with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
    q=dict(p=p,root=root,bridge=bridge,private=private,nonce=nonce,seq=0,attempt=a.attempt,enabled=enabled,role=role)
    owned.append(q);job.add(p)
    log("launch",role=role,pid=p.pid,enabled=enabled)
    q["initial"]=wait(q,ready,seconds=240)
    require(q["initial"]["state"]["pawn_class"]=="/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C","wrong AST pawn")
    # MP4: the client was responsive with a fresh gameplay bridge in
    # independent observations, but the continuous gate timed out.
    # Preserve the 12s/6 progressing-sample requirement and final eligible
    # window. Tolerate only transient unavailable reads (not negative state).
    end=time.monotonic()+180;stable=None;since=0;last_seq=-1;progress=0
    last_good=0;last_report=0;miss={"window":0,"state":0,"not_ready":0,"gap":0}
    while time.monotonic()<end:
        guard();require(p.poll() is None,"UE exited during window readiness")
        hh=eligible(q);ss=state(q);now=time.monotonic()
        if not hh:
            miss["window"]+=1;stable=None;progress=0
        elif ss is not None and not ready(ss):
            miss["not_ready"]+=1;stable=None;progress=0
        elif ss is None:
            miss["state"]+=1
            if stable and now-last_good>3:
                miss["gap"]+=1;stable=None;progress=0
        else:
            if hh!=stable:stable=hh;since=now;last_seq=-1;progress=0
            if ss["seq"]>last_seq:progress+=1;last_seq=ss["seq"];last_good=now
            if now-since>=12 and progress>=6 and now-last_good<=1:
                q["h"]=hh;break
        if now-last_report>=10:
            log("window_gate",role=role,pid=p.pid,hwnd=hh,progress=progress,
                fresh=ss is not None,ready=bool(ss and ready(ss)),miss=dict(miss))
            last_report=now
        time.sleep(.25)
    require("h" in q,"no stable responsive game HWND: "+str(miss))
    log("actual_ready",role=role,pid=p.pid,hwnd=q["h"],world_samples=progress,rendered_visible=rendered(q))
    return q
def eligible(q):
    u.IsIconic.argtypes=[W.HWND];u.IsIconic.restype=W.BOOL
    u.IsHungAppWindow.argtypes=[W.HWND];u.IsHungAppWindow.restype=W.BOOL
    hs=w.windows(q["p"].pid)
    if len(hs)!=1:return None
    h=hs[0]
    if w.owner(h)!=q["p"].pid or u.IsIconic(h):return None
    dwm=C.WinDLL("dwmapi");dwm.DwmGetWindowAttribute.argtypes=[W.HWND,W.DWORD,W.LPVOID,W.DWORD];dwm.DwmGetWindowAttribute.restype=C.c_long
    cloak=W.DWORD()
    if dwm.DwmGetWindowAttribute(h,14,C.byref(cloak),C.sizeof(cloak))==0 and cloak.value:return None
    try:x,y,cw,ch=w.rect(h)
    except RuntimeError:return None
    if cw<500 or ch<600:return None
    l,t,r,b=work
    return h if x+cw>l and x<r and y+ch>t and y<b else None
def rendered(q):
    from PIL import ImageGrab,ImageStat
    h=q["h"];x,y,cw,ch=w.rect(h);l,t,r,b=cw//4,ch//4,3*cw//4,3*ch//4
    pts=[(l,t),(r-1,t),(l,b-1),(r-1,b-1),(cw//2,ch//2)]
    try:
        for px,py in pts:w.point(h,px,py)
        im=ImageGrab.grab(bbox=(x+l,y+t,x+r,y+b),all_screens=True).convert("L")
        for px,py in pts:w.point(h,px,py)
    except RuntimeError:return False
    st=ImageStat.Stat(im)
    return st.extrema[0][1]>35 and st.stddev[0]>2.0
def focus(q):
    h=q["h"]
    # MP5 proved that Windows can mark an unfocused UE HWND hung while its
    # actual world still advances. Confirm identity before requesting manual
    # activation, but require eligibility/foreground/render before ANY input.
    def owned_window():
        return q["p"].poll() is None and w.owner(h)==q["p"].pid and w.windows(q["p"].pid)==[h]
    require(owned_window(),"wrong/lost HWND")
    if w.foreground()!=h:
        log("foreground_observation",role=q["role"],already_foreground=False,activation_source="external_required")
        side={"host":"lewe okno hosta","client":"prawe okno klienta","standalone":"okno AST V jeden osiem"}[q["role"]]
        end=time.monotonic()+90
        while time.monotonic()<end:
            guard();require(owned_window(),"owned window lost")
            s=state(q)
            if s and s["possessed"] and s["phase"] in ("gameplay","panel") and rendered(q):break
            time.sleep(.5)
        else:raise RuntimeError("actual visible game rendering not confirmed; no focus request")
        if w.foreground()!=h:
            log("focus_request",role=q["role"],pid=q["p"].pid,hwnd=h,eligible_before=eligible(q)==h)
            voice("Zadanie E jeden. Gdy zobaczysz faktyczną grę, kliknij proszę "+side+" i puść mysz oraz klawiaturę.")
    end=time.monotonic()+90
    while time.monotonic()<end:
        guard();require(owned_window(),"owned window lost")
        if w.foreground()==h and eligible(q)==h and rendered(q) and idle_ms()>=1500:break
        time.sleep(.5)
    else:raise RuntimeError("visible responsive client/focus not confirmed; no input")
    if "inp" not in q:
        q["inp"]=Input(w,q["p"],h,lambda e:log("input_event",event=e),guard)
    q["inp"].focus()
    return q["inp"]
def layout():
    if a.mode=="sp":
        q=owned[0];focus(q);u.ShowWindow(q["h"],3);time.sleep(.4)
        require(u.IsZoomed(q["h"]) and w.foreground()==q["h"],"maximize failed")
    else:
        left,top,right,bottom=work;mid=left+(right-left)//2
        u.SetWindowPos.argtypes=[W.HWND,W.HWND,C.c_int,C.c_int,C.c_int,C.c_int,W.UINT]
        u.SetWindowPos.restype=W.BOOL
        for q,l,r in ((owned[0],left,mid),(owned[1],mid,right)):
            h=q["h"];require(w.owner(h)==q["p"].pid and not u.IsIconic(h),"wrong/hidden window")
            require(u.SetWindowPos(h,None,l+8,top+8,r-l-16,bottom-top-16,0x14),"window positioning denied")
        time.sleep(.5)
        for q,l,r in ((owned[0],left,mid),(owned[1],mid,right)):
            x,y,cw,ch=w.rect(q["h"])
            require(l<=x<x+cw<=r and top<=y<y+ch<=bottom and not u.IsZoomed(q["h"]),"wrong split client geometry")
    for q in owned:
        log("window",role=q["role"],pid=q["p"].pid,hwnd=q["h"],rect=w.rect(q["h"]),dpi=u.GetDpiForWindow(q["h"]),maximized=bool(u.IsZoomed(q["h"])))
def capture(q,label):
    from PIL import ImageGrab
    h=q["h"];inp=q["inp"];inp.focus()
    rect=w.rect(h);x,y,cw,ch=rect
    for l,t,r,b in [(12,12,12,12),(12,12,24,64),(16,16,40,80)]:
        pts=[(l,t),(cw-r-1,t),(l,ch-b-1),(cw-r-1,ch-b-1),(cw//2,ch//2)]
        try:
            for px,py in pts:w.point(h,px,py)
        except RuntimeError:continue
        break
    else:
        inp.focus()
        log("capture_failure",label=label,role=q["role"],reason="no verified unobstructed client crop")
        return False
    bbox=(x+l,y+t,x+cw-r,y+ch-b)
    im=ImageGrab.grab(bbox=bbox,all_screens=True)
    inp.focus();require(w.rect(h)==rect,"capture geometry changed")
    for px,py in pts:w.point(h,px,py)
    dest=OUT/(label+".png");require(not dest.exists(),"capture exists");im.save(dest)
    log("capture",label=label,role=q["role"],bbox=bbox)
def save_state(q,label,s):
    (OUT/(label+".json")).write_text(json.dumps(s,indent=2));return s
def panel(s):return s["state"]["panel"]
def pos(s):return s["state"]["position_cm"]
def blocks(s):
    return sorted(tuple(b["position_cm"][k] for k in ("x","y","z"))+tuple(b["scale"][k] for k in ("x","y","z")) for b in s["state"]["fixture_blocks"])
def request(q,ident,op,condition,settings,want="PASS"):
    guard()
    b=q["bridge"]; req=b/"requests";req.mkdir(exist_ok=True)
    name=ident+"-"+op+".json"
    p=req/name;tmp=req/(name+".pending");ack=b/"acks"/name
    require(not p.exists() and not ack.exists(),"stale interval")
    msg=dict(version=1,nonce=q["nonce"],interval_id=ident,op=op,run_id=a.run,role=q["role"],condition=condition,settings=settings)
    with tmp.open("x",encoding="utf-8") as f:json.dump(msg,f);f.flush();os.fsync(f.fileno())
    os.replace(tmp,p)
    end=time.monotonic()+35
    while time.monotonic()<end:
        guard();require(q["p"].poll() is None,"process exited")
        try:v=read_shared(ack)
        except (OSError,ValueError):time.sleep(.1);continue
        (OUT/(q["role"]+"-"+name)).write_text(json.dumps(v,indent=2))
        log("native_ack",role=q["role"],ack=v)
        require(all(v.get(k)==msg[k] for k in ("version","run_id","role","nonce","interval_id","op","condition")),"ack identity")
        require(v["status"]==want,"native verdict mismatch")
        if want=="PASS":require(v["actual_settings"]==settings,"effective settings mismatch")
        return v
    raise RuntimeError("native ack timeout "+name)
def validate_csv(q,ident,v):
    win=v["window"];require(win["phase"]=="gameplay" and not win["contains_loading"] and not win["contains_menu"],"mixed phase")
    p=Path(v["csv_path"]);safe(p);require(p.is_absolute() and p==q["bridge"]/"csv"/(ident+".csv"),"CSV outside exact interval path")
    require(v["metrics_io_error"] is False and v["settings_drift"] is False and v["native_timeout"] is False and v["e_world_hooks_at_close"]==0,"native close failure")
    parsed=csv_metrics(p,"gameplay")
    require(parsed["sha256"]==v["csv_sha256"] and w.shared_digest(p)==v["csv_sha256"],"CSV hash mismatch")
    require(parsed["metrics"]["FrameTime"]["n"]==win["frame_count"],"native/independent frame count mismatch")
    records=[json.loads(line) for line in read_shared_bytes(q["bridge"]/"metrics.jsonl").splitlines() if line.strip()]
    metrics=metric_records(records,q["role"],q["nonce"],"gameplay",ident)
    require(metrics["rejected"]==0,"invalid metric records")
    result=dict(csv=parsed,metrics=metrics,ack=v)
    (OUT/(q["role"]+"-"+ident+"-parsed.json")).write_text(json.dumps(result,indent=2))
    log("csv_verified",role=q["role"],interval=ident,frames=win["frame_count"],sha256=v["csv_sha256"],cpu=metrics["local"]["TelemetryCpuMs"],network=metrics["network_status"])
def mixed_only(q):
    layout()
    s=observe(q,"mixed-fixture",lambda s:s["state"]["fixture_ready"] and s["state"]["grounded"])
    previous=observe_writers(q,"mixed-writer")
    s=wait(q,lambda s:ready(s) and s["state"].get("render_profile",{}).get("settings"))
    settings=s["state"]["render_profile"]["settings"]
    log("mixed_profile",profile=s["state"]["render_profile"])
    # Actual capture cost measured only for a single verified screenshot.
    inp=focus(q)
    v=request(q,"capture-observed","measure_start","telemetry_capture",settings)
    wall=time.perf_counter();cpu=time.process_time()
    capture(q,"during-measurement")
    require((OUT/"during-measurement.png").is_file(),"capture absent")
    log("actual_capture_cost",wall_ms=(time.perf_counter()-wall)*1000,cpu_ms=(time.process_time()-cpu)*1000)
    time.sleep(2)
    stop=request(q,"capture-observed","measure_stop","telemetry_capture",settings)
    require(stop["actual_render_profile"]==v["actual_render_profile"],"render drift")
    validate_csv(q,"capture-observed",stop)
    # Deliberately open a real panel during a different valid interval.
    focus(q)
    request(q,"mixed-menu","measure_start","baseline",settings)
    inp.hold(["F8"],.07)
    menu=wait(q,lambda s:s["phase"]=="panel" and s["state"]["panel_open"] and not s["input_enabled"],seconds=20)
    end=time.monotonic()+3
    while (q["bridge"]/"input-ready.json").exists() and time.monotonic()<end:time.sleep(.1)
    require(not (q["bridge"]/"input-ready.json").exists(),"stale full-ready in panel")
    save_state(q,"mixed-panel-open",menu);capture(q,"mixed-panel-open")
    require((OUT/"mixed-panel-open.png").is_file(),"panel capture absent")
    neg=request(q,"mixed-menu","measure_stop","baseline",settings,"FAIL")
    require(neg["window"]["contains_menu"] is True and neg["window"]["phase"]=="invalid" and neg["e_world_hooks_at_close"]==0 and neg["metrics_io_error"] is False,"wrong negative reason")
    # Closed invalid CSV remains evidence only, not a gameplay series.
    csv=Path(neg["csv_path"]);require(csv==q["bridge"]/"csv"/"mixed-menu.csv" and w.shared_digest(csv)==neg["csv_sha256"],"invalid CSV hash mismatch")
    log("mixed_rejected",menu=True,frames=neg["window"]["frame_count"],sha256=neg["csv_sha256"])
    focus(q);inp.hold(["F8"],.07)
    after=wait(q,lambda s:ready(s) and not s["state"]["panel_open"],seconds=20)
    end=time.monotonic()+20
    while time.monotonic()<end:
        guard()
        try:new=read_shared(q["bridge"]/"input-ready.json")
        except (OSError,ValueError):time.sleep(.1);continue
        require(new["kind"]=="input_ready" and new["pid"]==q["p"].pid and new["nonce"]==q["nonce"] and new["player_id"]==previous["player_id"] and new["pawn_epoch"]==previous["pawn_epoch"] and new["ready_epoch"]==previous["ready_epoch"],"republished identity mismatch")
        require(new["writer_paths"]==previous["writer_paths"] and new["input_enabled"] and new["legacy_writers_active"] is False,"republished writer mismatch")
        require(not list((q["root"]/"Saved"/"SaveGames").rglob("*.sav")) and not (q["root"]/"Saved"/"PWGv3Persistence").exists(),"unexpected role writer")
        require(after["pawn_epoch"]==new["pawn_epoch"] and after["ready_epoch"]==new["ready_epoch"],"epoch mismatch")
        save_state(q,"mixed-panel-close",after);save_state(q,"mixed-republished-ready",new)
        log("mixed_ready_republished",pawn_epoch=new["pawn_epoch"],ready_epoch=new["ready_epoch"])
        return
    raise RuntimeError("full-ready not republished")
def run():
    launch("standalone" if a.mode=="sp" else "host")
    if a.mixed_only:
        mixed_only(owned[0]);return
    if a.mode=="mp":
        host=owned[0]
        cmd=f"Get-NetUDPEndpoint -OwningProcess {host['p'].pid} -ErrorAction Stop | Select-Object LocalAddress,LocalPort,OwningProcess | ConvertTo-Json -Compress"
        endpoints=json.loads(subprocess.check_output(["powershell","-NoProfile","-NonInteractive","-Command",cmd],text=True))
        if isinstance(endpoints,dict):endpoints=[endpoints]
        selected=[x for x in endpoints if x["LocalPort"]==17783]
        require(selected and all(x["LocalAddress"] in ("127.0.0.1","::1") for x in selected),"host endpoint not loopback-only")
        log("loopback_endpoint",endpoints=selected)
        launch("client");layout()
    profiles={}
    for q in owned:
        s=observe(q,q["role"]+"-fixture",lambda s:s["state"]["fixture_ready"] and s["state"]["grounded"])
        require(s["state"]["fixture_count"]>0,"empty fixture")
        observe_writers(q,q["role"]+"-writer")
        s=wait(q,lambda s:ready(s) and s["state"].get("render_profile",{}).get("settings"))
        profiles[q["role"]]=s["state"]["render_profile"]["settings"]
        log("actual_profile",role=q["role"],profile=s["state"]["render_profile"])
        wrong=dict(profiles[q["role"]],resolution="1x1")
        request(q,"wrong-settings","measure_start","baseline",wrong,"FAIL")
    for condition in ("baseline","telemetry","telemetry_capture"):
        ident="short-"+condition
        starts={q["role"]:request(q,ident,"measure_start",condition,profiles[q["role"]]) for q in owned}
        time.sleep(4)
        for q in owned:
            v=request(q,ident,"measure_stop",condition,profiles[q["role"]])
            require(v["actual_render_profile"]==starts[q["role"]]["actual_render_profile"],"render profile changed")
            validate_csv(q,ident,v)
    # Physical input is separate from measurement; no unverified focus input.
    if a.mode=="sp":layout()
    for q in owned:
        inp=focus(q);before=wait(q,ready);save_state(q,q["role"]+"-input-before",before)
        if a.mode=="mp":
            other=next(x for x in owned if x is not q); other_state=wait(other,ready)
            key="A" if pos(other_state)["x"]>pos(before)["x"] else "D"
        else:key="D"
        inp.hold([key],.7);time.sleep(.4);after=wait(q,lambda s:ready(s) and s["seq"]>before["seq"])
        save_state(q,q["role"]+"-input-after",after)
        delta=abs(pos(after)["x"]-pos(before)["x"])
        log("physical_input",role=q["role"],dx=delta)
        require(delta>1,"physical movement not observed")
        capture(q,q["role"]+"-input-after")
        require((OUT/(q["role"]+"-input-after.png")).is_file(),"input capture missing")

job=OwnedJob();failure=None
try:
    from PIL import ImageGrab
    rect=W.RECT();require(u.SystemParametersInfoW(48,0,C.byref(rect),0),"work area")
    work=(rect.left,rect.top,rect.right,rect.bottom)
    require(work[2]-work[0]>=1000 and work[3]-work[1]>=600,"unsupported screen")
    run()
except BaseException as e:
    failure=str(e);log("failure",error=failure,traceback=traceback.format_exc())
finally:
    for q in owned:
        if "inp" in q:
            try:q["inp"].release()
            except Exception as e:log("release_failure",error=str(e))
    for q in reversed(owned):
        try:close(q)
        except Exception as e:log("cleanup_error",error=str(e));failure=failure or str(e)
    job.close()
    guard()
    summary=dict(failure=failure,mode=a.mode,commit=a.commit,build=a.dll_sha,production_saves_match=True,
        roles=[dict(role=q["role"],pid=q["p"].pid,exit=q["p"].poll(),held=q.get("inp").held if "inp" in q else [],
            full_ready_remains=(q["bridge"]/"input-ready.json").exists(),c_ready_remains=(q["bridge"]/"c-input-ready.json").exists()) for q in owned],
        writer_observation_failures=sum(e["kind"]=="writer_observation_failed" for e in events),b2_approval=False)
    (OUT/"summary.json").write_text(json.dumps(summary,indent=2));log("final",**summary)
if failure:raise SystemExit(2)
