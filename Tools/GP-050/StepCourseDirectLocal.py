"""Native standalone reference for the active Blend Stack, not remote acceptance."""
import hashlib,json,subprocess,time,uuid
from datetime import datetime
import StepCourseMP as M
from StepCourseDirectPair import CHECKPOINT,preflight,native_lines,observed,BAD,expired_only
from StepCourseConflictWitness import classify
import StepCourseRuntimeCompetition as RC
SP=M.SP
def main():
    r=preflight();M.need(not SP.conflicts(),"active game/build")
    M.need(RC.enough_memory(RC.memory(),True),"insufficient memory before local start")
    run=datetime.now().strftime("%Y%m%d")+"-GP050-SP-"+CHECKPOINT+"-DIRECT-"+uuid.uuid4().hex[:12]
    p=M.ROOT/run/"GP-010-B/roles/standalone/1";SP.safe(p)
    (p/"Saved/SaveGames").mkdir(parents=True,exist_ok=False);(p/"bridge").mkdir()
    nonce=uuid.uuid4().hex
    args=[x for x in SP.argv(p,run,nonce,r["dllSHA256"]) if not x.startswith("-PWGv3Commit=")]
    args+=["-PWGv3Commit="+r["commit"],"-PWGv3GP050StepCourseAuto","-PWGv3GP050StepCourseTemporal","-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=512,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0"]
    args.extend(["-unattended","-asyncassetcompilationmaxconcurrency=1"])
    args=[a.replace("-DisablePlugins=LudusAI","-DisablePlugins=LudusAI,NeoStackAI") if a=="-DisablePlugins=LudusAI" else a for a in args]
    M.need("-DisablePlugins=LudusAI,NeoStackAI" in args,"optional editor plugin scope mismatch")
    # Original accepted J1 standalone fixture has no MP scaled-profile argument.
    M.need(not any(a.startswith("-PWGv3GP031ScaledSide=") or a=="-PWGv3J3TerrainMP" for a in args),"SP fixture must not request MP profile")
    SP.write(p/"launch.json",args)
    with (p/"stdout.log").open("xb") as f:proc=subprocess.Popen(args,cwd=M.P,stdout=f,stderr=subprocess.STDOUT)
    SP.write(p/"attempt.json",dict(pid=proc.pid,run=run,nonce=nonce,commit=r["commit"],side=0))
    print("DIRECT_SP",proc.pid,p,flush=True)
    end=time.monotonic()+500;reason=None;unresolved=[];complete=False
    low_since=None;next_scan=0;minimum_memory=RC.memory()
    watch=[M.DLL,M.GAME,SP.PROJECT,*(M.P/f for f in r["pins"]),*(M.P/f for f in r["assets"])]
    baseline=RC.stamp(watch)
    try:
        while proc.poll() is None:
            now=time.monotonic()
            if now>=next_scan:
                next_scan=now+1.5
                sample=RC.memory();minimum_memory={k:min(minimum_memory[k],sample[k]) for k in sample}
                ok,low_since=RC.memory_pressure(sample,now,low_since)
                M.need(ok,"hard or sustained memory pressure "+repr(sample))
                M.need(RC.stamp(watch)==baseline,"pinned source/build/asset metadata changed during game")
                M.need(SP.protected()==SP.PROTECTED,"protected saves changed during game")
                conflicts=[(n,v) for n,v in SP.conflicts() if int(v)!=proc.pid]
                if conflicts:
                    rows=RC.classify_runtime(conflicts,{proc.pid:p},SP.PROJECT,SP.E)
                    hard=[q for q in rows if q["blocking"]]
                    unresolved.extend(q for q in rows if q.get("uncertain") and q not in unresolved)
                    if hard:SP.write(p/"conflict.json",dict(conflicts=hard));raise RuntimeError("actual competing workload "+repr(hard))
            ls=native_lines(p/"UE.log")
            M.need(not any(any(x in l for x in BAD) for l in ls),"native fault")
            if observed(ls,"GP050_STEP_AUTO_RESULT complete=1 phase=10"):complete=True;break
            M.need(time.monotonic()<end,"bounded local observation deadline")
            time.sleep(.5)
    except Exception as e:reason=str(e)
    finally:
        if proc.poll() is None:proc.terminate()
        proc.wait(timeout=15)
        log=p/"UE.log";raw=log.read_bytes() if log.is_file() else b""
        protected=SP.protected()==SP.PROTECTED
        try:build=M.preflight(CHECKPOINT)==r
        except Exception:build=False
        receipt=dict(scope="LOCAL_CLIP_REFERENCE_ONLY",status="NATIVE_ROUTE_MARKERS_OBSERVED" if complete and not reason and protected and build else "INCOMPLETE",reason=reason,run=run,source=r["commit"],logSHA256=hashlib.sha256(raw).hexdigest(),exit=proc.returncode,protectedUnchanged=protected,buildUnchanged=build,minimumMemory=minimum_memory,unresolvedTransients=unresolved)
        SP.write(p/"result.json",receipt);print(json.dumps(receipt),flush=True)
    return 0 if receipt["status"]=="NATIVE_ROUTE_MARKERS_OBSERVED" else 1
if __name__=="__main__":raise SystemExit(main())
