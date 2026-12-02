# CP106: exact conditional successor of CP105, not part of R07.
# Fixed attached epoch only, no client, native clock, solver or wire changes.
from pathlib import Path
import subprocess,sys,json
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain")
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
p=base/"JointRuntime32.h";require(p,"f35389917f0cabad49ab6493d50c3a795cf2e559")
s=p.read_text(encoding="utf-8")
def rep(a,b):
    global s
    if s.count(a)!=1:raise SystemExit(f"CP106 anchor mismatch {a[:100]} count={s.count(a)}")
    s=s.replace(a,b)
rep("    std::shared_ptr<const j3::AttachedAdmission> attachedProfile_;",
    """    std::shared_ptr<const j3::AttachedAdmission> attachedProfile_;
    // Immutable proof installed only when the fixed attached owner finalizes.
    // This is a derivative of the existing bound lease, not dynamic state
    // or an alternate authority. No lazy cache writes in receipt capture.
    std::shared_ptr<const j3::GeometryClosure> attachedGeometry_;""")
rep("    void fail() noexcept{\n","    void fail() noexcept{\n        attachedGeometry_.reset();\n")
rep("        if(result.committed){\n","        if(result.committed){\n            attachedGeometry_.reset();\n")
rep("          const j3::AttachedAdmission& admitted,const j3::Roster& roster)const{",
    """          const j3::AttachedAdmission& admitted,const j3::Roster& roster,
          const std::shared_ptr<const j3::GeometryClosure>& geometry)const{""")
rep("        if(!active||support(admitted.feature,active)!=admitted.binding.anchorFeature)return {};",
    """        if(!active||!geometry||geometry->bound()!=active->bound||
           support(admitted.feature,active)!=admitted.binding.anchorFeature)return {};""")
rep("        const auto geometry=j3::GeometryClosure::deriveVerified(active->bound);\n        if(!geometry||!admitted.descriptor(*p,roster,player)||!admitted.geometry(*p,*geometry)||",
    """        if(bundle()!=active||!admitted.descriptor(*p,roster,player)||!admitted.geometry(*p,*geometry)||""")
rep("        if(!checkedAttached(std::move(base),player,*p.contract,roster))return false;",
    """        // Full derivation once from the actual committed immutable lease.
        // Never install a proof on a failed or partial admission.
        const auto geometry=j3::GeometryClosure::deriveVerified(active->bound);
        if(!checkedAttached(std::move(base),player,*p.contract,roster,geometry))return false;""")
rep("            attachedProfile_=p.contract;clock_->session.rigOccupation_->pendingAttached=false;",
    """            attachedProfile_=p.contract;attachedGeometry_=geometry;
            clock_->session.rigOccupation_->pendingAttached=false;""")
rep("        return checkedAttached(std::move(registry),player,*attachedProfile_,roster);",
    "        return checkedAttached(std::move(registry),player,*attachedProfile_,roster,attachedGeometry_);")
p.write_bytes(s.encode("utf-8"))
require(p,"90970fc49e4b48abd560973457b1142321599d62")
require(base/"J3ReplicaUE.h","aaf06c5b1c772093b3f81dd7b658506e9064d056")
final=[]
for row in rows:
    x=dict(row);x["blob"]=git("hash-object",Path(x["path"]));final.append(x)
before={x["path"]:x for x in rows}
delta={x["path"] for x in final if x!=before.get(x["path"])}
if delta!={p.as_posix()}:raise SystemExit(f"CP106 delta {delta}")
expected={x["path"] for x in final if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
added={x["path"] for x in final if x["cp69Preimage"]=="ABSENT"}
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!=added:raise SystemExit(f"unexpected plugin changes {tracked^expected} {untracked^added}")
for row in final:print("CP106_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP106_MANIFEST_READY files=83 delta=1 unchanged_vs_R07=82")
