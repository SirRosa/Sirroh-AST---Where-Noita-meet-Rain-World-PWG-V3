"""C2 final private evidence and protected file verification, only after owned UE stops."""
import argparse, json, os, re, hashlib, subprocess
from pathlib import Path
from win import Windows
from core import require
ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--run",required=True)
a=ap.parse_args()
require(re.fullmatch(r"[A-Za-z0-9_-]{1,80}",a.run),"invalid run")
p=a.project.absolute()
run=p/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run
r=run/"GP-010-C2";roles=run/"GP-010-B"/"roles"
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
    dest=r/name
    require(not dest.exists(),"preserve prior evidence: "+name)
    with dest.open("x",encoding="utf-8") as f:json.dump(obj,f,indent=2)
def git_blob(q):
    b=q.read_bytes();return hashlib.sha1(("blob "+str(len(b))+"\0").encode()+b).hexdigest()
prior=json.loads((r/"before-build-private.json").read_text(encoding="utf-8-sig"))
old={x["path"]:{"size":x["size"],"sha256":x["sha256"].lower()} for x in prior}
protected=["Saved/SaveGames","Config","Saved/Autosaves","Saved/DebugMenu","Saved/Ludus","Saved/LudusCache",".Aura","Saved/SourceControl","Saved/Collections"]
paths=[q for d in protected for q in walk(p/d)]
paths.append(p/"AST_V1_18.uproject")
new={str(q.relative_to(p)):digest(q) for q in paths}
diff=[{"path":k,"before":old.get(k),"after":new.get(k)} for k in sorted(old.keys()|new.keys()) if old.get(k)!=new.get(k)]
write("final-protected-private.json",[{"path":k,**v} for k,v in sorted(new.items())])
write("final-protected-diff-private.json",diff)
artifacts=[
 "Source/Sirroh_Reimagineg_v3/Private/UI/SirrohUISubsystem.cpp",
 "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp",
 "Plugins/AST_PWGv3/Source/AST_PWGv3/Public/PWGv3SandboxGameMode.h",
 "Plugins/AST_PWGv3/Source/AST_PWGv3/AST_PWGv3.Build.cs",
 "Plugins/AST_PWGv3/AST_PWGv3.uplugin",
 "Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll",
 "Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll",
 "Binaries/Win64/AST_V1_18Editor.target",
 "Plugins/AST_PWGv3/Content/Maps/L_PWGv3_Sandbox.umap",
 "Content/SirrohIntegration/BP_SirrohCharacter.uasset"
]
art=[]
for n in artifacts:
    q=p/n;safe(q);v={"path":n,**digest(q)}
    if q.suffix in (".cpp",".h",".cs",".uplugin"):v["git_blob"]=git_blob(q)
    art.append(v)
write("final-artifacts-private.json",art)
# Only curated raw evidence, never bulk engine intermediate caches or save copies from other runs.
files=[q for q in walk(r) if "__pycache__" not in q.parts and q.suffix.lower() in (".json",".jsonl",".log",".png",".jpg",".sav",".cpp",".h",".txt",".py",".ps1") and q.name not in ("final-evidence-index-private.json","final-summary-private.json")]
role_saves=[]
for role in roles.iterdir():
    if not role.is_dir():continue
    safe(role)
    for attempt in role.iterdir():
        if not attempt.is_dir():continue
        safe(attempt)
        for n in ("UE.log","stdout.log","launch.json","bridge/state.json","bridge/c-input-ready.json","bridge/input-ready.json"):
            q=attempt/n
            if q.is_file():safe(q);files.append(q)
        role_saves.extend(str(q.relative_to(run)) for q in walk(attempt/"Saved"/"SaveGames") if q.suffix.lower()==".sav")
index=[{"path":str(q.relative_to(run)),**digest(q)} for q in sorted(set(files))]
write("final-evidence-index-private.json",index)
require(not w.busy(),"UE slot occupied during finalization")
summary={"run":a.run,"protected_before":len(old),"protected_after":len(new),"protected_diffs":len(diff),
 "production_saves":[{"path":k,**v} for k,v in new.items() if k.startswith("Saved\\SaveGames\\")],
 "evidence_count":len(index),"evidence_index_sha256":digest(r/"final-evidence-index-private.json")["sha256"],
 "artifact_manifest_sha256":digest(r/"final-artifacts-private.json")["sha256"],"artifacts":len(art),
 "ui_git_blob":art[0]["git_blob"],"cpp_git_blob":art[1]["git_blob"],"header_git_blob":art[2]["git_blob"],
 "dll_sha256":art[5]["sha256"],"role_saves":role_saves,"remaining_ue":0}
write("final-summary-private.json",summary)
print(json.dumps(summary),flush=True)
require(not diff and not role_saves,"protected drift or unexpected role save")
