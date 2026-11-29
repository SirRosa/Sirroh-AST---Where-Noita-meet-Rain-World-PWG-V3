import json,time,subprocess,traceback,sys
from pathlib import Path
from win import Windows
from core import require
P=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18");R=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-010\20261129-GP010C-01\GP-010-C")
BASE=R.parent/"GP-010-B"/"roles"
w=Windows();out=R/"mp-physical-input";out.mkdir(exist_ok=False)
require(len(sys.argv)==3,"supply currently owned host and client PIDs from the supervisor, never historical PIDs")
targets={"host":(int(sys.argv[1]),BASE/"host"/"2"),"client":(int(sys.argv[2]),BASE/"client"/"1")}
def log(kind,**data):
    with (out/"events.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(dict(kind=kind,utc=time.time(),**data))+"\n")
    print(kind,data,flush=True)
def hashes():return {str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
before={x["path"]:x["sha256"].lower() for x in json.loads((R/"before-build-private.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
def state(role):
    pid,root=targets[role]
    p=root/"bridge"/"state.json"
    if not p.exists():return None
    try:s=json.loads(p.read_text())
    except (OSError,ValueError):return None
    require(s["pid"]==pid and s["role"]==role,"unexpected state identity")
    return s
hs={};downs=set()
def guard(role):
    h=hs[role];pid,_=targets[role]
    require(w.owner(h)==pid and w.foreground()==h,"foreign foreground/owner")
    require(hashes()==before,"production saves drift")
def sample(role,label,capture=True):
    guard(role)
    both={k:state(k) for k in targets}
    require(all(both.values()),"missing state")
    (out/(label+".json")).write_text(json.dumps(both,indent=2))
    if capture:
        h=hs[role]
        for x,y in [(0,0),(w.rect(h)[2]//2,w.rect(h)[3]//2)]:
            w.point(h,x,y)
        subprocess.check_call(["powershell","-NoProfile","-ExecutionPolicy","Bypass","-File",str(R/"capture-window.ps1"),"-TargetPid",str(targets[role][0]),"-Out",str(out/(label+".png"))],stdout=subprocess.DEVNULL,timeout=10,creationflags=subprocess.CREATE_NO_WINDOW)
        guard(role)
    return both
def hold(role,key,seconds,label):
    guard(role);w.pre_down(key)
    a=sample(role,label+"-before")
    try:
        guard(role);w.send(key,True);downs.add(key);log("key_down",role=role,key=key)
        end=time.monotonic()+seconds;did=False
        while time.monotonic()<end:
            guard(role)
            if not did and time.monotonic()>end-seconds/2:
                sample(role,label+"-during",False);did=True
            time.sleep(.025)
    finally:
        for k in tuple(downs):w.send(k,False);downs.remove(k);log("key_up",role=role,key=k)
    time.sleep(.2)
    b=sample(role,label+"-after")
    log("observed_delta",role=role,key=key,before=a[role]["state"]["position_cm"],after=b[role]["state"]["position_cm"])
try:
    end=time.monotonic()+100
    while time.monotonic()<end:
        a=state("host");b=state("client")
        if a and b and a["possessed"] and b["possessed"] and a["input_enabled"] and b["input_enabled"]:
            break
        time.sleep(.25)
    else:raise RuntimeError("actual client/host readiness missing")
    hs={k:w.target(v[0]) for k,v in targets.items()}
    owned=set(hs.values())
    require(w.foreground() in owned,"foreign foreground; no input")
    for role in ("client","host"):
        w.activate(hs[role],owned);guard(role)
        for key,dur in [("D",.75),("A",.75),("SPACE",.35),("W",.75),("S",.75)]:
            hold(role,key,dur,role+"-"+key)
        time.sleep(.6);sample(role,role+"-settled")
    log("finished_actions")
except BaseException as e:log("blocked",error=str(e),traceback=traceback.format_exc())
finally:
    for k in tuple(downs):w.send(k,False);downs.remove(k)
    log("final",production_saves_match=hashes()==before,remaining_owned_keys=list(downs))