"""Offline timing regression of passive R3 collection, not gameplay evidence.
Replay ONLY already captured real states into private temporary test files.
No missing CP97 state is reconstructed, no game or protected action is invoked.
"""
import json,shutil,tempfile,threading,time,statistics
from pathlib import Path
import R3Capture as C
E=C.observer(Path("D:/0 Sirro/Reports/GP-050-MAIN/CP12"))
ORIGINAL=Path("D:/PWGT/20261213-GP050-R3-MAIN7-D/manual-evidence")
QUERIES={"host":{"GP050_R3_PAIR_ACTIVE":{"epoch":2,"tx":4},"GP050_D1_ACCEPT":{}},
         "client":{"GP050_R3_AP_ACTIVE":{"epoch":2,"tx":4}}}
ROLES=("host","client")
N=24
PERIOD=.075
with tempfile.TemporaryDirectory(prefix="R3Cadence-") as t:
    root=Path(t);paths={};cursors={};expected={};rows={};logs={};markers={}
    for role in ROLES:
        p=root/role;p.mkdir()
        state_src=ORIGINAL/(role+"-passage-states.jsonl")
        raw=state_src.read_bytes().splitlines()
        # Last N already observed states: real source data, paced only for a test.
        rows[role]=raw[-N:]
        expected[role]=[json.loads(b)["seq"] for b in rows[role]]
        paths[role]=p/"state.json";logs[role]=p/"UE.log"
        shutil.copyfile(ORIGINAL/(role+"-UE.log"),logs[role])
        cursors[role]=C.MarkerCursor(logs[role],E,QUERIES[role])
        markers[role]={k:list(v) for k,v in cursors[role].poll().items()}
        assert all(len(v)==1 for v in markers[role].values())
    failures=[];published_times={r:[] for r in ROLES};read_times={r:[] for r in ROLES}
    complete=threading.Event()
    def publish():
        try:
            start=time.perf_counter()
            for i in range(N):
                for role in ROLES:
                    tmp=paths[role].with_suffix(".tmp")
                    tmp.write_bytes(rows[role][i])
                    tmp.replace(paths[role])
                    published_times[role].append(time.perf_counter())
                    with logs[role].open("ab") as f:
                        f.write(b"offline cadence fixture padding "+b"x"*8192+b"\n")
                time.sleep(max(0.,start+(i+1)*PERIOD-time.perf_counter()))
        except BaseException as ex:
            failures.append(ex)
        finally:
            complete.set()
    seen={role:[] for role in ROLES};poll_ms=[]
    poller=C.MarkerPoller(cursors["host"],cursors["client"]);poller.start()
    writer=threading.Thread(target=publish);writer.start()
    try:
        until=time.perf_counter()+N*PERIOD+3
        while time.perf_counter()<until:
            st=time.perf_counter();assert poller.snapshot()==markers
            poll_ms.append((time.perf_counter()-st)*1000)
            for role in ROLES:
                q=C.read_state(paths[role]);read_times[role].append(time.perf_counter())
                if q is not None and (not seen[role] or q["seq"]!=seen[role][-1]):
                    seen[role].append(q["seq"])
            if complete.is_set() and all(seen[r] and seen[r][-1]==expected[r][-1] for r in ROLES):break
            time.sleep(.025)
    finally:
        writer.join();poller.close()
    assert not failures,failures
    def gaps(q):
        x=[(b-a)*1000 for a,b in zip(q,q[1:])];return {"min":round(min(x),3),"median":round(statistics.median(x),3),"max":round(max(x),3)} if x else {}
    print(json.dumps({"publicationGapsMs":{r:gaps(published_times[r]) for r in ROLES},"readGapsMs":{r:gaps(read_times[r]) for r in ROLES},"maxMarkerSnapshotMs":round(max(poll_ms),3),"maxWorkerPollMs":round(poller.max_poll_ms,3),"observed":{r:len(seen[r]) for r in ROLES}},indent=2),flush=True)
    assert seen==expected,{"expected":expected,"seen":seen}
    for role in ROLES:assert cursors[role].poll()==markers[role]
    print(json.dumps(dict(status="OFFLINE_CADENCE_ONLY",published={r:len(expected[r]) for r in ROLES},
        observed={r:len(seen[r]) for r in ROLES},intervalMs=PERIOD*1000,maxMarkerSnapshotMs=round(max(poll_ms),3),maxWorkerPollMs=round(poller.max_poll_ms,3),
        markerCounts={r:{k:len(v) for k,v in markers[r].items()} for r in ROLES}),indent=2))
