// F03 changed risk: simultaneous jump edges on two actually loaded pawns.
// Compare submission order and mirrored physical sides; report any key-order bias.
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
    Pose bob{};std::array<wire::Bytes,2> afterBytes{};uint64_t afterHash=0;
};
static Sample trial(bool reverse,bool mirror){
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
    check("both actors start beside assembly, before common startup",h.init(500,stage,reserve,true,spec.overhead,mirror?-890.f:-390.f,mirror?-390.f:-890.f));

    auto tick=[&](std::array<float,2> speed={},std::array<float,2> jump={}){
        const auto n=h.clock->nextNative();
        for(unsigned j=0;j<2;++j){
            const unsigned i=reverse?1-j:j;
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
            const auto key=k(i+1);const float sign=(i==0?1.f:-1.f)*(mirror?-1.f:1.f);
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
    std::cout<<"H_SIMULTANEOUS_SUPPORT mirror="<<mirror<<" reverse="<<reverse<<" first_both="<<firstBoth<<" longest="<<longest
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
        std::array<float,2> jump{};if(n==1)jump={700.f,700.f};
        tick({},jump);
        for(unsigned i=0;i<2;++i){
            const auto q=h.w.pose(k(i+1));
            if(n==1)out.after[i]=q;
            out.rise[i]=std::max(out.rise[i],q.p.z-out.initial[i].p.z);
            if(!h.w.ground(k(i+1)).support.id)++out.airborne[i];
        }
        if(n==1){
            out.bob=h.w.pose(bob);out.afterHash=h.w.stateHash();
            auto reg=h.registry();for(auto& m:reg.members)m.lastCommand=h.w.tick();
            for(unsigned i=0;i<2;++i){
                auto pkt=h.runtime->captureSelected(reg,256+i,roster);
                auto bytes=pkt?wire::encode(*pkt,P::Attached):std::nullopt;
                check("same common tick carries both actual independent jump edges",bytes&&pkt->seed.frame==out.frame+1&&
                    pkt->seed.members[0].last.jump==700.f&&pkt->seed.members[1].last.jump==700.f);
                out.afterBytes[i]=*bytes;
            }
        }
        if(n==2){
            auto reg=h.registry();for(auto& m:reg.members)m.lastCommand=h.w.tick();
            auto pkt=h.runtime->captureSelected(reg,257,roster);
            check("ordinary next tick has neither repeated jump command",pkt&&pkt->seed.frame==out.frame+2&&
                pkt->seed.members[0].last.jump==0.f&&pkt->seed.members[1].last.jump==0.f);
        }
    }
    std::cout<<"H_SIMULTANEOUS_EXIT mirror="<<mirror<<" reverse="<<reverse<<" frame="<<out.frame<<" vz0="<<out.after[0].v.z
        <<" vz1="<<out.after[1].v.z<<" rise0="<<out.rise[0]<<" rise1="<<out.rise[1]
        <<" air0="<<out.airborne[0]<<" air1="<<out.airborne[1]<<" bob_vz="<<out.bob.v.z
        <<" bob_omega="<<out.bob.omega<<std::endl;
    return out;
}
int main(){try{
    auto a=trial(false,false),b=trial(true,false);
    check("reverse delivery order does not alter exact initial loaded history",a.frame==b.frame&&a.hash==b.hash);
    check("reverse delivery order does not alter actual post-jump state or either packet",
        a.afterHash==b.afterHash&&a.afterBytes==b.afterBytes&&a.rise==b.rise&&a.airborne==b.airborne);
    auto m=trial(false,true);
    // Geometry mirrored, keys unchanged: expose any stable key-order effect,
    // do not assert ideal simultaneous impulse equality or retune solver.
    std::cout<<"H_SIMULTANEOUS_ORDER normal_vz0="<<a.after[0].v.z<<" normal_vz1="<<a.after[1].v.z
        <<" mirror_vz0="<<m.after[0].v.z<<" mirror_vz1="<<m.after[1].v.z
        <<" key0_minus_key1_normal="<<a.after[0].v.z-a.after[1].v.z
        <<" key0_minus_key1_mirror="<<m.after[0].v.z-m.after[1].v.z
        <<" normal_omega="<<a.bob.omega<<" mirror_omega="<<m.bob.omega<<std::endl;
    for(const auto* v:{&a,&b,&m})for(unsigned i=0;i<2;++i)
        check("both real simultaneous departures meet original upward/rise/airborne gate",
            v->after[i].v.z>10.f&&v->rise[i]>5.f&&v->airborne[i]>=5);
    std::cout<<"H_SIMULTANEOUS_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;
}catch(const std::exception& e){std::cerr<<"H_SIMULTANEOUS_ABORT "<<e.what()<<std::endl;return 1;}}
