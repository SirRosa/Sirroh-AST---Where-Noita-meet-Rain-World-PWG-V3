// CP103: exercise actual changed JointRuntime, not a stand-alone cache.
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
// Independent fresh reconstruction of the former checkedAttached path.
// Always captures actual native records/current intents and fresh geometry.
static std::optional<wire::Packet> fresh(Fixture& h,Registry reg,uint64_t recipient,
         const c::Roster& roster,const c::AttachedAdmission& contract){
    const auto active=h.runtime->bundle();
    if(!active||h.runtime->support(contract.feature,active)!=contract.binding.anchorFeature)return {};
    const auto& id=active->bound->id.content;
    reg.terrain=active->keys;reg.geometryRevision=id.geometryRevision;reg.originId=id.origin.revision;
    reg.bodies.insert(reg.bodies.end(),contract.group.bodies.begin(),contract.group.bodies.end());
    reg.joints.assign(contract.group.joints.begin(),contract.group.joints.end());reg.groups.push_back(contract.group);
    auto seed=AuthorityReceipt::capture(*h.clock,reg,recipient);
    auto proof=c::GeometryClosure::deriveVerified(active->bound);
    if(!seed||!proof)return {};
    wire::Packet p{proof->stamp(),*seed,contract.binding};
    if(!contract.descriptor(p,roster,recipient)||!contract.geometry(p,*proof)||!wire::encode(p,P::Attached))return {};
    return p;
}
int main(){try{
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto a=c::authoredAttachedFixture(local,spec,roster);
    auto expected=a?c::deriveInitialAttached(a->unbound,local,roster):std::nullopt;
    check("independent exact authored profile",expected&&expected->fixedContent);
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
    Fixture h;
    check("actual pending initial owner",h.init(500,stage,reserve,true)&&h.clock->attachedPending());
    bool noEarly=true;
    for(uint64_t f=2;f<=52;++f){
        auto n=h.clock->nextNative();
        for(auto& m:roster)if(h.clock->submit(n,{m.capsule,0,0,false})!=SubmitResult::Accepted)throw std::runtime_error("neutral input");
        if(!h.step(1))throw std::runtime_error("pending step");
        h.runtime->pump();noEarly&=!h.runtime->captureSelected(h.registry(),257,roster);
    }
    check("no pending receipt or early finalize",noEarly&&!h.runtime->finalizeAttached(h.registry(),257,roster,h.ev));
    h.mock->holdVisibility=false;
    for(int i=0;i<4;++i)h.runtime->pump();
    auto wrong=roster;++wrong[1].generation;
    check("wrong roster cannot finalize or install proof",!h.runtime->finalizeAttached(h.registry(),257,wrong,h.ev)&&
         !h.runtime->captureSelected(h.registry(),257,roster)&&h.clock->attachedPending());
    check("actual delayed finalize at common52",h.runtime->finalizeAttached(h.registry(),257,roster,h.ev)&&h.w.tick()==52);
    const auto active=h.runtime->bundle();const auto* admitted=h.runtime->selectedAttached();
    check("actual finalized immutable owner",active&&active->bound&&admitted&&admitted->fixedContent);
    std::vector<double> oldTimes,newTimes;
    bool exact=true,untouched=true,wrongRejected=true;
    for(int frame=0;frame<32;++frame){
        if(frame){
            const auto native=h.clock->nextNative();
            for(auto& m:roster)if(h.clock->submit(native,{m.capsule,frame<16?100.f:0.f,0,false})!=SubmitResult::Accepted)
                throw std::runtime_error("actual input");
            if(!h.step(1))throw std::runtime_error("actual common step");
        }
        auto reg=h.registry();for(auto& m:reg.members)m.lastCommand=h.w.tick();
        for(uint64_t recipient:{256ull,257ull}){
            const auto hash=h.w.stateHash(),tick=h.w.tick();const auto next=h.clock->nextNative();
            const auto start=Timer::now();
            auto packet=h.runtime->captureSelected(reg,recipient,roster);
            const auto mid=Timer::now();
            auto previous=fresh(h,reg,recipient,roster,*admitted);
            const auto end=Timer::now();
            exact&=packet&&previous&&packet->seed.frame==h.w.tick()&&wire::encode(*packet,P::Attached)==wire::encode(*previous,P::Attached);
            untouched&=h.w.stateHash()==hash&&h.w.tick()==tick&&h.clock->nextNative()==next&&h.runtime->bundle()==active;
            wrongRejected&=!h.runtime->captureSelected(reg,recipient,wrong);
            newTimes.push_back(micros(start,mid));oldTimes.push_back(micros(mid,end));
        }
    }
    check("64 actual role receipts identical to full fresh reconstruction",exact&&newTimes.size()==64);
    check("no world mutation or extra common tick on either path",untouched);
    check("dynamic roster validation is still performed every capture",wrongRejected);
    auto rr=h.registry();
    check("missing native member remains refused",!h.runtime->captureSelected(rr,999,roster));
    auto bad=rr;bad.bodies.pop_back();
    check("missing native body still refused",!h.runtime->captureSelected(bad,257,roster));
    check("legacy capture cannot bypass selected attached profile",!h.runtime->capture(rr,257));
    check("late reserve cannot replace immutable profile",!h.runtime->reserveAttached(a->unbound,roster,P::Attached,P::Attached));
    Fixture foreign;
    check("independent owner same canonical content but different lease",foreign.init(500,stage,reserve,true)&&
        foreign.runtime->bundle()->bound!=active->bound&&foreign.runtime->bundle()->bound->id.content==active->bound->id.content);
    check("independent pending epoch cannot inherit proof",!foreign.runtime->captureSelected(foreign.registry(),257,roster));
    foreign.mock->holdVisibility=false;for(int i=0;i<4;++i)foreign.runtime->pump();
    check("independent owner must finalize its own lease",foreign.runtime->finalizeAttached(foreign.registry(),257,roster,foreign.ev)&&
          foreign.runtime->captureSelected(foreign.registry(),257,roster));
    h.runtime->stop();
    check("stopped owner cannot emit cached receipt",!h.runtime->healthy()&&!h.runtime->captureSelected(rr,257,roster));
    check("separate healthy owner unaffected by stop",foreign.runtime->healthy()&&foreign.runtime->captureSelected(foreign.registry(),257,roster));
    // Deliberate invalid native state in a disposable portable world ONLY.
    // The immutable canonical lease has not changed; the actual current
    // native segment has. Verify per-receipt native validation is not cached.
    const auto foreignLease=foreign.runtime->bundle()->bound;
    const auto* foreignContract=foreign.runtime->selectedAttached();
    const auto anchor=foreign.w.nativeBody(foreignContract->binding.anchorFeature);
    check("actual terrain anchor body and lease valid before negative control",
          b2Body_IsValid(anchor)&&foreign.w.bindingValid(foreignContract->binding.anchorFeature));
    const auto p0=b2Body_GetPosition(anchor);const auto q0=b2Body_GetRotation(anchor);
    b2Body_SetTransform(anchor,{p0.x+.02f,p0.y},q0);
    check("real native segment displaced under unchanged immutable canonical lease",
          foreign.runtime->bundle()->bound==foreignLease&&
          std::abs(b2Body_GetPosition(anchor).x-p0.x)>.01f);
    check("cached proof refuses changed actual native geometry",
          !foreign.runtime->captureSelected(foreign.registry(),257,roster)&&
          !fresh(foreign,foreign.registry(),257,roster,*foreignContract));
    foreign.runtime->stop(); // never advance this deliberately invalid world
    check("invalid disposable owner stopped without another tick",!foreign.runtime->healthy());
    Fixture legacy;check("legacy owner path unchanged",legacy.init(500)&&legacy.packet()&&wire::encode(*legacy.packet(),P::Legacy));
    std::cout<<"CP103_RECEIPT_COST samples="<<newTimes.size()<<" full_fresh_median_us="<<median(oldTimes)
        <<" candidate_median_us="<<median(newTimes)<<std::endl;
    std::cout<<"CP103_PROOF_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;
}catch(const std::exception& e){std::cerr<<"CP103_ABORT "<<e.what()<<std::endl;return 1;}}
