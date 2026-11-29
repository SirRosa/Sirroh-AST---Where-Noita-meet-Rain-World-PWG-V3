"""C2 live scoped pilot, reuses B's actual Windows input and ownership guard.
Start only after explicit user desktop consent; no B2 approval, D/F or production writer.
"""
import argparse, json, os, re, subprocess, time, uuid, threading, traceback, statistics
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
ap.add_argument("--mode",choices=("sp","mp"),required=True)
ap.add_argument("--attempt",type=int,required=True)
ap.add_argument("--desktop-approved",action="store_true")
ap.add_argument("--focus-timeout",type=float,default=90)
a=ap.parse_args()
require(a.desktop_approved,"explicit user desktop authorization required")
require(re.fullmatch(r"[A-Za-z0-9_-]{1,80}",a.run) and 1<=a.attempt<99 and 5<=a.focus_timeout<=120,"invalid arguments")
P=a.project.absolute()
R=P/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run/"GP-010-C2"
BASE=R.parent/"GP-010-B"/"roles"
EXE=a.engine/"Engine"/"Binaries"/"Win64"/"UnrealEditor.exe"
MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
DLL=P/"Plugins"/"AST_PWGv3"/"Binaries"/"Win64"/"UnrealEditor-AST_PWGv3.dll"
w=Windows();port=17781
before={x["path"]:x["sha256"].lower() for x in json.loads((R/"before-build-private.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
def hashes():
    return {str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
def guard():
    require(len(before)==3 and hashes()==before,"production save drift")
guard()
require(w.shared_digest(DLL)==a.dll_sha and not w.busy(),"DLL mismatch or UE slot occupied")
out=R/("live-"+a.mode+"-"+str(a.attempt));out.mkdir(exist_ok=False)
owned=[];inputs=[];observers=[];events=[]
def log(kind,**data):
    row=dict(kind=kind,utc=time.time(),t=time.monotonic(),**data)
    events.append(row)
    with (out/"events.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(row)+"\n")
    print(kind,json.dumps(data,ensure_ascii=True),flush=True)
def same_path(x,y):return os.path.normcase(os.path.normpath(x))==os.path.normcase(os.path.normpath(y))
def check_root(root,role,attempt):
    require(root.is_dir() and not (root/"bridge").exists(),"not a fresh preprobed role")
    for q in (root,*root.parents):require(not q.lstat().st_file_attributes & 1024,"reparse")
    ev=R/"preprobes"/(role+"-"+str(attempt))
    q=json.loads((ev/"verified.json").read_text())
    require(q["exit"]==0 and q["dll_sha"]==a.dll_sha and same_path(q["root"],str(root)),"preprobe mismatch")
    require(w.shared_digest(ev/"probe-synthetic.sav")==q["sha256"],"probe payload hash")
    require(not list((root/"Saved"/"SaveGames").glob("*.sav")),"unexpected role save")
def read_json(path):
    try:return json.loads(path.read_text(encoding="utf-8")),None
    except FileNotFoundError:return None,"missing"
    except (OSError,ValueError) as e:return None,type(e).__name__
def identity(q,s):
    require(all(s.get(k)==v for k,v in dict(pid=q["p"].pid,nonce=q["nonce"],role=q["role"],run_id=a.run,commit=a.commit,build_id=a.dll_sha,map=MAP).items()),"bridge identity mismatch")
def state(q,ready=False):
    s,err=read_json(q["bridge"]/"state.json")
    if s is None:return None
    identity(q,s)
    if ready:
        c,e=read_json(q["bridge"]/"c-input-ready.json")
        if not c:return None
        identity(q,c)
        require(not (q["bridge"]/"input-ready.json").exists(),"unexpected full readiness; D/F not integrated")
        require(c["kind"]=="c_input_ready" and c["state"]["physical_probe"] and c["state"]["imc_active"] and
                same_path(c["actual_saved_dir"],str(q["root"]/"Saved")) and same_path(c["actual_user_dir"],str(q["root"])) and
                same_path(c["actual_log"],str(q["root"]/"UE.log")),"invalid scoped ready")
        if not (s["phase"]=="gameplay" and s["possessed"] and s["input_enabled"] and c["pawn_id"]==s["pawn_id"]):return None
    return s
def wait(q,predicate,seconds=300,ready=False):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        guard();require(q["p"].poll() is None,"UE exited before observation")
        s=state(q,ready)
        if s and predicate(s):return s
        time.sleep(.15)
    raise RuntimeError("observation timeout "+q["role"])
def observer(q):
    seen=False;last=-1
    try:
        with (out/("trace-"+q["role"]+"-"+str(q["attempt"])+".jsonl")).open("w",encoding="utf-8",buffering=1) as f:
            while not q["stop"].is_set():
                s,err=read_json(q["bridge"]/"state.json")
                ready,ready_err=read_json(q["bridge"]/"c-input-ready.json")
                row=dict(t=time.monotonic(),utc=time.time(),ready_id=ready.get("pawn_id") if ready else None,
                         ready_seq=ready.get("seq") if ready else None,ready_error=ready_err,
                         full_ready=(q["bridge"]/"input-ready.json").exists())
                if s:
                    identity(q,s);seen=True
                    if s["seq"]!=last:
                        last=s["seq"];row["state"]=s
                        q["samples"].append(row);f.write(json.dumps(row)+"\n")
                    else:q["duplicate"]+=1
                elif seen:
                    row["error"]=err;q["errors"].append(row);f.write(json.dumps(row)+"\n")
                time.sleep(.025)
    except Exception as e:
        q["errors"].append({"observer_error":str(e)})
def launch(role,attempt):
    guard()
    root=BASE/role/str(attempt);check_root(root,role,attempt)
    bridge=root/"bridge";bridge.mkdir()
    nonce=uuid.uuid4().hex;dest=MAP+("?listen" if role=="host" else "") if role!="client" else "127.0.0.1:"+str(port)
    args=[str(EXE),str(P/"AST_V1_18.uproject"),dest,"-game","-UserDir="+str(root),
        "-PWGv3Harness","-PWGv3Sandbox","-PWGv3ExpectedSavedDir="+str(root/"Saved"),
        "-PWGv3Run="+a.run,"-PWGv3Role="+role,"-PWGv3Evidence="+str(bridge),"-PWGv3Nonce="+nonce,
        "-PWGv3Commit="+a.commit,"-PWGv3Build="+a.dll_sha,"-DisablePlugins=LudusAI","-windowed",
        "-ResX=1280","-ResY=720","-WinX="+("40" if role!="client" else "180"),"-WinY="+("40" if role!="client" else "100"),
        "-d3d12","-nosplash","-nosound","-SCCProvider=None","-MULTIHOME=127.0.0.1","-Port="+str(port),"-abslog="+str(root/"UE.log")]
    if role=="standalone":args.append("-PWGv3C2LifecyclePilot")
    (root/"launch.json").write_text(json.dumps(args,indent=2))
    with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
    q=dict(p=p,root=root,bridge=bridge,nonce=nonce,role=role,attempt=attempt,stop=threading.Event(),samples=[],errors=[],duplicate=0,h=None)
    owned.append(q);job.add(p)
    th=threading.Thread(target=observer,args=(q,),daemon=True);q["thread"]=th;th.start()
    log("launch",role=role,attempt=attempt,pid=p.pid)
    s=wait(q,lambda s:True,ready=True)
    require(s["state"]["pawn_class"]=="/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C","wrong pawn class")
    q["initial"]=s
    log("ready",role=role,attempt=attempt,pid=p.pid,player_id=s["player_id"],pawn_id=s["pawn_id"],state=s["state"]["net_role"])
    return q
def focus(q):
    h=w.target(q["p"].pid);q["h"]=h
    hs={w.target(x["p"].pid) for x in owned if x["p"].poll() is None}
    if w.foreground() in hs:
        try:w.activate(h,hs)
        except RuntimeError as e:log("activation_denied",role=q["role"],pid=q["p"].pid,hwnd=h,error=str(e))
    if w.foreground()!=h:
        log("focus_request",role=q["role"],pid=q["p"].pid,hwnd=h,timeout=a.focus_timeout)
        end=time.monotonic()+a.focus_timeout
        while time.monotonic()<end and w.foreground()!=h:
            guard();require(q["p"].poll() is None and w.owner(h)==q["p"].pid,"owned window lost")
            time.sleep(.1)
    require(w.foreground()==h and w.owner(h)==q["p"].pid,"foreground denied; no physical input")
    inp=Input(w,q["p"],h,lambda e:log("input_event",event=e),guard);inputs.append(inp)
    log("focus_verified",role=q["role"],pid=q["p"].pid,hwnd=h)
    return inp
def capture(q,inp,label):
    inp.focus()
    try:
        w.capture(inp.h,out/(label+".png"))
        log("capture",label=label,pid=q["p"].pid,method="B Pillow screen")
    except Exception as e:
        inp.focus()
        log("capture_failure",label=label,error=str(e))
def observe(q,label):
    s=wait(q,lambda x:True,seconds=3)
    (out/(label+".json")).write_text(json.dumps(s,indent=2))
    return s
def action(q,inp,keys,duration,label,settle=.35):
    inp.focus();b=observe(q,label+"-before");capture(q,inp,label+"-before")
    t0=time.monotonic()
    inp.hold(keys,duration,lambda:capture(q,inp,label+"-during"))
    time.sleep(settle);inp.focus()
    s=observe(q,label+"-after");capture(q,inp,label+"-after")
    def pos(j):return j.get("state",{}).get("position_cm",{})
    log("action",role=q["role"],label=label,keys=keys,before=pos(b),after=pos(s),t_start=t0,t_end=time.monotonic(),before_pawn=b["pawn_id"],after_pawn=s["pawn_id"])
    return b,s
def close(q):
    p=q["p"]
    if p.poll() is None:
        w.close(p)
        try:p.wait(35)
        except subprocess.TimeoutExpired:
            log("forced_stop",pid=p.pid);p.kill();p.wait(10)
    q["stop"].set();q["thread"].join(timeout=5)
    s,_=read_json(q["bridge"]/"state.json")
    row=dict(role=q["role"],attempt=q["attempt"],pid=p.pid,exit=p.returncode,
             final_phase=s.get("phase") if s else None,ready_remains=(q["bridge"]/"c-input-ready.json").exists(),
             full_ready_remains=(q["bridge"]/"input-ready.json").exists(),role_saves=[str(x) for x in (q["root"]/"Saved"/"SaveGames").glob("*.sav")])
    q["closed"]=row;log("closed",**row)
def sp():
    q=launch("standalone",a.attempt)
    inp=focus(q);capture(q,inp,"sp-initial")
    action(q,inp,["A"],2.5,"sp-left-wall")
    action(q,inp,["A"],1.0,"sp-wall-hold")
    action(q,inp,["A","W"],1.2,"sp-bypass-w")
    action(q,inp,["A","S"],1.2,"sp-bypass-s")
    action(q,inp,["D"],1.2,"sp-right")
    action(q,inp,["W"],.6,"sp-lane-w")
    action(q,inp,["S"],.6,"sp-lane-s")
    action(q,inp,["SPACE"],.25,"sp-jump",1.3)
    old=wait(q,lambda s:s["possessed"],ready=True)
    action(q,inp,["F9"],.08,"sp-lifecycle",.1)
    new=wait(q,lambda s:s["pawn_id"]!=old["pawn_id"],seconds=15,ready=True)
    require(new["player_id"]==old["player_id"] and new["pawn_epoch"]==old["pawn_epoch"]+1,"identity/epoch mismatch")
    capture(q,inp,"sp-repossessed")
    log("respawn_observed",old=old["pawn_id"],new=new["pawn_id"],connection_id=new["player_id"])
    close(q)
def mp():
    h=launch("host",a.attempt);log("loopback",endpoints=w.loopback(h["p"].pid,port))
    c=launch("client",a.attempt);hs=h["initial"];cs=c["initial"]
    require(hs["player_id"]!=cs["player_id"],"duplicate identity")
    wait(h,lambda s:any(x["player_id"]==cs["player_id"] for x in s["state"]["peers"]),seconds=15)
    wait(c,lambda s:any(x["player_id"]==hs["player_id"] for x in s["state"]["peers"]),seconds=15)
    start=time.monotonic();log("joined_window_start",host=hs["player_id"],client=cs["player_id"],start=start)
    for q,label in [(c,"client"),(h,"host")]:
        try:
            inp=focus(q)
            action(q,inp,["D"],1.0,label+"-right")
            action(q,inp,["A"],1.0,label+"-left")
            action(q,inp,["SPACE"],.25,label+"-jump",1.3)
        except Exception as e:log("input_blocked",role=q["role"],error=str(e))
    while time.monotonic()-start<61:
        guard();require(h["p"].poll() is None and c["p"].poll() is None,"MP process exited");time.sleep(.25)
    log("joined_window_end",elapsed=time.monotonic()-start)
    close(c)
    wait(h,lambda s:all(x["player_id"]!=cs["player_id"] for x in s["state"]["peers"]),seconds=20)
    log("disconnect_observed",player_id=cs["player_id"])
    c2=launch("client",a.attempt+1)
    require(c2["initial"]["player_id"] not in (cs["player_id"],hs["player_id"]),"reconnect identity reused")
    wait(h,lambda s:s["player_id"]==hs["player_id"] and any(x["player_id"]==c2["initial"]["player_id"] for x in s["state"]["peers"]),seconds=20)
    end=time.monotonic()+10
    while time.monotonic()<end:
        guard();require(h["p"].poll() is None and c2["p"].poll() is None,"reconnect process exited");time.sleep(.25)
    log("reconnect_observed",host=hs["player_id"],old=cs["player_id"],new=c2["initial"]["player_id"])
    close(c2);close(h)
job=OwnedJob();failure=None
try:
    (sp if a.mode=="sp" else mp)()
except BaseException as e:
    failure=str(e);log("blocked",error=failure,traceback=traceback.format_exc())
finally:
    for inp in inputs:
        try:inp.release()
        except Exception as e:log("release_failure",error=str(e))
    for q in reversed(owned):
        if "closed" not in q:close(q)
    job.close()
    guard()
    results=[]
    for q in owned:
        rows=q["samples"]
        gameplay=[x for x in rows if x["state"]["phase"]=="gameplay" and x["state"]["possessed"]]
        dur=gameplay[-1]["t"]-gameplay[0]["t"] if len(gameplay)>1 else 0
        ys=[abs(x["state"]["state"]["position_cm"]["y"]) for x in gameplay]
        results.append(dict(role=q["role"],attempt=q["attempt"],unique=len(rows),gameplay=len(gameplay),
            observed_gameplay_span=dur,observed_unique_hz=(len(gameplay)-1)/dur if dur>0 else None,
            missing_or_parse_errors=q["errors"],duplicate_reads=q["duplicate"],max_abs_y=max(ys,default=None),
            inactive_samples=sum(not x["state"]["possessed"] for x in rows),
            inactive_with_ready=sum(not x["state"]["possessed"] and x["ready_id"] is not None for x in rows),
            unexpected_full_ready=sum(x["full_ready"] for x in rows),closed=q.get("closed")))
    summary=dict(mode=a.mode,commit=a.commit,build=a.dll_sha,roles=results,production_saves_match=hashes()==before,
                 remaining_held_keys=[k for inp in inputs for k in inp.held],failure=failure)
    (out/"summary.json").write_text(json.dumps(summary,indent=2))
    log("final",**summary)
if failure:raise SystemExit(2)
