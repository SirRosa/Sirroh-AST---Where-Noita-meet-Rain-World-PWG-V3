"""F2 physical persistent SP/MP candidate. D2 broker only provisions identities; UI performs fixture and storage operations. No B2 approval."""
import argparse, ctypes as C, ctypes.wintypes as W, os, msvcrt, json, time, subprocess, hashlib, secrets, uuid, traceback, re
from pathlib import Path
from win import Windows, OwnedJob
from core import Input, require
from datetime import datetime, timezone

ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--engine",type=Path,required=True)
ap.add_argument("--run",required=True)
ap.add_argument("--commit",required=True)
ap.add_argument("--dll-sha",required=True)
ap.add_argument("--mode",choices=("sp","mp"),required=True)
ap.add_argument("--attempt",type=int,required=True)
ap.add_argument("--restore-only",action="store_true",help="MP6 follow-up: repeat only the affected save/reset/load workflow")
a=ap.parse_args()
if a.restore_only and a.mode!="mp":ap.error("--restore-only requires MP")
require(re.fullmatch(r"[A-Za-z0-9_-]{1,80}",a.run) and 1<=a.attempt<=99,"bad run/attempt")
P=a.project.absolute()
R=P/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run/"GP-010-F"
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
OUT=R/(f"persistent-{a.mode}-{a.attempt}");OUT.mkdir(exist_ok=False)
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
def cmd(q,op,expected="PASS",**fields):
    require(op in ("init","issue","redeem"),"F2 UI operations must be physical")
    guard();require(q["p"].poll() is None,"process not running")
    q["seq"]+=1
    request=q["private"]/"request.json";tmp=q["private"]/"request.pending"
    require(not request.exists() and not tmp.exists(),"request occupied")
    data=dict(version=1,pid=q["p"].pid,seq=q["seq"],run_id=a.run,nonce=q["nonce"],op=op,**fields)
    with tmp.open("x",encoding="utf-8") as f:json.dump(data,f);f.flush();os.fsync(f.fileno())
    os.replace(tmp,request)
    deadline=time.monotonic()+40
    while time.monotonic()<deadline:
        guard();require(q["p"].poll() is None,"UE exited during command")
        try:v=read_shared(q["private"]/f"reply-{q['seq']}.json")
        except (OSError,ValueError):time.sleep(.1);continue
        if v.get("seq")==q["seq"]:
            require(v.get("pid")==q["p"].pid and v.get("op")==op,"reply identity mismatch")
            log("command",attempt=q["attempt"],op=op,reply=v)
            require(v["status"]==expected,f"{op}: expected {expected}, got {v['status']}")
            return v
        time.sleep(.1)
    raise RuntimeError("command timeout "+op)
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
def bind(host,target,principal,label):
    profile,player=principal
    connection=target["initial"]["player_id"]
    # Independently observe target process and exact matching server peer before grant.
    wait(host,lambda s:peer(s,connection) is not None)
    token=secrets.token_hex(32)
    cmd(host,"issue",connection_id=connection.lower(),token=token,profile_id=profile,persistent_player_id=player)
    cmd(host,"redeem",connection_id=connection.lower(),token=token)
    cmd(host,"redeem",expected="DENIED",connection_id=connection.lower(),token=token)
    return observe(target,label,lambda s:s["state"]["persistent_player_id"]==player and s["state"]["profile_id"]==profile)
def snapshot(q,world):
    base=q["root"]/"Saved"/"PWGv3Persistence"/"v1"/world
    safe(base)
    files=sorted(base.glob("snapshot-*.pwg"))
    require(len(files)==1,"one committed snapshot expected")
    return files[0]
def actual(q,label,principal,marker,x,seed=847):
    return observe(q,label,lambda s:s["state"]["fixture_ready"] and s["seed"]==seed and
        s["scenario"]=="GP010A_Control" and s["state"]["persistent_player_id"]==principal[1] and
        s["state"]["persistence_marker"]==marker and s["state"]["grounded"] and
        abs(s["state"]["position_cm"]["x"]-x)<=1 and abs(s["state"]["position_cm"]["y"])<=1)
def match_peers(host,client,label,hs,cs):
    hc=hs["player_id"];cc=cs["player_id"]
    def good(s,other,role):
        p=peer(s,other["player_id"])
        return p and p["persistent_player_id"]==other["state"]["persistent_player_id"] and p["persistence_marker"]==other["state"]["persistence_marker"] and p["net_role"]==role and all(abs(p["position_cm"][k]-other["state"]["position_cm"][k])<=1 for k in ("x","y","z"))
    observe(host,label+"-host-peers",lambda s:good(s,cs,"ROLE_Authority"))
    observe(client,label+"-client-peers",lambda s:good(s,hs,"ROLE_SimulatedProxy"))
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
    if q["role"]=="client":
        require(not (q["root"]/"Saved"/"PWGv3Persistence").exists(),"client persistence writer")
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
    if enabled:args+=["-PWGv3Persistence","-PWGv3D2Pilot"]
    (root/"launch.json").write_text(json.dumps(args,indent=2))
    if not owned:
        voice("Zadanie F trzy. Teraz uruchamiam test Unreal. Puść klawiaturę i mysz.")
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
    if w.owner(h)!=q["p"].pid or u.IsIconic(h) or u.IsHungAppWindow(h):return None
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
            voice("Zadanie F trzy. Gdy zobaczysz faktyczną grę, kliknij proszę "+side+" i puść mysz oraz klawiaturę.")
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
def toggle(q,want,label):
    inp=focus(q);b=wait(q,lambda s:s["state"]["panel_open"]!=want)
    inp.hold(["F8"],.07)
    s=wait(q,lambda s:s["state"]["panel_open"]==want and (want or ready(s)),seconds=20)
    require(s["input_enabled"]!=want,"panel input gate")
    if want:
        end=time.monotonic()+3
        while (q["bridge"]/"input-ready.json").exists() and time.monotonic()<end:time.sleep(.1)
        require(not (q["bridge"]/"input-ready.json").exists(),"stale full-ready")
    save_state(q,label,s);capture(q,label);return s
def click(q,key,x,y,label,pred=lambda s:True,screen=True):
    inp=focus(q);b=wait(q,lambda s:s["state"]["panel_open"]);seq=panel(b)["click_sequence"]
    _,_,cw,ch=w.rect(q["h"])
    # Actual MP attempt3 capture: 928x1025 client, centered 928x522
    # camera-constrained 16:9 canvas (not full HWND); HUD scale uses canvas.
    # Preserve the already verified SP mapping; MP only changes click mapping.
    if a.mode=="mp":
        vw=min(cw,ch*16/9);vh=min(ch,cw*9/16)
        ox=(cw-vw)/2;oy=(ch-vh)/2
    else:vw,vh,ox,oy=cw,ch,0,0
    scale=min(1.,vw/500.,vh/700.)
    px,py=round(ox+x*scale),round(oy+y*scale)
    log("hitbox_mapping",role=q["role"],key=key,client=[cw,ch],canvas=[ox,oy,vw,vh],scale=scale,point=[px,py])
    inp.focus();w.move(q["h"],px,py);time.sleep(.12)
    inp.hold(["MOUSE_LEFT"],.07)
    def clicked(s):
        return s["state"]["panel_open"] and panel(s)["click_sequence"]>seq and panel(s)["last_click"]==key
    def terminal(s):
        # Record actual completed storage errors immediately; never reinterpret
        # a physical IO_ERROR as a generic observation timeout or fake a PASS.
        status=panel(s)["status"]
        return key in ("Save","Load") and status.startswith(key+": ") and status!=key+": PASS"
    s=wait(q,lambda s:clicked(s) and (pred(s) or terminal(s)),seconds=30)
    if not pred(s):
        save_state(q,label+"-failure",s)
        try:
            if screen:capture(q,label+"-failure")
        except Exception as e:log("failure_capture_error",label=label,error=str(e))
        log("physical_storage_failure",role=q["role"],key=key,label=label,status=panel(s)["status"],seed=s["seed"],epoch=s["ready_epoch"],pawn_epoch=s["pawn_epoch"])
        try:
            raw=read_shared_bytes(q["bridge"]/"lifecycle.jsonl")
            (OUT/(label+"-failure-lifecycle.jsonl")).write_bytes(raw)
            log("storage_failure_lifecycle",label=label,events=[json.loads(l)["event"] for l in raw.splitlines() if l.strip()])
        except (OSError,ValueError) as e:log("storage_failure_lifecycle_unavailable",error=str(e))
        raise RuntimeError("actual physical "+panel(s)["status"])
    save_state(q,label,s)
    if screen:capture(q,label)
    log("click",role=q["role"],key=key,label=label,status=panel(s)["status"],seed=s["seed"],epoch=s["ready_epoch"],pawn_epoch=s["pawn_epoch"])
    return s
def valid_fixture(s,count):
    return s["state"]["fixture_ready"] and s["state"]["fixture_count"]==count and len(blocks(s))==count and all(x["active"] and x["usable_mesh"] for x in s["state"]["fixture_blocks"])
def reset(q,label,count):
    before=wait(q,lambda s:s["state"]["panel_open"])
    s=click(q,"Reset",90,272,label,lambda s:valid_fixture(s,count) and (not before["state"]["fixture_ready"] or s["ready_epoch"]==before["ready_epoch"]+1))
    require(s["seed"]==panel(s)["seed"] and s["scenario"]==panel(s)["scenario"],"draft not effective")
    require(s["pawn_epoch"]>before["pawn_epoch"] and s["player_id"]==before["player_id"] and s["possessed"],"possession/epoch")
    require(abs(pos(s)["x"]-panel(s)["start_x"])<=1 and abs(pos(s)["y"])<=1,"start position")
    require(s["state"]["fixture_handler_count"]==s["state"]["fixture_timer_count"]==0,"F resource growth")
    return s
def move(q,label,keys=("D","A")):
    inp=focus(q);b=wait(q,lambda s:ready(s) and s["state"]["grounded"])
    save_state(q,label+"-before",b)
    for key in keys:
        samples=[];last=b["seq"]
        try:
            inp.emit(key,True);down=time.monotonic()
            while time.monotonic()-down<2.5:
                inp.focus();z=state(q)
                if z and z["seq"]>last:
                    samples.append({"t":time.monotonic()-down,"key_down":True,"sample":z});last=z["seq"]
                time.sleep(.025)
            inp.emit(key,False);duration=time.monotonic()-down
        finally:inp.release()
        end=time.monotonic()+.8
        while time.monotonic()<end:
            inp.focus();z=state(q)
            if z and z["seq"]>last:
                samples.append({"t":time.monotonic()-down,"key_down":False,"sample":z});last=z["seq"]
            time.sleep(.025)
        z=wait(q,lambda s:ready(s) and s["state"]["grounded"] and s["seq"]>b["seq"])
        samples.append({"t":time.monotonic()-down,"key_down":False,"sample":z})
        (OUT/(label+"-"+key+"-samples.json")).write_text(json.dumps(samples,indent=2))
        save_state(q,label+"-after",z);capture(q,label+"-"+key)
        require(sum(x["key_down"] for x in samples)>=8,"insufficient movement samples")
        dx=max(abs(pos(x["sample"])["x"]-pos(b)["x"]) for x in samples)
        dy=max(abs(pos(x["sample"])["y"]) for x in samples)
        log("actual_move",role=q["role"],label=label,key=key,dx=dx,y_max=dy,hold_s=duration,observed=dx>10 and dy<=1)
        if dx>10 and dy<=1:return z
        b=z
    raise RuntimeError("no observed movement either direction")
def verify_peer_fixture(host,client,label,hs):
    cs=wait(client,lambda s:valid_fixture(s,hs["state"]["fixture_count"]) and s["ready_epoch"]==hs["ready_epoch"] and s["seed"]==hs["seed"] and blocks(s)==blocks(hs),seconds=30)
    require(cs["scenario"]==hs["scenario"] and cs["possessed"] and cs["player_id"]!=hs["player_id"],"MP fixture/identity mismatch")
    save_state(client,label,cs);return cs
def writers(q,label,committed=None):
    # D2 writer observation is independent of panel success. Preserve
    # a failed observation, never synthesize full readiness.
    try:return observe_writers(q,label,committed)
    except Exception as e:
        log("writer_observation_failed",role=q["role"],label=label,error=str(e))
        return None
def lifecycle_ids(q):
    try:return {json.loads(l)["operation_id"] for l in read_shared_bytes(q["bridge"]/"lifecycle.jsonl").splitlines() if l.strip()}
    except FileNotFoundError:return set()
def check_reset_pair(q,epoch,prior):
    # Full-ready evidence belongs to C/D; do not infer it from fixture-ready.
    end=time.monotonic()+5
    while time.monotonic()<end:
        path=q["bridge"]/"lifecycle.jsonl"
        try:
            lines=[json.loads(l) for l in read_shared_bytes(path).splitlines() if l.strip()]
        except (OSError,ValueError):time.sleep(.1);continue
        req=[x for x in lines if x.get("event")=="reset_request" and x.get("operation_id") not in prior]
        try:full=read_shared(q["bridge"]/"input-ready.json")
        except (OSError,ValueError):time.sleep(.1);continue
        if full.get("ready_epoch")==epoch and req and any(x.get("operation_id")==req[-1]["operation_id"] and x.get("event")=="input_ready" and x.get("status")=="PASS" for x in lines):
            log("reset_pair_observed",role=q["role"],ready_epoch=epoch);return True
        time.sleep(.1)
    log("reset_pair_missing",role=q["role"],ready_epoch=epoch);return False
def run():
    ui=(P/"Source"/"Sirroh_Reimagineg_v3"/"Private"/"UI"/"SirrohUISubsystem.cpp").read_bytes()
    require(hashlib.sha1(b"blob "+str(len(ui)).encode()+b"\0"+ui).hexdigest()=="fc365214b0a5498607014c12068c0a3553d724b3","DEC-015 source drift")
    world=uuid.uuid4().hex
    roles=("standalone",) if a.mode=="sp" else ("host","client")
    for role in roles:precheck(role)
    h=launch(roles[0]);c=None
    if a.mode=="mp":
        w.loopback(h["p"].pid,17783)
        c=launch("client")
        wait(h,lambda s:peer(s,c["initial"]["player_id"]) is not None)
        wait(c,lambda s:peer(s,h["initial"]["player_id"]) is not None)
    # Broker is used only for trusted synthetic identity provisioning.
    cmd(h,"init",world_id=world)
    bind(h,h,(uuid.uuid4().hex,uuid.uuid4().hex),"bound-host")
    if c:bind(h,c,(uuid.uuid4().hex,uuid.uuid4().hex),"bound-client")
    layout()
    toggle(h,True,"host-panel-open")
    click(h,"SeedPlusBig",455,96,"seed-1000",lambda s:panel(s)["seed"]==1000)
    first=reset(h,"physical-initial-reset",2)
    if c:verify_peer_fixture(h,c,"client-initial-fixture",first)
    toggle(h,False,"host-gameplay")
    move(h,"host-move-before-save")
    if c:move(c,"client-move-before-save")
    focus(h);toggle(h,True,"host-save-panel")
    saved=wait(h,lambda s:s["state"]["panel_open"] and s["state"]["grounded"])
    save_state(h,"saved-host-before",saved)
    if c:
        saved_client=wait(c,lambda s:ready(s) and s["state"]["grounded"])
        save_state(c,"saved-client-before",saved_client)
    click(h,"Save",240,272,"physical-save",lambda s:panel(s)["status"]=="Save: PASS")
    old=snapshot(h,world);sha=w.shared_digest(old);size=old.stat().st_size
    require(size>0,"empty physical save")
    log("physical_save_file",bytes=size,sha256=sha)
    toggle(h,False,"after-save-gameplay")
    # Observe the actual committed snapshot and role save path.
    wr=writers(h,"host-before-reset",old)
    if c:writers(c,"client-before-reset")
    if c and not a.restore_only:
        toggle(c,True,"client-panel-open")
        for key,x in [("Reset",90),("Save",240),("Load",402)]:
            click(c,key,x,272,"client-denied-"+key.lower(),lambda s:"DENIED" in panel(s)["status"])
        click(c,"Mode",442,250,"client-denied-mode",lambda s:"DENIED" in panel(s)["status"])
        unchanged=wait(h,ready)
        require(unchanged["ready_epoch"]==first["ready_epoch"] and blocks(unchanged)==blocks(first) and w.shared_digest(old)==sha,"client mutated host")
        require(not (c["root"]/"Saved"/"PWGv3Persistence").exists(),"client storage")
        toggle(c,False,"client-panel-closed")
    toggle(h,True,"host-mutation-panel")
    if not a.restore_only:
        click(h,"Mode",442,250,"request-ephemeral",lambda s:not panel(s)["desired_persistence"] and s["state"]["persistence_enabled"])
        click(h,"Mode",442,250,"request-persistent",lambda s:panel(s)["desired_persistence"] and s["state"]["persistence_enabled"])
    click(h,"SeedPlus",397,96,"seed-1001",lambda s:panel(s)["seed"]==1001)
    click(h,"Scenario",440,118,"climb",lambda s:panel(s)["scenario"]=="GP010F_Climb")
    click(h,"XPlus",450,140,"changed-start-x",lambda s:panel(s)["start_x"]==-910)
    prior=lifecycle_ids(h)
    changed=reset(h,"physical-mutation-reset",4)
    require(blocks(first)!=blocks(changed) and w.shared_digest(old)==sha and snapshot(h,world)==old,"reset autosaved or geometry unchanged")
    if c:verify_peer_fixture(h,c,"client-mutated-fixture",changed)
    toggle(h,False,"host-after-reset")
    hwr=writers(h,"host-after-reset",old)
    if c:writers(c,"client-after-reset")
    if hwr:check_reset_pair(h,changed["ready_epoch"],prior)
    if c:match_peers(h,c,"after-reset",wait(h,ready),wait(c,ready))
    if not a.restore_only:
        move(h,"host-after-reset-move")
        if c:move(c,"client-after-reset-move")
    else:log("scope",skipped="MP6 already observed client denials, mode requests, post-reset movement; same native DLL")
    toggle(h,True,"host-load-panel")
    prior=lifecycle_ids(h)
    if a.restore_only:
        (OUT/"before-load-lifecycle.jsonl").write_bytes(read_shared_bytes(h["bridge"]/"lifecycle.jsonl"))
    loaded=click(h,"Load",402,272,"physical-load",lambda s:panel(s)["status"]=="Load: PASS" and s["ready_epoch"]==changed["ready_epoch"]+1 and valid_fixture(s,2))
    require(loaded["seed"]==saved["seed"] and loaded["scenario"]==saved["scenario"] and blocks(loaded)==blocks(first),"restore fixture mismatch")
    require(loaded["state"]["persistent_player_id"]==saved["state"]["persistent_player_id"] and all(abs(pos(loaded)[ax]-pos(saved)[ax])<=1 for ax in ("x","y","z")),"restore host identity/XZ")
    if c:
        lc=verify_peer_fixture(h,c,"client-restored-fixture",loaded)
        require(lc["state"]["persistent_player_id"]==saved_client["state"]["persistent_player_id"] and all(abs(pos(lc)[ax]-pos(saved_client)[ax])<=1 for ax in ("x","y","z")),"restore client identity/XZ")
    require(w.shared_digest(old)==sha and snapshot(h,world)==old,"load changed save")
    toggle(h,False,"host-after-load")
    wr=writers(h,"host-after-load",old)
    if c:writers(c,"client-after-load")
    if wr:check_reset_pair(h,loaded["ready_epoch"],prior)
    if c:match_peers(h,c,"after-load",wait(h,ready),wait(c,ready))
    if c:
        # MP7: moving the host toward the restored client wedged the latter
        # between a real fixture and the host capsule. Exercise movement in
        # the opposite order/direction without changing collision or physics.
        hs=wait(h,ready);cs=wait(c,ready)
        gap=pos(cs)["x"]-pos(hs)["x"]
        require(abs(gap)>60,"restored players already adjacent; no free movement assumption")
        away="A" if gap>0 else "D"
        toward_open=away
        log("post_load_move_plan",host_x=pos(hs)["x"],client_x=pos(cs)["x"],gap=gap,host_key=away,client_first_key=toward_open)
        move(h,"host-final-move",keys=(away,))
        hs=wait(h,ready);cs=wait(c,ready)
        log("post_load_peer_clearance",gap=abs(pos(cs)["x"]-pos(hs)["x"]),client_sweep=cs["state"]["capsule_clearance_100cm_lift2cm"])
        move(c,"client-final-move",keys=(toward_open,"D" if toward_open=="A" else "A"))
    else:move(h,"host-final-move")
    log("physical_persistence_scoped",save_bytes=size,save_sha256=sha,restore_only=a.restore_only)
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
