// F03 changed risk: both natural capsules load the SAME moving assembly,
// then one recipient jumps, compared with identical neutral control.
// Existing canonical owner/clock, native observed capsule dimensions.
// No new physics ownership, no forced movement, no live H3.
#include "support_fixture.h"
#include "J3AttachedFixture32.h"
#include "J3FixedProfile32.h"
#include <array>
using P=wire::Profile;
using namespace d32::topology;
struct Sample{
    uint64_t frame=0,hash=0;
    std::array<Pose,2> initial{},after{};
    std::array<unsigned,2> airborne{};
    std::array<float,2> load{},rise{};
    Pose bob{};
};
static Sample trial(int jumpRole){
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
    Sample out;out.frame=h.w.tick();out.hash=h.w.stateHash();
    for(unsigned i=0;i<2;++i){out.initial[i]=h.w.pose(k(i+1));out.load[i]=h.w.ground(k(i+1)).normalImpulse;}
    for(int n=1;n<=30;++n){
        std::array<float,2> jump{};if(n==1&&jumpRole>=0)jump[jumpRole]=700.f;
        tick({},jump);
        for(unsigned i=0;i<2;++i){
            const auto q=h.w.pose(k(i+1));
            if(n==1)out.after[i]=q;
            out.rise[i]=std::max(out.rise[i],q.p.z-out.initial[i].p.z);
            if(!h.w.ground(k(i+1)).support.id)++out.airborne[i];
        }
        if(n==1)out.bob=h.w.pose(bob);
    }
    std::cout<<"H_DUAL_EXIT role="<<jumpRole<<" frame="<<out.frame<<" vz0="<<out.after[0].v.z
        <<" vz1="<<out.after[1].v.z<<" rise0="<<out.rise[0]<<" rise1="<<out.rise[1]
        <<" air0="<<out.airborne[0]<<" air1="<<out.airborne[1]<<" bob_vz="<<out.bob.v.z
        <<" bob_omega="<<out.bob.omega<<std::endl;
    return out;
}
int main(){try{
    auto neutral=trial(-1);
    for(int role=0;role<2;++role){
        auto action=trial(role);
        check("same exact dual-loaded frame/hash before changed input",action.frame==neutral.frame&&action.hash==neutral.hash);
        const float delta=action.after[role].v.z-neutral.after[role].v.z;
        const float bobDelta=std::hypot(action.bob.v.x-neutral.bob.v.x,action.bob.v.z-neutral.bob.v.z);
        const float omega=action.bob.omega-neutral.bob.omega;
        const float peerDelta=action.after[1-role].v.z-neutral.after[1-role].v.z;
        std::cout<<"H_DUAL_CONTROL role="<<role<<" pawn_delta_vz="<<delta<<" peer_delta_vz="<<peerDelta
            <<" bob_delta_v="<<bobDelta<<" bob_delta_omega="<<omega<<std::endl;
        check("actual single recipient jump and reciprocal shared assembly response",delta>10.f&&(bobDelta>1.f||std::abs(omega)>.01f));
        check("original upward velocity and rise gate with other rider present",action.after[role].v.z>10.f&&action.rise[role]>5.f&&action.airborne[role]>=5);
    }
    std::cout<<"H_DUAL_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;
}catch(const std::exception& e){std::cerr<<"H_DUAL_ABORT "<<e.what()<<std::endl;return 1;}}
