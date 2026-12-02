# CP101 existing field codec feasibility only, conditional on R05 outcome.
# Exact R04 generated common code unchanged. No altered admission.
from pathlib import Path
import subprocess,sys,json
tools=Path("Tools/GP-020/D")
docs=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def require(p,expected):
    got=git("hash-object",p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
g=tools/"J3NativeSendTrace/manifest.py"
require(g,"97785105f12210cff06e7d1a1cb5d2c587574a7d")
m=docs/"J3-D9-CP96-SendTraceManifest.json"
require(m,"a144e12510db5ee06612fcb4192e70e46f96c1f7")
subprocess.check_call([sys.executable,str(g),*sys.argv[1:]])
rows=json.loads(m.read_text(encoding="utf-8"))["files"]
if len(rows)!=83:raise SystemExit("manifest row count")
for row in rows:require(Path(row["path"]),row["blob"])
print("CP101_EXACT_R04_83_PATHS_READY")
