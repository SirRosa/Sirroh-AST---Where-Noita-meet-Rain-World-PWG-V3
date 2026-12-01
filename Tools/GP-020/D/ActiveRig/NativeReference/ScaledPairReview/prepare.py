"""Temporary review overlay only, exact D8 World source. No production import."""
import argparse,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"D8Review"))
from stage import run,blob,req
def main():
    p=argparse.ArgumentParser();p.add_argument("d8",type=Path);a=p.parse_args()
    root=a.d8.resolve();req(root.name=="rig-scaled-review","isolated checkout")
    req(run(root,"rev-parse","HEAD").decode().strip()=="e1030ff233f0639d13508ba764b40fe6640cab35","exact D8 pin")
    req(run(root,"status","--porcelain")==b"","clean checkout")
    target=root/"Tools/GP-020/D/J3RigOccupationReview"
    w=root/"Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/World32.h"
    data=w.read_bytes();req(blob(data)=="6357906eb5ac634d08b7764085a23b58b12c7d56","exact World preimage")
    s=data.decode()
    def rep(old,new):
        nonlocal s
        req(s.count(old)==1,"one exact World preimage "+old[:100]);s=s.replace(old,new)
    rep("#include <array>","#include <array>\n#include \"ReviewFixedPairTable.h\"")
    rep("    std::vector<Intent> intents;\n    struct Entry{","""    std::vector<Intent> intents;
    // Fixed-roster review-only context owned by this World. Never changes
    // inside one history; all real topology/lifecycle mutation excluded.
    using ReviewTable=ReviewFixedPairTable<Key>;
    std::unique_ptr<ReviewTable> reviewPolicy_;
    std::vector<Key> reviewCustom_;
    std::vector<ReviewTable::Bound> reviewBindings()const{
        std::vector<ReviewTable::Bound> out;
        for(auto& r:records){
            if(B2_IS_NULL(r.body)||!b2Shape_IsValid(r.shape)||b2Shape_IsSensor(r.shape)||
               b2Body_GetShapeCount(r.body)!=1||!bindingValid(r.key))return {};
            out.push_back({r.key,r.shape,b2Shape_GetFilter(r.shape),
                std::find(reviewCustom_.begin(),reviewCustom_.end(),r.key)!=reviewCustom_.end()});
        }
        return out;
    }
    struct Entry{""")
    rep("bool createCircle(Key k,XZ p,float radiusCm,float mass,float gravity=1,XZ velocity={}){",
        "bool createCircle(Key k,XZ p,float radiusCm,float mass,float gravity=1,XZ velocity={},bool custom=false){")
    rep("auto sh=b2CreateCircleShape(b,&s,&c);add({k,b,sh});return true;",
        "s.enableCustomFiltering=custom;auto sh=b2CreateCircleShape(b,&s,&c);add({k,b,sh});return true;")
    rep("public:\n    bool circle(Key k,XZ p,float radiusCm,float mass,float gravity=1){",
        """public:
    bool reviewCircle(Key k,XZ p,float radiusCm,float mass){
        if(frame||!history.empty()||reviewPolicy_||!createCircle(k,p,radiusCm,mass,1,{},true))return false;
        reviewCustom_.push_back(k);return true;
    }
    bool installReviewPolicy(const ReviewPairInput<Key>& input){
        if(frame||!history.empty()||reviewPolicy_||poisoned)return false;
        auto policy=ReviewTable::build(input,reviewBindings());if(!policy)return false;
        reviewPolicy_=std::move(policy);
        b2World_SetCustomFilterCallback(w,&ReviewTable::callback,reviewPolicy_.get());return true;
    }
    uint64_t reviewPolicyFingerprint()const{return reviewPolicy_?reviewPolicy_->reviewFingerprint():0;}
    bool reviewPolicyHealthy()const{return reviewPolicy_&&!reviewPolicy_->faulted()&&reviewPolicy_->matches(reviewBindings());}
    bool circle(Key k,XZ p,float radiusCm,float mass,float gravity=1){""")
    rep("        if(poisoned||next!=frame+1||commands.size()>64)return false;",
        """        if(poisoned||next!=frame+1||commands.size()>64)return false;
        if(!reviewCustom_.empty()&&!reviewPolicyHealthy())return false;
        if(reviewPolicy_&&std::any_of(commands.begin(),commands.end(),[](auto& c){
            return c.type!=Command::Drive&&c.type!=Command::Jump;}))return false;""")
    rep("b2World_Step(w,(1.f/60)/refresh,4/refresh);collect();",
        """b2World_Step(w,(1.f/60)/refresh,4/refresh);
            if(reviewPolicy_&&reviewPolicy_->faulted()){poisoned=true;return false;}
            collect();""")
    rep("        try{rebind();}catch(...){poisoned=true;return false;}",
        """        try{rebind();}catch(...){poisoned=true;return false;}
        if(reviewPolicy_&&!reviewPolicyHealthy()){poisoned=true;return false;}""")
    # Block ordinary direct structural routes in this fixed-roster fixture;
    # not a replacement for CP73 or the actual structural successor owner.
    for old in ("if(poisoned||at!=frame||keys.empty()||keys.size()>=intents.size())return false;",):
        rep(old,old.replace("if(poisoned","if(reviewPolicy_||poisoned"))
    w.write_bytes(s.encode());print("SCALED_PAIR_REVIEW_WORLD",blob(s.encode()),flush=True)
    for name in ("ReviewFixedPairTable.h","scaled_review.cpp"):
        path=target/name;req(not path.exists(),"new path");path.write_bytes((HERE/name).read_bytes())
    with (target/"CMakeLists.txt").open("a",encoding="utf-8") as out:
        out.write('\nadd_executable(rig_scaled_pair scaled_review.cpp)\n'
                  'target_include_directories(rig_scaled_pair PRIVATE "${PHYS}/GP020D32" "${CMAKE_CURRENT_SOURCE_DIR}")\n'
                  'target_link_libraries(rig_scaled_pair PRIVATE Threads::Threads box2d::box2d)\n'
                  'if(MSVC)\n target_compile_options(rig_scaled_pair PRIVATE /fp:strict)\nelse()\n target_compile_options(rig_scaled_pair PRIVATE -ffp-contract=off)\nendif()\n'
                  'add_test(NAME rig_scaled_pair COMMAND rig_scaled_pair)\n')
if __name__=="__main__":main()
