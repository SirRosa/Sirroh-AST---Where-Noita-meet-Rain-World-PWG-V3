# CP108 conditional alternate physical fixture, NOT part of R07.
# Row48 exact authored default shared by all three native call sites.
# Test-only fixture uses target poses that must be reached by real AST
# preactivation movement in any future native trial. Never force a pawn.
from pathlib import Path
import subprocess,sys,json
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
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
p=base/"GP020Terrain/J3AttachedFixture32.h"
require(p,"a30e8e4ade47f1566acb51a27e7faef7842e7e3c")
s=p.read_text(encoding="utf-8")
def once(a,b):
    global s
    if s.count(a)!=1:raise SystemExit("CP108 anchor "+a)
    s=s.replace(a,b)
once("floorBottom=2,floorThickness=1,overhead=60;","floorBottom=2,floorThickness=1,overhead=48;")
p.write_bytes(s.encode("utf-8"))
runtime=base/"GP020D32/Runtime32.inl"
require(runtime,"c5feefd0fae52390ab2f4f8e75995d497b2fbcbe")
v=runtime.read_text(encoding="utf-8")
if v.count("AttachedFixtureSpec Spec;")!=3 or "Spec.overhead" in v:
    raise SystemExit("native fixture call sites changed")
# Preserve exact generated fixture.h; only use sibling portable harness.
out=Path(sys.argv[1])/"generated"
s=(out/"fixture.h").read_text(encoding="utf-8")
once("bool hold=false)","bool hold=false,uint16_t overhead=48,float hostX=-390.f,float clientX=-890.f)")
once("for(int row:{2,60})","for(int row:{2,int(overhead)})")
once("Participant{256,1,k(1),30,80,80}","Participant{256,1,k(1),30,86,80}")
once("Participant{257,1,k(2),30,80,80}","Participant{257,1,k(2),30,86,80}")
once("w.capsule(k(1),{0,160},30,80,80)","w.capsule(k(1),{hostX,126},30,86,80)")
once("w.capsule(k(2),{400,160},30,80,80)","w.capsule(k(2),{clientX,126},30,86,80)")
(out/"physical_fixture.h").write_bytes(s.encode("utf-8"))
final=[]
for row in rows:
    x=dict(row);x["blob"]=git("hash-object",Path(x["path"]));final.append(x)
before={x["path"]:x for x in rows}
delta={x["path"] for x in final if x!=before.get(x["path"])}
if delta!={p.as_posix()}:raise SystemExit(f"CP108 delta {delta}")
expected={x["path"] for x in final if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
added={x["path"] for x in final if x["cp69Preimage"]=="ABSENT"}
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!=added:raise SystemExit(f"unexpected plugin changes {tracked^expected} {untracked^added}")
for row in final:print("CP108_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP108_MANIFEST_READY files=83 delta=1 unchanged_vs_R07=82 native_default_sites=3")
