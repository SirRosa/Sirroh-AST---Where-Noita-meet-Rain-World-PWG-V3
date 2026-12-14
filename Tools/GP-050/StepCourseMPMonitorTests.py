"""Read-only comparison with original MP runner observations; no game launch."""
import hashlib,json,re,tempfile,time
from pathlib import Path
from StepCourseMPMonitor import Monitor,BAD,MARKERS,PHASE
def original(raw):
    s=raw.decode("utf-8-sig",errors="replace")
    # Only complete non-command lines are native observations.
    lines=[x for x in s.splitlines() if "Command Line:" not in x]
    text="\n".join(lines)
    phases=PHASE.findall(text)
    return dict(phase=phases[-1] if phases else None,
        seen={k:v in text for k,v in MARKERS.items()},
        bad=[x for x in lines if any(m in x for m in BAD)][-3:])
def got(c):
    return dict(phase=c.phase,seen=c.seen,bad=list(c.bad))
def require_reject(fn):
    try:fn()
    except RuntimeError:return
    raise AssertionError("invalid log lifecycle accepted")
def append(p,b):
    with p.open("ab") as f:f.write(b)
with tempfile.TemporaryDirectory(prefix="GP050MPMonitor-") as t:
    p=Path(t)/"UE.log";c=Monitor(p)
    assert c.poll().phase is None
    p.write_bytes(b"\xef\xbb\xbfLogTemp: GP050_STEP_AUTO_PHASE phase=2")
    assert not c.poll().seen["interactive"]
    append(p,b"\r\n");assert c.poll().seen["interactive"] and c.phase=="2"
    append(p,b"Command Line: GP050_STEP_AUTO_RESULT complete=1 phase=10\r\n")
    assert not c.poll().seen["routes"]
    append(p,b"x"*(256*1024-7)+b"\nLog: GP050_STEP_AUTO_PHASE phase=10\n")
    assert c.poll().phase=="10"
    append(p,b"Log: GP050_STEP_AUTO_RESULT complete=1 phase=10\r\n")
    assert c.poll().seen["routes"]
    append(p,b"Log: GP050_STEP_MP_MUTATION_RESULT complete=1 tx=2\n")
    assert c.poll().seen["mutation"]
    append(p,b"Log: GP050_STEP_MUTATION_ONLY_READY\n")
    assert c.poll().seen["mutation_only"]
    for i,s in enumerate(BAD):append(p,("Log: "+s+" "+str(i)+"\n").encode())
    assert got(c.poll())==original(p.read_bytes())
    assert got(c.poll())==original(p.read_bytes())
    with p.open("r+b") as f:f.seek(-2,2);f.write(b"9\n")
    require_reject(c.poll)
    for variant in ("truncate","replace","remove"):
        p2=Path(t)/(variant+".log");p2.write_bytes(b"Log: test\n");d=Monitor(p2);d.poll()
        if variant=="truncate":p2.write_bytes(b"")
        elif variant=="replace":
            new=Path(t)/"other.log";new.write_bytes(p2.read_bytes());new.replace(p2)
        else:p2.unlink()
        require_reject(d.poll)
print("14/14 complete marker, fault and lifecycle cases PASS")

root=Path("D:/PWG/Saved/ChatGPT/PWGv3/GP-010")
runs=("20261214-GP050-MP-CP146-715ee46fdde8",
      "20261214-GP050-MP-CP156-3cc444efa895",
      "20261214-GP050-MP-CP163-ac7f284d50a8")
report=[]
for name in runs:
    r=root/name/"GP-010-B/roles";q=json.loads((r/"result.json").read_bytes())
    for role,receipt in q["role"].items():
        p=r/role/"1/UE.log";raw=p.read_bytes()
        digest=hashlib.sha256(raw).hexdigest();assert digest==receipt["logSHA256"]
        # Live incomplete final lines are deliberately not accepted.
        complete=raw[:raw.rfind(b"\n")+1]
        a=time.perf_counter();expected=original(complete);old=(time.perf_counter()-a)*1000
        c=Monitor(p);a=time.perf_counter();assert got(c.poll())==expected;first=(time.perf_counter()-a)*1000
        idle=[]
        for i in range(10):
            a=time.perf_counter();assert got(c.poll())==expected;idle.append((time.perf_counter()-a)*1000)
        assert hashlib.sha256(p.read_bytes()).hexdigest()==digest
        report.append(dict(run=name,role=role,bytes=len(raw),phase=expected["phase"],seen=expected["seen"],
            originalMs=round(old,3),initialMs=round(first,3),maxUnchangedMs=round(max(idle),3),sha256=digest))
print(json.dumps(report,indent=2))
print("ARCHIVED_MONITOR_EQUIVALENCE_ONLY")
