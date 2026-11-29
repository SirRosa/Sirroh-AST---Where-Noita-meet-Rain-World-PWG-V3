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
ap.add_argument("--phase",choices=("restore",),required=True)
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
OUT=R/("mp-native-02-"+a.phase);OUT.mkdir(exist_ok=False)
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
        "-PWGv3Harness","-PWGv3Sandbox","-PWGv3D2Pilot","-PWGv3ExpectedSavedDir="+str(root/"Saved"),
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
job=OwnedJob()
status="FAIL"
try:
    require(a.phase=="restore","this retry consumes only the verified prior save")
    if a.phase=="restore":
        prior=R/"mp-native-01-capture"
        hs=json.loads((prior/"saved-host.json").read_text());cs=json.loads((prior/"saved-client.json").read_text())
        summary=json.loads((prior/"summary.json").read_text())
        require(summary["status"]=="FAIL" and not summary["remaining_owned"],"unexpected source summary")
        require(all(x["exit"]==0 for x in summary["attempts"]),"source process proof")
        require(any(x["role"]=="host" and x["attempt"]==1 and x["pid"]==9500 for x in summary["attempts"]),"source process identity")
        rows=[json.loads(line) for line in (prior/"events.jsonl").read_text().splitlines() if line.strip()]
        sv=next(x["reply"] for x in rows if x.get("kind")=="command" and x.get("op")=="save")
        require(sv["pid"]==9500 and sv["status"]=="PASS" and sv["lifecycle_complete"] and sv["bytes"]==291,"source save proof")
        world=sv["world_id"];session=sv["session_id"]
        require(re.fullmatch(r"[a-f0-9]{32}",world) and re.fullmatch(r"[a-f0-9]{32}",session),"invalid transfer IDs")
        require(hs["pid"]==9500 and cs["pid"]==16412 and hs["seed"]==cs["seed"]==847 and hs["scenario"]==cs["scenario"]=="GP010A_Control","source observations")
        A=(hs["state"]["profile_id"],hs["state"]["persistent_player_id"])
        B=(cs["state"]["profile_id"],cs["state"]["persistent_player_id"])
        require(len(set(A+B))==4 and all(re.fullmatch(r"[a-f0-9]{32}",x) for x in A+B),"source identities")
        old=BASE/"host"/"1"/"Saved"/"PWGv3Persistence"/"v1"/world/"snapshot-1.pwg"
        safe(old);data=old.read_bytes();sha=hashlib.sha256(data).hexdigest()
        require(sha=="a35b2ebe83b363f3096e3484f2a6789c8141fc5b50a016a0c44553bf4bbbbaec" and len(data)==291 and data.splitlines()[2:4]==[world.encode(),session.encode()],"source integrity")
        lines=data.decode("ascii").splitlines()
        require(lines[:2]==["PWG3TEST","1"] and lines[4:6]==["847","GP010A_Control"] and lines[7]=="2","source grammar")
        records={tuple(line.split()[:2]):tuple(map(int,line.split()[2:])) for line in lines[8:10]}
        require(records=={A:(-9600,1150,101),B:(-7600,1150,202)},"source player records")
        prior_host=BASE/"host"/"1"
        life=[json.loads(line) for line in (prior_host/"bridge"/"lifecycle.jsonl").read_text().splitlines()]
        require(len(life)==2 and life[0]["event"]=="save_begin" and life[1]["event"]=="save_end" and life[1]["status"]=="PASS" and life[1]["bytes"]==291 and life[0]["operation_id"]==life[1]["operation_id"],"source lifecycle")
        transfer=dict(source_run=a.run,source_role="host",source_attempt=1,source_session=session,world_id=world,source_pid=9500,source_stopped=True,bytes=len(data),sha256=sha,approved_by="local test supervisor",destination_role="host",destination_attempt=3,original_capture_status="FAIL_IPC_PUBLICATION",source_save_verified=True)
        (OUT/"transfer-approved-private.json").write_text(json.dumps(transfer,indent=2))
        h=launch("host",3,True);w.loopback(h["p"].pid,17783)
        c=launch("client",4,False)
        second=cmd(h,"init",world_id=world);require(second["session_id"]!=session,"session reused")
        cmd(h,"import",expected="DENIED",bytes_hex=data.hex(),sha256=sha,source_session=uuid.uuid4().hex)
        cmd(h,"import",bytes_hex=data.hex(),sha256=sha,source_session=session)
        # Swap principals and reverse grant order across restart.
        bind(h,h,B,"bound-B-host")
        bind(h,c,A,"bound-A-client")
        v=cmd(h,"load");require(v["lifecycle_complete"] and v["bytes"]==len(data),"load evidence")
        h2=actual(h,"restored-host-B",B,202,-760)
        c2=actual(c,"restored-client-A",A,101,-960)
        match_peers(h,c,"restored",h2,c2)
        for actual_state,source_state in ((h2,cs),(c2,hs)):
            require(all(abs(actual_state["state"]["position_cm"][k]-source_state["state"]["position_cm"][k])<=1 for k in ("x","z")),"restore position")
        require(not (c["root"]/"Saved"/"PWGv3Persistence").exists(),"client persistence writer")
        require(snapshot(h,world).read_bytes()==data and old.read_bytes()==data,"snapshot bytes changed")
        # Explicit incomplete write in isolated namespace: previous snapshot unchanged,
        # store either refuses new save or retains the old committed generation.
        pending=old.parent/"snapshot-2.pwg.pending"
        require(not pending.exists(),"unexpected pending file")
        # Test on live destination only, not the historical source.
        pending=snapshot(h,world).parent/"snapshot-2.pwg.pending"
        with pending.open("xb") as f:f.write(b"partial")
        # Expected refusal is determined by the actual core policy.
        cmd(h,"save",expected="BAD_PATH")
        require(snapshot(h,world).read_bytes()==data,"prior snapshot lost")
        # Reconnect after role swap; the real host is now principal B.
        prior_connection=c["initial"]["player_id"]
        close(c)
        wait(h,lambda s:peer(s,prior_connection) is None)
        c=launch("client",5,False)
        require(c["initial"]["player_id"]!=prior_connection,"reconnect reused connection")
        bind(h,c,A,"reconnect-bound-A")
        hc=actual(h,"reconnect-host-B",B,202,-760)
        cc=actual(c,"reconnected-client-A",A,101,-960)
        match_peers(h,c,"reconnect",hc,cc)
        wait(c,lambda s:s["state"]["persistence_request_status"]=="DENIED")
        require(not (c["root"]/"Saved"/"PWGv3Persistence").exists(),"reconnect client persistence writer")
        require(snapshot(h,world).read_bytes()==data and old.read_bytes()==data,"snapshot bytes changed after reconnect")
        close(c);close(h)
        status="PASS_SCOPED_NATIVE_MP";log("MP_PASS",bytes=len(data),sha256=sha)
except BaseException as e:
    log("failure",error=repr(e));traceback.print_exc()
finally:
    for q in reversed(owned):
        if q["p"].poll() is None:
            try:close(q)
            except Exception as e:log("cleanup_error",error=repr(e))
    job.close();guard()
    summary=dict(status=status,production_saves_match=True,remaining_owned=[q["p"].pid for q in owned if q["p"].poll() is None],
        attempts=[dict(pid=q["p"].pid,role=q["role"],attempt=q["attempt"],exit=q["p"].poll()) for q in owned],physical_input=False,hud=False)
    (OUT/"summary.json").write_text(json.dumps(summary,indent=2))
    print(json.dumps(summary),flush=True)
require(status==("PASS_SCOPED_MP_CAPTURE" if a.phase=="capture" else "PASS_SCOPED_NATIVE_MP"),"MP test failed")
