#include "fixture.h"
#include "AnchorPlan32.h"
namespace h3=c::h3review;
static void scenario(int kind){
    // Ordinary field-only owner, no H admission or activation. Actual
    // canonical A worker produces the immutable successor; never commit it.
    Fixture x;check("actual ordinary field with overhead committed",x.init());
    auto old=x.runtime->bundle();auto root=old->bound->finalRoot;
    c::AttachedFixtureSpec spec;
    auto authored=c::authoredAttachedFixture(old->bound->source,spec,roster);
    check("actual authored mount resolves independently",bool(authored));
    auto it=std::find_if(old->features.begin(),old->features.end(),[&](const auto& f){return f.feature==authored->unbound.feature;});
    check("actual canonical feature and current native key",it!=old->features.end()&&x.runtime->support(it->feature,old)==it->key);
    const auto oldFeature=*it;const auto point=authored->unbound.surface;
    j::Request req;req.key={17,1,9,1};req.authorityPlayer=256;req.intentTick=x.w.tick();req.baseTransaction=root->transaction();
    auto add=[&](f::Key chunk,uint16_t cx,uint16_t cz){
        auto old=root->chunks().at(chunk);req.cells.push_back({{chunk,cx,cz},old->stamp(),old->at(cx,cz)});
    };
    if(kind==0)add({-1,0},30,2); // floor only: same overhead geometry, new halo
    if(kind==1)add({-1,0},30,60); // split overhead away from mount
    if(kind==2){add({-1,0},63,60);add({-1,0},64,60);} // remove BOTH cells at mount
    if(kind==3)add({-1,0},64,60); // exact seam endpoint ambiguous
    add({0,0},100,2); // existing A fixture requires both owners edited
    const auto hash=x.w.stateHash(),frame=x.w.tick(),rev=x.w.rev(),high=x.w.highWater(),history=x.w.historyCount();
    check("real owner dispatches canonical candidate",x.runtime->submit(req).code==j::Code::Pending&&x.drain()&&x.runtime->pump()==j::Code::Ok);
    auto candidate=x.owner->poll(req.key).lease;
    check("actual worker invalidates old feature, old committed root stays current",
        candidate&&candidate->base==root&&std::count(candidate->invalidated.begin(),candidate->invalidated.end(),oldFeature.feature)==1&&
        x.owner->diagnosticRoot()==root);
    auto plan=h3::classify(old,oldFeature,point,candidate);
    auto expected=kind==0?h3::Disposition::RebindIdenticalRun:kind==2?h3::Disposition::AnchorMaterialRemoved:h3::Disposition::ChangedRunUnsupported;
    check("real successor classified conservatively",plan.disposition==expected);
    check("only identical canonical run offers successor feature, never assigns native key",
          kind==0?plan.successor&&*plan.successor!=oldFeature.feature:!plan.successor);
    auto forged=std::make_shared<j::ContentView>(*candidate);forged->invalidated.clear();
    check("invalidated-list tampering denied",h3::classify(old,oldFeature,point,forged).disposition==h3::Disposition::Invalid);
    auto bad=oldFeature;bad.key.id+=1;
    check("wrong old native key denied",h3::classify(old,bad,point,candidate).disposition==h3::Disposition::Invalid);
    check("wrong mount off surface denied",h3::classify(old,oldFeature,{point.x,point.z+10},candidate).disposition==h3::Disposition::Invalid);
    check("planning preserves actual solver root history and old feature",
          x.w.stateHash()==hash&&x.w.tick()==frame&&x.w.rev()==rev&&x.w.highWater()==high&&x.w.historyCount()==history&&
          x.owner->diagnosticRoot()==root&&x.runtime->bundle()==old&&x.runtime->support(oldFeature.feature,old)==oldFeature.key);
    check("existing owner cancels candidate without commit",x.runtime->cancelForMembership()&&x.owner->diagnosticRoot()==root&&x.w.stateHash()==hash);
}
int main(){try{for(int i=0;i<4;++i)scenario(i);std::cout<<"CP86_H3_PLAN_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;}
catch(const std::exception& e){std::cerr<<"CP86_H3_PLAN_ABORT "<<e.what()<<"\n";return 1;}}
