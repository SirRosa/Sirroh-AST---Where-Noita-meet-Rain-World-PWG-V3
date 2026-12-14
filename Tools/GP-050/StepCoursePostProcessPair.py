"""One direct native -game pair on the already compiled CP177 build.

No StepCourseMP.start, no build, no desktop input, no protected commands,
no persistence. Existing native in-game input driver only. This launcher
collects raw terminal receipts; a separate reader decides observations.
Active unknown or competing game/build processes remain fail-closed.
Only an exact owned read-only SDK query is positively classified safe.
Strict mode retains the existing expired-only policy. The explicitly selected
ordinary observation mode uses project/toolchain and actual resource checks.
Unattributed .NET events make that run non-exclusive observations; no change
to the strict runner, build authorization, protected saves, or foreign processes.
"""
import argparse, datetime as dt, json, os, re, socket, subprocess, time, uuid
from pathlib import Path
import StepCourseMP as M
import StepCoursePackagedLaunch as PL
import shutil
from StepCourseConflictWitness import classify
import StepCourseRuntimeCompetition as RC
SP=M.SP
CHECKPOINT="CP200"
ROLES=("host","client")
BAD=("Fatal error:","Ensure condition failed:","GP050_STEP_AUTO_RESULT complete=0",
     "GP050_STEP_COURSE_NATIVE_WRITER_DENIED","GP020C_ACTIVATION_REFUSED",
     "J1_DENY","GP020D32_DENY","GP020_DENY","J3H_NP_SERIALIZE_REFUSED")
def need(ok,msg):
    if not ok: raise RuntimeError(msg)
def native_lines(path):
    if not path.is_file():return []
    raw=path.read_bytes()
    if not raw.endswith((b"\n",b"\r")):raw=raw[:raw.rfind(b"\n")+1]
    return [l for l in raw.decode("utf-8-sig",errors="replace").splitlines() if "Command Line:" not in l]
def observed(lines,marker):
    return any(marker in l for l in lines)
def preflight():
    r=M.preflight(CHECKPOINT)
    # This is native secondary-instance mode already verified in CP177,
    # not a new engine setting or a source rebuild.
    need(r.get("nativeMultiprocessPair"),"native pair SDK startup mode missing")
    return r
def expired_only(rejected,receipts,first_clear,second_clear):
    """Distinguish a vanished event from an active workload, not safe identity."""
    return bool(rejected) and first_clear and second_clear and all(
        n.lower()=="dotnet.exe" and any(v.get("pid")==int(pid) and
            v.get("status")=="exited_or_unavailable" for v in receipts)
        for n,pid in rejected)
def launch(r,side,ordinary=False,post_off=False):
    need(not PL.conflicts(),"active game/build")
    if ordinary:need(RC.enough_memory(RC.memory(),True),"insufficient physical or commit memory before launch")
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as probe:probe.bind(("127.0.0.1",M.PORT))
    run=dt.datetime.now().strftime("%Y%m%d")+"-GP050-MP-"+CHECKPOINT+"-DIRECT-"+uuid.uuid4().hex[:12]
    root=M.ROOT/run/"GP-010-B/roles";SP.safe(root);root.mkdir(parents=True,exist_ok=False)
    SP.write(root/"sdk-preflight.json",dict(sha256=r["sdkSHA256"],exit=r["sdkExit"],platform="Win64"))
    roles={};reason=None;finished=False;start=time.monotonic();end=start+500
    next_scan=start;scans=0;unresolved=[];observed_dotnet=set()
    watch_paths=[M.DLL,M.GAME,SP.PROJECT,M.DLL.parent/"UnrealEditor.modules",M.GAME.parent/"UnrealEditor.modules",*(M.P/f for f in r["pins"]),*(M.P/f for f in r["assets"])]
    baseline=RC.stamp(watch_paths) if ordinary else None
    minimum_memory=RC.memory() if ordinary else None
    low_since=None
    def guard(force=False,launching=False):
        nonlocal next_scan,scans,minimum_memory,low_since
        now=time.monotonic()
        need(now<end,"native pair deadline")
        if force or now>=next_scan:
            next_scan=now+1.5;scans+=1
            owned={q["proc"].pid:q["root"] for q in roles.values()}
            candidates=[(n,p) for n,p in PL.conflicts() if int(p) not in owned]
            if ordinary:
                sample=RC.memory()
                minimum_memory={k:min(minimum_memory[k],sample[k]) for k in sample}
                previous=low_since
                ok,low_since=RC.memory_pressure(sample,now,low_since,launching)
                if low_since is not None and previous is None:
                    print("PHYSICAL_MEMORY_PRESSURE",sample,flush=True)
                if previous is not None and low_since is None:
                    print("PHYSICAL_MEMORY_RECOVERED",sample,flush=True)
                need(ok,"hard or sustained memory pressure "+repr(sample))
                need(RC.stamp(watch_paths)==baseline,"pinned source/build/asset metadata changed during game")
                need(SP.protected()==SP.PROTECTED,"protected saves changed during game")
                need(shutil.disk_usage(M.P).free>20*1024**3,"disk reserve reached")
                if candidates:
                    classifications=RC.classify_runtime(candidates,owned,SP.PROJECT,SP.E)
                    hard=[q for q in classifications if q["blocking"]]
                    for q in classifications:
                        if q.get("uncertain") and (q["pid"],q["kind"]) not in observed_dotnet:
                            observed_dotnet.add((q["pid"],q["kind"]))
                            unresolved.append(q)
                            print("DOTNET_OBSERVATION",q["pid"],q["kind"],flush=True)
                    with (root/"slot-observations.jsonl").open("a",encoding="utf-8") as f:
                        f.write(json.dumps(dict(observed=candidates,classification=classifications,memory=sample))+"\n")
                    if hard:
                        SP.write(root/"conflict.json",dict(conflicts=hard))
                        need(False,"actual competing workload "+repr(hard))
            elif candidates:
                rejected,receipts=classify(candidates,owned,SP.PROJECT,SP.E)
                event=dict(observed=candidates,rejected=rejected,provenance=receipts)
                expired=False
                # Do not call an unidentified transient safe. If no active
                # competitor remains in two fresh scans, retain only a scoped
                # observation; never launch while an active conflict exists.
                if rejected and all(n.lower()=="dotnet.exe" for n,_ in rejected) and all(
                    any(v.get("pid")==int(p) and v.get("status")=="exited_or_unavailable" for v in receipts)
                    for _,p in rejected):
                    first=[(n,p) for n,p in PL.conflicts() if int(p) not in owned]
                    time.sleep(.25)
                    second=[(n,p) for n,p in PL.conflicts() if int(p) not in owned]
                    expired=expired_only(rejected,receipts,not first,not second)
                    event.update(recheckFirst=first,recheckSecond=second,expiredUnresolved=expired)
                with (root/"slot-observations.jsonl").open("a",encoding="utf-8") as f:
                    f.write(json.dumps(event)+"\n")
                if expired:
                    unresolved.append(event)
                    print("UNRESOLVED_EXPIRED_EVENT",repr(rejected),flush=True)
                elif rejected:
                    SP.write(root/"conflict.json",dict(conflicts=rejected,provenance=receipts))
                    need(False,"unexpected active or identified game/build "+repr(rejected))
        need(all(q["proc"].poll() is None for q in roles.values()),"native game exited")
    def start_role(role):
        guard(True,launching=True)
        directory=root/role/"1";SP.safe(directory)
        (directory/"Saved/SaveGames").mkdir(parents=True,exist_ok=False)
        (directory/"bridge").mkdir();nonce=uuid.uuid4().hex
        # Reuse only the verified pure argument builder. No execution
        # or result logic from the former StepCourseMP runner.
        args=M.argv(role,directory,run,nonce,r,side,False,False,True,True)
        # Native unattended mode is intended for autonomous, non-UI tests.
        # TurnkeySupportModule.cpp:3511 skips redundant SDK enumeration;
        # CP177 preflight already validates the exact Win64 SDK receipt.
        if ordinary:
            args.extend(["-unattended","-asyncassetcompilationmaxconcurrency=1"])
            # NeoStackAI is optional editor tooling (78 editor-only modules).
            # Preserve every gameplay plugin; use the native explicit plugin list.
            args=[a.replace("-DisablePlugins=LudusAI","-DisablePlugins=LudusAI,NeoStackAI") if a=="-DisablePlugins=LudusAI" else a for a in args]
            need("-DisablePlugins=LudusAI,NeoStackAI" in args,"optional editor plugin scope mismatch")
            # Serialize asset preparation to limit overlapping transient
            # allocations in the host/AP startup, not asset quality or input.
            # Native AsyncCompilationHelpers.cpp parses this per-process flag.
            if role=="host":
                # Rendered native host remains a player, but use less visual
                # memory. The client viewport and native simulation are unchanged.
                overrides={"-ResX=1280":"-ResX=640","-ResY=720":"-ResY=360",
                    "-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=512":"-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=128"}
                args=[overrides.get(a,a) for a in args]
                args.append("-ini:Engine:[SystemSettings]:r.Streaming.MipBias=2")
        need("-game" in args and "-PWGv3GP050StepCourseAuto" in args
             and "-PWGv3GP050StepCourseMotionMatching" not in args
             and "-PWGv3GP050StepCourseMutation" not in args
             and "-PWGv3GP050ManualR3" not in args,"unexpected gameplay scope")
        if post_off:args.append("-PWGv3GP050SourcePostProcessOff")
        SP.write(directory/"launch.json",args)
        with (directory/"stdout.log").open("xb") as f:
            p=subprocess.Popen(args,cwd=M.P,stdout=f,stderr=subprocess.STDOUT)
        roles[role]=dict(proc=p,root=directory)
        SP.write(directory/"attempt.json",dict(pid=p.pid,run=run,nonce=nonce,commit=r["commit"],side=side,interpolation_ms=100,net_rate=100000,source_foot_off=False,source_postprocess_off=post_off))
        print("DIRECT_GAME",role,p.pid,str(directory),flush=True)
    try:
        start_role("host")
        while True:
            guard()
            lines=native_lines(roles["host"]["root"]/"UE.log")
            need(not any(any(x in l for x in BAD) for l in lines),"host native fault")
            if observed(lines,"D2_INITIALIZED enabled=0"):break
            time.sleep(.5)
        start_role("client")
        active=False;phases={}
        while True:
            guard()
            ls={k:native_lines(q["root"]/"UE.log") for k,q in roles.items()}
            for role,lines in ls.items():
                need(not any(any(x in l for x in BAD) for l in lines),role+" native fault")
                rows=[m.group(1) for l in lines if (m:=re.search(r"GP050_STEP_AUTO_PHASE phase=(\d+)",l))]
                if rows and phases.get(role)!=rows[-1]:
                    phases[role]=rows[-1];print("NATIVE_PHASE",role,rows[-1],flush=True)
            if not active and all(observed(l,"GP050_STEP_AUTO_PHASE phase=2") for l in ls.values()):
                active=True;print("BOTH_INTERACTIVE",flush=True)
            if all(observed(l,"GP050_STEP_AUTO_RESULT complete=1 phase=10") for l in ls.values()):
                finished=True;break
            time.sleep(.5)
    except Exception as exc:
        reason=str(exc);print("DIRECT_STOP",reason,flush=True)
    finally:
        # Only exact children created by this invocation, no arbitrary PID kill.
        for q in reversed(list(roles.values())):
            p=q["proc"]
            if p.poll() is None:p.terminate()
            p.wait(timeout=30)
        raw={}
        for role,q in roles.items():
            f=q["root"]/"UE.log";b=f.read_bytes() if f.is_file() else b""
            raw[role]=dict(pid=q["proc"].pid,exit=q["proc"].returncode,
                logSHA256=__import__("hashlib").sha256(b).hexdigest(),logBytes=len(b))
        protected=SP.protected()==SP.PROTECTED
        try:
            after=M.preflight(CHECKPOINT)
            build_unchanged=after==r
        except Exception as exc:
            build_unchanged=False
            if reason is None:reason="final build pins: "+str(exc)
        receipt=dict(run=run,source=r["commit"],build=r["dllSHA256"],side=side,sourcePostProcessOff=post_off,
            status="NATIVE_ROUTE_MARKERS_OBSERVED" if finished and not reason and protected and build_unchanged else "INCOMPLETE",
            reason=reason,protectedUnchanged=protected,buildUnchanged=build_unchanged,
            slotObservation=("DOTNET_UNCERTAINTY" if ordinary else "UNRESOLVED_EXPIRED") if unresolved else ("CONFLICT" if reason else "NO_OBSERVED_CONFLICT"),
            runtimeMode="ORDINARY_RESOURCE_AWARE" if ordinary else "DIRECT_STRICT",
            minimumMemory=minimum_memory,unresolvedTransients=unresolved,
            role=raw,slotScans=scans,
            shutdown="owned native processes after observations; not graceful exit evidence")
        SP.write(root/"direct-receipt.json",receipt);print(json.dumps(receipt),flush=True)
    return 0 if receipt["status"]=="NATIVE_ROUTE_MARKERS_OBSERVED" else 1
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--auto",action="store_true");p.add_argument("--side",type=int,choices=(128,256),default=128);p.add_argument("--ordinary-observe",action="store_true",help="resource-aware ordinary game observations only; no exclusive-slot acceptance");p.add_argument("--post-off",action="store_true");a=p.parse_args()
    r=preflight();print("DIRECT "+CHECKPOINT+" exact build, conflicts",PL.conflicts(),flush=True)
    if a.auto:raise SystemExit(launch(r,a.side,a.ordinary_observe,a.post_off))
