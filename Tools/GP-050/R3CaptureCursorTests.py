"""Passive R3 log cursor tests; never launches a game or touches live saves.
Compare original CP37 marker parser on exact archived CP97 native logs.
"""
import json, tempfile, time
from pathlib import Path
import R3Capture as C

O=Path("D:/0 Sirro/Reports/GP-050-MAIN/CP12")
E=C.observer(O)
H={"GP050_R3_PAIR_ACTIVE":{"epoch":2,"tx":4},"GP050_D1_ACCEPT":{}}
A={"GP050_R3_AP_ACTIVE":{"epoch":2,"tx":4}}
def line(name,fields=""):
    return ("[2026.12.13-07.46.18:530][ 20]LogTemp: Display: "+name+" "+fields+"\r\n").encode()
def append(p,b):
    with p.open("ab") as f:f.write(b)
def rejects(fn):
    try:fn()
    except RuntimeError:return
    raise AssertionError("invalid log lifecycle accepted")

with tempfile.TemporaryDirectory(prefix="R3Cursor-") as t:
    p=Path(t)/"UE.log";c=C.MarkerCursor(p,E,H)
    assert c.poll()=={k:[] for k in H}
    q=line("GP050_R3_PAIR_ACTIVE","epoch=2 tx=4")
    p.write_bytes(b"\xef\xbb\xbf"+q[:-1]);assert not c.poll()["GP050_R3_PAIR_ACTIVE"]
    append(p,q[-1:]);assert len(c.poll()["GP050_R3_PAIR_ACTIVE"])==1
    assert len(c.poll()["GP050_R3_PAIR_ACTIVE"])==1
    append(p,line("GP050_R3_PAIR_ACTIVE","epoch=1 tx=4"));assert len(c.poll()["GP050_R3_PAIR_ACTIVE"])==1
    append(p,b"Command Line: GP050_D1_ACCEPT fake=1\r\n");assert not c.poll()["GP050_D1_ACCEPT"]
    append(p,b"x"*(256*1024-7)+b"\n"+line("GP050_D1_ACCEPT","request=4"))
    assert len(c.poll()["GP050_D1_ACCEPT"])==1
    append(p,q);assert len(c.poll()["GP050_R3_PAIR_ACTIVE"])==2
    raw=p.read_bytes()
    assert c.poll()=={k:E.marked(raw.decode("utf-8-sig"),k,**v) for k,v in H.items()}
    # A same-size edit at the last observed bytes cannot become a new marker.
    with p.open("r+b") as f:f.seek(-3,2);f.write(b"9\r\n")
    rejects(c.poll)
    p2=Path(t)/"truncate.log";p2.write_bytes(q);d=C.MarkerCursor(p2,E,H);d.poll();p2.write_bytes(b"");rejects(d.poll)
    p3=Path(t)/"replace.log";p3.write_bytes(q);d=C.MarkerCursor(p3,E,H);d.poll();new=Path(t)/"new.log";new.write_bytes(q);new.replace(p3);rejects(d.poll)
    p4=Path(t)/"missing.log";p4.write_bytes(q);d=C.MarkerCursor(p4,E,H);d.poll();p4.unlink();rejects(d.poll)
print("13/13 cursor lifecycle and exact parser cases PASS")

class BrokenCursor:
    rows={"marker":[]}
    def poll(self):raise RuntimeError("test cursor failure")

worker=C.MarkerPoller(BrokenCursor(),BrokenCursor());worker.start()
assert worker.stop.wait(2.),"worker did not report error"
rejects(worker.snapshot);rejects(worker.close)
assert not worker.thread.is_alive(),"worker escaped observer lifetime"
print("2/2 marker worker failure propagation and bounded shutdown PASS")

root=Path("D:/PWGT/20261213-GP050-R3-MAIN7-D/manual-evidence")
times={}
for name,queries in (("host",H),("client",A)):
    p=root/(name+"-UE.log")
    before=C.sha(p)
    start=time.perf_counter()
    expected={k:C.markers(E,p,k,**v) for k,v in queries.items()}
    full=(time.perf_counter()-start)*1000
    assert all(len(v)==1 for v in expected.values()),{k:len(v) for k,v in expected.items()}
    c=C.MarkerCursor(p,E,queries);start=time.perf_counter()
    assert c.poll()==expected
    initial=(time.perf_counter()-start)*1000
    idle=[]
    for i in range(10):
        start=time.perf_counter();assert c.poll()==expected;idle.append((time.perf_counter()-start)*1000)
    assert C.sha(p)==before
    times[name]=dict(bytes=p.stat().st_size,fullScanMs=round(full,3),initialCursorMs=round(initial,3),maxUnchangedPollMs=round(max(idle),3),markers={k:len(v) for k,v in expected.items()},sha256=before)
print(json.dumps(times,indent=2))
print("ARCHIVED_MARKER_EQUIVALENCE_ONLY; missing CP97 bridge publications remain absent")
