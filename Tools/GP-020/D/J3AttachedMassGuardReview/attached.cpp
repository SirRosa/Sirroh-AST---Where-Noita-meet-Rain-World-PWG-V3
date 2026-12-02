// CP90 targeted changed-risk proof: actual common attached fixture, strict
// primitive mass representability in the CP88 composition. NOT UE/MP.
#include "fixture.h"
#include "J3AttachedFixture32.h"
#include "J3NPCompact32.h"
using P=wire::Profile;
using namespace d32::topology;
enum class Alter {None,RodCOM,BobInertia};
static void scenario(Alter alteration){
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto a=c::authoredAttachedFixture(local,spec,roster);
    check("actual authored attached fixture",bool(a));
    Fixture authority;
    auto stage=[&](World& w,const j::Root& staging){
        if(!staging||staging->chunks().size()!=local->base->chunks().size())return false;
        for(const auto& [key,chunk]:staging->chunks()){
            auto old=local->base->chunks().find(key);
            if(old==local->base->chunks().end()||old->second->stamp()!=chunk->stamp())return false;
            for(uint16_t z=0;z<128;++z)for(uint16_t x=0;x<128;++x)
                if(old->second->at(x,z)!=chunk->at(x,z))return false;
        }
        return c::stageAuthoredAttached(w,*a,roster);
    };
    auto reserve=[&](Fixture& x){return x.runtime->reserveAttached(a->unbound,roster,P::Attached,P::Attached);};
    check("same common owner stages and commits attached fixture",authority.init(500,stage,reserve,true));
    authority.mock->holdVisibility=false;
    for(int i=0;i<4;++i)authority.runtime->pump();
    check("normal attached finalize with strict guard",authority.runtime->finalizeAttached(authority.registry(),257,roster,authority.ev));
    check("actual completed common tick",authority.runtime->step(authority.clock->nextNative(),authority.ev).stepped);
    auto normal=authority.runtime->captureSelected(authority.registry(),257,roster);
    check("authored pivot rod bob and capsules are representable",bool(normal));
    auto raw=wire::encode(*normal,P::Attached);
    auto packed=raw?c::npcompact::pack(*raw):std::nullopt;
    check("normal actual attached receipt still roundtrips through CP88 codec",
          raw&&packed&&c::npcompact::unpack(*packed,raw->size())==raw);
    if(alteration==Alter::None)return;
    // Negative only: inject an external mass override into this disposable
    // fixture after a real completed tick. No further simulation or replay.
    // The guard must refuse the whole receipt, not normalize this state.
    auto& w=authority.w;
    const auto body=w.nativeBody(k(alteration==Alter::RodCOM?11:12));
    check("actual dynamic native rod or payload",b2Body_IsValid(body)&&b2Body_GetType(body)==b2_dynamicBody);
    auto prior=b2Body_GetMassData(body), changed=prior;
    if(alteration==Alter::RodCOM)changed.center.x+=.05f;
    else changed.rotationalInertia*=1.125f;
    b2Body_SetMassData(body,changed);
    const auto before=b2Body_GetMassData(body);
    check("unsupported native override actually persisted",
        alteration==Alter::RodCOM?std::abs(before.center.x-changed.center.x)<1e-6f:
            std::abs(before.rotationalInertia-changed.rotationalInertia)<1e-5f&&before.rotationalInertia>prior.rotationalInertia);
    const auto hash=w.stateHash();const auto history=w.historyCount();const auto frame=w.tick();
    auto rejected=authority.runtime->captureSelected(authority.registry(),257,roster);
    check("common attached publication refuses unrepresented mass properties",!rejected);
    const auto after=b2Body_GetMassData(body);
    check("refusal does not alter native mass, history or completed tick",
          hash==w.stateHash()&&history==w.historyCount()&&frame==w.tick()&&
          before.mass==after.mass&&before.center.x==after.center.x&&before.center.y==after.center.y&&
          before.rotationalInertia==after.rotationalInertia);
}
int main(){try{
    for(auto a:{Alter::None,Alter::RodCOM,Alter::BobInertia})scenario(a);
    std::cout<<"CP90_ATTACHED_MASS_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP90_ABORT "<<e.what()<<"\n";return 1;}}
