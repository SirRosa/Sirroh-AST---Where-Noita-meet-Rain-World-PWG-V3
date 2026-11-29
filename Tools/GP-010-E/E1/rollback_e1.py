"""E1 targeted offline rollback drill. No v2 gameplay or whole-project restore."""
import argparse, hashlib, json, os, shutil
from pathlib import Path
from win import Windows
from core import require

ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--run",required=True)
a=ap.parse_args()
require(a.run=="20261129-GP010E1-01","unreviewed run")
P=a.project.absolute()
R=P/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run/"GP-010-E"
OLD=R/"preimage-01"
OUT=R/"rollback-drill-01"
w=Windows()
def digest(p):
    require(p.is_file(),f"missing {p}")
    return w.shared_digest(p).lower()
def safe(p):
    for q in (p,*p.parents):
        if q.exists():
            require(not q.lstat().st_file_attributes&1024,f"reparse {q}")
def manifest(p):
    return {x["path"]:x["sha256"].lower() for x in json.loads(p.read_text(encoding="utf-8-sig"))}
base=manifest(OLD/"manifest.json")
candidate=manifest(R/"candidate-build-04.json")
saves=manifest(R/"production-before.json")
plugin=Path("Plugins/AST_PWGv3")
gm=str(plugin/"Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp")
build=str(plugin/"Source/AST_PWGv3/AST_PWGv3.Build.cs")
inl=str(plugin/"Source/AST_PWGv3/Private/Instrumentation/PWGv3Measurement.inl")
dll=str(plugin/"Binaries/Win64/UnrealEditor-AST_PWGv3.dll")
pdb=str(plugin/"Binaries/Win64/UnrealEditor-AST_PWGv3.pdb")
changed=(gm,build,dll,pdb)
require(not w.busy(),"UE slot occupied")
require(not OUT.exists(),"evidence exists")
for r in (*base,*candidate,*saves):safe(P/r)
for r in base:
    safe(OLD/r);require(digest(OLD/r)==base[r],"old backup drift")
for r,h in candidate.items():require(digest(P/r)==h,"candidate drift")
def guard():
    require(not w.busy(),"UE slot occupied")
    actual={str(x.relative_to(P)):digest(x) for x in (P/"Saved/SaveGames").rglob("*") if x.is_file()}
    require(len(saves)==3 and actual==saves,"production drift")
guard()
protected={}
for root in (P/"Config",P/plugin/"Content"):
    safe(root)
    for f in root.rglob("*"):
        safe(f)
        if f.is_file():protected[str(f.relative_to(P))]=digest(f)
ui=Path("Source/Sirroh_Reimagineg_v3/Private/UI/SirrohUISubsystem.cpp")
require(digest(P/ui)=="0328e590501403a0b81dca05be838c49ecb86558da5c8c76a4a60d880fb56eb8","DEC-015 drift")
protected[str(ui)]=digest(P/ui)
OUT.mkdir()
C=OUT/"candidate"
# Exact verified candidate backup before changes.
for r in (*changed,inl):
    dest=C/r;dest.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(P/r,dest)
    require(digest(dest)==digest(P/r),"candidate backup drift")
candidate[pdb]=digest(C/pdb)
(OUT/"candidate.json").write_text(json.dumps({r:candidate[r] for r in (*changed,inl)},indent=2))
(OUT/"protected-before.json").write_text(json.dumps(protected,indent=2))
events=[]
def event(stage,**data):
    row=dict(stage=stage,**data);events.append(row)
    with (OUT/"events.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(row)+"\n")
    print(stage,json.dumps(data),flush=True)
def replace(src,dest,expected):
    guard();safe(src);safe(dest)
    require(digest(dest)==expected,f"unexpected current bytes: {dest}")
    temp=dest.with_name(dest.name+".e1-rollback-pending")
    require(not temp.exists(),"temporary path occupied")
    shutil.copy2(src,temp)
    require(digest(temp)==digest(src),"staging mismatch")
    os.replace(temp,dest)
    require(digest(dest)==digest(src),"post-copy mismatch")
def protect_check():
    guard()
    actual={}
    for root in (P/"Config",P/plugin/"Content"):
        for f in root.rglob("*"):
            safe(f)
            if f.is_file():actual[str(f.relative_to(P))]=digest(f)
    actual[str(ui)]=digest(P/ui)
    require(actual==protected,"protected config/assets/UI drift")
failure=None
rollback_ok=False
reenable_ok=False
moved=OUT/"removed-measurement.inl"
try:
    event("preflight",candidate=len(candidate),old=len(base),protected=len(protected),saves=len(saves))
    for r in changed:replace(OLD/r,P/r,candidate[r])
    guard()
    require(digest(P/inl)==candidate[inl] and not moved.exists(),"unexpected instrumentation")
    os.replace(P/inl,moved)
    require(not (P/inl).exists() and digest(moved)==candidate[inl],"instrumentation move failed")
    for r,h in base.items():require(digest(P/r)==h,"rollback original mismatch")
    protect_check()
    rollback_ok=True
    event("rollback_verified",old=len(base),dll=base[dll],measurement_absent=True)
except BaseException as e:
    failure=str(e);event("rollback_failure",reason=failure)
finally:
    try:
        # Never overwrite concurrent/unexpected bytes. Restore only if exact
        # original or our candidate is still present.
        for r in changed:
            current=digest(P/r)
            require(current in (base[r],candidate[r]),"unexpected concurrent change; manual intervention")
            if current!=candidate[r]:replace(C/r,P/r,base[r])
        guard()
        if not (P/inl).exists():
            require(moved.is_file() and digest(moved)==candidate[inl],"missing removed source")
            temp=(P/inl).with_name("PWGv3Measurement.inl.e1-rollback-pending")
            require(not temp.exists(),"temporary path occupied")
            shutil.copy2(C/inl,temp);require(digest(temp)==candidate[inl],"restore stage mismatch")
            os.replace(temp,P/inl)
        require(digest(P/inl)==candidate[inl],"candidate source mismatch")
        for r,h in candidate.items():require(digest(P/r)==h,"reenable mismatch")
        protect_check()
        reenable_ok=True
        event("reenable_verified",candidate=len(candidate),dll=candidate[dll],protected=len(protected),saves=len(saves))
    except BaseException as e:
        failure=failure or str(e);event("reenable_failure",reason=str(e))
summary=dict(rollback_verified=rollback_ok,reenable_verified=reenable_ok,failure=failure,protected=len(protected),saves=len(saves),runtime_test=False,full_plugin_detached=False)
(OUT/"summary.json").write_text(json.dumps(summary,indent=2))
require(rollback_ok and reenable_ok and not failure,"rollback drill incomplete")
