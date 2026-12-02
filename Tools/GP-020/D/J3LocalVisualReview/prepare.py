# CP91 isolated visual-only API review; never stage in the live project.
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
prior=docs/"J3-D9-CP90-MassGuardManifest.json"
require(prior,"5d0b80b628739a769e2f553e4f38d9f82278abfa")
m=json.loads(prior.read_text(encoding="utf-8"))
require(tools/"J3AttachedMassGuardReview/prepare.py","9365c9496698c8c41365ebfbc5a66a59b8419b1f")
subprocess.check_call([sys.executable,str(tools/"J3AttachedMassGuardReview/prepare.py"),*sys.argv[1:]])
for row in m["files"]:require(Path(row["path"]),row["blob"])
p=base/"GP020Terrain/J3ReplicaDomain32.h"
require(p,"235c479cc81ed8db9c522b378ba8f0b33edd1f75")
s=p.read_text(encoding="utf-8")
def rep(a,b):
    global s
    if s.count(a)!=1:raise SystemExit(f"anchor {a[:80]}")
    s=s.replace(a,b)
rep("namespace d32::terrain::j3 {\n","namespace d32::terrain::j3 {\n"+"// Only positions and angle for visual presentation. No wire/physics type\n// conversion, velocity/force or permission to act on a predicted receipt.\nstruct LocalVisualPose {Key key{};XZ position{};float angle=0;};\nstruct LocalVisualSample {\n    uint64_t epoch=0,frame=0,confirmedFrame=0,revision=0,geometryRevision=0,origin=0;\n    uint64_t group=0,generation=0,recipient=0;\n    int64_t nativeOutput=-1;\n    LocalVisualPose rod,payload;\n};\n")
rep("    bool advance(const Input& input,const Roster& roster)","    // Visual-only sample from the existing retained client world. This is\n    // deliberately not a Seed, Packet or authority receipt and cannot open\n    // admission, advance, restore or apply physical/gameplay state. Caller\n    // must supply independently observed completed native output frame, not\n    // infer it from this API; do not cache across correction/rollback/close.\n    std::optional<LocalVisualSample> localVisual(const Roster& roster,uint64_t expectedCommon,int64_t expectedNative){\n        try{\n            if(!interactive()||!requireNP_||active_->profile()!=wire::Profile::Attached||\n               !expectedCommon||expectedNative<0||!closure_)return {};\n            const auto* confirmed=active_->authority();\n            const auto* current=gameplay(roster);\n            if(!confirmed||!current||!confirmed->assembly||\n               !active_->admits(*confirmed,roster,*closure_))return {};\n            const auto& a=confirmed->seed;const auto& s=*current;\n            if(s.frame!=expectedCommon||s.frame<a.frame||\n               s.frame-a.frame>ClientDomain::maxLead()||\n               s.nativeOrigin<0||s.frame>=uint64_t(std::numeric_limits<int32_t>::max())||\n               uint64_t(s.nativeOrigin)>uint64_t(std::numeric_limits<int32_t>::max())-s.frame||\n               s.nativeOrigin+int64_t(s.frame)-1!=expectedNative||\n               s.epoch!=a.epoch||s.revision!=a.revision||s.geometryRevision!=a.geometryRevision||\n               s.originId!=a.originId||s.nativeOrigin!=a.nativeOrigin||s.ownPlayer!=recipient_||\n               s.high!=a.high||s.groups.size()!=1||a.groups.size()!=1||!topology::valid(s))return {};\n            const auto& g=s.groups.front();const auto& admitted=a.groups.front();\n            if(g.kind!=topology::Assembly::HybridPendulum||g.id!=admitted.id||g.kind!=admitted.kind||\n               g.bodies!=admitted.bodies||g.joints!=admitted.joints)return {};\n            auto pose=[&](Key key)->std::optional<LocalVisualPose>{\n                const auto p=std::find_if(s.bodies.begin(),s.bodies.end(),[&](const auto& x){return x.key==key;});\n                if(p==s.bodies.end()||!topology::motion(p->pose))return {};\n                return LocalVisualPose{key,p->pose.p,p->pose.angle};\n            };\n            auto rod=pose(g.bodies[1]),payload=pose(g.bodies[2]);\n            if(!rod||!payload)return {};\n            return LocalVisualSample{s.epoch,s.frame,a.frame,s.revision,s.geometryRevision,s.originId,\n                g.id,confirmed->assembly->generation,recipient_,expectedNative,*rod,*payload};\n        }catch(...){return {};}\n    }\n"+"    bool advance(const Input& input,const Roster& roster)")
p.write_bytes(s.encode("utf-8"))
rows=[]
for row in m["files"]:
    x=dict(row);x["blob"]=git("hash-object",Path(x["path"]));rows.append(x)
before={x["path"]:x for x in m["files"]}
delta={x["path"] for x in rows if x!=before.get(x["path"])}
if len(rows)!=83 or delta!={p.as_posix()}:raise SystemExit(f"CP91 delta {delta}")
expected={x["path"] for x in rows if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
added={x["path"] for x in rows if x["cp69Preimage"]=="ABSENT"}
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!=added:raise SystemExit(f"unexpected plugin changes {tracked^expected} {untracked^added}")
for row in rows:print("CP91_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP91_MANIFEST_READY files=83 delta=1 unchanged_vs_CP90=82")
