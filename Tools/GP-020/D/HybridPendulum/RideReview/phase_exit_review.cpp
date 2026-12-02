// H-2: phase-conditioned jump from actual moving support, not R03.
// Same previously verified approach, unchanged 700cm/s jump and original gates.
// No product action gating: this merely chooses an experimental input tick.
// Same pinned common owner, canonical terrain, clock, body and wire profile.
// No native action, new transport, force-spawn or runtime H3 authorization.
#include "support_fixture.h"
#include "J3AttachedFixture32.h"
#include "J3FixedProfile32.h"
#include "Physics2D/GP020HybridPendulum/Presentation32.h"
using P=wire::Profile;
using namespace d32::topology;
static float top(const Pose& q,XZ half){
    return q.p.z+std::abs(std::sin(q.angle))*half.x+std::abs(std::cos(q.angle))*half.z;
}
struct Exit {
    uint64_t frame=0,hash=0;
    float startZ=0,startVz=0,firstVz=0,maxVz=0,peakRise=0;
    Pose firstBob{};
    float firstRelativeVz=0,startSupportVz=0;
    int firstLoss=-1,airborne=0,longestAir=0,supportTicks=0;
};
static Exit trial(int role,bool jump){
    const auto who=k(role+1),bob=k(12);
    const float sign=role==0?1.f:-1.f;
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
    auto tick=[&](float speed=0,float jump=0,bool motor=false){
        auto n=h.clock->nextNative();
        for(const auto& m:roster){
            Input in{m.capsule,m.capsule==who?speed:0.f,m.capsule==who?jump:0.f,m.capsule==who&&(motor||std::abs(speed)>0)};
            if(h.clock->submit(n,in)!=SubmitResult::Accepted)throw std::runtime_error("real input admission");
        }
        if(!h.step(1))throw std::runtime_error("real common step");
    };
    for(int i=0;i<51;++i){tick();h.runtime->pump();}
    h.mock->holdVisibility=false;
    for(int i=0;i<4;++i)h.runtime->pump();
    check("actual alternate field finalize at common frame52",h.runtime->finalizeAttached(h.registry(),257,roster,h.ev)&&h.w.tick()==52);
    c::TransferId ch{17,1,9,257,1,0,0};
    c::FixedProfile contract(ch,std::make_shared<const c::AttachedAdmission>(*expected),P::Attached,P::Attached);
    const auto start=h.w.pose(who);
    const auto floor=h.w.ground(who);
    const float neutralX=h.w.pose(bob).p.x;
    const auto half=a->descriptor.payloadHalf;
    check("actual floor start",floor.support.id&&floor.support!=bob&&floor.nz>=.7f&&std::abs(start.v.z)<.1f);
    bool takeoff=false;
    for(int i=0;i<70;++i){
        auto q=h.w.pose(who);
        const float side=sign*(q.p.x-neutralX);
        if(side<=205.f&&side>=190.f&&-sign*q.v.x>=120.f&&h.w.ground(who).support==floor.support){
            std::cout<<"H_RIDE_TAKEOFF role="<<role<<" frame="<<h.w.tick()<<" offset_cm="<<side
                <<" vx_cmps="<<q.v.x<<" z_cm="<<q.p.z<<std::endl;
            tick(-sign*180.f,560.f,true);takeoff=true;break;
        }
        if(side<190.f)break;
        tick(-sign*180.f,0,true);
    }
    check("low-impact approach launches through actual bounded drive and jump",takeoff);
    float peak=start.p.z,maxPointError=0,maxPointSpeed=0,maxLandingSpeed=0;
    int streak=0,longest=0,samples=0;uint64_t firstSupport=0;
    bool leftFloor=false,eligible=false;float minSide=1000.f;
    for(int i=0;i<180;++i){
        auto q=h.w.pose(who),p=h.w.pose(bob);auto g=h.w.ground(who);
        peak=std::max(peak,q.p.z);leftFloor|=g.support!=floor.support;
        minSide=std::min(minSide,sign*(q.p.x-p.p.x));
        if(g.support==bob&&g.nz>=.7f&&g.normalImpulse>0){
            if(!firstSupport){firstSupport=h.w.tick();maxLandingSpeed=std::abs(q.v.z-g.pointVelocity.z);
                std::cout<<"H_RIDE_FIRST_SUPPORT role="<<role<<" frame="<<firstSupport<<" pawn_x="<<q.p.x
                    <<" pawn_z="<<q.p.z<<" pawn_vz="<<q.v.z<<" payload_angle="<<p.angle
                    <<" relative_vz_cmps="<<maxLandingSpeed<<std::endl;}
            ++streak;++samples;longest=std::max(longest,streak);
            const auto v=h.w.pointVelocity(bob,g.point);
            maxPointError=std::max(maxPointError,std::hypot(v.x-g.pointVelocity.x,v.z-g.pointVelocity.z));
            maxPointSpeed=std::max(maxPointSpeed,std::hypot(v.x,v.z));
            // Distinct phase hypothesis: first actual supported frame with
            // non-descending point motion after five consecutive load samples.
            // Five is precondition of this early-jump experiment, NOT a new
            // acceptance or replacement of the prior 15-tick ride proof.
            std::cout<<"H_PHASE_CONTACT role="<<role<<" frame="<<h.w.tick()<<" streak="<<streak<<" support_vz="<<g.pointVelocity.z<<" pawn_vz="<<q.v.z<<std::endl;
            if(streak>=5&&g.pointVelocity.z>=0.f){eligible=true;break;}
            tick(0,0,false); // actual relative support braking, not world-space velocity override
        }else{
            streak=0;
            if(firstSupport&&g.support==floor.support)break;
            // Do not chase an assembly swung sideways by impact. Real bounded
            // motor target toward one side of neutral top, not into central rod.
            const float dx=neutralX+sign*70.f-q.p.x;
            tick(std::clamp(dx*5.f,-180.f,180.f),0,true);
        }
    }
    std::cout<<"H_RIDE_MEASURE role="<<role<<" first_support="<<firstSupport<<" samples="<<samples
        <<" longest_consecutive="<<longest<<" peak_center_cm="<<peak<<" end_center_cm="<<h.w.pose(who).p.z
        <<" min_side_cm="<<minSide<<" payload_top_cm="<<top(h.w.pose(bob),half)
        <<" landing_relative_vz_cmps="<<maxLandingSpeed<<" max_point_speed_cmps="<<maxPointSpeed
        <<" point_velocity_error_cmps="<<maxPointError<<std::endl;
    check("actual low-impact floor approach reaches moving support",leftFloor&&firstSupport&&samples>0);
    check("actual non-descending support phase after consecutive load",eligible&&longest>=5&&maxPointSpeed>1.f&&maxPointError<=.02f);
    // The approach is the exact accepted row48 ride, reused only as
    // a prerequisite. Compare the next 30 REAL common frames, no rewind,
    // pose injection or new solver path. Same controls except jump edge.
    const auto initial=h.w.pose(who);
    const auto g0=h.w.ground(who);
    check("exit starts from actual non-descending point support",g0.support==bob&&g0.normalImpulse>0&&streak>=5&&g0.pointVelocity.z>=0.f);
    Exit out;out.frame=h.w.tick();out.hash=h.w.stateHash();
    out.startZ=initial.p.z;out.startVz=initial.v.z;out.maxVz=initial.v.z;out.startSupportVz=g0.pointVelocity.z;
    const auto supportLocal=b2Body_GetLocalPoint(h.w.nativeBody(bob),meters(g0.point));
    std::cout<<"H_PHASE_EXIT_START role="<<role<<" input_jump="<<jump
        <<" frame="<<out.frame<<" pawn_z_cm="<<out.startZ<<" pawn_vz_cmps="<<out.startVz
        <<" support_vz_cmps="<<g0.pointVelocity.z<<" support_nz="<<g0.nz<<std::endl;
    int airStreak=0;
    for(int i=1;i<=30;++i){
        tick(0,i==1&&jump?700.f:0.f,false);
        const auto q=h.w.pose(who),body=h.w.pose(bob);
        const auto g=h.w.ground(who);
        out.maxVz=std::max(out.maxVz,q.v.z);
        out.peakRise=std::max(out.peakRise,q.p.z-out.startZ);
        if(i==1){
            out.firstVz=q.v.z;out.firstBob=body;
            const auto bp=b2Body_GetWorldPoint(h.w.nativeBody(bob),supportLocal);
            out.firstRelativeVz=q.v.z-cm(b2Body_GetWorldPointVelocity(h.w.nativeBody(bob),bp)).z;
        }
        if(g.support==bob)++out.supportTicks;
        else if(out.firstLoss<0)out.firstLoss=i;
        if(!g.support.id){++airStreak;++out.airborne;out.longestAir=std::max(out.longestAir,airStreak);}
        else airStreak=0;
    }
    std::cout<<"H_PHASE_EXIT role="<<role<<" input_jump="<<jump
        <<" first_vz_cmps="<<out.firstVz<<" first_relative_vz_cmps="<<out.firstRelativeVz
        <<" peak_vz_cmps="<<out.maxVz<<" peak_rise_cm="<<out.peakRise
        <<" first_loss_tick="<<out.firstLoss<<" support_ticks="<<out.supportTicks
        <<" airborne_ticks="<<out.airborne<<" longest_air="<<out.longestAir<<std::endl;
    return out;
}
int main(){
    int failed=0;
    for(int role=0;role<2;++role)try{
        auto j=trial(role,true),n=trial(role,false);
        check("paired experiments start at identical actual completed frame and state hash",
            j.frame==n.frame&&j.hash==n.hash&&j.startZ==n.startZ&&j.startVz==n.startVz&&j.startSupportVz==n.startSupportVz);
        const float dv=j.firstVz-n.firstVz;
        const float db=std::hypot(j.firstBob.v.x-n.firstBob.v.x,j.firstBob.v.z-n.firstBob.v.z);
        const float dw=j.firstBob.omega-n.firstBob.omega;
        const bool early=j.firstLoss>0&&(n.firstLoss<0||j.firstLoss<n.firstLoss);
        std::cout<<"H_PHASE_EXIT_CONTROL role="<<role<<" pawn_delta_vz_cmps="<<dv
            <<" payload_delta_v_cmps="<<db<<" payload_delta_omega="<<dw
            <<" earlier_loss="<<early<<" peak_rise_delta_cm="<<j.peakRise-n.peakRise<<std::endl;
        check("jump input causes incremental upward response and reciprocal moving payload reaction",
            dv>10.f&&(db>1.f||std::abs(dw)>.01f));
        check("actual positive ascent, height gain and sustained airborne interval",
            j.maxVz>10.f&&j.peakRise>5.f&&j.longestAir>=5&&j.firstLoss>0);
        check("jump separates earlier than matched neutral control",early);
    }catch(const std::exception& e){++failed;std::cerr<<"H_PHASE_EXIT_ABORT role="<<role<<" "<<e.what()<<std::endl;}
    std::cout<<"H_PHASE_EXIT_RESULT roles="<<2-failed<<"/2"<<std::endl;
    return failed?1:0;
}
