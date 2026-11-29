"""Index selected D2 private evidence and exact original checkpoint, after UE exit."""
import argparse, json, os, re, hashlib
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
    for x in (q,*q.parents):
        if x.exists():require(not x.lstat().st_file_attributes&1024,"reparse")
def digest(q):
    safe(q)
    return dict(path=str(q.relative_to(run)),size=q.stat().st_size,sha256=w.shared_digest(q))
files=[]
for q in r.iterdir():
    if q.is_file() and (q.suffix in (".json",".log",".ps1",".py") or q.name.endswith(".txt")):
        files.append(q)
for d in ("checkpoint","sp-native-01","sp-restore-02","mp-native-01-capture","mp-native-02-restore","mp-writer-01","mp-writer-02","preprobes"):
    base=r/d
    if base.exists():
        safe(base)
        for q in base.rglob("*"):
            if q.is_file():files.append(q)
for role in roles.iterdir():
    if not role.is_dir():continue
    for attempt in role.iterdir():
        if not attempt.is_dir():continue
        for n in ("UE.log","launch.json","stdout.log","bridge/state.json","bridge/lifecycle.jsonl"):
            q=attempt/n
            if q.is_file():files.append(q)
        for d in ("Saved/PWGv3Persistence","d2-private"):
            b=attempt/d
            if b.is_dir():
                safe(b)
                for q in b.rglob("*"):
                    # Grant request files are intentionally excluded: secret material
                    # must not be copied/indexed as part of public evidence.
                    if q.is_file() and ("reply" in q.name or q.name.startswith("snapshot-")):files.append(q)
index=[digest(q) for q in sorted(set(files))]
dest=r/(a.label+"-evidence-index-private.json")
require(not dest.exists(),"index already exists")
with dest.open("x",encoding="utf-8") as f:json.dump(index,f,indent=2)
print(json.dumps(dict(files=len(index),bytes=dest.stat().st_size,sha256=w.shared_digest(dest)),indent=2),flush=True)
