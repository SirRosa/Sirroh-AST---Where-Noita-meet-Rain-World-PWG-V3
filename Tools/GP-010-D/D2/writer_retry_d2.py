"""D2 native seam in real UE MP processes. No keyboard/mouse/HUD; no B2 approval."""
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
OUT=R/"mp-writer-02";OUT.mkdir(exist_ok=False)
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
    require(all(s.get(key)==val for key,val in dict(pid=q["p"].pid,nonce=q["nonce"],role=q["role"],run_id=a.run,commit=a.commit,build_id=a.dll_sha,map=MAP).items()),"bridge identity mismatch")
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
def launch(role,attempt,enabled):
    guard()
    if role=="host":require(not w.busy(),"unexpected UE process")
    else:require(any(q["role"]=="host" and q["p"].poll() is None for q in owned),"no owned host")
    root=BASE/role/str(attempt);safe(root)
    ev=R/"preprobes"/(role+"-"+str(attempt));v=json.loads((ev/"verified.json").read_text())
    require(v["exit"]==0 and v["dll_sha"]==a.dll_sha and Path(v["root"])==root,"preprobe mismatch")
    require(w.shared_digest(ev/"probe-synthetic.sav")==v["sha256"],"probe hash")
    require(not (root/"bridge").exists() and not (root/"d2-private").exists(),"not fresh")
    require(not list((root/"Saved"/"SaveGames").glob("*.sav")),"unexpected role save")
    bridge=root/"bridge";bridge.mkdir();private=root/"d2-private";protect(private)
    nonce=uuid.uuid4().hex
    dest=MAP+"?listen" if role=="host" else "127.0.0.1:17783"
    args=[str(EXE),str(P/"AST_V1_18.uproject"),dest,"-game","-UserDir="+str(root),
        "-PWGv3Harness","-PWGv3Sandbox","-PWGv3D2Pilot","-PWGv3D2WriterPilot","-PWGv3ExpectedSavedDir="+str(root/"Saved"),
        "-PWGv3Run="+a.run,"-PWGv3Role="+role,"-PWGv3Evidence="+str(bridge),"-PWGv3Nonce="+nonce,
        "-PWGv3Commit="+a.commit,"-PWGv3Build="+a.dll_sha,"-DisablePlugins=LudusAI","-windowed",
        "-ResX=1280","-ResY=720","-WinX=40","-WinY=40","-d3d12","-nosplash","-nosound","-SCCProvider=None",
        "-MULTIHOME=127.0.0.1","-Port=17783","-abslog="+str(root/"UE.log")]
    if enabled:args.append("-PWGv3Persistence")
    if role=="client":args.append("-PWGv3D2DenyPilot")
    (root/"launch.json").write_text(json.dumps(args,indent=2))
    with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
    q=dict(p=p,root=root,bridge=bridge,private=private,nonce=nonce,seq=0,attempt=attempt,enabled=enabled,role=role)
    owned.append(q);job.add(p)
    log("launch",role=role,attempt=attempt,pid=p.pid,enabled=enabled)
    q["initial"]=wait(q,ready,seconds=240)
    log("actual_ready",role=role,attempt=attempt,pid=p.pid,connection=q["initial"]["player_id"],position=q["initial"]["state"]["position_cm"])
    return q
def cmd(q,op,expected="PASS",**fields):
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
        require(q["role"]=="host" and committed.is_file() and committed.stat().st_size>0 and committed.parent==q["root"]/"Saved"/"PWGv3Persistence"/"v1"/s["state"]["world_id"],"writer snapshot mismatch")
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
job=OwnedJob()
status="FAIL"
try:
    ui=(P/"Source"/"Sirroh_Reimagineg_v3"/"Private"/"UI"/"SirrohUISubsystem.cpp").read_bytes()
    require(hashlib.sha1(b"blob "+str(len(ui)).encode()+b"\0"+ui).hexdigest()=="fc365214b0a5498607014c12068c0a3553d724b3","DEC-015 source drift")
    A=(uuid.uuid4().hex,uuid.uuid4().hex);B=(uuid.uuid4().hex,uuid.uuid4().hex);world=uuid.uuid4().hex
    h=launch("host",5,True);w.loopback(h["p"].pid,17783)
    c=launch("client",7,False)
    cmd(h,"init",world_id=world)
    bind(h,h,A,"bound-A");bind(h,c,B,"bound-B")
    cmd(h,"reset",seed=847,scenario="GP010A_Control",x=-960,z=115)
    actual(h,"fixture-host",A,0,-960);actual(c,"fixture-client",B,0,-760)
    v=cmd(h,"save");require(v["lifecycle_complete"] and v["bytes"]>0,"actual save evidence")
    old=snapshot(h,world);sha=hashlib.sha256(old.read_bytes()).hexdigest()
    hr=observe_writers(h,"host-before-reset",old)
    cr=observe_writers(c,"client-before-reset")
    cmd(h,"reset",seed=123,scenario="GP010A_Control",x=-800,z=115)
    # Actual C readiness must be removed after reset, and a fresh scoped writer
    # observation must bind the new epoch and actual possession on each role.
    hs=actual(h,"after-reset-host",A,0,-800,123)
    cs=actual(c,"after-reset-client",B,0,-600,123)
    require(hs["ready_epoch"]==hr["ready_epoch"]+1 and cs["ready_epoch"]==cr["ready_epoch"]+1,"reset epoch")
    hr2=observe_writers(h,"host-after-reset",old);cr2=observe_writers(c,"client-after-reset")
    require(hr2["pawn_epoch"]>hr["pawn_epoch"] and cr2["pawn_epoch"]>cr["pawn_epoch"],"pawn epoch")
    life=h["bridge"]/"lifecycle.jsonl"
    deadline=time.monotonic()+20
    while time.monotonic()<deadline:
        rows=[json.loads(line) for line in life.read_text().splitlines() if line.strip()]
        rs=[x for x in rows if x["operation"]=="reset"]
        if len(rs)==2:break
        time.sleep(.2)
    require(len(rs)==2 and rs[0]["event"]=="reset_request" and rs[1]["event"]=="input_ready" and rs[1]["status"]=="PASS" and rs[0]["operation_id"]==rs[1]["operation_id"] and rs[1]["mono_ms"]>=rs[0]["mono_ms"],"reset lifecycle not paired")
    require(snapshot(h,world).read_bytes()==old.read_bytes() and hashlib.sha256(old.read_bytes()).hexdigest()==sha,"reset autosaved")
    log("reset_lifecycle",duration_ms=rs[1]["mono_ms"]-rs[0]["mono_ms"],actual=True)
    close(c);close(h)
    for q,first,second in ((h,hr,hr2),(c,cr,cr2)):
        native_log=(q["root"]/"UE.log").read_text(encoding="utf-8",errors="replace")
        for ready_file in (first,second):
            pattern=f"D2_WRITER_OBSERVATION accepted=1 legacy_active=0 paths={len(ready_file['writer_paths'])} pawn_epoch={ready_file['pawn_epoch']} ready_epoch={ready_file['ready_epoch']}"
            require(pattern in native_log,"native hook not evidenced after clean exit")
    require(not (h["bridge"]/"input-ready.json").exists() and not (c["bridge"]/"input-ready.json").exists(),"stale full readiness")
    status="PASS_SCOPED_WRITER_OBSERVATION";log("WRITER_PASS")
except BaseException as e:
    log("failure",error=repr(e));traceback.print_exc()
finally:
    for q in reversed(owned):
        if q["p"].poll() is None:
            try:close(q)
            except Exception as e:log("cleanup_error",error=repr(e))
    job.close();guard()
    summary=dict(status=status,production_saves_match=True,remaining_owned=[q["p"].pid for q in owned if q["p"].poll() is None],
        attempts=[dict(pid=q["p"].pid,role=q["role"],attempt=q["attempt"],exit=q["p"].poll()) for q in owned],physical_input=False,hud=False,approval=False)
    (OUT/"summary.json").write_text(json.dumps(summary,indent=2))
    print(json.dumps(summary),flush=True)
require(status=="PASS_SCOPED_WRITER_OBSERVATION","writer test failed")
