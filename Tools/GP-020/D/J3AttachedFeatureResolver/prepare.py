"""CP114: independent R07-only FeatureKey overlay. Never apply to live UE.
CP113 diagnostic package is not an input and is not modified.
"""
from pathlib import Path
import ast,hashlib,json,subprocess,sys
D=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
T=Path("Tools/GP-020/D")
B=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain")
R07=D/"J3-D9-CP105-InitialFieldPackRepairManifest.json"
R07_SHA="7a5af847762faad77d2b5ac12fb2bda79322c840"
GEN=T/"J3InitialFieldPackRepair/manifest.py"
CP112=T/"J3ClientFeatureResolver/prepare.py"
PINS={"J3ClientDomain32.h":"93e4d41b9242f07f21c6a206d9012855f46fd866",
      "J3ReplicaDomain32.h":"235c479cc81ed8db9c522b378ba8f0b33edd1f75",
      "J3ReplicaUE.h":"aaf06c5b1c772093b3f81dd7b658506e9064d056"}
def blob(b):return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
def require(ok,why):
    if not ok:raise SystemExit(why)
def pinned(p,sha):
    require(blob(p.read_bytes())==sha,"pin mismatch "+str(p))
def git(*a):return subprocess.check_output(["git",*a],text=True).strip()
def insert(s,old,new):
    require(s.count(old)==1,"nonunique anchor "+old[:100])
    return s.replace(old,new,1)
def accepted_edits():
    # Read literal reviewed patch data, never execute a second transformer.
    pinned(CP112,"dc546a7edb96b3479c15b8e941705f93fa26c67a")
    tree=ast.parse(CP112.read_text(encoding="utf-8"))
    calls=[x for x in ast.walk(tree) if isinstance(x,ast.Call) and isinstance(x.func,ast.Name) and x.func.id=="patch"]
    result={ast.literal_eval(x.args[0]):ast.literal_eval(x.args[2]) for x in calls}
    require(set(result)==set(PINS),"CP112 patch shape")
    return result
def edits_for(accepted):
    original=accepted["J3ClientDomain32.h"]
    old,new=next((a,b) for a,b in original if a.startswith("    const j::BoundLease& bound()"))
    # R07 already has the canonical feature list and anchorMatches. Preserve
    # both, use an aligned immutable descriptor list and existing shape list.
    old_block="""        const ExactRun* selected=nullptr;
        for(const auto& run:runs_)if(run.feature==feature){
            if(selected||!sameRun(run.descriptor,descriptor))return {};
            selected=&run;
        }
        if(!selected)return {};"""
    new_block="""        if(features_.size()!=runs_.size()||descriptors_.size()!=runs_.size())return {};
        const auto it=std::find(features_.begin(),features_.end(),feature);
        if(it==features_.end()||std::count(features_.begin(),features_.end(),feature)!=1)return {};
        const auto index=size_t(it-features_.begin());
        if(!sameRun(descriptors_[index],descriptor))return {};
        const auto& selected=runs_[index];"""
    new=insert(new,old_block,new_block)
    new=insert(new,"sameShape(s,selected->shape)","sameShape(s,selected)")
    return {
        "J3ClientDomain32.h":[
            ("    std::vector<j::FeatureKey> features_;","    std::vector<j::FeatureKey> features_;\n    std::vector<f::Run> descriptors_;"),
            ("                    out->features_.push_back({id.request.fieldEpoch,key,manifest.halo,d.a,d.direction,id.origin.revision});",
             "                    out->features_.push_back({id.request.fieldEpoch,key,manifest.halo,d.a,d.direction,id.origin.revision});\n                    out->descriptors_.push_back(d);"),
            ("               !digest::validateContent(c))return {};","               out->features_.size()!=out->runs_.size()||out->descriptors_.size()!=out->runs_.size()||\n               !digest::validateContent(c))return {};"),
            (old,new),
            next((a,b) for a,b in original if a.startswith("    ContactView ground("))],
        "J3ReplicaDomain32.h":accepted["J3ReplicaDomain32.h"],
        "J3ReplicaUE.h":accepted["J3ReplicaUE.h"]}
def main():
    require(len(sys.argv)==5,"build-dir H-input RIG-input C-input")
    out,h,rig,c=map(Path,sys.argv[1:])
    require(not Path("AST_V1_18.uproject").exists(),"disposable checkout only")
    for p,sha in ((R07,R07_SHA),(GEN,"320a8518ec95fd7038f51b274627dd687dc58500")):pinned(p,sha)
    for p,rev in ((h,"4c97c3803a58c22d900bfd9595b89739485518c3"),(rig,"29082839da672ab011b15d704e56eaeb4b4a712b"),(c,"925b4488ee82018fa5710d2141daaf2375f34009")):
        require(git("-C",str(p),"rev-parse","HEAD")==rev,"external input commit mismatch")
    report=c/"Docs/Stages/GP-030/Tasks/GP-030-C/ResolverReviewReport.md"
    manifest=c/"Docs/Stages/GP-030/Tasks/GP-030-C/ResolverReviewManifest.json"
    review=c/"Tools/GP-030/ResolverReview/Review.cpp"
    for p,sha in ((report,"ded13fa85a354411947044216f5ba48e106be4d5"),(manifest,"872479cc3449f579402b1d514cf24c2ff863ed86"),(review,"a8431c2ac4bbaa7f7b66d1648868bbd9f6d7a7ce")):pinned(p,sha)
    # Copy the independent C oracle functions verbatim, not its old campaign.
    s=review.read_text(encoding="utf-8")
    a=s.index("static bool pointEq(");b=s.index("static void allRuns(")
    oracle=s[a:b]
    require(a<b and oracle.count("static std::optional<Key> oracle(")==1,"C oracle anchor")
    subprocess.check_call([sys.executable,str(GEN),str(out),str(h/"Tools/GP-020/D/HybridPendulum"),str(rig)])
    rows=json.loads(R07.read_text(encoding="utf-8"))["files"]
    require(len(rows)==83 and len({x["path"] for x in rows})==83,"R07 row count")
    for row in rows:pinned(Path(row["path"]),row["blob"])
    edits=edits_for(accepted_edits())
    for name,pin in PINS.items():
        p=B/name;pinned(p,pin)
        raw=p.read_bytes();s=raw.decode("utf-8")
        for a,b in edits[name]:s=insert(s,a,b)
        restored=s
        for a,b in reversed(edits[name]):restored=insert(restored,b,a)
        require(restored.encode("utf-8")==raw,"nonreversible source delta")
        p.write_bytes(s.encode("utf-8"))
        print("CP114_DELTA",name,pin,blob(p.read_bytes()))
    (out/"generated"/"CP114IndependentOracle.h").write_bytes(("// Exact C DEC-021 oracle functions, test only.\n"+oracle).encode("utf-8"))
    final=[{**row,"r07Blob":row["blob"],"blob":blob(Path(row["path"]).read_bytes())} for row in rows]
    require({x["path"] for x in final if x["blob"]!=x["r07Blob"]}=={(B/name).as_posix() for name in PINS},"unexpected R07 delta")
    expected={x["path"] for x in final if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
    added={x["path"] for x in final if x["cp69Preimage"]=="ABSENT"}
    require(set(git("diff","--name-only","--","Plugins").splitlines())==expected and set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())==added,"unexpected generated plugin files")
    for row in final:print("CP114_ROW "+json.dumps(row,sort_keys=True,separators=(",",":")))
    (out/"CP114-generated-manifest.json").write_bytes((json.dumps(final,indent=2,sort_keys=True)+"\n").encode())
    print("CP114_MANIFEST_READY files=83 delta=3 unchanged_vs_R07=80")
if __name__=="__main__":main()
