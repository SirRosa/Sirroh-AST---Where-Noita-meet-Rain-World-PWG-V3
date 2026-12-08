"""Read only owned test receipts and automation results; redact unrelated logs."""
import pathlib,json,re
ROOT=pathlib.Path(__file__).resolve().parent
def read(p):return json.loads(p.read_text(encoding="utf-8-sig"))
state=read(ROOT/"run-state.json")
pre=read(ROOT/"preflight.json")
report_path=ROOT/"AutomationReport/index.json"
entries=read(report_path).get("tests",[]) if report_path.exists() else []
log=(ROOT/"ue.log").read_text(encoding="utf-8",errors="replace") if (ROOT/"ue.log").exists() else ""
out={"run":state,"tests":{}}
for name in pre["tests"]:
    found=[t for t in entries if t.get("fullTestPath")==name or t.get("testDisplayName")==name]
    lines=[x for x in log.splitlines() if name in x and ("Test Completed" in x or "Test Started" in x or "TestStart" in x or "TestEnd" in x)]
    status="NOT_RUN"; details=[]
    if len(found)==1:
        t=found[0]
        events=[e.get("event",{}) for e in t.get("entries",[])]
        for e in events:
            msg=e.get("message","")
            if e.get("type","").lower() in ("warning","error") or "Not exercised" in msg:
                details.append({"type":e.get("type"),"message":msg[:600]})
        skipped=any("not exercised" in x["message"].lower() and not (name.endswith("BatchGate") and "runbatchretarget path" in x["message"].lower()) for x in details)
        if t.get("state","").lower() in ("fail","failed","failure") or t.get("errors",0)>0:
            status="FAIL"
        elif t.get("state","").lower() in ("success","passed") and not skipped:
            status="PASS"
        elif skipped:
            status="NOT_RUN"
    out["tests"][name]={"status":status,"report_matches":len(found),"events":details,"log":lines[:6]}
out["counts"]={k:sum(t["status"]==k for t in out["tests"].values()) for k in ("PASS","FAIL","NOT_RUN")}
(ROOT/"result-summary.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
print(json.dumps(out,indent=2))
