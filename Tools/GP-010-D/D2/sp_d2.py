"""D2 native seam in real UE SP processes. No keyboard/mouse/HUD; no B2 approval."""
import argparse, ctypes as C, ctypes.wintypes as W, os, msvcrt, json, time, subprocess, hashlib, secrets, uuid, traceback, re
from pathlib import Path
from win import Windows, OwnedJob
from core import require

ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--engine",type=Path,required=True)
ap.add_argument("--run",required=True)
ap.add_argument("--commit",required=True)
ap.add_argument("--dll-sha",required=True)
a=ap.parse_args()
P=a.project.absolute()
R=P/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run/"GP-010-D"
BASE=R.parent/"GP-010-B"/"roles"
EXE=a.engine/"Engine"/"Binaries"/"Win64"/"UnrealEditor.exe"
MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
DLL=P/"Plugins"/"AST_PWGv3"/"Binaries"/"Win64"/"UnrealEditor-AST_PWGv3.dll"
w=Windows()
before={x["path"]:x["sha256"].lower() for x in json.loads((R/"protected-before-integration-private.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
def guard():
    now={str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
    require(len(before)==3 and now==before,"production save drift")
guard()
require(w.shared_digest(DLL)==a.dll_sha and not w.busy(),"DLL mismatch or UE slot occupied")
OUT=R/"sp-native-01";OUT.mkdir(exist_ok=False)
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
def read_shared(path):
    h=k.CreateFileW(str(path),0x80000000,7,None,3,0x08000000,None)
    if h==C.c_void_p(-1).value:raise OSError(C.get_last_error(),"CreateFileW")
    try:fd=msvcrt.open_osfhandle(h,os.O_RDONLY|os.O_BINARY)
    except BaseException:k.CloseHandle(h);raise
    with os.fdopen(fd,"rb") as f:return json.loads(f.read())
def state(q):
    try:s=read_shared(q["bridge"]/"state.json")
    except (OSError,ValueError):return None
    require(all(s.get(key)==val for key,val in dict(pid=q["p"].pid,nonce=q["nonce"],role="standalone",run_id=a.run,commit=a.commit,build_id=a.dll_sha,map=MAP).items()),"bridge identity mismatch")
    return s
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
def launch(attempt,enabled):
    guard();require(not w.busy(),"unexpected UE process")
    root=BASE/"standalone"/str(attempt);safe(root)
    ev=R/"preprobes"/("standalone-"+str(attempt));v=json.loads((ev/"verified.json").read_text())
    require(v["exit"]==0 and v["dll_sha"]==a.dll_sha and Path(v["root"])==root,"preprobe mismatch")
    require(w.shared_digest(ev/"probe-synthetic.sav")==v["sha256"],"probe hash")
    require(not (root/"bridge").exists() and not (root/"d2-private").exists(),"not fresh")
    require(not list((root/"Saved"/"SaveGames").glob("*.sav")),"unexpected role save")
    bridge=root/"bridge";bridge.mkdir();private=root/"d2-private";protect(private)
    nonce=uuid.uuid4().hex
    args=[str(EXE),str(P/"AST_V1_18.uproject"),MAP,"-game","-UserDir="+str(root),
        "-PWGv3Harness","-PWGv3Sandbox","-PWGv3D2Pilot","-PWGv3ExpectedSavedDir="+str(root/"Saved"),
        "-PWGv3Run="+a.run,"-PWGv3Role=standalone","-PWGv3Evidence="+str(bridge),"-PWGv3Nonce="+nonce,
        "-PWGv3Commit="+a.commit,"-PWGv3Build="+a.dll_sha,"-DisablePlugins=LudusAI","-windowed",
        "-ResX=1280","-ResY=720","-WinX=40","-WinY=40","-d3d12","-nosplash","-nosound","-SCCProvider=None",
        "-MULTIHOME=127.0.0.1","-Port=17782","-abslog="+str(root/"UE.log")]
    if enabled:args.append("-PWGv3Persistence")
    (root/"launch.json").write_text(json.dumps(args,indent=2))
    with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
    q=dict(p=p,root=root,bridge=bridge,private=private,nonce=nonce,seq=0,attempt=attempt,enabled=enabled)
    owned.append(q);job.add(p)
    log("launch",attempt=attempt,pid=p.pid,enabled=enabled)
    q["initial"]=wait(q,ready,seconds=180)
    log("actual_ready",attempt=attempt,pid=p.pid,connection=q["initial"]["player_id"],position=q["initial"]["state"]["position_cm"])
    return q
def cmd(q,op,expected="PASS",**fields):
    guard();require(q["p"].poll() is None,"process not running")
    q["seq"]+=1
    request=q["private"]/"request.json";tmp=q["private"]/"request.pending"
    require(not request.exists() and not tmp.exists(),"request occupied")
    data=dict(version=1,pid=q["p"].pid,seq=q["seq"],run_id=a.run,nonce=q["nonce"],op=op,**fields)
    with tmp.open("x",encoding="utf-8") as f:json.dump(data,f);f.flush();os.fsync(f.fileno())
    os.replace(tmp,request)
    deadline=time.monotonic()+25
    while time.monotonic()<deadline:
        guard();require(q["p"].poll() is None,"UE exited during command")
        try:v=read_shared(q["private"]/"reply.json")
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
    log("closed",attempt=q["attempt"],pid=p.pid,exit=p.returncode)
    require(p.returncode==0,"unclean exit")
    guard()
    require(not list((q["root"]/"Saved"/"SaveGames").glob("*.sav")),"legacy save detected")
def bind(q,profile,player):
    connection=q["initial"]["player_id"].lower();token=secrets.token_hex(32)
    cmd(q,"issue",connection_id=connection,token=token,profile_id=profile,persistent_player_id=player)
    cmd(q,"redeem",connection_id=connection,token=token)
    cmd(q,"redeem",expected="DENIED",connection_id=connection,token=token)
    return observe(q,"bound-"+str(q["attempt"]),lambda s:s["state"]["persistent_player_id"]==player)
def reset(q,seed,scene,x):
    return cmd(q,"reset",seed=seed,scenario=scene,x=x,z=115)
def settled(q,seed,scene):
    return observe(q,"settled-"+str(q["attempt"])+"-"+str(seed),lambda s:s["state"]["fixture_ready"] and s["seed"]==seed and s["scenario"]==scene and s["state"].get("grounded"))
def snapshots(q,world):
    base=q["root"]/"Saved"/"PWGv3Persistence"/"v1"/world
    safe(base)
    return sorted(base.glob("snapshot-*.pwg"))
job=OwnedJob()
status="FAIL"
try:
    # Default mode (explicit diagnostic seam only; persistence flag absent).
    world0=uuid.uuid4().hex;q=launch(1,False)
    cmd(q,"init",world_id=world0)
    reset(q,847,"GP010A_Control",-960)
    settled(q,847,"GP010A_Control")
    cmd(q,"save",expected="DISABLED")
    require(not (q["root"]/"Saved"/"PWGv3Persistence").exists(),"ephemeral writer")
    close(q)
    log("ephemeral_verified")
    # Actual enabled save, mutate fixture then close.
    world=uuid.uuid4().hex;profile=uuid.uuid4().hex;player=uuid.uuid4().hex
    q=launch(2,True);initial=cmd(q,"init",world_id=world)
    session=initial["session_id"];bind(q,profile,player)
    reset(q,847,"GP010A_Control",-960)
    saved=settled(q,847,"GP010A_Control")
    cmd(q,"mark",connection_id=q["initial"]["player_id"].lower(),marker=101)
    saved=observe(q,"before-save",lambda s:s["state"]["persistence_marker"]==101 and s["state"]["grounded"])
    v=cmd(q,"save");require(v["lifecycle_complete"] and v["bytes"]>0,"save evidence")
    files=snapshots(q,world);require(len(files)==1,"one committed snapshot")
    old=files[0];data=old.read_bytes();sha=hashlib.sha256(data).hexdigest()
    require(len(data)==v["bytes"],"save byte count")
    reset(q,123,"GP010F_Climb",-800)
    mutated=settled(q,123,"GP010F_Climb")
    require(mutated["state"]["persistence_marker"]==0 and abs(mutated["state"]["position_cm"]["x"]-saved["state"]["position_cm"]["x"])>100,"mutation not observed")
    require(snapshots(q,world)==[old] and hashlib.sha256(old.read_bytes()).hexdigest()==sha,"reset autosaved")
    close(q)
    require(q["p"].poll()==0 and hashlib.sha256(old.read_bytes()).hexdigest()==sha,"source process or hash mismatch")
    safe(old);require(old.parent==q["root"]/"Saved"/"PWGv3Persistence"/"v1"/world and old.name=="snapshot-1.pwg","source namespace")
    transfer=dict(source_run=a.run,source_role="standalone",source_attempt=2,source_session=session,world_id=world,
                  source_pid=q["p"].pid,source_stopped=True,bytes=len(data),sha256=sha,approved_by="local test supervisor",
                  destination_role="standalone",destination_attempt=3)
    (OUT/"transfer-approved-private.json").write_text(json.dumps(transfer,indent=2))
    # Fresh process/root, verified bytes only, no old root or legacy copy.
    q=launch(3,True);new=cmd(q,"init",world_id=world)
    require(new["session_id"]!=session,"session reused")
    cmd(q,"import",expected="DENIED",bytes_hex=data.hex(),sha256="0"*64,source_session=session)
    wrong=data.replace(b"PWG3TEST\n1\n",b"PWG3TEST\n2\n",1)
    cmd(q,"import",expected="BAD_VERSION",bytes_hex=wrong.hex(),sha256=hashlib.sha256(wrong).hexdigest(),source_session=session)
    cmd(q,"import",bytes_hex=data.hex(),sha256=sha,source_session=session)
    cmd(q,"import",expected="CONFLICT",bytes_hex=data.hex(),sha256=sha,source_session=session)
    bind(q,profile,player)
    v=cmd(q,"load");require(v["lifecycle_complete"] and v["bytes"]==len(data),"load evidence")
    restored=observe(q,"restored",lambda s:s["state"]["fixture_ready"] and s["seed"]==847 and s["scenario"]=="GP010A_Control" and s["state"]["grounded"] and s["state"]["persistence_marker"]==101)
    for axis in ("x","z"):require(abs(restored["state"]["position_cm"][axis]-saved["state"]["position_cm"][axis])<=1,"restore X/Z mismatch")
    require(restored["state"]["persistent_player_id"]==player and restored["player_id"]!=saved["player_id"],"persistent identity")
    require(hashlib.sha256(old.read_bytes()).hexdigest()==sha and snapshots(q,world)[0].read_bytes()==data,"old or imported bytes changed")
    close(q);status="PASS_SCOPED_NATIVE_SP";log("SP_PASS",saved_bytes=len(data),sha256=sha)
except BaseException as e:
    log("failure",error=repr(e));traceback.print_exc()
finally:
    for q in owned:
        if q["p"].poll() is None:
            try:close(q)
            except Exception as e:log("cleanup_error",error=repr(e))
    job.close()
    guard()
    summary=dict(status=status,production_saves_match=True,remaining_owned=[q["p"].pid for q in owned if q["p"].poll() is None],
                 attempts=[dict(pid=q["p"].pid,attempt=q["attempt"],exit=q["p"].poll()) for q in owned],physical_input=False,hud=False)
    (OUT/"summary.json").write_text(json.dumps(summary,indent=2))
    print(json.dumps(summary),flush=True)
require(status=="PASS_SCOPED_NATIVE_SP","SP test failed")
