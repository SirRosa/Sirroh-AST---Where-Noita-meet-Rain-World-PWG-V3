"""CP198 approach-brake candidate with the CP194 loopback rate trial.
Exact native R3 scope and independent CP37 audit; no production config edit.
Default read-only plan, --auto starts exactly one pair.
"""
import argparse, datetime as dt, hashlib, json, re, shutil, socket, subprocess, sys, time, uuid
from pathlib import Path
import R3PackagedObserved as B
C,R,M,PL,RC,SP=B.C,B.R,B.M,B.PL,B.RC,B.SP
ROLES=B.ROLES
RATE=200000
RATE_ARGS=(
    "-ini:Engine:[/Script/Engine.Player]:ConfiguredInternetSpeed=200000",
    "-ini:Engine:[/Script/Engine.Player]:ConfiguredLanSpeed=200000",
    "-ini:Engine:[/Script/OnlineSubsystemUtils.IpNetDriver]:MaxClientRate=200000",
    "-ini:Engine:[/Script/OnlineSubsystemUtils.IpNetDriver]:MaxInternetClientRate=200000")
def actual_rates(text):
    return [int(m.group(1)) for line in text.splitlines()
            if "Command Line:" not in line
            for m in [re.search(r"LogNet: Client netspeed is (\d+)\s*$",line)] if m]
BAD=B.BAD+("PWGv3_GATE_DENIED","PWGv3_CLIENT_GATE_DENIED","J3_CLIENT_CLOSED")
def need(ok,msg):
    if not ok:raise RuntimeError(msg)
def marks(e,h,c,wal):
    """Only real native success markers permit normal closure instructions."""
    return bool(e.marked(h,"GP050_F5_PUBLISHED",tx=5) and
        e.marked(c,"GP050_TOOL_OUTCOME",seq=1,status=1,request=4,tx=5) and
        e.marked(h,"J2_VIEWPORT_OBSERVED",result=1,tx=5) and
        e.marked(c,"J2_VIEWPORT_OBSERVED",result=1,tx=5) and
        all((wal/("5."+s)).is_file() for s in ("record","commit","manifest")))
def plan():
    r,e,spec=B.preflight("CP198")
    stage,back=PL.candidate("CP198");pkg=PL.receipt(stage,back)
    print("CP198 FULL R3 PLAN: exact staged Game and Tx4 source verified",flush=True)
    print("Current conflicts:",PL.conflicts(),flush=True)
    print("Native full auto: both passages, one AP F10, actual Tx5 ACK, normal UE shutdown. Loopback rate",RATE,flush=True)
    return r,e,spec,stage,back,pkg
def run():
    r,e,spec,stage,back,pkg=plan()
    need(not PL.conflicts(),"active game/build")
    need(RC.enough_memory(RC.memory(),True),"initial memory reserve")
    project,exe=PL.layout(stage);build=pkg["exeSHA256"]
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as probe:probe.bind(("127.0.0.1",B.PORT))
    name=dt.datetime.now().strftime("%Y%m%d")+"-GP050-R3-FULL-CP198-"+uuid.uuid4().hex[:12]
    out=Path("D:/PWGT")/name
    root=project/"Saved/ChatGPT/PWGv3/GP-010"/name/"GP-010-B/roles"
    wal=out/"F5-Isolated/TerrainJournal"
    ev=out/"full-evidence";pass_ev=out/"passage-precheck"
    for p in (out,root,wal,ev,pass_ev):SP.safe(p);need(not p.exists(),"existing evidence directory")
    wal.mkdir(parents=True,exist_ok=False)
    for f,h in e.PREFIX.items():
        with (R.ORIGINAL/f).open("rb") as src,(wal/f).open("xb") as dst:shutil.copyfileobj(src,dst)
        need(SP.sha(wal/f)==h,"isolated prefix mismatch "+f)
    watch=[*(R.ORIGINAL/f for f in e.PREFIX),*(stage/f for f in pkg["files"]),*(M.P/f for f in r["pins"]),*(M.P/f for f in r["assets"]),M.P/"Config/DefaultGame.ini",M.P/PL.INSTANCE,*(M.P/f for f in pkg["runtimeAssets"])]
    watch.append(Path(__file__).resolve())
    baseline=RC.stamp(watch)
    runner_hash=SP.sha(Path(__file__))
    roles={};collectors=[];reason=None;capture=None;pre=None;success=False
    minimum=RC.memory();low=None;next_scan=0;scans=0;uncertainty=[];seen=set();hard_seen=[]
    deadline=time.monotonic()+500;last={};counts={}
    def guard(force=False,closing=False):
        nonlocal low,next_scan,minimum,scans
        now=time.monotonic();need(now<deadline,"full R3 bounded window expired")
        if force or now>=next_scan:
            next_scan=now+2;scans+=1
            owned={q["proc"].pid:q["root"] for q in roles.values()}
            rows=RC.classify_runtime(M.conflicting(roles,PL.conflicts()),owned,SP.PROJECT,SP.E)
            for q in rows:
                k=(q["pid"],q["kind"])
                if q.get("uncertain") and k not in seen:seen.add(k);uncertainty.append(q)
            if rows:
                with (out/"slot-observations.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(rows)+"\n")
            hard=[q for q in rows if q["blocking"]];hard_seen.extend(hard)
            need(not hard,"actual competing workload "+repr(hard))
            sample=RC.memory();minimum={k:min(minimum[k],sample[k]) for k in sample}
            ok,low=RC.memory_pressure(sample,now,low,force)
            need(ok,"hard or sustained memory pressure")
            need(shutil.disk_usage(project).free>20*1024**3,"stage disk reserve")
            need(RC.stamp(watch)==baseline and SP.protected()==SP.PROTECTED,"pinned source/package/protected saves changed")
        if not closing:need(all(q["proc"].poll() is None for q in roles.values()),"game closed before full success")
        for role,q in roles.items():
            lines=B.native_lines(q["root"]/"UE.log")
            need(not any(any(x in l for x in BAD) for l in lines),role+" native fault")
            s=C.read_state(q["root"]/"bridge/state.json")
            if not s or s.get("pid")!=q["proc"].pid or s.get("run_id")!=name or s.get("role")!=role:continue
            n=s.get("seq")
            if not isinstance(n,int) or n<=last.get(role,-1):continue
            with (out/(role+"-raw-states.jsonl")).open("a",encoding="utf-8") as f:f.write(json.dumps(s,separators=(",",":"),allow_nan=False)+"\n")
            last[role]=n;counts[role]=counts.get(role,0)+1
    def collector(dest,passage_only):
        args=[sys.executable,str(M.P/"Tools/GP-050/R3Capture.py"),"--host",str(roles["host"]["root"]),
            "--client",str(roles["client"]["root"]),"--observer",str(R.O),"--out",str(dest),
            "--run",name,"--source",r["commit"],"--build",build,"--seconds","500"]
        if passage_only:args.append("--passage-only")
        p=subprocess.Popen(args);collectors.append(p);return p
    try:
        for role in ROLES:
            guard(True)
            directory=root/role/"1";SP.safe(directory)
            (directory/"Saved/SaveGames").mkdir(parents=True,exist_ok=False);(directory/"bridge").mkdir()
            nonce=uuid.uuid4().hex
            args=B.argv(role,directory,name,nonce,r,spec,wal)
            args=[a.replace("-PWGv3Build="+r["dllSHA256"],"-PWGv3Build="+build) for a in args]
            args=PL.transform(args,project,exe,directory)+["-unattended","-PWGv3GP050R3FullAuto",*RATE_ARGS]
            SP.write(directory/"launch.json",args)
            with (directory/"stdout.log").open("xb") as f:p=subprocess.Popen(args,cwd=project,stdout=f,stderr=subprocess.STDOUT)
            roles[role]=dict(proc=p,root=directory)
            SP.write(directory/"attempt.json",dict(pid=p.pid,run=name,nonce=nonce,commit=r["commit"],side=128,requestedNetRate=RATE,runnerSHA256=runner_hash))
            print("LAUNCHED",role,p.pid,flush=True)
            if role=="host":
                while "D2_INITIALIZED enabled=0" not in M.log(roles[role]):guard();time.sleep(.25)
        full=collector(ev,False);passage=collector(pass_ev,True)
        while passage.poll() is None:
            guard();need(full.poll() is None,"early tool action or full capture failure");time.sleep(.25)
        need(passage.poll()==0 and full.poll() is None,"pre-mutation passage proof not accepted")
        pre=json.loads((pass_ev/"passage-capture.json").read_bytes())
        need(pre["status"]=="PASSAGE_CAPTURE_ONLY" and pre["scope"]=="NATIVE_PASSAGE_ONLY","precheck scope")
        print("PASSAGE_PRECHECK_ACCEPTED: waiting for native single AP tool action",flush=True)
        while full.poll() is None:guard();time.sleep(.25)
        need(full.poll()==0,"full pre-mutation evidence not accepted")
        capture=json.loads((ev/"passage-capture.json").read_bytes())
        need(capture["status"]=="PASSAGE_CAPTURE_ONLY","full collector scope")
        need(actual_rates(M.log(roles["host"]))==[RATE],"requested rate not actually negotiated")
        while not marks(e,M.log(roles["host"]),M.log(roles["client"]),wal):guard();time.sleep(.25)
        success=True
        print("TX5_OBSERVED: waiting for both native normal exits",flush=True)
        while any(q["proc"].poll() is None for q in roles.values()):guard(closing=True);time.sleep(.25)
    except Exception as exc:
        reason=str(exc);print("FULL R3 NOT ACCEPTED:",reason,flush=True)
    finally:
        for p in collectors:
            if p.poll() is None:p.terminate()
            p.wait(timeout=10)
        # On fault only, retire own processes; never claim graceful exit.
        for q in reversed(list(roles.values())):
            if q["proc"].poll() is None:q["proc"].terminate()
            q["proc"].wait(timeout=30)
        ev.mkdir(exist_ok=True)
        logs={}
        for role,q in roles.items():
            src=q["root"]/"UE.log";raw=src.read_bytes() if src.is_file() else b""
            with (ev/(role+"-UE.log")).open("xb") as f:f.write(raw)
            faults=[l for l in raw.decode("utf-8-sig",errors="replace").splitlines() if "Command Line:" not in l and any(x in l for x in BAD)]
            logs[role]=dict(pid=q["proc"].pid,exit=q["proc"].returncode,faults=faults,logSHA256=hashlib.sha256(raw).hexdigest())
        original=all(SP.sha(R.ORIGINAL/f)==h for f,h in e.PREFIX.items())
        prefix=all((wal/f).is_file() and SP.sha(wal/f)==h for f,h in e.PREFIX.items())
        protected=SP.protected()==SP.PROTECTED
        try:unchanged=PL.receipt(stage,back)==pkg and M.preflight("CP198")==r
        except Exception as exc:unchanged=False;reason=reason or str(exc)
        negotiated=actual_rates((ev/"host-UE.log").read_text(encoding="utf-8-sig",errors="replace")) if "host" in roles else []
        result=dict(status="R3_FULL_AUTO_NOT_ACCEPTED",reason=reason,run=name,commit=r["commit"],
            requestedNetRate=RATE,actualNetRates=negotiated,runnerSHA256=runner_hash,
            build=dict(commit=r["commit"],dllSHA256=build,identityKind="PACKAGED_GAME_EXE"),
            roles=logs,verdict={k:capture[k] for k in ("nativeBindings","r3EvidenceSHA256")} if capture else {},
            slotReleased=all(q["proc"].poll() is not None for q in roles.values()),
            protectedSavesUnchanged=protected,inputsUnchanged=unchanged,archiveOriginalUnchanged=original,
            archivePrefixUnchanged=prefix,minimumMemory=minimum,slotScans=scans,rawStateCounts=counts,
            slotObservation="BLOCKING_WORKLOAD" if hard_seen else "DOTNET_UNCERTAINTY" if uncertainty else "NO_OBSERVED_CONFLICT",
            unresolvedTransients=uncertainty)
        if not reason and success and capture and pre and protected and original and prefix and unchanged and set(logs)==set(ROLES) and all(q["exit"]==0 and not q["faults"] for q in logs.values()):
            audit=ev/"audit-candidate";audit.mkdir(exist_ok=False)
            for f in ("host-UE.log","client-UE.log","host-ready.json","client-ready.json","host-passage-states.jsonl","client-passage-states.jsonl"):shutil.copyfile(ev/f,audit/f)
            SP.write(audit/"runtime-result.json",dict(result,status="R3_RUNTIME_PASSAGE_TX5_SCOPED"))
            try:proof=e.audit(audit,wal,r["commit"],build)
            except Exception as exc:result["reason"]="Independent CP37 audit failed: "+str(exc)
            else:
                SP.write(ev/"independent-audit.json",proof)
                result["status"]="R3_RUNTIME_PASSAGE_TX5_SCOPED"
        SP.write(ev/"runtime-result.json",result);print(json.dumps(result),flush=True)
    return 0 if result["status"]=="R3_RUNTIME_PASSAGE_TX5_SCOPED" else 1
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--auto",action="store_true");a=p.parse_args()
    if a.auto:raise SystemExit(run())
    plan()
