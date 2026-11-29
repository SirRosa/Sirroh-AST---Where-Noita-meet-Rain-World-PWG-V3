"""Read-only, pinned Git verification and optional staging OUTSIDE project/backup."""
import argparse, hashlib, json, pathlib, re, subprocess
P=argparse.ArgumentParser()
P.add_argument("--commit",required=True)
P.add_argument("--dest",type=pathlib.Path)
P.add_argument("--project",type=pathlib.Path)
P.add_argument("--backup",type=pathlib.Path)
a=P.parse_args()
if not re.fullmatch(r"[0-9a-f]{40}",a.commit): P.error("full commit SHA required")
def git(*args): return subprocess.check_output(["git",*args])
if git("rev-parse",a.commit+"^{commit}").decode().strip()!=a.commit: P.error("not exact commit")
manifest=json.loads(git("show",a.commit+":Docs/Stages/GP-010/Tasks/GP-010-F/Manifest.json"))
root="Plugins/AST_PWGv3/Source/AST_PWGv3/"
def valid(p): return re.fullmatch(r"(?:Plugins/AST_PWGv3/Source/AST_PWGv3/(?:Public|Private)/SandboxPanel/[A-Za-z0-9_.-]+|Tools/GP-010-F/[A-Za-z0-9_.-]+|\.github/workflows/gp010-f-offline\.yml)",p)
verified={}
for item in manifest["files"]:
    p=item["path"]
    if not valid(p) or p in verified or item["operation"]!="added": raise ValueError(p)
    raw=git("show",a.commit+":"+p)
    blob=git("rev-parse",a.commit+":"+p).decode().strip()
    if (blob,len(raw),hashlib.sha256(raw).hexdigest())!=(item["git_blob"],item["bytes"],item["sha256"]): raise ValueError("integrity: "+p)
    verified[p]=raw
# Require all F source/tools/workflow files, not just listed entries.
actual=set(git("ls-tree","-r","--name-only",a.commit).decode().splitlines())
expected={p for p in actual if valid(p)}
if expected!=set(verified): raise ValueError("manifest coverage mismatch")
print("MANIFEST PASS",len(verified),flush=True)
if a.dest:
    if not a.project or not a.backup: P.error("project and backup exclusion paths required")
    if not all(p.is_absolute() for p in (a.dest,a.project,a.backup)): P.error("absolute paths required")
    dest=a.dest.resolve()
    for protected in (a.project.resolve(),a.backup.resolve()):
        if dest==protected or protected in dest.parents or dest in protected.parents: P.error("protected path")
    if dest.exists() or a.dest.is_symlink(): P.error("fresh staging directory required")
    dest.mkdir(parents=False)
    for p,raw in verified.items():
        if not p.startswith(root): continue
        target=dest/p
        target.parent.mkdir(parents=True,exist_ok=True)
        with target.open("xb") as f: f.write(raw)
    print("STAGED ONLY",dest)
