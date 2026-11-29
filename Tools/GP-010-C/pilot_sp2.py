import os, sys, json, time, subprocess, hashlib, traceback, uuid
from pathlib import Path
from win import Windows, OwnedJob
from core import require
P=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18")
R=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-010\20261129-GP010C-01\GP-010-C")
RUN=R.parent.name
BASE=R.parent/"GP-010-B"/"roles"
EXE=Path(r"D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe")
MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
COMMIT="92701ef6ac1ae2829f41467324ab2e80f8bc8887"
w=Windows()
role="standalone"
root=BASE/role/"2"
bridge=root/"bridge"
out=R/"standalone-runtime-2"
out.mkdir(exist_ok=False)
def log(kind,**data):
    with (out/"events.jsonl").open("a",encoding="utf-8") as f:
        f.write(json.dumps(dict(kind=kind,utc=time.time(),**data))+"\n")
    print(kind,data,flush=True)
def hashes():
    return {str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
before=hashes()
expected={x["path"]:x["sha256"].lower() for x in json.loads((R/"before-build-private.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
require(before==expected,"production saves baseline drift")
require(not w.busy(),"UE slot occupied")
pre=json.loads((R/"standalone-preprobe-2"/"preprobe-standalone-2"/"probe-result-private.json").read_text())
require(pre["root"].casefold()==str(root/"Saved").casefold() and pre["payload"] and pre["delete"] and not Path(pre["physical_file"]).exists(),"external probe missing")
require(not any((root/"Saved"/"SaveGames").glob("*.sav")),"preexisting saves")
bridge.mkdir(exist_ok=False)
for q in (root,bridge,*root.parents):
    require(not q.lstat().st_file_attributes & 1024,"reparse")
nonce=uuid.uuid4().hex
dll=P/"Plugins"/"AST_PWGv3"/"Binaries"/"Win64"/"UnrealEditor-AST_PWGv3.dll"
build=hashlib.sha256(dll.read_bytes()).hexdigest()
args=[str(EXE),str(P/"AST_V1_18.uproject"),MAP,"-game","-UserDir="+str(root),"-PWGv3Harness","-PWGv3Sandbox","-PWGv3ExpectedSavedDir="+str(root/"Saved"),"-PWGv3Run="+RUN,"-PWGv3Role="+role,"-PWGv3Evidence="+str(bridge),"-PWGv3Nonce="+nonce,"-PWGv3Commit="+COMMIT,"-PWGv3Build="+build,"-DisablePlugins=LudusAI","-windowed","-ResX=1280","-ResY=720","-d3d12","-nosplash","-nosound","-SCCProvider=None","-abslog="+str(root/"UE.log")]
(out/"launch.json").write_text(json.dumps(args,indent=2))
job=OwnedJob();p=None;h=None;owned=set();downs=set()
def guard():
    require(p.poll() is None,"process exited")
    require(h and w.owner(h)==p.pid and w.foreground()==h,"foreign foreground")
    require(hashes()==before,"production saves drift")
def sample(label,capture=False):
    for _ in range(10):
        try:st=json.loads((bridge/"state.json").read_text());break
        except (OSError,ValueError):time.sleep(.02)
    else:raise RuntimeError("no complete state")
    require(st["pid"]==p.pid and st["nonce"]==nonce,"state identity mismatch")
    (out/(label+".json")).write_text(json.dumps(st,indent=2))
    if capture:
        require(w.foreground()==h and w.owner(h)==p.pid,"capture focus")
        subprocess.check_call(["powershell","-NoProfile","-ExecutionPolicy","Bypass","-File",str(R/"capture-window.ps1"),"-TargetPid",str(p.pid),"-Out",str(out/(label+".png"))],stdout=subprocess.DEVNULL,timeout=10,creationflags=subprocess.CREATE_NO_WINDOW)
        require(w.foreground()==h and w.owner(h)==p.pid,"capture focus changed")
    return st
def hold(keys,seconds,label):
    guard()
    for k in keys:w.pre_down(k)
    sample(label+"-before",True)
    try:
        for k in keys:
            guard();w.send(k,True);downs.add(k);log("key_down",key=k)
        end=time.monotonic()+seconds
        did=False
        while time.monotonic()<end:
            guard()
            if not did and time.monotonic()>end-seconds/2:
                sample(label+"-during",False);did=True
            time.sleep(.04)
    finally:
        for k in tuple(downs):w.send(k,False);downs.remove(k);log("key_up",key=k)
    time.sleep(.25)
    guard()
    sample(label+"-after",True)
try:
    with (out/"stdout.log").open("wb") as f:
        p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
        job.add(p)
        log("launch",pid=p.pid)
        end=time.monotonic()+100
        while time.monotonic()<end:
            require(p.poll() is None,"UE exited during startup")
            require(hashes()==before,"production saves drift")
            if (bridge/"state.json").exists():
                s=sample("startup")
                if s["possessed"] and s["input_enabled"]:break
            time.sleep(.25)
        else:raise RuntimeError("actual input-ready missing")
        h=w.target(p.pid);owned.add(h)
        focus_end=time.monotonic()+8
        while time.monotonic()<focus_end and w.foreground()!=h:time.sleep(.1)
        require(w.foreground()==h,"foreign foreground; no physical input")
        log("ready",state=s)
        sample("initial",True)
        hold(["A"],1.75,"left-wall")
        hold(["A","W"],1.5,"attempt-bypass-w")
        hold(["A","S"],1.5,"attempt-bypass-s")
        hold(["D"],1.2,"right")
        hold(["SPACE"],.6,"jump")
        time.sleep(1.0);sample("land",True)
        hold(["W"],1.0,"depth-w")
        hold(["S"],1.0,"depth-s")
        log("pilot_actions_complete")
except BaseException as e:
    log("blocked",error=str(e),traceback=traceback.format_exc())
finally:
    for k in tuple(downs):
        w.send(k,False);downs.remove(k)
    if p is not None and p.poll() is None:
        w.close(p)
        try:p.wait(15)
        except subprocess.TimeoutExpired:p.kill();p.wait(10)
    job.close()
    after=hashes()
    log("final",pid=p.pid if p else None,exit=p.returncode if p else None,production_saves_match=after==before,remaining_owned_keys=list(downs),role_saves=[str(s) for s in (root/"Saved"/"SaveGames").glob("*.sav")])
    require(after==before,"production saves drift")