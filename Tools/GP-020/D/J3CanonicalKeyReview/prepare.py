# CP92 design review on exact R03; no generated source changes.
from pathlib import Path
import json,subprocess,sys
tools=Path("Tools/GP-020/D")
docs=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def require(p,expected):
    got=git("hash-object",p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
prior=docs/"J3-D8-CP88-NPCompactNativeManifest.json"
require(prior,"69ee200af889e3c6ce5760c60b182474747c1e30")
m=json.loads(prior.read_text(encoding="utf-8"))
p=tools/"J3AttachedNPCompactNative/manifest.py"
require(p,"20287e2ae00c6e4402ccb7855f975276f409296a")
subprocess.check_call([sys.executable,str(p),*sys.argv[1:]])
if len(m["files"])!=83:raise SystemExit("manifest row count")
for row in m["files"]:require(Path(row["path"]),row["blob"])
print("CP92_EXACT_R03_83_PATHS_READY")
