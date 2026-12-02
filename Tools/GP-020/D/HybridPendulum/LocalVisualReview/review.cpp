// H reciprocal consumer review. Setup reused from pinned CP91; no runtime activation.
#include "fixture.h"
#include "J3AttachedFixture32.h"
#include "J3NPCompact32.h"
#include "LocalMeshProjection32.h"
#include <type_traits>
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
    using namespace d32::hybrid;
    static_assert(!std::is_convertible_v<LocalMeshPair,topology::Seed>);
    static_assert(!std::is_convertible_v<LocalMeshPair,PresentationPair>);
    auto confirmedIdentity=[&](uint64_t confirmed){
        return CommittedIdentity{a->descriptor.epoch,confirmed,h.w.rev(),
            bound->id.content.geometryRevision,bound->id.content.origin.revision,
            expected->group.id,expected->binding.generation,expected->semanticFeature,257,h.clock->origin()};
    };
    auto observe=[&](const LocalVisualExpected& e){return readLocalMeshPair(client,roster,a->descriptor,e);};
    LocalVisualExpected e{confirmedIdentity(first),h.w.tick(),nf};
    check("H consumer denies preinstall owner",!observe(e));
    check("existing field and receipt stage independently",
          verified.value&&client.stage(verified.value,*unpacked,roster)==j::Code::Pending&&
          client.pump(roster)==j::Code::Pending&&client.pump(roster)==j::Code::Ok);
    check("display readiness does not grant H predicted meshes",!observe(e));
    check("existing owner aligns NP receipt",client.alignAuthority(*unpacked,roster)&&client.interactive());
    auto at=observe(e);
    check("H mesh-only copy initially equals actual confirmed poses",at&&
          at->rod.key==rod&&at->payload.key==bob&&distance(at->payload.position,h.w.pose(bob).p)<.001f);
    auto deny=[&](const char* label,auto change){auto x=e;change(x);check(label,!observe(x));};
    deny("independent recipient mismatch rejected",[](auto& x){++x.confirmed.recipient;});
    deny("independent epoch mismatch rejected",[](auto& x){++x.confirmed.epoch;});
    deny("independent geometry mismatch rejected",[](auto& x){++x.confirmed.geometryRevision;});
    deny("independent origin mismatch rejected",[](auto& x){++x.confirmed.origin;});
    deny("independent topology mismatch rejected",[](auto& x){++x.confirmed.topologyRevision;});
    deny("independent generation mismatch rejected",[](auto& x){++x.confirmed.generation;});
    deny("independent semantic feature mismatch rejected",[](auto& x){++x.confirmed.feature;});
    deny("independent group mismatch rejected",[](auto& x){++x.confirmed.group;});
    deny("independent confirmation mismatch rejected",[](auto& x){++x.confirmed.frame;});
    deny("wrong native frame rejected",[](auto& x){++x.completedNative;});
    deny("future common and native output rejected",[](auto& x){++x.completedCommon;++x.completedNative;});
    auto bad=a->descriptor;bad.first+=100;
    check("foreign rod and payload keys rejected",!readLocalMeshPair(client,roster,bad,e));
    auto initial=*at;
    float maxGap=0;
    for(int i=1;i<=12;++i){
        Input in{k(2),0,0,false};
        if(!client.advance(in,roster)||!hostStep(in))throw std::runtime_error("real forward step");
        e.completedCommon=h.w.tick();e.completedNative=nf+i;
        auto pair=observe(e);auto current=client.gameplay(roster);
        auto p=current?std::find_if(current->bodies.begin(),current->bodies.end(),[&](const auto& x){return x.key==bob;}):decltype(current->bodies.begin()){};
        auto q=current?std::find_if(current->bodies.begin(),current->bodies.end(),[&](const auto& x){return x.key==rod;}):decltype(current->bodies.begin()){};
        check("both H mesh transforms match retained current poses, not authority",
            pair&&current&&p!=current->bodies.end()&&q!=current->bodies.end()&&
            distance(pair->payload.position,p->pose.p)==0&&pair->payload.angle==p->pose.angle&&
            distance(pair->rod.position,q->pose.p)==0&&pair->rod.angle==q->pose.angle&&
            client.confirmedFrame()==first);
        maxGap=std::max(maxGap,distance(pair->payload.position,initial.payload.position));
        auto stale=e;--stale.completedCommon;--stale.completedNative;
        check("H requery rejects obsolete completed output",!observe(stale));
    }
    check("actual local visual path moves beyond historical pose",maxGap>1.f);
    auto correction=capture();
    auto corrected=correction?wire::encode(*correction,P::Attached):std::nullopt;
    check("fresh owner correction",corrected&&client.alignAuthority(*corrected,roster));
    check("old confirmed identity now denied even at same completed output",!observe(e));
    e.confirmed=confirmedIdentity(h.w.tick());
    auto fresh=observe(e);
    check("fresh identity returns corrected current visual positions",fresh&&
        distance(fresh->payload.position,h.w.pose(bob).p)<.001f);
    client.suspend();
    check("H consumer immediately refuses after suspension",!observe(e));
    client.closeMembership();
    check("H consumer immediately refuses after close",!observe(e));
    std::cout<<"H_LOCAL_MESH_RESULT "<<total<<"/"<<total<<" PASS max_historical_gap_cm="<<maxGap<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"H_LOCAL_MESH_ABORT "<<e.what()<<"\n";return 1;}}
