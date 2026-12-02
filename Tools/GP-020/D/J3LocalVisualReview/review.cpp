// CP91 targeted real portable client-world seam, NOT native UE/MP.
#include "fixture.h"
#include "J3AttachedFixture32.h"
#include "J3NPCompact32.h"
using P=wire::Profile;
using namespace d32::topology;
static float distance(XZ a,XZ b){return std::hypot(a.x-b.x,a.z-b.z);}
int main(){try{
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto a=c::authoredAttachedFixture(local,spec,roster);
    auto expected=a?c::deriveInitialAttached(a->unbound,local,roster):std::nullopt;
    check("actual canonical fixture independently admits exact attached profile",bool(expected));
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
    check("actual attached authority",h.init(500,stage,reserve,true));
    h.mock->holdVisibility=false;
    for(int i=0;i<4;++i)h.runtime->pump();
    check("actual attached finalize",h.runtime->finalizeAttached(h.registry(),257,roster,h.ev));
    const auto rod=k(11),bob=k(12);
    auto capture=[&](){
        auto r=h.registry();
        for(auto& m:r.members)m.lastCommand=h.w.tick();
        return h.runtime->captureSelected(r,257,roster);
    };
    auto hostStep=[&](Input client){
        const auto n=h.clock->nextNative();
        if(h.clock->submit(n,{k(1),0,0,false})!=SubmitResult::Accepted||
           h.clock->submit(n,client)!=SubmitResult::Accepted)return false;
        return h.runtime->step(n,h.ev).stepped;
    };
    // Target a single moving receipt rather than repeat H's broad contact
    // campaign. Use real bounded input and a single jump from actual support.
    bool moving=false,jumped=false;
    for(int i=0;i<420&&!moving;++i){
        auto pos=h.w.pose(k(2));float target=h.w.pose(bob).p.x+40.f;
        const float dx=target-pos.p.x;
        const bool jump=!jumped&&std::abs(dx)<30&&h.w.ground(k(2)).support.id;
        jumped|=jump;
        if(!hostStep({k(2),std::clamp(dx*4.f,-350.f,350.f),jump?550.f:0.f,std::abs(dx)>2}))
            throw std::runtime_error("real moving authority step");
        auto q=h.w.pose(bob);
        moving=std::hypot(q.v.x,q.v.z)>20.f&&jumped;
    }
    check("real moving attached payload, no artificial pose injection",moving&&jumped);
    auto packet=capture();
    auto raw=packet?wire::encode(*packet,P::Attached):std::nullopt;
    auto packed=raw?c::npcompact::pack(*raw):std::nullopt;
    auto unpacked=packed?c::npcompact::unpack(*packed,raw->size()):std::nullopt;
    check("exact complete moving authority receipt",packet&&raw&&unpacked==raw);
    using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
    auto bound=h.runtime->bundle()->bound;
    auto snap=Codec::encode(bound,Kind::Snapshot);
    f::a2::j3wire::Identity identity{bound->finalRoot->config(),reg,1,9,{{0,0},1,2}};
    auto verified=snap?Codec::decode(*snap,identity,{},true):Codec::Decoded{};
    auto contract=std::make_shared<const c::AttachedAdmission>(*expected);
    c::ClientReplica client(257,std::make_unique<R>(std::make_unique<Mock>()),true,true,contract,P::Attached,P::Attached);
    const auto first=packet->seed.frame;
    const auto nf=packet->seed.nativeOrigin+int64_t(first)-1;
    check("empty replica cannot emit visual sample",!client.localVisual(roster,first,nf));
    check("actual field stages and commits in independent replica",
          verified.value&&client.stage(verified.value,*unpacked,roster)==j::Code::Pending&&
          client.pump(roster)==j::Code::Pending&&client.pump(roster)==j::Code::Ok&&client.presentationReady());
    check("display alone never opens local visual prediction",!client.localVisual(roster,first,nf)&&!client.interactive());
    check("actual receipt aligns through existing barrier",client.alignAuthority(*unpacked,roster)&&client.interactive());
    auto v0=client.localVisual(roster,first,nf);
    check("confirmed current visual sample uses exact identity and keys",v0&&v0->frame==first&&v0->confirmedFrame==first&&
          v0->rod.key==rod&&v0->payload.key==bob&&v0->generation==contract->binding.generation&&v0->nativeOutput==nf);
    check("stale or future common/native frame denied",
          !client.localVisual(roster,first-1,nf-1)&&!client.localVisual(roster,first+1,nf+1)&&
          !client.localVisual(roster,first,nf+1)&&!client.localVisual(roster,first,INT64_MAX));
    float excursion=0;
    for(int i=1;i<=12;++i){
        Input in{k(2),0,0,false};
        check("one actual retained prediction step",client.advance(in,roster));
        check("one actual common authority step",hostStep(in));
        auto v=client.localVisual(roster,first+i,nf+i);
        const auto* s=client.gameplay(roster);
        auto p=std::find_if(s->bodies.begin(),s->bodies.end(),[&](const auto& x){return x.key==bob;});
        auto q=std::find_if(s->bodies.begin(),s->bodies.end(),[&](const auto& x){return x.key==rod;});
        check("visual-only pair equals actual current retained solver receipt, authority watermark unchanged",
              v&&s&&p!=s->bodies.end()&&q!=s->bodies.end()&&
              distance(v->payload.position,p->pose.p)==0&&v->payload.angle==p->pose.angle&&
              distance(v->rod.position,q->pose.p)==0&&v->rod.angle==q->pose.angle&&
              v->confirmedFrame==first&&client.confirmedFrame()==first);
        excursion=std::max(excursion,distance(v->payload.position,v0->payload.position));
        check("previous output frame refused even though confirmed field unchanged",!client.localVisual(roster,first+i-1,nf+i-1));
    }
    check("actual moving current visuals differ from historical confirmed pose",excursion>1.f);
    auto correction=capture();
    auto corrected=correction?wire::encode(*correction,P::Attached):std::nullopt;
    check("actual fresh receipt corrects same retained owner",corrected&&client.alignAuthority(*corrected,roster));
    auto now=client.localVisual(roster,first+12,nf+12);
    check("fresh visual copy after correction has new confirmed watermark and exact authority pose",
          now&&now->confirmedFrame==first+12&&distance(now->payload.position,h.w.pose(bob).p)<.001f);
    client.suspend();
    check("cutover suspension denies previous visual sample even with exact frame",!client.localVisual(roster,first+12,nf+12));
    client.closeMembership();
    check("terminal membership closure denies visual read and motion",
          !client.localVisual(roster,first+12,nf+12)&&!client.advance({k(2),0,0,false},roster));
    std::cout<<"CP91_VISUAL_MEASURE first_frame="<<first<<" samples=12 max_historical_gap_cm="<<excursion<<"\n";
    std::cout<<"CP91_LOCAL_VISUAL_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP91_ABORT "<<e.what()<<"\n";return 1;}}
