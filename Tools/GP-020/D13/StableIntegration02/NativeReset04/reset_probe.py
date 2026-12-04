"""GP-020-C dynamic MP probe."""
import argparse, ctypes as C, ctypes.wintypes as W, os, msvcrt, json, time, subprocess, hashlib, uuid, traceback, re, statistics
from pathlib import Path
from datetime import datetime, timezone
from win import Windows, OwnedJob, Event, Key
from core import Input, require
# Fail before creating any run or launching UE if the capture dependency is absent.
ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--engine",type=Path,required=True)
ap.add_argument("--run",required=True)
ap.add_argument("--commit",required=True)
ap.add_argument("--dll-sha",required=True)
ap.add_argument("--mode",choices=("mp",),required=True)
ap.add_argument("--attempt",type=int,default=1)
ap.add_argument("--backend",choices=("D32",),required=True)
a=ap.parse_args()
require(a.attempt==1,"one reset attempt")
require(a.run=="20261204-D13-CP04-NativeReset04","fresh reset namespace")
require(a.commit=="e73ae38bc7a59c8de8d2fa1e9d8027bed8f9b17f","exact CP13 native build")
require(re.fullmatch(r"[0-9a-f]{64}",a.dll_sha) and a.dll_sha not in ("f856536d091da50178f15e524c78e8fe0552d2ed4feb86cb6ac9ad5d0b120dc7","b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690"),"new diagnostic DLL hash required")
require(a.dll_sha=="69a9e9a7188ed2db8fc7b2ffb5c68c1457435d66234f7ef688f930694455d901","exact CP13 DLL required")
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
    if v["pawn_id"]!=s["pawn_id"] or v["pawn_epoch"]!=s["pawn_epoch"] or v["ready_epoch"]!=s["ready_epoch"] or v["seq"]>s["seq"]:return False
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
    def accepted(s):
        return full(q,s) and bool(re.search(r"D2_WRITER_OBSERVATION accepted=1 legacy_active=0 paths=1 pawn_epoch="+str(s["pawn_epoch"])+r" ready_epoch="+str(s["ready_epoch"])+r"\b",native_log(q)))
    s=wait(q,accepted,40)
    (OUT/(label+"-ready.json")).write_text(json.dumps(read_shared(q["bridge"]/"input-ready.json"),indent=2))
    log("writer_observed",role=q["role"],pid=q["p"].pid,pawn_epoch=s["pawn_epoch"],ready_epoch=s["ready_epoch"],fix=s["state"]["fix001"])
    return s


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
    if role=="host":args+=["-PWGv3D2Pilot","-PWGv3J3ResetPilot"]
    require(role in ("host","client") and args.count("-PWGv3J3AttachedPilot")==1 and "-PWGv3H03JumpTrace" not in args and args.count("-PWGv3J3ResetPilot")==int(role=="host"),"exact attached reset launch scope")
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

def record(label,ok,**kw):
    v=dict(label=label,pass_=bool(ok),**kw);results.append(v);log("probe",**v)

def dyn(s):return s["state"].get("dynamic2d",{})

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
    require(key in ("F9","F7","D"),"only local pilot start/reset/move")
    if key in ("F9","F7"):
        require(q["role"]=="host" and not q.get("sent_"+key),"host-only single key")
        q["sent_"+key]=True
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
    h=launch("host",a.attempt)
    require(w.loopback(h["p"].pid,17785),"host is not loopback-only")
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


    # One physical host-only F7, after fresh bilateral state AND native receipts.
    # CP13 J3H_READY is authority-only; the client emits J3H_CLIENT_AGREEMENT.
    require("Game class is 'PWGv3SandboxGameMode'" in native_log(h),"host game mode")
    require("Load map complete /AST_PWGv3/Maps/L_PWGv3_Sandbox" in native_log(c),"client map")
    require(w.loopback(h["p"].pid,17785),"host loopback")
    def writer_log(q,s,raw):
        return bool(re.search(r"D2_WRITER_OBSERVATION accepted=1 legacy_active=0 paths=1 pawn_epoch="+str(s["pawn_epoch"])+r" ready_epoch="+str(s["ready_epoch"])+r"\b",raw))
    def live_pair(old=None):
        sh,sc=state(h),state(c)
        if not sh or not sc:return None
        if not all(q["p"].poll() is None for q in (h,c)):raise RuntimeError("owned process exited")
        if old is not None:
            for now,prev in zip((sh,sc),old):
                if now["pid"]!=prev["pid"] or now["player_id"]!=prev["player_id"]:raise RuntimeError("player/PID replaced")
                if now["pawn_epoch"]>prev["pawn_epoch"]+1 or now["ready_epoch"]>prev["ready_epoch"]+1:raise RuntimeError("unexpected extra reset")
                if now["pawn_epoch"]!=prev["pawn_epoch"]+1 or now["ready_epoch"]!=prev["ready_epoch"]+1:return None
        if not full(h,sh) or not full(c,sc):return None
        if not c_ready(h,sh) or not c_ready(c,sc):return None
        if not writer_log(h,sh,native_log(h)) or not writer_log(c,sc,native_log(c)):return None
        pair=cg_pair(sh,sc,pidH,pidC)
        if not pair:return None
        expect=ep+(old is not None)
        if any(x["epoch"]!=expect for x in pair):return None
        return sh,sc,pair
    def owned_census():
        raw=w.ps("Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor.*|UnrealTraceServer|UnrealBuildTool|ShaderCompileWorker|AST_V1_18.*|MSBuild|cl|link|Uba.*)\\.exe$' -or ($_.Name -eq 'dotnet.exe' -and $_.CommandLine -match 'UnrealBuildTool')} | Select-Object ProcessId,Name | ConvertTo-Json -Compress")
        procs=json.loads(raw) if raw else []
        if isinstance(procs,dict):procs=[procs]
        # ShaderCompileWorker may transiently exist: not admissible for input.
        require({x["ProcessId"] for x in procs}=={h["p"].pid,c["p"].pid},"foreign or additional process before input")
    first=None;fresh=None;deadline=time.monotonic()+12
    while time.monotonic()<deadline:
        guard();pair=live_pair()
        if pair:
            if first and all(pair[i]["seq"]>first[i]["seq"] for i in (0,1)):
                fresh=pair;break
            if first is None:first=pair
        time.sleep(.075)
    require(fresh,"fresh full-ready pair plus exact writer/NP5 receipts unavailable")
    sh,sc,pair=fresh
    require(all(x["ready_epoch"]+1==ep for x in (sh,sc)),"old fixture/domain epoch")
    require(archive_pair[1][4]==ng_clock(sc,"client",pidC)["own_id"],"matched wire archive is wrong client capsule")
    owned_census();guard();protected()
    # Re-read after the process query so F7 is never based on stale bridge data.
    fresh=live_pair();require(fresh,"pair lost before F7");sh,sc,pair=fresh
    require(all(x['ready_epoch']+1==ep for x in (sh,sc)), 'fixture changed before trigger')
    old=(sh,sc)
    pre={"host":sh,"client":sc,"observations":pair,
         "host_receipt":read_shared(h["bridge"]/"input-ready.json"),
         "client_receipt":read_shared(c["bridge"]/"input-ready.json"),
         "host_ready":ready,"client_agreement":agree,"matched_np5":archive_pair}
    (OUT/"reset-preflight.json").write_text(json.dumps(pre,indent=2))
    offsets={q["role"]:len(native_log(q)) for q in (h,c)}
    def tail(q):return native_log(q)[offsets[q["role"]]:]
    require(not any("J3_RESET_PILOT_" in native_log(q) for q in (h,c)),"reset already attempted")
    post(h,"F7",.10)
    # While fixture replacement is held, refresh the existing writer observation
    # only from real new state + role-local physical probe and safe saves.
    # This is NOT a reset ACK and never writes synthetic readiness.
    issued=set();rows=[];lastseq={"host":-1,"client":-1}
    def refresh(q,prev,s):
        if q["role"] in issued or not s:return
        if s["player_id"]!=prev["player_id"] or s["pid"]!=prev["pid"]:raise RuntimeError("identity changed")
        if s["pawn_epoch"]!=prev["pawn_epoch"]+1 or s["ready_epoch"]!=prev["ready_epoch"]+1:return
        if not c_ready(q,s) or not s["state"]["fixture_ready"]:return
        try:cv=read_shared(q["bridge"]/"c-input-ready.json")
        except (OSError,ValueError):return
        if cv.get("ready_epoch")!=s["ready_epoch"] or cv.get("pawn_id")!=s["pawn_id"]:return
        if (q["bridge"]/"input-ready.json").exists():return
        native=native_log(q)
        require("PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED opt_in=1" in native,"writer suppression missing")
        matches=re.findall(r"PWGv3_PHYSICAL_PROBE ok=(\d+) bytes=(\d+) file=([^\r\n]+)",native)
        save_dir=q["root"]/"Saved"/"SaveGames";safe(save_dir)
        require(matches and all(ok=="1" and int(n)>0 and Path(path).parent==save_dir and not Path(path).exists() for ok,n,path in matches),"new writer physical evidence mismatch")
        require(save_dir.is_dir() and not list(save_dir.rglob("*.sav")),"new legacy save")
        require(s["state"]["game_instance"]=="/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C" and not s["state"]["persistence_enabled"],"new writer GI/persistence")
        require(not (q["root"]/"Saved"/"PWGv3Persistence").exists() and s["state"]["legacy_actor_count"]==0,"new writer persistence or legacy actor")
        guard()
        # Candidate was verified immediately before F7; recheck current identity before submission.
        now=state(q)
        require(now and now["pawn_id"]==s["pawn_id"] and now["ready_epoch"]==s["ready_epoch"] and c_ready(q,now),"writer observation became stale")
        report=dict(version=1,pid=q["p"].pid,nonce=q["nonce"],run_id=a.run,role=q["role"],commit=a.commit,build_id=a.dll_sha,connection_id=now["player_id"],pawn_epoch=now["pawn_epoch"],ready_epoch=now["ready_epoch"],scope="D2_known_writers_observed",legacy_writers_active=False,writer_paths=[str(save_dir)])
        dest=q["private"]/"writer-observation.json";tmp=q["private"]/"writer-observation.pending"
        require(not dest.exists() and not tmp.exists(),"writer observation occupied")
        (OUT/(q["role"]+"-reset-writer-evidence.json")).write_text(json.dumps(dict(report=report,actual_state=now,physical_probes=matches),indent=2))
        with tmp.open("x",encoding="utf-8") as f:json.dump(report,f);f.flush();os.fsync(f.fileno())
        os.replace(tmp,dest);issued.add(q["role"])
        log("new_writer_observation",role=q["role"],generation=now["pawn_epoch"],epoch=now["ready_epoch"])
    def collect():
        guard()
        for q,prev in zip((h,c),old):
            require(q["p"].poll() is None,"owned role exited during reset "+q["role"])
            s=state(q)
            if s and s["seq"]>lastseq[q["role"]]:
                lastseq[q["role"]]=s["seq"];rows.append(s)
                with (OUT/"reset-observations.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(s)+"\n")
            refresh(q,prev,s)
        for q in (h,c):
            raw=tail(q)
            m=re.search(r"J3_RESET_(?:PILOT_REFUSED|FAIL_CLOSED)[^\r\n]*",raw)
            require(not m,m.group(0) if m else "")
    deadline=time.monotonic()+45;newpair=None
    while time.monotonic()<deadline:
        collect()
        if "J3_RESET_AUTH_RELEASE " in tail(h) and "J3_RESET_AP_RELEASE " in tail(c):
            newpair=live_pair(old)
            if newpair:break
        time.sleep(.075)
    require(newpair,"reset incomplete: no bilateral native release and new full-ready pair within 45s")
    nh,nc,newobs=newpair
    (OUT/"reset-postpair.json").write_text(json.dumps(dict(host=nh,client=nc,observations=newobs,host_receipt=read_shared(h["bridge"]/"input-ready.json"),client_receipt=read_shared(c["bridge"]/"input-ready.json")),indent=2))
    require(issued=={"host","client"},"new writer observations not both issued")
    H,Cc=tail(h),tail(c)
    def single(raw,pattern,label):
        hits=list(re.finditer(pattern,raw))
        require(len(hits)==1,label+" count="+str(len(hits)))
        return hits[0]
    ep2=ep+1
    used=single(H,r"J3_RESET_PILOT_USED epoch=(\d+)\b","used")
    before_rows=re.findall(r"J3_RESET_PILOT_BEFORE epoch=(\d+) player=(\d+) generation=(\d+) capsule=(\d+) local=(\d+) common=(\d+) next_native=(\d+)",H)
    require(len(before_rows)==2,"pilot before pair count")
    expect_before={(ep,pidH,sh["pawn_epoch"],ng_clock(sh,"host",pidH)["own_id"],1),(ep,pidC,sc["pawn_epoch"],ng_clock(sc,"client",pidC)["own_id"],0)}
    require({tuple(map(int,m[:5])) for m in before_rows}==expect_before and len({m[5:] for m in before_rows})==1,"pilot actual old pair mismatch")
    start=single(H,r"J3_RESET_PILOT_STARTED epoch=(\d+) id=([0-9A-Fa-f-]+)","started")
    rid=start[2];require(int(start[1])==int(used[1])==ep,"old epoch")
    def event(raw,marker,epoch,extra=""):
        return single(raw,marker+r" epoch="+str(epoch)+extra+r" id="+re.escape(rid)+r"\b",marker)
    awaitold=event(H,"J3_RESET_AWAIT_OLD_ACK",ep)
    oldclosed=event(Cc,"J3_RESET_CLIENT_OLD_CLOSED",ep)
    ack=event(H,"J3_RESET_OLD_ACK",ep)
    seal=single(H,r"GP020D32_RESET_SEAL epoch="+str(ep)+r" app_frame=(\d+) players=2 confirmed_events=\d+","old seal")
    fixture=event(H,"J3_RESET_NEW_FIXTURE_READY",ep2,r" seed=847")
    boot=single(H,r"J3_RESET_BOOTSTRAP epoch="+str(ep2)+r" native=(\d+) frame=1 neutral=2","bootstrap")
    snap=event(H,"J3_RESET_SNAPSHOT_INSTALLED",ep2,r" serial=1 tx=1")
    staged=event(H,"J3_RESET_RESUME_STAGED",ep2,r" common=2 native=(\d+) origin=(\d+)")
    observed=event(H,"J3_RESET_NATIVE_PAIR_OBSERVED",ep2,r" publish=(\d+) observed=(\d+)")
    agreed=event(H,"J3_RESET_RESUME_AGREED",ep2,r" common=2 native=(\d+)")
    apwait=event(Cc,"J3_RESET_RESUME_WAIT_NATIVE_AP",ep2,r" common=2 native=(\d+)")
    auth=event(H,"J3_RESET_AUTH_RELEASE",ep2,r" native=(\d+)")
    ap=event(Cc,"J3_RESET_AP_RELEASE",ep2,r" native=(\d+)")
    require(used.start()<seal.start()<awaitold.start()<start.start()<ack.start()<fixture.start()<boot.start()<snap.start()<staged.start()<observed.start()<agreed.start()<auth.start(),"host reset sequence")
    require(oldclosed.start()<apwait.start()<ap.start(),"client reset sequence")
    F=int(auth[1]);require(int(staged[1])==int(agreed[1])==int(apwait[1])==F and int(ap[1])>F and int(observed[2])==int(observed[1])+1 and int(boot[1])==int(staged[2]),"native release/origin mapping")
    ready2=single(H,r"J3H_READY player="+str(pidC)+r" epoch="+str(ep2)+r" protocol=5","new authority ready")
    agree2=single(Cc,r"J3H_CLIENT_AGREEMENT epoch="+str(ep2)+r" player="+str(pidC)+r" protocol=5","new client agreement")
    require(fixture.start()<ready2.start()<snap.start() and oldclosed.start()<agree2.start()<apwait.start(),"new agreement sequence")
    hd2=single(H,r"J3_SERVER_CONTENT tx=1 digest=([0-9a-f]{64})","new field digest")[1]
    cd2=single(Cc,r"J3_CLIENT_CONTENT tx=1 digest=([0-9a-f]{64})","new client field digest")[1]
    require(hd2==cd2,"new field digest mismatch")
    single(H,r"J3_SERVER_CLIENT_INSTALLED player="+str(pidC)+r" tx=1 serial=1\b","new install receipt")
    single(Cc,r"J3_CUTOVER_PRESENTED serial=1 tx=1 ","new presentation")
    require(re.findall(r"GP020D32_COMMON frame=(\d+) native_frame=(\d+) players=(\d+)",H[seal.end():boot.start()])==[("1",boot[1],"2")],"old or premature domain step")
    require(not re.search(r"GP020D32_COMMON frame=\d+",H[boot.end():auth.start()]),"domain advanced during hold")
    # Require real authoritative frame stream after F and live AP prediction.
    def frames():
        H2=tail(h);C2=tail(c)
        after=H2[H2.index("J3_RESET_AUTH_RELEASE "):]
        stream=[tuple(map(int,x)) for x in re.findall(r"GP020D32_COMMON frame=(\d+) native_frame=(\d+) players=(\d+)",after)]
        require(all(p==2 and n==F+k-2 for k,n,p in stream),"non-monotonic common/native continuation")
        require(all(b[0]==a[0]+1 for a,b in zip(stream,stream[1:])),"duplicate or missing common frame")
        if len(stream)<60 or stream[0]!=(2,F,2):return False
        for pid in (pidH,pidC):
            if not re.search(r"GP020D32_COMMIT player_id="+str(pid)+r" role=3 native_frame="+str(F)+r"[^\r\n]*resim=0[^\r\n]*seed_epoch="+str(ep2)+r" seed_frame=2\b",after):return False
        if not re.search(r"J3H_CLIENT_PREDICT epoch="+str(ep2)+r" frame=\d+",C2):return False
        own=ng_clock(nc,"client",pidC)["own_id"]
        archives=lambda raw,loading:[tuple(map(int,x)) for x in re.findall(archive_re,raw) if int(x[0])==loading and int(x[1])==ep2 and int(x[4])==own and int(x[2])>=2 and int(x[7])==1]
        host_saves={x[1:] for x in archives(H2,0)}
        return bool(host_saves.intersection(x[1:] for x in archives(C2,1)))
    deadline=time.monotonic()+8
    while time.monotonic()<deadline:
        collect()
        if frames():break
        time.sleep(.09)
    require(frames(),"60 consecutive resumed frames / pair native commits / actual NP5 save-load not proven")
    record("RESET_NATIVE_RELEASE",True,old_epoch=ep,new_epoch=ep2,reset_id=rid,first_native=F,field_digest=hd2,old_pair=pair,new_pair=newobs)
    # One independent real motion pulse per role; same new generation and native seeds.
    for q,pid in ((h,pidH),(c,pidC)):
        owned_census();z=live_pair(old);require(z,"new live pair lost before movement")
        index=0 if q is h else 1
        state0=z[index];x0=state0["state"]["position_cm"]["x"]
        host0=next(x for x in dyn(z[0])["actual_roots"] if x["player_id"]==pid)["x"]
        base_frame=ng_clock(z[index],q["role"],pid)["seed_frame"]
        driven=False
        def during_pulse(_):
            nonlocal driven
            sample=state(h)
            if sample:
                own=ng_clock(z[index],q["role"],pid)["own_id"]
                driven=driven or any(o.get("pawn") and o.get("player_id")==pid and o.get("id")==own and o.get("world_epoch")==ep2 and o.get("world_frame",0)>base_frame and o.get("drive_intent") and abs(o.get("target_x_mps",0))>.01 for o in dyn(sample).get("objects",[]))
                if driven:
                    (OUT/("reset-motion-drive-"+q["role"]+".json")).write_text(json.dumps(sample,indent=2))
            return False
        post(q,"D",.35,during_pulse)
        deadline=time.monotonic()+3;motion=hostmotion=0.;last=None
        while time.monotonic()<deadline:
            collect();v=live_pair(old)
            if v:
                last=v[index]
                with (OUT/('reset-motion-'+q['role']+'.jsonl')).open('a',encoding='utf-8') as f:f.write(json.dumps(dict(host=v[0],client=v[1]))+'\n')
                motion=max(motion,abs(last["state"]["position_cm"]["x"]-x0))
                hostmotion=max(hostmotion,abs(next(x for x in dyn(v[0])["actual_roots"] if x["player_id"]==pid)["x"]-host0))
                own=ng_clock(v[index],q["role"],pid)["own_id"]
                driven=driven or any(o.get("pawn") and o.get("player_id")==pid and o.get("id")==own and o.get("world_epoch")==ep2 and o.get("world_frame",0)>base_frame and o.get("drive_intent") and abs(o.get("target_x_mps",0))>.01 for o in dyn(v[0]).get("objects",[]))
                if motion>5 and hostmotion>5 and driven:break
            time.sleep(.09)
        record("RESET_NATIVE_MOTION_"+q["role"],motion>5 and hostmotion>5 and driven,local_cm=motion,authority_cm=hostmotion,drive_observed=driven,player=pid,generation=state0["pawn_epoch"])
        require(motion>5 and hostmotion>5 and driven,"real resumed motion not proven "+q["role"])
    require(frames() and live_pair(old),"new pair/continuation lost after movement")
    collect()
    record("RESET_MP_SCOPED",True,reset_id=rid,old_epoch=ep,new_epoch=ep2,host_pid=h["p"].pid,client_pid=c["p"].pid,scope="native reset and bilateral movement; no late join or H04 claim")
    # Request normal close of both owned games only after evidence; do not score logout.
    for q in (c,h):request_close(q)
    for q in (c,h):close(q)

guard();protected();require(w.shared_digest(DLL)==a.dll_sha and not w.busy(),"DLL mismatch or UE slot occupied")
class ObservedJob:
    def add(self,p): pass
    def close(self):require(all(q["p"].poll() is not None for q in owned),"owned game still running; restoration blocked")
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
    job.close()
    guard();protected()
    summary=dict(mode=a.mode,commit=a.commit,build=a.dll_sha,results=results,closed=[q.get("closed") for q in owned],production_saves_match=True,protected_files=len(candidate),failure=failure)
    (OUT/"summary.json").write_text(json.dumps(summary,indent=2));log("final",**summary)
if failure:raise SystemExit(2)
