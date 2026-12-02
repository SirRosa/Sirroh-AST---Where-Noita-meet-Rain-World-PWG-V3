// F05 changed risk: two independently bound local replicas on SAME dual-loaded
// assembly. Remote jump is not predicted or attributed to the other player.
// Existing canonical owner/clock, native observed capsule dimensions.
// No new physics ownership, no forced movement, no live H3.
#include "support_fixture.h"
#include "J3AttachedFixture32.h"
#include "J3FixedProfile32.h"
#include <array>
using P=wire::Profile;
using namespace d32::topology;
static void trial(int jumpRole){
    const auto bob=k(12);
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    c::AttachedFixtureSpec spec;spec.overhead=48; // 120 cm lower than immutable R03, experiment only
    auto local=c::previewAttachedFixture(cfg,reg,1,9,spec);
    auto a=c::authoredAttachedFixture(local,spec,roster);
    auto expected=a?c::deriveInitialAttached(a->unbound,local,roster):std::nullopt;
    check("alternate canonical fixture independently admits exact mount and footprint",expected&&expected->fixedContent);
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
    check("both actors start beside assembly, before common startup",h.init(500,stage,reserve,true,spec.overhead,-390.f,-890.f));

    auto tick=[&](std::array<float,2> speed={},std::array<float,2> jump={}){
        const auto n=h.clock->nextNative();
        for(unsigned i=0;i<2;++i){
            Input in{k(i+1),speed[i],jump[i],std::abs(speed[i])>0};
            check("one actual command per admitted pawn",h.clock->submit(n,in)==SubmitResult::Accepted);
        }
        check("one existing common step",h.step(1));
    };
    for(int i=0;i<51;++i){tick();h.runtime->pump();}
    h.mock->holdVisibility=false;
    for(int i=0;i<4;++i)h.runtime->pump();
    check("actual alternate field finalize at common52",h.runtime->finalizeAttached(h.registry(),257,roster,h.ev)&&h.w.tick()==52);
    const float neutralX=h.w.pose(bob).p.x;
    std::array<Key,2> floors{};
    for(unsigned i=0;i<2;++i){
        auto g=h.w.ground(k(i+1));floors[i]=g.support;
        check("both real actors begin on floor",g.support.id&&g.support!=bob&&g.nz>=.7f&&std::abs(h.w.pose(k(i+1)).v.z)<.1f);
    }
    std::array<bool,2> jumped{};
    unsigned streak=0,longest=0;
    std::array<unsigned,2> seen{};
    float maxSpeed=0,maxPointError=0,minSeparation=10000;
    uint64_t firstBoth=0;
    for(int n=0;n<240;++n){
        std::array<float,2> speed{},jump{};
        bool both=true;
        for(unsigned i=0;i<2;++i){
            const auto key=k(i+1);const float sign=i==0?1.f:-1.f;
            const auto q=h.w.pose(key);const auto g=h.w.ground(key);
            const bool loaded=g.support==bob&&g.nz>=.7f&&g.normalImpulse>0;
            both&=loaded;
            if(loaded){
                ++seen[i];auto v=h.w.pointVelocity(bob,g.point);
                maxSpeed=std::max(maxSpeed,std::hypot(v.x,v.z));
                maxPointError=std::max(maxPointError,std::hypot(v.x-g.pointVelocity.x,v.z-g.pointVelocity.z));
                // Neutral relative motor while supported, not a velocity override.
            }else if(!jumped[i]){
                speed[i]=-sign*180.f;
                const float side=sign*(q.p.x-neutralX);
                if(side<=205.f&&side>=190.f&&-sign*q.v.x>=120.f&&g.support==floors[i]){
                    jumped[i]=true;jump[i]=560.f;
                    std::cout<<"H_DUAL_TAKEOFF role="<<i<<" frame="<<h.w.tick()<<" offset="<<side<<std::endl;
                }
            }else{
                const float dx=neutralX+sign*70.f-q.p.x;
                speed[i]=std::clamp(dx*5.f,-180.f,180.f);
            }
        }
        auto a=h.w.pose(k(1)),b=h.w.pose(k(2));
        minSeparation=std::min(minSeparation,std::hypot(a.p.x-b.p.x,a.p.z-b.p.z));
        if(both){
            if(!firstBoth)firstBoth=h.w.tick();
            ++streak;longest=std::max(longest,streak);
            std::cout<<"H_DUAL_LOAD frame="<<h.w.tick()<<" load0="<<h.w.ground(k(1)).normalImpulse
                <<" load1="<<h.w.ground(k(2)).normalImpulse<<" x0="<<a.p.x<<" x1="<<b.p.x
                <<" omega="<<h.w.pose(bob).omega<<std::endl;
            if(streak>=10)break;
        }else streak=0;
        tick(speed,jump);
    }
    std::cout<<"H_DUAL_SUPPORT jump_role="<<jumpRole<<" first_both="<<firstBoth<<" longest="<<longest
        <<" samples0="<<seen[0]<<" samples1="<<seen[1]<<" max_point_speed="<<maxSpeed
        <<" min_center_separation="<<minSeparation<<" point_velocity_error="<<maxPointError<<std::endl;
    check("both independent real input edges launched",jumped[0]&&jumped[1]);
    check("ten consecutive actual simultaneously loaded common ticks",longest>=10&&maxPointError<=.02f);
    check("both actual contacts at separate payload points",std::abs(h.w.ground(k(1)).point.x-h.w.ground(k(2)).point.x)>30.f);
    auto regNow=h.registry();for(auto& m:regNow.members)m.lastCommand=h.w.tick();
    for(unsigned i=0;i<2;++i){
        auto pkt=h.runtime->captureSelected(regNow,256+i,roster);
        check("each independently addressed actual packet includes shared same-frame assembly",pkt&&pkt->seed.frame==h.w.tick()&&wire::encode(*pkt,P::Attached));
    }
    const auto at=h.w.tick();const auto hash=h.w.stateHash();
    using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
    const auto bound=h.runtime->bundle()->bound;
    auto snap=Codec::encode(bound,Kind::Snapshot);
    f::a2::j3wire::Identity identity{bound->finalRoot->config(),reg,1,9,{{0,0},1,2}};
    auto capture=[&](unsigned role){
        auto r=h.registry();for(auto& m:r.members)m.lastCommand=h.w.tick();
        return h.runtime->captureSelected(r,256+role,roster);
    };
    auto makeReplica=[&](unsigned role){
        return std::make_unique<c::ClientReplica>(256+role,std::make_unique<R>(std::make_unique<Mock>()),true,true,
            std::make_shared<const c::AttachedAdmission>(*expected),P::Attached,P::Attached);
    };
    auto install=[&](c::ClientReplica& client,const wire::Bytes& bytes){
        auto verified=snap?Codec::decode(*snap,identity,{},true):Codec::Decoded{};
        return verified.value&&client.stage(verified.value,bytes,roster)==j::Code::Pending&&
            client.pump(roster)==j::Code::Pending&&client.pump(roster)==j::Code::Ok&&
            client.alignAuthority(bytes,roster)&&client.interactive()&&client.confirmedFrame()==at;
    };
    std::array<wire::Bytes,2> actualBytes;
    std::array<std::unique_ptr<c::ClientReplica>,2> clients;
    for(unsigned i=0;i<2;++i){
        auto pkt=capture(i);auto bytes=pkt?wire::encode(*pkt,P::Attached):std::nullopt;
        check("actual independently addressed dual-loaded receipt at same frame",bytes&&pkt->seed.frame==at);
        actualBytes[i]=*bytes;
    }
    for(unsigned i=0;i<2;++i){
        auto wrong=makeReplica(i);
        auto v=snap?Codec::decode(*snap,identity,{},true):Codec::Decoded{};
        check("foreign recipient actual packet cannot admit local prediction",
            v.value&&wrong->stage(v.value,actualBytes[1-i],roster)!=j::Code::Pending&&!wrong->interactive());
        clients[i]=makeReplica(i);
        check("correct per-recipient canonical field and actual NP receipt align",install(*clients[i],actualBytes[i]));
        check("cold load has no cached physical support, no manufactured load",!clients[i]->ground(k(i+1),roster).support.id);
    }
    check("portable replica setup never changes the common authority state",h.w.tick()==at&&h.w.stateHash()==hash);
    auto poseIn=[](const topology::Seed& seed,Key key)->Pose{
        auto i=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& b){return b.key==key;});
        if(i==seed.bodies.end())throw std::runtime_error("missing retained body");
        return i->pose;
    };
    auto intentIn=[](const topology::Seed& seed,Key key)->Input{
        auto i=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& m){return m.capsule==key;});
        if(i==seed.members.end())throw std::runtime_error("missing retained member");
        return i->last;
    };
    auto dist=[](XZ a,XZ b){return std::hypot(a.x-b.x,a.z-b.z);};
    for(unsigned i=0;i<2;++i){
        check("one actual local input only",clients[i]->advance({k(i+1),0,int(i)==jumpRole?700.f:0.f,false},roster));
        const auto* pred=clients[i]->gameplay(roster);
        check("prediction advances one frame without advancing authenticated receipt",pred&&pred->frame==at+1&&clients[i]->confirmedFrame()==at);
        check("local jump belongs only to its own recipient; remote jump never extrapolated",
            intentIn(*pred,k(i+1)).jump==(int(i)==jumpRole?700.f:0.f)&&
            intentIn(*pred,k(2-i)).jump==0.f);
    }
    std::array<float,2> jump{};jump[jumpRole]=700.f;
    tick({},jump);
    check("same actual common authority step once, not one tick per recipient",h.w.tick()==at+1);
    float peerError=0;
    for(unsigned i=0;i<2;++i){
        const auto* pred=clients[i]->gameplay(roster);
        auto actual=capture(i);auto bytes=actual?wire::encode(*actual,P::Attached):std::nullopt;
        check("actual authority captures both input identities",bytes&&actual->seed.frame==at+1&&
            intentIn(actual->seed,k(jumpRole+1)).jump==700.f&&intentIn(actual->seed,k(2-jumpRole)).jump==0.f);
        const auto p=poseIn(*pred,k(i+1)),a=h.w.pose(k(i+1));
        const auto pb=poseIn(*pred,bob),ab=h.w.pose(bob);
        const float vzError=std::abs(p.v.z-a.v.z);
        if(int(i)!=jumpRole)peerError=vzError;
        std::cout<<"H_DUAL_MP_LOCAL jump_role="<<jumpRole<<" recipient="<<256+i
            <<" pawn_pred_vz="<<p.v.z<<" pawn_authority_vz="<<a.v.z<<" pawn_vz_error="<<vzError
            <<" pawn_pos_error_cm="<<dist(p.p,a.p)<<" payload_vz_error="<<std::abs(pb.v.z-ab.v.z)
            <<" payload_pos_error_cm="<<dist(pb.p,ab.p)<<std::endl;
        check("actual fresh same-recipient authority correction",clients[i]->alignAuthority(*bytes,roster)&&
            clients[i]->confirmedFrame()==at+1);
        const auto* corrected=clients[i]->gameplay(roster);
        check("correction restores both actual pawn poses and shared payload",
            corrected&&corrected->frame==at+1&&
            dist(poseIn(*corrected,k(1)).p,h.w.pose(k(1)).p)<.001f&&
            dist(poseIn(*corrected,k(2)).p,h.w.pose(k(2)).p)<.001f&&
            dist(poseIn(*corrected,bob).p,h.w.pose(bob).p)<.001f&&
            intentIn(*corrected,k(jumpRole+1)).jump==700.f);
        check("next ordinary neutral prediction does not repeat either prior jump command",
            clients[i]->advance({k(i+1),0,0,false},roster)&&clients[i]->gameplay(roster)&&
            clients[i]->gameplay(roster)->frame==at+2&&
            intentIn(*clients[i]->gameplay(roster),k(1)).jump==0.f&&
            intentIn(*clients[i]->gameplay(roster),k(2)).jump==0.f);
        clients[i]->closeMembership();
        check("terminal close denies future commands and queries",!clients[i]->gameplay(roster)&&
            !clients[i]->advance({k(i+1),0,0,false},roster));
    }
    check("remote jump creates observed local prediction risk, corrected by actual receipt",peerError>1.f);
}
int main(){
    int failed=0;
    for(int role=0;role<2;++role)try{trial(role);}catch(const std::exception& e){++failed;std::cerr<<"H_DUAL_MP_ABORT role="<<role<<" "<<e.what()<<std::endl;}
    std::cout<<"H_DUAL_MP_RESULT roles="<<2-failed<<"/2 assertions="<<total-fail<<"/"<<total<<std::endl;
    return failed?1:0;
}
