"""Stage only the three E1-owned source files from exact pinned Git bytes.
Default is read-only. --apply requires exact F3 originals, private backup,
production save baseline, and an idle UE slot. Never stages DLLs or builds.
"""
import argparse,hashlib,json,os,shutil,subprocess
from pathlib import Path
ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--source",type=Path,required=True,help="root containing files from pinned source commit")
ap.add_argument("--manifest",type=Path,required=True)
ap.add_argument("--baseline",type=Path,required=True)
ap.add_argument("--backup",type=Path)
ap.add_argument("--apply",action="store_true")
a=ap.parse_args()
def require(ok,why):
    if not ok:raise RuntimeError(why)
def safe(p):
    for q in (p,*p.parents):
        if q.exists():
            require(not q.lstat().st_file_attributes&1024,f"reparse: {q}")
def digest(p):
    safe(p);require(p.is_file(),f"missing {p}")
    return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads(p.read_text(encoding="utf-8-sig"))
P=a.project.absolute()
S=a.source.absolute()
safe(P);safe(S)
M=read(a.manifest)
require(M["source_commit"]=="463bb7e7f622392f0c9e5766e6c8c577e1f9f880","unexpected source commit")
expected={
 "Plugins/AST_PWGv3/Source/AST_PWGv3/AST_PWGv3.Build.cs":"ec6c0542ffbe6b9dc41e90e257f79b4cea1bd4e80bb0bef984af01d8fc81c261",
 "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/PWGv3SandboxGameMode.cpp":"03fac51a777f95dcdb7ae9d4f8b85ad3fce8a25f13a782d6e7143e5721a87d5a",
 "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Instrumentation/PWGv3Measurement.inl":"c904a3608e7bcba4e08a8059a9be12059efa3410ed3e29e427a4f7ddc13cadc5"}
original={
 list(expected)[0]:"ec510457a9945b34965f406b7f671f6f8055aa3b6f6eef80dd5c8c42aea77d4a",
 list(expected)[1]:"8639c13cf0c827dfe34ad2351daf660714a72166cf48d6b6ee212de670b84a1f",
 list(expected)[2]:None}
rows={x["path"]:x for x in M["files"]}
require({x["path"] for x in M["changed"]}==set(expected),"unexpected E ownership")
for r,h in expected.items():
    require(rows[r]["sha256"]==h and digest(S/r)==h,"source hash mismatch")
    b=(S/r).read_bytes()
    blob=hashlib.sha1(b"blob "+str(len(b)).encode()+b"\x00"+b).hexdigest()
    require(blob==rows[r]["git_blob"] and len(b)==rows[r]["bytes"],"source Git identity mismatch")
def idle():
    cmd="$p=@(Get-Process UnrealEditor*,UnrealBuildTool,ShaderCompileWorker,LiveCodingConsole -ErrorAction SilentlyContinue); if($p.Count){exit 7}"
    require(subprocess.run(["powershell","-NoProfile","-NonInteractive","-Command",cmd],capture_output=True).returncode==0,"UE busy")
baseline={x["path"]:x["sha256"].lower() for x in read(a.baseline)}
def guard():
    idle()
    root=P/"Saved/SaveGames"
    safe(root)
    actual={str(f.relative_to(P)):digest(f) for f in root.rglob("*") if f.is_file()}
    require(len(baseline)==3 and actual==baseline,"production saves mismatch")
guard()
# Other candidate files must remain exact. The sole DLL may be F3 or E1.
for r,x in rows.items():
    if r in expected:continue
    h=digest(P/r)
    if r=="Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll":
        require(h in (x["sha256"],"d9c1018543e6f80067707dc30060a7a7914f68dfb5864012f9781b3387c3aaa2"),"unexpected DLL")
    else:require(h==x["sha256"],"protected candidate drift: "+r)
def current(r):
    safe(P/r)
    return digest(P/r) if (P/r).exists() else None
state={r:current(r) for r in expected}
if state==expected:
    print("CHECK_PASS_ALREADY_STAGED=3")
    raise SystemExit(0)
require(state==original,"mixed or unexpected originals; manual review required")
if not a.apply:
    print("CHECK_PASS_EXACT_ORIGINALS=3")
    raise SystemExit(0)
require(a.backup is not None,"private backup required")
B=a.backup.absolute();safe(B)
require(B.is_relative_to(P/"Saved/ChatGPT/PWGv3/GP-010") and not B.exists(),"unsafe/existing backup")
B.mkdir(parents=True,exist_ok=False)
for r,h in original.items():
    if h is None:continue
    dest=B/r;dest.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(P/r,dest);require(digest(dest)==h,"backup drift")
(B/"preimage.json").write_text(json.dumps(original,indent=2))
for r,h in expected.items():
    guard();require(current(r)==original[r],"concurrent source change")
    dest=P/r;dest.parent.mkdir(parents=True,exist_ok=True)
    safe(dest);temp=dest.with_name(dest.name+".e1-stage-pending")
    require(not temp.exists(),"temporary path occupied")
    shutil.copy2(S/r,temp);require(digest(temp)==h,"stage drift")
    os.replace(temp,dest);require(digest(dest)==h,"deployment drift")
guard()
require({r:current(r) for r in expected}==expected,"post-stage mismatch")
print("STAGED=3; compile separately; no runtime claim")
