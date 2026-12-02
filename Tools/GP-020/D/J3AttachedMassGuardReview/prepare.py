# CP90: compose the accepted CP84 guard with exact CP88 R03 source.
# Disposable CI overlay only. Does not replace or cancel immutable R03.
from pathlib import Path
import json,subprocess,sys
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
docs=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def require(p,expected):
    got=git("hash-object",p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
prior=docs/"J3-D8-CP88-NPCompactNativeManifest.json"
require(prior,"69ee200af889e3c6ce5760c60b182474747c1e30")
m=json.loads(prior.read_text(encoding="utf-8"))
require(tools/"J3AttachedNPCompactNative/manifest.py","20287e2ae00c6e4402ccb7855f975276f409296a")
# Verify exact source of the strict guard; never deploy its baseline macro.
guardSource=tools/"J3RepresentableMassReview/prepare.py"
require(guardSource,"36958465a14baad53391259f31f3d82c74a038cb")
guard=guardSource.read_text(encoding="utf-8").split("#if !defined(PWG_CP84_BASELINE_OBSERVATION_ONLY)\n")[1].split("\n#endif")[0]
if "PWG_CP84" in guard or not guard.startswith("        // The current receipt"):
    raise SystemExit("strict guard extraction mismatch")
subprocess.check_call([sys.executable,str(tools/"J3AttachedNPCompactNative/manifest.py"),*sys.argv[1:]])
for row in m["files"]:require(Path(row["path"]),row["blob"])
p=base/"GP020Topology/AuthorityReceipt32.h"
require(p,"785da5bab96ac65920ea98670a5d743ab73a52d7")
s=p.read_text(encoding="utf-8")
old="        return b;\n    }\npublic:\n    // Called after the completed common tick"
if s.count(old)!=1:raise SystemExit("body receipt anchor")
s=s.replace(old,guard+"\n"+old)
if "PWG_CP84_BASELINE_OBSERVATION_ONLY" in s:raise SystemExit("baseline bypass forbidden")
p.write_bytes(s.encode("utf-8"))
rows=[]
for row in m["files"]:
    x=dict(row);x["blob"]=git("hash-object",Path(x["path"]));rows.append(x)
before={x["path"]:x for x in m["files"]}
delta={x["path"] for x in rows if x!=before.get(x["path"])}
if len(rows)!=83 or delta!={p.as_posix()}:raise SystemExit(f"unexpected CP90 delta {delta}")
expected={x["path"] for x in rows if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
added={x["path"] for x in rows if x["cp69Preimage"]=="ABSENT"}
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!=added:raise SystemExit(f"unexpected plugin changes {tracked^expected} {untracked^added}")
for row in rows:print("CP90_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP90_MANIFEST_READY files=83 delta=1 unchanged_vs_R03=82 no_baseline_bypass=1")
