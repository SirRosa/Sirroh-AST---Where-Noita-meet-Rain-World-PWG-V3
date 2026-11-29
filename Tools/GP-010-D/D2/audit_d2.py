"""Read-only scoped D2 writer/path/lifecycle audit after all owned UE exits.
Does not certify absence of arbitrary unobserved writes or publish readiness."""
import argparse, json, os, re, hashlib, subprocess
from pathlib import Path
from win import Windows
from core import require
ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--run",required=True)
ap.add_argument("--label",required=True)
a=ap.parse_args()
require(re.fullmatch(r"[A-Za-z0-9_-]{1,80}",a.run) and re.fullmatch(r"[A-Za-z0-9_-]{1,80}",a.label),"invalid run/label")
p=a.project.absolute()
run=p/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run
r=run/"GP-010-D";roles=run/"GP-010-B"/"roles"
w=Windows();require(not w.busy(),"UE slot occupied")
def safe(q):
    require(not q.lstat().st_file_attributes & 1024,"reparse: "+str(q))
def walk(root):
    if not root.exists():return
    safe(root)
    for dp,dirs,files in os.walk(root,followlinks=False):
        for d in dirs:safe(Path(dp)/d)
        for f in files:
            q=Path(dp)/f;safe(q);yield q
def digest(q):
    return {"size":q.stat().st_size,"sha256":w.shared_digest(q)}
def write(name,obj):
    dest=r/(a.label+"-"+name)
    require(not dest.exists(),"preserve prior evidence: "+name)
    with dest.open("x",encoding="utf-8") as f:json.dump(obj,f,indent=2)
prior=json.loads((r/"protected-before-integration-private.json").read_text(encoding="utf-8-sig"))
old={x["path"]:{"size":x["size"],"sha256":x["sha256"].lower()} for x in prior}
protected=["Saved/SaveGames","Config","Saved/Autosaves","Saved/DebugMenu","Saved/Ludus","Saved/LudusCache",".Aura","Saved/SourceControl","Saved/Collections"]
paths=[q for d in protected for q in walk(p/d)]
paths.append(p/"AST_V1_18.uproject")
new={str(q.relative_to(p)):digest(q) for q in paths}
diff=[{"path":k,"before":old.get(k),"after":new.get(k)} for k in sorted(old.keys()|new.keys()) if old.get(k)!=new.get(k)]
write("protected-private.json",[{"path":k,**v} for k,v in sorted(new.items())])
write("protected-diff-private.json",diff)
role_rows=[];unexpected=[]
for role in sorted(roles.iterdir()):
    if not role.is_dir():continue
    safe(role)
    for attempt in sorted(role.iterdir()):
        if not attempt.is_dir():continue
        safe(attempt)
        log=attempt/"UE.log"
        if not log.is_file():continue
        safe(log)
        text=log.read_text(encoding="utf-8",errors="replace")
        probes=re.findall(r"PWGv3_PHYSICAL_PROBE ok=(\d+) bytes=(\d+) file=([^\r\n]+)",text)
        valid=[]
        for ok,n,path in probes:
            q=Path(path);expected=attempt/"Saved"/"SaveGames"
            valid.append(ok=="1" and int(n)>0 and q.parent==expected and q.name.startswith("PWGv3CProbe_") and not q.exists())
        role_saved=attempt/"Saved"
        legacy=[str(q.relative_to(attempt)) for q in walk(role_saved/"SaveGames") if q.suffix.lower()==".sav"]
        droot=role_saved/"PWGv3Persistence"
        drows=[{"path":str(q.relative_to(attempt)),**digest(q)} for q in walk(droot)]
        if legacy or (role.name=="client" and droot.exists()) or not probes or not all(valid):
            unexpected.append(f"{role.name}/{attempt.name}")
        lifecycle=attempt/"bridge"/"lifecycle.jsonl"
        events=[json.loads(line) for line in lifecycle.read_text(encoding="utf-8-sig").splitlines() if line.strip()] if lifecycle.exists() else []
        pairs=[]
        byid={}
        for event in events:
            require(event["run_id"]==a.run and event["role"]==role.name,"lifecycle identity")
            byid.setdefault(event["operation_id"],[]).append(event)
        for op,rows in byid.items():
            first,last=rows[0],rows[-1]
            pairs.append({"id":op,"operation":first["operation"],"events":[v["event"] for v in rows],
                "paired":len(rows)==2 and first["event"]==("reset_request" if first["operation"]=="reset" else first["operation"]+"_begin") and last["event"] in (("input_ready","reset_failed") if first["operation"]=="reset" else (first["operation"]+"_end",)) and last["mono_ms"]>=first["mono_ms"] and first["nonce"]==last["nonce"],
                "status":last.get("status"),"bytes":last.get("bytes"),"duration_ms":last.get("duration_ms")})
        if any(not x["paired"] for x in pairs):unexpected.append(f"{role.name}/{attempt.name}:lifecycle")
        if (attempt/"bridge"/"input-ready.json").exists():unexpected.append(f"{role.name}/{attempt.name}:stale readiness")
        role_rows.append(dict(role=role.name,attempt=attempt.name,physical_probe=valid,legacy_slots=legacy,persistence=drows,lifecycle=pairs,
            full_ready_remains=(attempt/"bridge"/"input-ready.json").exists(),log_sha256=digest(log)["sha256"],
            remote_save_denials=text.count("D2_REMOTE_SAVE_REQUEST status=DENIED bytes=0"),
            writer_observations=text.count("D2_WRITER_OBSERVATION accepted=1 legacy_active=0"),
            reply_pending_count=len(list((attempt/"d2-private").glob("reply-*.pending"))),
            fatal="=== Critical error: ===" in text))
write("writer-lifecycle-private.json",role_rows)
require(not w.busy(),"UE slot occupied during audit")
result=dict(status="PASS_SCOPED" if not diff and not unexpected else "FAIL",protected_before=len(old),protected_after=len(new),
    protected_diffs=len(diff),production_saves=sum(k.startswith("Saved\\SaveGames\\") for k in new),roles=role_rows,
    unexpected=unexpected,scope="actual log physical probes + file inventory + protected hashes; no kernel I/O trace or B2 approval")
write("audit-summary-private.json",result)
print(json.dumps(result),flush=True)
require(not diff and not unexpected,"writer/protected drift")
