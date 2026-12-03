# CP109 H03 changed route only. Keep all 83 R07 native source rows exact.
from pathlib import Path
import subprocess,sys,json
tools=Path("Tools/GP-020/D")
docs=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def require(p,expected):
    got=git("hash-object",p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
g=tools/"J3InitialFieldPackRepair/manifest.py"
require(g,"320a8518ec95fd7038f51b274627dd687dc58500")
m=docs/"J3-D9-CP105-InitialFieldPackRepairManifest.json"
require(m,"7a5af847762faad77d2b5ac12fb2bda79322c840")
subprocess.check_call([sys.executable,str(g),*sys.argv[1:]])
rows=json.loads(m.read_text(encoding="utf-8"))["files"]
if len(rows)!=83:raise SystemExit("manifest row count")
for row in rows:require(Path(row["path"]),row["blob"])
out=Path(sys.argv[1])/"generated"
s=(out/"fixture.h").read_text(encoding="utf-8")
def once(a,b):
    global s
    if s.count(a)!=1:raise SystemExit("CP109 fixture anchor "+a)
    s=s.replace(a,b)
once("Participant{256,1,k(1),30,80,80}","Participant{256,1,k(1),30,86,80}")
once("Participant{257,1,k(2),30,80,80}","Participant{257,1,k(2),30,86,80}")
once("w.capsule(k(1),{0,160},30,80,80)","w.capsule(k(1),{-440,126},30,86,80)")
once("w.capsule(k(2),{400,160},30,80,80)","w.capsule(k(2),{-240,126},30,86,80)")
(out/"h03_fixture.h").write_bytes(s.encode("utf-8"))
for row in rows:require(Path(row["path"]),row["blob"])
print("CP109_R07_MANIFEST files=83 delta=0 unchanged=83")
