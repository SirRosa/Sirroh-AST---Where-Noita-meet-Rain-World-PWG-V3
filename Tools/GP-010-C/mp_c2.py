import json,time,subprocess,hashlib,traceback,uuid,os
from pathlib import Path
from win import Windows,OwnedJob
from core import require
P=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18");R=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-010\20261129-GP010C-01\GP-010-C")
RUN=R.parent.name; BASE=R.parent/"GP-010-B"/"roles"
EXE=Path(r"D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe")
CMD=EXE.with_name("UnrealEditor-Cmd.exe")
MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
COMMIT="977b180e9775a87fcb85fdee94ee5d71ef8f8132"
w=Windows();out=R/"mp-runtime-2";out.mkdir(exist_ok=False);port=17779
build=hashlib.sha256((P/"Plugins"/"AST_PWGv3"/"Binaries"/"Win64"/"UnrealEditor-AST_PWGv3.dll").read_bytes()).hexdigest()
def log(kind,**data):
    with (out/"events.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(dict(kind=kind,utc=time.time(),**data))+"\n")
    print(kind,data,flush=True)
def hashes():
    return {str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
before=hashes()
expected={x["path"]:x["sha256"].lower() for x in json.loads((R/"before-build-private.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
require(before==expected,"production saves baseline drift")
require(not w.busy(),"UE slot occupied")
def guard():
    require(hashes()==before,"production saves drift")
def probe(role,attempt):
    root=BASE/role/str(attempt);root.mkdir(parents=True,exist_ok=False)
    for q in (root,*root.parents):require(not q.lstat().st_file_attributes & 1024,"reparse")
    ev=out/("preprobe-"+role+"-"+str(attempt));ev.mkdir()
    env=dict(os.environ,PWGV3_EXPECTED_SAVED=str(root/"Saved"),PWGV3_EVIDENCE=str(ev))
    args=[str(CMD),str(P/"AST_V1_18.uproject"),"-run=PythonScript","-Script="+(R/"probe_c.py").as_posix(),"-UserDir="+str(root),"-DisablePlugins=LudusAI","-EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer","-unattended","-nullrhi","-nosound","-nosplash","-SCCProvider=None","-stdout","-FullStdOutLogOutput","-abslog="+str(ev/"UE.log"),"-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorLoadingSavingSettings]:bAutoSaveEnable=False,[/Script/UnrealEd.EditorLoadingSavingSettings]:bMonitorContentDirectories=False"]
    with (ev/"stdout.log").open("wb") as f:
        p=subprocess.Popen(args,env=env,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
        log("probe_launch",role=role,attempt=attempt,pid=p.pid)
        try:
            end=time.monotonic()+120
            while p.poll() is None:
                guard();require(time.monotonic()<end,"probe timeout");time.sleep(.5)
            require(p.returncode==0,"probe exit "+str(p.returncode))
        finally:
            if p.poll() is None:p.kill();p.wait(10)
    q=json.loads((ev/"probe-result-private.json").read_text())
    require(q["payload"] and q["delete"] and not Path(q["physical_file"]).exists() and q["root"].casefold()==str(root/"Saved").casefold(),"probe mismatch")
    require(hashlib.sha256((ev/"probe-synthetic.sav").read_bytes()).hexdigest()==q["sha256"],"probe hash mismatch")
    log("probe_verified",role=role,attempt=attempt,size=q["size"],sha256=q["sha256"])
    return root
job=OwnedJob();owned=[]
def launch(role,attempt):
    root=BASE/role/str(attempt);bridge=root/"bridge";bridge.mkdir()
    nonce=uuid.uuid4().hex;dest=MAP+"?listen" if role=="host" else "127.0.0.1:"+str(port)
    args=[str(EXE),str(P/"AST_V1_18.uproject"),dest,"-game","-UserDir="+str(root),"-PWGv3Harness","-PWGv3Sandbox","-PWGv3ExpectedSavedDir="+str(root/"Saved"),"-PWGv3Run="+RUN,"-PWGv3Role="+role,"-PWGv3Evidence="+str(bridge),"-PWGv3Nonce="+nonce,"-PWGv3Commit="+COMMIT,"-PWGv3Build="+build,"-DisablePlugins=LudusAI","-windowed","-ResX=1280","-ResY=720","-d3d12","-nosplash","-nosound","-SCCProvider=None","-MULTIHOME=127.0.0.1","-Port="+str(port),"-abslog="+str(root/"UE.log")]
    (root/"launch.json").write_text(json.dumps(args,indent=2))
    with (root/"stdout.log").open("wb") as f:
        p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
    owned.append(p);job.add(p);log("launch",role=role,attempt=attempt,pid=p.pid)
    return dict(p=p,root=root,nonce=nonce,role=role,attempt=attempt)
def state(q):
    p=q["p"];require(p.poll() is None,q["role"]+" exited "+str(p.returncode))
    f=q["root"]/"bridge"/"state.json"
    if not f.exists():return None
    try:s=json.loads(f.read_text())
    except (OSError,ValueError):return None
    require(s["pid"]==p.pid and s["nonce"]==q["nonce"] and s["role"]==q["role"],"identity mismatch")
    return s
def wait_state(q,seconds=150):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        guard();s=state(q)
        if s and s["possessed"]:
            log("possessed",role=q["role"],attempt=q["attempt"],id=s["player_id"],input=s["input_enabled"])
            return s
        time.sleep(.5)
    raise RuntimeError("no possessed state "+q["role"])
def close(q):
    p=q["p"]
    if p.poll() is None:
        w.close(p)
        try:p.wait(15)
        except subprocess.TimeoutExpired:p.kill();p.wait(10)
    log("closed",role=q["role"],attempt=q["attempt"],pid=p.pid,exit=p.returncode)
def snap_pair(host,client,label,seconds):
    end=time.monotonic()+seconds
    count=0;last={}
    while time.monotonic()<end:
        guard();a=state(host);b=state(client)
        if a and b:
            now=time.time()
            row={"utc":now,"host":a,"client":b}
            with (out/(label+".jsonl")).open("a",encoding="utf-8") as f:f.write(json.dumps(row)+"\n")
            count+=1
            last=row
        time.sleep(.5)
    log("observed",label=label,seconds=seconds,samples=count,host_id=last.get("host",{}).get("player_id"),client_id=last.get("client",{}).get("player_id"))
    return last
try:
    for role,attempt in [("host",2),("client",1),("client",2)]:probe(role,attempt)
    host=launch("host",2);hs=wait_state(host)
    log("loopback",endpoints=w.loopback(host["p"].pid,port))
    client=launch("client",1);cs=wait_state(client)
    require(hs["player_id"]!=cs["player_id"],"duplicate identity")
    snap_pair(host,client,"joined-60s",60)
    close(client)
    # Observe the real host state without the departing peer.
    end=time.monotonic()+15
    while time.monotonic()<end:
        guard();a=state(host)
        if a and all(x["player_id"]!=cs["player_id"] for x in a["state"]["peers"]):
            (out/"after-disconnect.json").write_text(json.dumps(a,indent=2));log("disconnect_observed");break
        time.sleep(.5)
    client2=launch("client",2);cs2=wait_state(client2)
    require(cs2["player_id"]!=cs["player_id"],"ephemeral reconnect identity reused")
    snap_pair(host,client2,"reconnected",10)
    close(client2);close(host)
except BaseException as e:log("blocked",error=str(e),traceback=traceback.format_exc())
finally:
    for p in reversed(owned):
        if p.poll() is None:
            w.close(p)
            try:p.wait(15)
            except subprocess.TimeoutExpired:p.kill();p.wait(10)
    job.close()
    after=hashes()
    log("final",production_saves_match=after==before,exits={p.pid:p.returncode for p in owned},role_saves=[str(s) for s in BASE.rglob("*.sav")])
    require(after==before,"production saves drift")