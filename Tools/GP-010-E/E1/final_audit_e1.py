"""Read-only final scoped evidence index for E1. No gameplay or approval."""
import json, hashlib, subprocess
from pathlib import Path
from datetime import datetime,timezone
from win import Windows
from core import require
E=Path(__file__).resolve().parent
P=E.parents[4]
# GP-010-E / run / GP-010 / PWGv3 / ChatGPT / Saved / project.
P=E.parents[5]
RUN=E.parent
G=RUN.parent
w=Windows()
def read(p):return json.loads(p.read_text(encoding="utf-8-sig"))
def digest(p):
    require(p.is_file(),f"missing {p}")
    require(not p.lstat().st_file_attributes&1024,f"reparse {p}")
    return w.shared_digest(p)
def files(root):
    require(root.is_dir(),f"missing evidence dir {root}")
    for f in root.rglob("*"):
        require(not f.lstat().st_file_attributes&1024,"evidence reparse")
        if f.is_file():yield f
require(not w.busy(),"UE slot occupied")
build=read(E/"candidate-full-hashes.json")
for x in build:require(digest(P/x["path"])==x["sha256"],"candidate drift")
baseline={x["path"]:x["sha256"].lower() for x in read(E/"production-before.json")}
saves={str(x.relative_to(P)):digest(x) for x in files(P/"Saved/SaveGames")}
require(len(baseline)==3 and saves==baseline,"production save drift")
rollback=read(E/"rollback-drill-01"/"summary.json")
require(rollback["rollback_verified"] and rollback["reenable_verified"] and rollback["failure"] is None,"rollback evidence")
for r,h in read(E/"rollback-drill-01"/"candidate.json").items():require(digest(P/r)==h,"restored candidate drift")
paths=set()
for name in ("measure-sp-2","measure-sp-3","measure-mp-3","measure-sp-4-mixed","measure-sp-5-mixed","preprobes","b2a-review"):
    paths.update(f for f in files(E/name) if "__pycache__" not in f.parts)
for name in ("build-01.log","build-02.log","build-03.log","build-04.log","candidate-full-hashes.json","production-before.json","rollback-drill-01/summary.json","rollback-drill-01/events.jsonl","rollback-drill-01/candidate.json","rollback-drill-01/protected-before.json"):
    paths.add(E/name)
for name in ("measure-sp-3","measure-mp-3","measure-sp-5-mixed"):
    s=read(E/name/"summary.json")
    require(s["failure"] is None and s["production_saves_match"] and not s["b2_approval"],"invalid positive summary")
    for role in s["roles"]:require(role["exit"]==0 and not role["held"] and not role["full_ready_remains"] and not role["c_ready_remains"],"role cleanup")
count=0
for role,n in (("standalone",2),("standalone",3),("host",3),("client",3),("standalone",4),("standalone",5)):
    root=RUN/"GP-010-B"/"roles"/role/str(n)
    require(not (root/"bridge/input-ready.json").exists() and not (root/"bridge/c-input-ready.json").exists(),"stale ready")
    require(not list((root/"Saved/SaveGames").rglob("*.sav")) and not (root/"Saved/PWGv3Persistence").exists(),"unexpected role save")
    paths.update(files(root/"bridge"))
    paths.update([root/"UE.log",root/"launch.json"])
    for ackp in (root/"bridge/acks").glob("*measure_stop.json"):
        a=read(ackp)
        if "csv_sha256" in a:
            csv=Path(a["csv_path"])
            require(csv==root/"bridge/csv"/(a["interval_id"]+".csv") and digest(csv)==a["csv_sha256"],"closed CSV drift")
            count+=1
for pilot in ("20261129-GP010E1-LayoutPilot","20261129-GP010E1-LayoutPilot2"):
    paths.update(files(G/pilot/"GP-010-E"/"preprobes"))
    root=G/pilot/"GP-010-B"/"roles"/"standalone"/"1"
    require({x.name for x in root.iterdir()}=={"Saved"} and not list((root/"Saved/SaveGames").rglob("*")),"layout pilot drift")
require(count==14,"unexpected closed CSV count") # SP2 3, SP3 3, MP3 6, SP5 2
index=[dict(path=str(f.relative_to(G)),bytes=f.stat().st_size,sha256=digest(f)) for f in sorted(paths)]
out=E/"final-evidence-index.json"
require(not out.exists(),"audit exists")
out.write_text(json.dumps(index,indent=2))
summary=dict(utc=datetime.now(timezone.utc).isoformat(),candidate_files=len(build),production_saves=len(saves),closed_csv_all_attempts=count,valid_positive_csv=10,rejected_mixed_csv=1,historical_sp2_csv=3,evidence_files=len(index),png_count=sum(x["path"].endswith(".png") for x in index),index_sha256=digest(out),ue_idle=not w.busy(),b2_approval=False)
require(summary["ue_idle"],"slot no longer idle")
(E/"final-audit.json").write_text(json.dumps(summary,indent=2))
print(json.dumps(summary))