# CP93 disposable exact R03 overlay plus contiguous semantic successor guard.
from pathlib import Path
import json,subprocess,sys
tools=Path("Tools/GP-020/D")
docs=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def require(p,expected):
    got=git("hash-object",p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
p=tools/"J3CanonicalKeyReview/prepare.py"
require(p,"33772f81ccdd139a7880cfa17e125560d8142b62")
subprocess.check_call([sys.executable,str(p),*sys.argv[1:]])
m=json.loads((docs/"J3-D8-CP88-NPCompactNativeManifest.json").read_text(encoding="utf-8"))
p=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3ClientDomain32.h")
require(p,"93e4d41b9242f07f21c6a206d9012855f46fd866")
s=p.read_text(encoding="utf-8")
def rep(a,b):
    global s
    if s.count(a)!=1:raise SystemExit(f"anchor mismatch {a[:100]}")
    s=s.replace(a,b)
rep("    std::vector<topology::Segment> runs_;","    std::vector<topology::Segment> runs_;\n    std::vector<j::FeatureKey> features_;")
rep("                for(const auto& r:geometry.value->runs){","                for(size_t i=0;i<geometry.value->runs.size();++i){\n                    const auto& r=geometry.value->runs[i];const auto& d=contour->runs[i];")
rep("                    out->runs_.push_back(s);","                    j::FeatureKey feature{id.request.fieldEpoch,key,contour->dependencies,d.a,d.direction,id.origin.revision};\n                    if(std::find(out->features_.begin(),out->features_.end(),feature)!=out->features_.end())return {};\n                    out->features_.push_back(std::move(feature));out->runs_.push_back(s);")
rep("    const j::BoundLease& bound()const noexcept","    // Contiguous canonical field successor only. Matching geometry alone\n    // cannot authorize reuse of a semantic feature invalidated by its halo.\n    // Both closures come from independently verified canonical field leases.\n    bool matchesSuccessor(const GeometryClosure& old,const wire::Packet& next,const wire::Packet& prior)const{\n        try{\n            const auto& a=old.bound_->id.content;const auto& b=bound_->id.content;\n            if(a.nextTx==UINT64_MAX||a.geometryRevision==UINT64_MAX||\n               b.baseTx!=a.nextTx||b.nextTx!=a.nextTx+1||b.geometryRevision!=a.geometryRevision+1||\n               b.job<=a.job||b.request.world!=a.request.world||b.request.fieldEpoch!=a.request.fieldEpoch||\n               b.request.domainEpoch!=a.request.domainEpoch||!(a.origin==b.origin)||\n               next.seed.high<prior.seed.high||!matches(next)||!old.matches(prior)||\n               features_.size()!=runs_.size()||old.features_.size()!=old.runs_.size())return false;\n            auto keys=[](const GeometryClosure& closure,const wire::Packet& packet)->std::optional<std::vector<Key>>{\n                std::vector<Key> out;out.reserve(closure.runs_.size());\n                for(const auto& run:closure.runs_){\n                    const topology::Segment* found=nullptr;\n                    for(const auto& s:packet.seed.segments)if(sameShape(run,s)){\n                        if(found)return {};found=&s;\n                    }\n                    if(!found)return {};out.push_back(found->key);\n                }\n                return out;\n            };\n            auto previous=keys(old,prior),current=keys(*this,next);\n            if(!previous||!current)return false;\n            for(size_t i=0;i<features_.size();++i){\n                auto at=std::find(old.features_.begin(),old.features_.end(),features_[i]);\n                if(at==old.features_.end()){if((*current)[i].id<=prior.seed.high)return false;continue;}\n                const auto n=size_t(at-old.features_.begin());\n                if(!sameShape(runs_[i],old.runs_[n])||(*current)[i]!=(*previous)[n])return false;\n            }\n            return true;\n        }catch(...){return false;}\n    }\n"+"    const j::BoundLease& bound()const noexcept")
rep("            if(gap&&kind!=FieldInstall::Snapshot)return {};","            if(gap&&kind!=FieldInstall::Snapshot)return {};\n            if(old&&!gap&&(!geometry_||!target->matchesSuccessor(*geometry_,*p,*old)))return {};")
rep("            if(gap&&installed.kind!=FieldInstall::Snapshot)return Receive::NeedSnapshot;","            if(gap&&installed.kind!=FieldInstall::Snapshot)return Receive::NeedSnapshot;\n            if(old&&change&&!gap&&(!geometry_||!installed.closure->matchesSuccessor(*geometry_,*p,*old))){blocked_=true;return Receive::Rejected;}")
p.write_bytes(s.encode("utf-8"))
rows=[]
for row in m["files"]:
    x=dict(row);x["blob"]=git("hash-object",Path(x["path"]));rows.append(x)
before={x["path"]:x for x in m["files"]}
delta={x["path"] for x in rows if x!=before.get(x["path"])}
if len(rows)!=83 or delta!={p.as_posix()}:raise SystemExit(f"CP93 delta {delta}")
expected={x["path"] for x in rows if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
added={x["path"] for x in rows if x["cp69Preimage"]=="ABSENT"}
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!=added:raise SystemExit(f"unexpected plugin changes {tracked^expected} {untracked^added}")
for row in rows:print("CP93_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP93_MANIFEST_READY files=83 delta=1 unchanged_vs_R03=82")
