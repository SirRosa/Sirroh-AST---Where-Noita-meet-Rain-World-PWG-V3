// CP81: one actual authority world; local expectation has no solver.
#include "fixture.h"
#include "J3AttachedFixture32.h"
using P=wire::Profile;
using namespace d32::topology;
int main(){try{
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    check("pure local prepared field uses canonical worker no solver",local&&local->base->transaction()==0&&
        local->unboundPreview->transaction()==1&&terrain::digest::validateContent(*local));
    auto a=c::authoredAttachedFixture(local,spec,roster);
    check("actual canonical overhead feature and full-contact authored fixture",a&&a->descriptor.anchor.x==spec.mountX&&
         a->descriptor.anchor.z==595&&a->unbound.binding.anchorFeature==Key{}&&!a->unbound.bodies[1].noContacts);
    auto expected=c::deriveInitialAttached(a->unbound,local,roster);
    c::TransferId ch{17,1,9,257,1,0,0};
    auto agreement=expected?c::attachedAgreement(ch,*expected,roster,local):std::nullopt;
    check("local independently derives exact key and agreement before authority construction",expected&&agreement&&expected->binding.anchorFeature.id);
    auto bad=spec;bad.overhead=3;
    check("floor and overhead clearance invalid before allocation",!c::previewAttachedFixture(cfg,reg,1,9,bad));
    bad=spec;bad.mountX=0;
    check("non-authored mount position invalid before allocation",!c::previewAttachedFixture(cfg,reg,1,9,bad));
    auto wrong=roster;wrong[1].capsule=k(3);
    check("unreviewed initial native body identity refused",!c::authoredAttachedFixture(local,spec,wrong));
    bad=spec;bad.overhead=61;
    check("missing local actual overhead contour rejected",!c::authoredAttachedFixture(local,bad,roster));
    // A real staging-world overlap refuses before adding H; no mutation.
    {
        World w(9,4,8*1024*1024,61);
        check("overlap staging fixture",w.capsule(k(1),{spec.mountX,265},30,80,80)&&w.capsule(k(2),{400,160},30,80,80));
        const auto high=w.highWater();auto hash=w.stateHash();
        check("actual capsule footprint overlap before adding any H body",!c::stageAuthoredAttached(w,*a,roster)&&
              w.highWater()==high&&w.stateHash()==hash);
    }
    Fixture authority;
    Key actualKey{};
    auto stage=[&](World& w,const j::Root& staging){
        // Verify actual staging resident cells against independent local
        // preview; no authority key learned from client or receipt.
        if(!staging||staging->chunks().size()!=local->base->chunks().size())return false;
        for(const auto& [key,chunk]:staging->chunks()){
            auto old=local->base->chunks().find(key);
            if(old==local->base->chunks().end()||old->second->stamp()!=chunk->stamp())return false;
            for(uint16_t z=0;z<128;++z)for(uint16_t x=0;x<128;++x)
                if(old->second->at(x,z)!=chunk->at(x,z))return false;
        }
        return c::stageAuthoredAttached(w,*a,roster);
    };
    auto reserve=[&](Fixture& x){
        if(!x.runtime->reserveAttached(a->unbound,roster,P::Attached,P::Attached))return false;
        actualKey=x.runtime->reservedAttached()->binding.anchorFeature;
        return true;
    };
    check("actual single authority world stages and commits authored fixture",authority.init(500,stage,reserve,true));
    const auto host=authority.runtime->bundle()->bound;
    auto authorityAuthored=c::authoredAttachedFixture(host->source,spec,roster);
    auto authorityExpected=authorityAuthored?c::deriveInitialAttached(authorityAuthored->unbound,host->source,roster):std::nullopt;
    auto hostAgreement=authorityExpected?c::attachedAgreement(ch,*authorityExpected,roster,host->source):std::nullopt;
    check("actual canonical owner preparation matches transient pure local expectation",host->source!=local&&
         host->id.content==local->id&&actualKey==expected->binding.anchorFeature&&hostAgreement==agreement);
    authority.mock->holdVisibility=false;
    for(int i=0;i<4;++i)authority.runtime->pump();
    check("same existing authority finalizes display barrier",authority.runtime->finalizeAttached(authority.registry(),257,roster,authority.ev));
    auto packet=authority.runtime->captureSelected(authority.registry(),257,roster);
    c::FixedProfile contract(ch,std::make_shared<const c::AttachedAdmission>(*expected),P::Attached,P::Attached);
    auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
    check("local expectation admits actual authority without any scout solver",packet&&bytes&&contract.decode(*bytes,roster)&&
          packet->assembly->anchorFeature==actualKey);
    std::cout<<"CP81_FIXTURE_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP81_FIXTURE_ABORT "<<e.what()<<"\n";return 1;}}
