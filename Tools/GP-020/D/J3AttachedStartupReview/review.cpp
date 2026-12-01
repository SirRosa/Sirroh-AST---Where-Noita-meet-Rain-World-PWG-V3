// CP77 changed-risk native seam tests, portable actual solver and field.
#include "fixture.h"
#include "StageFootprint32.h"
#include "J3FixedProfile32.h"
#include "J3ExactReceipt32.h"
#include "LegacyCodec.h"
using P=wire::Profile;
using namespace d32::topology;
static bool clear(const hybrid::Descriptor& d,const j::Root& actual,const j::Root& coverage){
    auto boxes=hybrid::attachedFootprints(d);
    if(!boxes||!actual||!coverage||actual->config().world!=coverage->config().world||
       actual->config().side!=128||coverage->config().side!=128||
       uint64_t(actual->config().cellCmNumerator)!=10ULL*actual->config().cellCmDenominator||
       uint64_t(coverage->config().cellCmNumerator)!=10ULL*coverage->config().cellCmDenominator)return false;
    size_t visited=0,solid=0;
    for(const auto& b:*boxes){
        int64_t x0=int64_t(std::floor(b.bounds.lo.x/10)),x1=int64_t(std::floor(b.bounds.hi.x/10)),
                z0=int64_t(std::floor(b.bounds.lo.z/10)),z1=int64_t(std::floor(b.bounds.hi.z/10));
        for(auto z=z0;z<=z1;++z)for(auto x=x0;x<=x1;++x){
            if(++visited>65536)return false;
            auto sx=f::split(x,128),sz=f::split(z,128);f::Key key{sx.first,sz.first};
            if(!coverage->derivedReady(key))return false;
            auto a=actual->chunks().find(key),c=coverage->chunks().find(key);
            if(a==actual->chunks().end()||c==coverage->chunks().end()||a->second->stamp()!=c->second->stamp())return false;
            auto id=a->second->at(sx.second,sz.second);
            if(id!=c->second->at(sx.second,sz.second))return false;
            const auto* mat=actual->registry().find(id);if(!mat)return false;
            if(mat->solid){
                ++solid;auto dep=hybrid::solidCellPenetrationCm(b,{{float(x*10),float(z*10)},{float((x+1)*10),float((z+1)*10)}});
                if(!dep||*dep>.01f)return false;
            }
        }
    }
    std::cout<<"CP74 actual resident cells "<<visited<<" solid "<<solid<<"\n";return visited>0;
}

static c::NPStamp stamp(const wire::Packet& p,bool authority=true){
    const auto& s=p.seed;auto m=std::find_if(s.members.begin(),s.members.end(),[&](const auto& a){return a.player==s.ownPlayer;});
    return {int32_t(s.epoch),int32_t(s.frame),int32_t(s.revision),int32_t(s.geometryRevision),int32_t(s.nativeOrigin),
            m==s.members.end()?0:int32_t(m->capsule.id),authority};
}
int main(){try{
    Fixture scout;
    check("actual canonical overhead setup",scout.init());
    auto legacy=scout.packet();check("legacy exact authority receipt setup",bool(legacy));
    auto active=scout.runtime->bundle();
    const terrain::FeatureBinding* feature=nullptr;XZ surface{};
    for(const auto& f:active->features){
        auto it=std::find_if(legacy->seed.segments.begin(),legacy->seed.segments.end(),[&](const auto& x){return x.key==f.key;});
        if(it!=legacy->seed.segments.end()&&std::abs(it->a.z-600)<.001f&&std::abs(it->b.z-600)<.001f&&it->b.x-it->a.x>100&&it->a.x<0){
            feature=&f;surface={(it->a.x+it->b.x)*.5f,it->a.z};break;
        }
    }
    check("actual canonical mount",feature&&scout.runtime->support(feature->feature,active)==feature->key);
    hybrid::Descriptor d;d.epoch=9;d.first=10;d.group=7;d.generation=3;d.feature=61;d.geometryRevision=1;
    d.anchor={surface.x,surface.z-5};
    auto coverage=active->bound->finalRoot;
    auto layout=hybrid::describe(d);auto footprints=hybrid::attachedFootprints(d);
    auto group=layout->group;group.id=d.group;group.kind=Assembly::HybridPendulum;
    c::AttachedAdmission desired{17,1,9,1,{d.generation,{}},feature->feature,surface,group,layout->bodies,layout->joints,d.feature};
    Fixture authority;
    Key predictedKey{};
    auto stage=[&](World& w,const j::Root& staging){
        if(!clear(d,staging,coverage))return false;
        for(const auto& b:*footprints)for(const auto& p:legacy->seed.bodies){
            if(p.shape!=Shape::Capsule||!w.bindingValid(p.key))return false;
            const auto pose=w.pose(p.key);
            if(b.bounds.lo.x<pose.p.x+p.half.x&&b.bounds.hi.x>pose.p.x-p.half.x&&
               b.bounds.lo.z<pose.p.z+p.half.z&&b.bounds.hi.z>pose.p.z-p.half.z)return false;
        }
        return hybrid::stage(w,d,9);
    };
    auto reserve=[&](Fixture& x){
        check("actual staged authority is before first tick and initial CAS",x.w.tick()==0&&!x.runtime->bundle()&&x.runtime->readyForCommit());
        auto bad=desired;bad.feature.originRevision++;
        auto old=x.w.stateHash();
        check("wrong canonical feature rejected before reserve",!x.runtime->reserveAttached(bad,roster,P::Attached,P::Attached)&&
              x.w.stateHash()==old&&!x.clock->structuralOccupied());
        bad=desired;bad.binding.anchorFeature=k(99);
        check("caller cannot choose native terrain segment key",!x.runtime->reserveAttached(bad,roster,P::Attached,P::Attached));
        bad=desired;bad.surface.x+=2000;
        check("off-segment surface rejected before reserve",!x.runtime->reserveAttached(bad,roster,P::Attached,P::Attached));
        check("mixed profile rejected before reserve",!x.runtime->reserveAttached(desired,roster,P::Attached,P::Legacy));
        check("reserve exact existing owner and actual planned canonical key",x.runtime->reserveAttached(desired,roster,P::Attached,P::Attached)&&
             x.clock->attachedPending()&&x.runtime->reservedAttached()&&x.runtime->selectedProfile()==P::Attached);
        predictedKey=x.runtime->reservedAttached()->binding.anchorFeature;
        check("native key derived independently from actual plan, not semantic ID",predictedKey.id&&predictedKey.id!=d.feature);
        check("non-neutral pre-first-tick input refused",x.clock->submit(x.clock->nextNative(),{k(1),100,0,true})==SubmitResult::Invalid);
        check("pending owner excludes membership and topology changes",!x.clock->queueRetire(k(2))&&!x.clock->topologyStable());
        return true;
    };
    check("actual initial CAS and first neutral tick with display held",layout&&footprints&&authority.init(500,stage,reserve,true));
    const auto at=authority.runtime->bundle();const auto key=std::find_if(at->features.begin(),at->features.end(),[&](const auto& a){return a.feature==feature->feature;});
    check("exact planned key equals actual committed solver segment",key!=at->features.end()&&key->key==predictedKey&&authority.w.bindingValid(predictedKey));
    check("pending initial commit not interactive and no receipt published",authority.w.tick()==1&&!authority.runtime->interactive()&&
         !authority.runtime->captureSelected(authority.registry(),257,roster)&&!authority.runtime->capture(authority.registry(),257));
    check("display held: finalize cannot open gameplay",!authority.runtime->finalizeAttached(authority.registry(),257,roster,authority.ev));
    auto hash=authority.w.stateHash();auto tick=authority.w.tick();
    Frame badFrame{9,tick+1,authority.w.rev(),{{k(1),100,0,true},{k(2),0,0,false}},{}};
    check("direct Session input bypass refused before advancing",!authority.session->advance(badFrame)&&authority.w.tick()==tick&&authority.w.stateHash()==hash);
    check("pending owner still permits ordinary neutral NP submissions",
        authority.clock->submit(authority.clock->nextNative(),{k(1),0,0,false})==SubmitResult::Accepted);
    for(int i=0;i<5;++i){
        if(!authority.step(1))throw std::runtime_error("real neutral advance");
        authority.runtime->pump();
    }
    check("five additional real common ticks while display delayed",authority.w.tick()==6&&authority.clock->nextNative()==authority.clock->origin()+int64_t(authority.w.tick())&&
        authority.clock->attachedPending()&&!authority.runtime->interactive()&&authority.runtime->bundle()==at);
    check("no gameplay or legacy fallback after later pending tick",!authority.runtime->captureSelected(authority.registry(),257,roster)&&
        !authority.runtime->capture(authority.registry(),257));
    authority.mock->holdVisibility=false;
    for(int i=0;i<4;++i)authority.runtime->pump();
    check("renderer becomes ready but pending profile still gates gameplay",authority.runtime->healthy()&&!authority.runtime->interactive()&&
        authority.runtime->reservedAttached());
    auto wrong=roster;++wrong[1].generation;
    check("wrong final owner roster refused without clearing reservation",!authority.runtime->finalizeAttached(authority.registry(),257,wrong,authority.ev)&&
         authority.clock->attachedPending());
    check("exact finalize after actual later display establishes confirmed barrier",authority.runtime->finalizeAttached(authority.registry(),257,roster,authority.ev)&&
         authority.runtime->interactive()&&authority.clock->attachedOccupied()&&!authority.clock->attachedPending()&&
         authority.session->confirmedTick()==6&&authority.w.tick()==6&&authority.clock->nextNative()==authority.clock->origin()+int64_t(authority.w.tick()));
    auto packet=authority.runtime->captureSelected(authority.registry(),257,roster);
    check("first published receipt at real current native frame, no fake frame1",packet&&packet->seed.frame==6&&
        packet->seed.nativeOrigin==500&&packet->assembly->anchorFeature==predictedKey&&wire::encode(*packet,P::Attached));
    check("startup history cannot be corrected into non-neutral motion",!authority.session->correct(5,{k(1),100,0,true}));
    check("normal actual authority command after exact finalize",authority.clock->submit(authority.clock->nextNative(),{k(1),100,0,true})==SubmitResult::Accepted&&
        authority.step(1)&&authority.w.tick()==7&&authority.runtime->captureSelected(authority.registry(),257,roster));
    check("late admission cannot reserve another profile",!authority.runtime->reserveAttached(desired,roster,P::Attached,P::Attached));
    c::TransferId ch{17,1,9,257,1,0,0};
    auto finalExpected=desired;finalExpected.binding.anchorFeature=predictedKey;
    c::FixedProfile validator(ch,std::make_shared<const c::AttachedAdmission>(finalExpected),P::Attached,P::Attached);
    auto b=wire::encode(*packet,P::Attached);c::PartHeader hd{{17,1,9,257,1,1,packet->geometry.transaction+1},128,0,1,{}};
    check("independent wrong transaction only refused before first-part mutation",b&&!validator.acceptsFirst(hd,*b,roster));
    // Inject actual initial field failure after native mutation: never publish
    // pending profile or advance the invalid epoch.
    Fixture rejected;
    const auto failInitial=[&](Fixture& x){
        if(!x.runtime->reserveAttached(desired,roster,P::Attached,P::Attached))return false;
        auto result=x.runtime->step(x.clock->nextNative(),x.ev,nullptr,nullptr,true);
        return !result.stepped&&!x.runtime->healthy()&&!x.runtime->captureSelected({},257,roster)&&x.w.tick()==0;
    };
    bool rolled=false;auto failCallback=[&](Fixture& x){rolled=failInitial(x);return false;};
    check("injected initial CAS rollback closes reserved epoch without publication",!rejected.init(500,stage,failCallback,true)&&rolled);
    std::cout<<"CP78_STARTUP_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP78_STARTUP_ABORT "<<e.what()<<"\n";return 1;}}
