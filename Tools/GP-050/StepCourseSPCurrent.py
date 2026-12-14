"""Run one native, isolated SP course on the verified current MP build.
No desktop input, protected save access beyond digest checks, or build.
Default: read-only preflight. --auto executes the ordinary SP fixture.
"""
import argparse, re, subprocess, time, uuid
from datetime import datetime
import StepCourseManual as SP
import StepCourseMP as MP

def start(r, checkpoint, temporal=False):
    SP.need(not SP.conflicts(), "Conflicting game/build: "+repr(SP.conflicts()))
    run=datetime.now().strftime("%Y%m%d")+"-GP050-SP-"+checkpoint+"-"+uuid.uuid4().hex[:12]
    directory=SP.ROOT/run/"GP-010-B/roles/standalone/1"
    SP.safe(directory)
    (directory/"Saved/SaveGames").mkdir(parents=True,exist_ok=False)
    (directory/"bridge").mkdir()
    nonce=uuid.uuid4().hex
    args=[x for x in SP.argv(directory,run,nonce,r["dllSHA256"]) if not x.startswith("-PWGv3Commit=")]
    args+=["-PWGv3Commit="+r["commit"],"-PWGv3GP050StepCourseAuto"]
    if temporal:args+=["-PWGv3GP050StepCourseTemporal"]
    SP.write(directory/"launch.json",args)
    with (directory/"stdout.log").open("xb") as f:
        proc=subprocess.Popen(args,cwd=SP.P,stdout=f,stderr=subprocess.STDOUT)
    SP.write(directory/"attempt.json",dict(pid=proc.pid,run=run,nonce=nonce,commit=r["commit"],build=r,auto=True))
    print("PID:",proc.pid,"Evidence:",directory,flush=True)
    log=directory/"UE.log"
    begin=time.monotonic();ready=False;reason=None
    last=None
    try:
        while proc.poll() is None:
            s=log.read_text(encoding="utf-8-sig",errors="replace") if log.is_file() else ""
            ready="GP050_STEP_COURSE_NATIVE_WRITER " in s and "D2_WRITER_OBSERVATION accepted=1" in s
            phases=re.findall(r"GP050_STEP_AUTO_PHASE phase=(\d+)",s)
            if phases and phases[-1]!=last:
                last=phases[-1];print("PHASE",last,flush=True)
            elapsed=time.monotonic()-begin
            if (not ready and elapsed>500) or elapsed>730:
                reason="native fixture timeout";break
            time.sleep(.5)
    finally:
        if proc.poll() is None:proc.terminate()
        proc.wait(timeout=30)
    s=log.read_text(encoding="utf-8-sig",errors="replace") if log.is_file() else ""
    ready="GP050_STEP_COURSE_NATIVE_WRITER " in s and "D2_WRITER_OBSERVATION accepted=1" in s
    faults=[l for l in s.splitlines() if "Command Line:" not in l and any(m in l for m in ("Fatal error:","Ensure condition failed:","GP050_STEP_COURSE_NATIVE_WRITER_DENIED","J1_DENY","GP020C_ACTIVATION_REFUSED","GP050_STEP_AUTO_RESULT complete=0"))]
    interactive=bool(re.search(r"J1_AUTHORITY_RECEIPT [^\n]*interactive=1",s))
    pixels=bool(re.search(r"J2_VIEWPORT_OBSERVED result=1 .*tx=1 ",s))
    routes=[dict(re.findall(r"(\w+)=([^\s]+)",l)) for l in s.splitlines() if "GP050_STEP_AUTO_ROUTE phase=" in l]
    complete="GP050_STEP_AUTO_RESULT complete=1 phase=10" in s and [q.get("phase") for q in routes]==["3","5","7","9"]
    protected=SP.protected()==SP.PROTECTED
    ok=proc.returncode==0 and ready and interactive and pixels and complete and protected and not faults and reason is None
    marks={m:s.count(m) for m in ("GP050_STEP_RENDER_FRAME","GP050_STEP_RENDER_CONTACT","GP050_STEP_NATIVE_CONTACT","GP050_STEP_POSE_REJECT","GP050_STEP_CONTINUITY_CONFLICT","GP050_STEP_GAIT render=")}
    result=dict(status="OBSERVATION_ONLY" if ok else "INCOMPLETE",exit=proc.returncode,reason=reason,writerReady=ready,interactive=interactive,pixelAccepted=pixels,autoComplete=complete,autoRoutes=routes,protectedUnchanged=protected,faults=faults,marks=marks,blend=SP.blend_summary(s),logSHA256=SP.sha(log) if log.is_file() else None)
    SP.write(directory/"result.json",result)
    print(result,flush=True)
    return 0 if ok else 1

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--checkpoint",choices=["CP146","CP148","CP149","CP151","CP152","CP156"],default="CP156")
    p.add_argument("--temporal",action="store_true")
    p.add_argument("--auto",action="store_true")
    a=p.parse_args()
    receipt=MP.preflight(a.checkpoint)
    SP.need(not a.temporal or a.checkpoint in ("CP149","CP151","CP152","CP156"),"temporal requires a verified temporal build")
    if a.checkpoint=="CP146":SP.need(receipt["commit"]=="d732ea2591356f644a2fe6ba1e3dc30b6c480ec2","CP146 identity mismatch")
    SP.need(re.fullmatch(r"[0-9a-f]{40}",receipt["commit"]) is not None,"invalid source commit")
    print("Verified",a.checkpoint,"conflicts:",SP.conflicts(),flush=True)
    if a.auto:raise SystemExit(start(receipt,a.checkpoint,a.temporal))
