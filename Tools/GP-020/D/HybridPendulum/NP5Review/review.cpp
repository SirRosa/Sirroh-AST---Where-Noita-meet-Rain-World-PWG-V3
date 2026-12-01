// H reciprocal B022 triage; exact CP85 generated portable common owner.
// No UE archive/transport emulation, no second runtime authority, no fake
// frame or client game result. Focus late first receipt and payload cost.
#include "fixture.h"
#include "J3AttachedFixture32.h"
#include "J3FixedProfile32.h"
using P=wire::Profile;
using namespace d32::topology;
static c::NPStamp stamp(const wire::Packet& p,bool authority=true){
    const auto& s=p.seed;auto m=std::find_if(s.members.begin(),s.members.end(),[&](const auto& a){return a.player==s.ownPlayer;});
    return {int32_t(s.epoch),int32_t(s.frame),int32_t(s.revision),int32_t(s.geometryRevision),int32_t(s.nativeOrigin),
            m==s.members.end()?0:int32_t(m->capsule.id),authority};
}
static size_t report(const char* role,const wire::Packet& p,const wire::Bytes& bytes,uint8_t protocol){
    const auto& s=p.seed;
    std::cout<<"NP_PAYLOAD role="<<role<<" protocol="<<unsigned(protocol)<<" frame="<<s.frame<<" recipient="<<s.ownPlayer
             <<" segments="<<s.segments.size()<<" bodies="<<s.bodies.size()<<" joints="<<s.joints.size()<<" groups="<<s.groups.size()
             <<" members="<<s.members.size()<<" bytes="<<bytes.size()<<" bits="<<bytes.size()*8<<"\n";
    return bytes.size();
}
int main(){try{
    // Ordinary control uses the already generated fixture with overhead;
    // compare identical terrain size, not actual B021 floor-only log bytes.
    Fixture ordinary;
    check("actual ordinary portable authority fixture",ordinary.init(500));
    check("ordinary common frame52 reached",ordinary.step(51)&&ordinary.w.tick()==52);
    auto legacy=ordinary.packet();
    auto old=legacy?wire::encode(*legacy,P::Legacy):std::nullopt;
    check("actual legacy control exact NP3 syntax",legacy&&old&&c::npSyntax(*old,c::LegacyNP,stamp(*legacy)));
    auto oldSize=report("ordinary_same_overhead",*legacy,*old,c::LegacyNP);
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
    c::TransferId ch{17,1,9,257,1,0,0};
    c::FixedProfile contract(ch,std::make_shared<const c::AttachedAdmission>(*expected),P::Attached,P::Attached);
    size_t minSize=SIZE_MAX,maxSize=0;bool all=true,mixed=false;
    for(uint64_t f=52;f<=112;++f){
        if(f>52){
            auto n=h.clock->nextNative();
            for(auto& m:roster)if(h.clock->submit(n,{m.capsule,0,0,false})!=SubmitResult::Accepted)throw std::runtime_error("neutral input after finalize");
            if(!h.step(1))throw std::runtime_error("actual post-finalize step");
        }
        for(uint64_t player:{256ull,257ull}){
            auto packet=h.runtime->captureSelected(h.registry(),player,roster);
            auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
            if(!packet||!bytes||!c::npSyntax(*bytes,c::AttachedNP,stamp(*packet))||packet->seed.frame!=f){all=false;continue;}
            if(player==257){
                all&=bool(contract.decodeNP(*bytes,c::AttachedNP,stamp(*packet),roster));
                mixed|=bool(contract.decodeNP(*bytes,c::LegacyNP,stamp(*packet),roster));
            }
            minSize=std::min(minSize,bytes->size());maxSize=std::max(maxSize,bytes->size());
            if(f==52||f==53||f==112)report(player==256?"attached_host":"attached_remote",*packet,*bytes,c::AttachedNP);
        }
    }
    check("actual 61 frames and both recipients exact NP5 syntax, remote independent admission",all&&h.w.tick()==112);
    check("no accidental legacy acceptance after delayed startup",!mixed);
    check("actual topology payload size stable and larger than same terrain NP3",minSize==maxSize&&minSize>oldSize&&maxSize<=wire::profileCap(P::Attached));
    std::cout<<"NP_PAYLOAD_DELTA topology_only_legacy_bytes="<<oldSize<<" topology_only_attached_bytes="<<minSize<<" delta_bytes="<<(minSize-oldSize)
             <<" attached_bits="<<minSize*8<<" cap="<<wire::profileCap(P::Attached)<<"\n";
    std::cout<<"HYBRID_NP5_REVIEW_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"HYBRID_NP5_REVIEW_ABORT "<<e.what()<<"\n";return 1;}}
