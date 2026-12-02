// H-2 changed-risk performance review: the existing actual geometry
// closure proof against the SAME immutable bound lease, no solver/field
// mutation or runtime cache adoption. R04 diagnostic source shared core.
#include "fixture.h"
#include "J3AttachedFixture32.h"
#include <chrono>
#include <algorithm>
using P=wire::Profile;
using namespace d32::topology;
using Timer=std::chrono::steady_clock;
static double micros(Timer::time_point a,Timer::time_point b){
    return std::chrono::duration<double,std::micro>(b-a).count();
}
static double median(std::vector<double> v){
    std::sort(v.begin(),v.end());return v[v.size()/2];
}
static bool sameLeaseProof(const j::BoundLease& active,
        const std::shared_ptr<const c::GeometryClosure>& proof,
        const c::AttachedAdmission& contract,const wire::Packet& packet){
    return active&&proof&&proof->bound()==active&&contract.geometry(packet,*proof);
}
int main(){try{
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto a=c::authoredAttachedFixture(local,spec,roster);
    auto expected=a?c::deriveInitialAttached(a->unbound,local,roster):std::nullopt;
    check("independent exact authored profile and geometry",expected&&expected->fixedContent);
    Fixture h;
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
    check("one actual pending attached authority",h.init(500,stage,reserve,true)&&h.clock->attachedPending());
    bool noEarly=true;
    // B022 finalized at common52. Keep actual field visibility held and
    // submit actual neutral two-member intents on the existing clock.
    for(uint64_t f=2;f<=52;++f){
        auto n=h.clock->nextNative();
        for(auto& m:roster)if(h.clock->submit(n,{m.capsule,0,0,false})!=SubmitResult::Accepted)throw std::runtime_error("neutral input");
        if(!h.step(1))throw std::runtime_error("real pending step");
        h.runtime->pump();
        noEarly &= !h.runtime->captureSelected(h.registry(),257,roster);
    }
    check("no attached NP receipt before actual delayed finalize52",noEarly&&h.w.tick()==52&&h.clock->attachedPending());
    h.mock->holdVisibility=false;
    for(int i=0;i<4;++i)h.runtime->pump();
    check("actual finalize52 after render mock releases",h.runtime->finalizeAttached(h.registry(),257,roster,h.ev)&&h.w.tick()==52);
    const auto active=h.runtime->bundle();
    const auto* admitted=h.runtime->selectedAttached();
    check("actual immutable attached owner lease",active&&active->bound&&admitted&&admitted->fixedContent);
    auto cached=c::GeometryClosure::deriveVerified(active->bound);
    check("existing independent canonical geometry proof derived once",cached&&cached->bound()==active->bound);
    std::vector<double> captureTimes,freshTimes,reuseTimes;
    std::optional<wire::Packet> last;
    bool equivalent=true,unchanged=true;
    for(int frame=0;frame<16;++frame){
        if(frame){
            const auto native=h.clock->nextNative();
            for(auto& m:roster)if(h.clock->submit(native,{m.capsule,0,0,false})!=SubmitResult::Accepted)
                throw std::runtime_error("real common input");
            if(!h.step(1))throw std::runtime_error("real common advance");
        }
        auto reg=h.registry();for(auto& m:reg.members)m.lastCommand=h.w.tick();
        for(uint64_t recipient:{256ull,257ull}){
            const auto begin=Timer::now();
            auto packet=h.runtime->captureSelected(reg,recipient,roster);
            const auto t1=Timer::now();
            if(!packet||packet->seed.frame!=h.w.tick()||!admitted->descriptor(*packet,roster,recipient))
                throw std::runtime_error("actual current receipt");
            const auto hash=h.w.stateHash(),tick=h.w.tick();const auto next=h.clock->nextNative();
            const auto before=Timer::now();
            auto fresh=c::GeometryClosure::deriveVerified(active->bound);
            const bool freshOK=fresh&&admitted->geometry(*packet,*fresh);
            const auto after=Timer::now();
            const bool cachedOK=sameLeaseProof(h.runtime->bundle()->bound,cached,*admitted,*packet);
            const auto done=Timer::now();
            equivalent&=freshOK&&cachedOK&&fresh->stamp()==cached->stamp();
            unchanged&=h.w.stateHash()==hash&&h.w.tick()==tick&&h.clock->nextNative()==next&&h.runtime->bundle()==active;
            captureTimes.push_back(micros(begin,t1));freshTimes.push_back(micros(before,after));reuseTimes.push_back(micros(after,done));
            last=std::move(packet);
        }
    }
    check("32 real current role receipts give identical fresh/reused geometry decisions",equivalent&&last&&captureTimes.size()==32);
    check("no mutation or extra common tick by proof reuse",unchanged);
    auto bad=*last;++bad.geometry.transaction;
    check("reused proof rejects wrong geometry transaction",!sameLeaseProof(active->bound,cached,*admitted,bad));
    auto wrong=*admitted;++wrong.binding.anchorFeature.id;
    check("reused proof still rejects wrong actual terrain key",!sameLeaseProof(active->bound,cached,wrong,*last));
    // Same independently authored terrain in a new owner is not the same
    // immutable lease. No equality-by-digest or reuse across owners.
    Fixture foreign;
    check("independent canonical owner has a separate bound lease",foreign.init(500)&&foreign.runtime->bundle()->bound!=active->bound);
    check("no proof reuse across owner/lease identity",!sameLeaseProof(foreign.runtime->bundle()->bound,cached,*admitted,*last));
    check("no proof reuse with missing current lease",!sameLeaseProof({},cached,*admitted,*last));
    std::cout<<"H_GEOMETRY_COST samples="<<captureTimes.size()
        <<" capture_median_us="<<median(captureTimes)<<" derive_and_match_median_us="<<median(freshTimes)
        <<" reuse_and_match_median_us="<<median(reuseTimes)<<std::endl;
    std::cout<<"H_GEOMETRY_COST_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;
    return 0;
}catch(const std::exception& e){std::cerr<<"H_GEOMETRY_COST_ABORT "<<e.what()<<std::endl;return 1;}}
