"""Native standalone reference for the active Blend Stack, not remote acceptance."""
import hashlib,json,subprocess,time,uuid
from datetime import datetime
import StepCourseMP as M
from StepCourseDirectPair import preflight,native_lines,observed,BAD,expired_only
from StepCourseConflictWitness import classify
SP=M.SP
def main():
    r=preflight();M.need(not SP.conflicts(),"active game/build")
    run=datetime.now().strftime("%Y%m%d")+"-GP050-SP-CP177-DIRECT-"+uuid.uuid4().hex[:12]
    p=M.ROOT/run/"GP-010-B/roles/standalone/1";SP.safe(p)
    (p/"Saved/SaveGames").mkdir(parents=True,exist_ok=False);(p/"bridge").mkdir()
    nonce=uuid.uuid4().hex
    args=[x for x in SP.argv(p,run,nonce,r["dllSHA256"]) if not x.startswith("-PWGv3Commit=")]
    args+=["-PWGv3Commit="+r["commit"],"-PWGv3GP050StepCourseAuto","-PWGv3GP050StepCourseTemporal","-PWGv3GP031ScaledSide=128","-Multiprocess","-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=512,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0"]
    SP.write(p/"launch.json",args)
    with (p/"stdout.log").open("xb") as f:proc=subprocess.Popen(args,cwd=M.P,stdout=f,stderr=subprocess.STDOUT)
    SP.write(p/"attempt.json",dict(pid=proc.pid,run=run,nonce=nonce,commit=r["commit"],side=128))
    print("DIRECT_SP",proc.pid,p,flush=True)
    end=time.monotonic()+120;reason=None;unresolved=[];complete=False
    try:
        while proc.poll() is None:
            conflicts=[(n,v) for n,v in SP.conflicts() if int(v)!=proc.pid]
            if conflicts:
                rejected,receipts=classify(conflicts,{proc.pid:p},SP.PROJECT,SP.E)
                if rejected:
                    first=[(n,v) for n,v in SP.conflicts() if int(v)!=proc.pid]
                    time.sleep(.25)
                    second=[(n,v) for n,v in SP.conflicts() if int(v)!=proc.pid]
                    expired=expired_only(rejected,receipts,not first,not second)
                    event=dict(rejected=rejected,provenance=receipts,recheckFirst=first,recheckSecond=second,expired=expired)
                    if expired:unresolved.append(event);print("UNRESOLVED_EXPIRED",rejected,flush=True)
                    else:SP.write(p/"conflict.json",event);raise RuntimeError("active or identified conflict "+repr(rejected))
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
        try:build=M.preflight("CP177")==r
        except Exception:build=False
        receipt=dict(scope="LOCAL_CLIP_REFERENCE_ONLY",status="NATIVE_ROUTE_MARKERS_OBSERVED" if complete and not reason and protected and build else "INCOMPLETE",reason=reason,run=run,source=r["commit"],logSHA256=hashlib.sha256(raw).hexdigest(),exit=proc.returncode,protectedUnchanged=protected,buildUnchanged=build,unresolvedTransients=unresolved)
        SP.write(p/"result.json",receipt);print(json.dumps(receipt),flush=True)
    return 0 if receipt["status"]=="NATIVE_ROUTE_MARKERS_OBSERVED" else 1
if __name__=="__main__":raise SystemExit(main())
