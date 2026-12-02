// H-2: low-impact floor approach and sustained ride, not R03.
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
struct DriveResult {
    uint64_t frame=0,hash=0;
    float firstRelative=0,firstRelativeDelta=0,startLocalX=0,endLocalX=0;
    Pose firstBob{};
    unsigned supported=0;
};
static DriveResult trial(int role,bool drive){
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
    // Exact low-impact approach until the FIRST actual loaded support.
    // The following motor command is the only changed-risk part. Do not
    // restart or preposition the rider and do not manufacture a contact.
    bool landed=false;
    for(int i=0;i<180;++i){
        auto q=h.w.pose(who);auto g=h.w.ground(who);
        if(g.support==bob&&g.nz>=.7f&&g.normalImpulse>0){landed=true;break;}
        const float dx=neutralX+sign*70.f-q.p.x;
        tick(std::clamp(dx*5.f,-180.f,180.f),0,true);
    }
    check("actual loaded support before new motor command",landed);
    auto g0=h.w.ground(who);
    auto q0=h.w.pose(who);
    const auto body=h.w.nativeBody(bob);
    const auto supportLocal=b2Body_GetLocalPoint(body,meters(g0.point));
    const auto capsuleLocal=[&](){return cm(b2Body_GetLocalPoint(body,meters(h.w.pose(who).p)));};
    const XZ tangent{g0.nz,-g0.nx};
    auto relative=[&](){
        const auto q=h.w.pose(who);
        const auto pt=b2Body_GetWorldPoint(body,supportLocal);
        const auto v=cm(b2Body_GetWorldPointVelocity(body,pt));
        return (q.v.x-v.x)*tangent.x+(q.v.z-v.z)*tangent.z;
    };
    DriveResult out;out.frame=h.w.tick();out.hash=h.w.stateHash();
    out.startLocalX=capsuleLocal().x;
    const float r0=relative();
    // Measured prior r0 approximately -sign*177 cm/s. A -sign*250
    // target intentionally reverses the initial velocity error relative to
    // zero; this is a discriminating experiment for saturation, not tuning.
    const float target=drive?-sign*250.f:0.f;
    check("initial driven and neutral target errors have opposing signs",
        -sign*r0>120.f&&-sign*r0<230.f&&(-sign*250.f-r0)*(-r0)<0.f);
    for(int i=1;i<=6;++i){
        // Bounded ordinary relative drive; no transform write, no new force
        // source, no adding the support point velocity to the input.
        tick(target,0,drive);
        const auto g=h.w.ground(who);
        if(g.support==bob&&g.nz>=.7f&&g.normalImpulse>0)++out.supported;
        if(i==1){out.firstRelative=relative();out.firstRelativeDelta=out.firstRelative-r0;out.firstBob=h.w.pose(bob);}
    }
    out.endLocalX=capsuleLocal().x;
    std::cout<<"H_RIDE_DRIVE role="<<role<<" input_drive="<<drive<<" start_frame="<<out.frame
        <<" start_rel_cmps="<<r0<<" target_cmps="<<target<<" first_rel_cmps="<<out.firstRelative
        <<" support_ticks="<<out.supported<<" local_dx_cm="<<out.endLocalX-out.startLocalX<<std::endl;
    return out;
}
int main(){
    int failed=0;
    for(int role=0;role<2;++role)try{
        auto m=trial(role,true),n=trial(role,false);
        const float sign=role==0?1.f:-1.f;
        check("both real trials start at identical support frame and world hash",
            m.frame==n.frame&&m.hash==n.hash&&m.startLocalX==n.startLocalX);
        const float relativeDelta=-sign*(m.firstRelative-n.firstRelative);
        const float localDx=-sign*((m.endLocalX-m.startLocalX)-(n.endLocalX-n.startLocalX));
        const float bodyDelta=std::hypot(m.firstBob.v.x-n.firstBob.v.x,m.firstBob.v.z-n.firstBob.v.z);
        const float angularDelta=m.firstBob.omega-n.firstBob.omega;
        std::cout<<"H_RIDE_DRIVE_CONTROL role="<<role<<" inward_relative_delta_cmps="<<relativeDelta
            <<" inward_local_delta_cm="<<localDx<<" payload_delta_v_cmps="<<bodyDelta
            <<" payload_delta_omega="<<angularDelta<<" drive_support_ticks="<<m.supported
            <<" neutral_support_ticks="<<n.supported<<std::endl;
        check("actual supported drive changes relative motion in commanded direction",
            relativeDelta>1.f&&localDx>.1f);
        check("actual moving payload reacts to the same drive",
            bodyDelta>.1f||std::abs(angularDelta)>.01f);
        check("ordinary movement keeps actual support during all six test ticks",
            m.supported==6&&n.supported==6);
    }catch(const std::exception& e){++failed;std::cerr<<"H_RIDE_DRIVE_ABORT role="<<role<<" "<<e.what()<<std::endl;}
    std::cout<<"H_RIDE_DRIVE_RESULT roles="<<2-failed<<"/2"<<std::endl;
    return failed?1:0;
}
