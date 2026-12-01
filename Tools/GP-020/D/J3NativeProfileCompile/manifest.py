# CP79: CP77/78 exact native profile/startup build-only candidate.
# Run in a disposable checkout only, never on live project/production.
from pathlib import Path
import json,subprocess,sys
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def hashfile(p):return git("hash-object",p)
def require(p,expected):
    got=hashfile(p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
def replace(s,a,b):
    if s.count(a)!=1:raise SystemExit(f"anchor mismatch {a}")
    return s.replace(a,b)
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
tools=Path("Tools/GP-020/D")
docs=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
out=Path(sys.argv[1]);h=Path(sys.argv[2]);rig=Path(sys.argv[3])
manifest=docs/"J3-D7-Checkpoint69-SourceOverlayManifest.json"
require(manifest,"3d9b96b0b7d436cf2e81f18deca3ec69ea0b6e59")
m=json.loads(manifest.read_text(encoding="utf-8"))
if len(m["files"])!=72:raise SystemExit("base count")
for f in m["files"]:require(Path(f["path"]),f["blob"])
require(tools/"J3AttachedStartupReview/prepare.py","b7d21bc258c71c504166a0e393a8d031d1da7162")
require(tools/"J3NativeProfileReview/FixedProfile32.h","e38d878f2c872e3b720052c91d1ea33bfaa90636")
subprocess.check_call([sys.executable,str(tools/"J3AttachedStartupReview/prepare.py"),str(out),str(h),str(rig)])
# Exactly H2 four additions already compiled by B013, unchanged except
# B013's already verified include relocation. H2 components remain inert.
targets=[
 ("HybridPendulum.h","19bb95d49fcb642a33d6cae0d02aa64403e39210",True),
 ("NativeCandidate/Presentation32.h","fe742043f0c6d0b3c0f07b372e44e6ddb7f792a5",False),
 ("NativeCandidate/GP020HybridPendulumPresentation.h","3a060d3b7d933ca34b4553423c9b9316449c117e",False),
 ("NativeCandidate/GP020HybridPendulumPresentation.cpp","da51637fcb89374fe2bc7339e963951eec098c60",False)]
adds=[]
for rel,sha,transform in targets:
    src=h/rel;require(src,sha);target=base/"GP020HybridPendulum"/src.name
    if target.exists():raise SystemExit("target exists "+str(target))
    target.parent.mkdir(parents=True,exist_ok=True)
    data=src.read_bytes()
    if transform:data=replace(data.decode("utf-8"),'#include "JointedSeed32.h"','#include "../GP020Topology/JointedSeed32.h"').encode("utf-8")
    target.write_bytes(data);adds.append(target)
# Extend the already compiled CP70 probe only by include coverage. The
# existing explicit template instantiations and no-entry-point policy stay.
probe=tools/"J3NativeCompile/NativeCompile.cpp"
require(probe,"6e27c196a2477c8c149c90ea206a79973894c091")
s=probe.read_text(encoding="utf-8")
s=replace(s,'#include "Physics2D/GP020Terrain/J3ClientJoinReplica32.h"', '''#include "Physics2D/GP020Terrain/J3ClientJoinReplica32.h"
#include "Physics2D/GP020P3/RigBoundary32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#if !defined(PWG_D8_PORTABLE_COMPILE_ONLY)
#include "Physics2D/GP020Terrain/J3AuthorityUE.h"
#include "Physics2D/GP020Terrain/J3ReplicaUE.h"
#include "Physics2D/GP020HybridPendulum/GP020HybridPendulumPresentation.h"
#endif''')
p=base/"GP020Terrain/J3D8ComposedCompileProbe.cpp"
if p.exists():raise SystemExit("probe already exists")
p.write_bytes(s.encode("utf-8"));adds.append(p)
p=base/"GP020P3/ActiveRig32.h"
if not p.exists():raise SystemExit("active rig header missing")
adds.append(p)
p=base/"GP020Terrain/J3FixedProfile32.h"
if not p.exists():raise SystemExit("fixed profile header missing")
adds.append(p)
# Explicit approved transform target set. No blanket plugin copy.
changed={
 "GP020D32/Session32.h","GP020D32/Coordinator32.h",
 "GP020P3/RigPlan32.h","GP020P3/RigBoundary32.h",
 "GP020Topology/AuthorityReceipt32.h","GP020Topology/JointedSeed32.h",
 "GP020Wire/TopologyWire32.h","GP020Terrain/J3PeerBinding32.h",
 "GP020Terrain/J3NativeJoinOwner32.h","GP020Terrain/J3Membership32.h",
 "GP020Terrain/J3JoinAdmission32.h","GP020Terrain/JointRuntime32.h",
 "GP020Terrain/TerrainBoundary32.h","GP020Terrain/JointBoundary32.h",
 "GP020Terrain/J3ClientDomain32.h","GP020Terrain/J3ReplicaDomain32.h",
 "GP020Terrain/J3ExactReceipt32.h","GP020Terrain/J3CutoverReceipt32.h",
 "GP020Terrain/J3ReplicaUE.h","GP020Terrain/J3AuthorityUE.h","GP020D32/Runtime32.inl",
 "PWGv3PlanarMode.cpp","PWGv3DynamicPlayground.cpp"}
expected={str((base/rel).as_posix()) for rel in changed}
seen=set();rows=[]
for f in m["files"]:
    p=Path(f["path"]);now=hashfile(p);old=f["blob"]
    if now!=old:seen.add(p.as_posix())
    rows.append({"path":p.as_posix(),"baselineGitBlob":f["baselineGitBlob"],"cp69Preimage":old,"blob":now})
if seen!=expected:raise SystemExit(f"changed set mismatch extra={seen-expected} missing={expected-seen}")
for p in adds:rows.append({"path":p.as_posix(),"baselineGitBlob":"ABSENT","cp69Preimage":"ABSENT","blob":hashfile(p)})
if len(rows)!=79 or len({r["path"] for r in rows})!=79:raise SystemExit("union mismatch")
# Verify no additional tracked or untracked plugin files in the worktree.
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!={p.as_posix() for p in adds}:
    raise SystemExit(f"unexpected plugin changes tracked={tracked^expected} untracked={untracked^{p.as_posix() for p in adds}}")
rows.sort(key=lambda r:r["path"])
for row in rows:print("CP79_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP79_MANIFEST_READY files=79 replaced=23 added=7 unchanged=49")
