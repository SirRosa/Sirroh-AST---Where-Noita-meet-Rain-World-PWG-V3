// H-2: distinct portable floor-to-moving-support experiment, not R03.
// Same pinned common owner, canonical terrain, clock, body and wire profile.
// No native action, new transport, force-spawn or runtime H3 authorization.
#include "support_fixture.h"
#include "J3AttachedFixture32.h"
#include "J3FixedProfile32.h"
#include "Physics2D/GP020HybridPendulum/Presentation32.h"
using P=wire::Profile;
using namespace d32::topology;
static c::NPStamp stamp(const wire::Packet& p){
    const auto& s=p.seed;auto m=std::find_if(s.members.begin(),s.members.end(),[&](const auto& a){return a.player==s.ownPlayer;});
    return {int32_t(s.epoch),int32_t(s.frame),int32_t(s.revision),int32_t(s.geometryRevision),int32_t(s.nativeOrigin),
        m==s.members.end()?0:int32_t(m->capsule.id),true};
}
static float top(const Pose& q,XZ half){
    return q.p.z+std::abs(std::sin(q.angle))*half.x+std::abs(std::cos(q.angle))*half.z;
}
struct ExitResult {
    uint64_t frame=0,hash=0;
    float beforeVz=0,afterVz=0,maxVz=0;
    Pose afterPayload{};
    bool detached=false;
};
static ExitResult trial(int role,bool issueJump){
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
    check("both actors start beside assembly, before common startup",h.init(500,stage,reserve,true,spec.overhead,-508.f,-772.f));
    auto tick=[&](float speed=0,float jump=0){
        auto n=h.clock->nextNative();
        for(const auto& m:roster){
            Input in{m.capsule,m.capsule==who?speed:0.f,m.capsule==who?jump:0.f,m.capsule==who&&std::abs(speed)>0};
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
    check("real takeoff on floor rather than preplaced on payload",floor.support.id&&floor.support!=bob&&floor.nz>=.7f&&std::abs(start.v.z)<.1f);
    const auto half=a->descriptor.payloadHalf;
    float peak=start.p.z,maxPointError=0;int samples=0;bool crossing=false,leftFloor=false,landed=false;
    uint64_t supportFrame=0;
    int contactLogs=0;const float neutralX=h.w.pose(bob).p.x;
    tick(0,700.f); // same bounded portable input as predecessor vertical control
    for(int i=0;i<120;++i){
        auto q=h.w.pose(who),p=h.w.pose(bob);
        auto g=h.w.ground(who);
        peak=std::max(peak,q.p.z);
        leftFloor|=g.support!=floor.support;
        if(!crossing&&q.p.z>top(p,half)+roster[role].half+8.f){
            crossing=true;
            std::cout<<"H_SUPPORT_CROSS role="<<role<<" frame="<<h.w.tick()<<" pawn_x="<<q.p.x<<" pawn_z="<<q.p.z
                <<" payload_top="<<top(p,half)<<std::endl;
        }
        auto bobContact=h.w.pair(who,bob),rodContact=h.w.pair(who,k(11));
        if((bobContact.impulse>0||rodContact.impulse>0)&&contactLogs<8){
            ++contactLogs;
            std::cout<<"H_SUPPORT_CONTACT role="<<role<<" frame="<<h.w.tick()<<" pawn_x="<<q.p.x<<" pawn_z="<<q.p.z
                <<" pawn_vx="<<q.v.x<<" pawn_vz="<<q.v.z<<" payload_x="<<p.p.x<<" payload_top="<<top(p,half)
                <<" payload_angle="<<p.angle<<" bob_impulse="<<bobContact.impulse<<" rod_impulse="<<rodContact.impulse
                <<" ground_id="<<g.support.id<<" ground_nz="<<g.nz<<std::endl;
        }
        if(g.support==bob&&g.nz>=.7f&&g.normalImpulse>0){
            ++samples;supportFrame=h.w.tick();
            const XZ v{p.v.x-p.omega*(g.point.z-p.p.z),p.v.z+p.omega*(g.point.x-p.p.x)};
            maxPointError=std::max(maxPointError,std::hypot(v.x-g.pointVelocity.x,v.z-g.pointVelocity.z));
            landed=true;break;
        }
        // Only ordinary bounded input, never change the pose or velocity.
        float target=neutralX+sign*60.f; // do not chase a body knocked sideways
        const float speed=crossing&&std::abs(target-q.p.x)>2.f?std::clamp((target-q.p.x)*5.f,-350.f,350.f):0.f;
        tick(speed);
    }
    std::cout<<"H_SUPPORT_ACCESS role="<<role<<" overhead_row="<<spec.overhead
        <<" start_x_cm="<<start.p.x<<" takeoff_z_cm="<<start.p.z<<" peak_z_cm="<<peak
        <<" end_x_cm="<<h.w.pose(who).p.x<<" end_z_cm="<<h.w.pose(who).p.z
        <<" payload_top_cm="<<top(h.w.pose(bob),half)<<" crossed="<<crossing
        <<" left_floor="<<leftFloor<<" support_samples="<<samples<<" support_frame="<<supportFrame
        <<" point_velocity_error_cmps="<<maxPointError<<std::endl;
    check("actual floor launch reaches physical payload support",crossing&&leftFloor&&landed&&samples>0);
    check("support velocity belongs to actual rotating body point",maxPointError<=.02f);
    auto registry=h.registry();for(auto& m:registry.members)m.lastCommand=h.w.tick();
    if(issueJump)for(uint64_t recipient:{256ull,257ull}){
        auto packet=h.runtime->captureSelected(registry,recipient,roster);
        auto bytes=packet?wire::encode(*packet,P::Attached):std::nullopt;
        check("support-frame receipt is current, valid attached NP5 for recipient",
            packet&&bytes&&packet->seed.frame==supportFrame&&c::npSyntax(*bytes,c::AttachedNP,stamp(*packet)));
        if(recipient==257)check("independent remote admission of real support-frame receipt",
            bool(contract.decodeNP(*bytes,c::AttachedNP,stamp(*packet),roster)));
    }
    const auto before=h.w.pose(who);
    ExitResult result;result.frame=h.w.tick();result.hash=h.w.stateHash();result.beforeVz=before.v.z;
    tick(0,issueJump?550.f:0.f);
    result.afterVz=h.w.pose(who).v.z;result.afterPayload=h.w.pose(bob);
    result.maxVz=result.afterVz;
    for(int i=0;i<15;++i){
        result.detached|=h.w.ground(who).support!=bob;
        result.maxVz=std::max(result.maxVz,h.w.pose(who).v.z);
        tick();
    }
    std::cout<<"H_SUPPORT_EXIT role="<<role<<" input_jump="<<issueJump
        <<" before_vz_cmps="<<result.beforeVz<<" after_vz_cmps="<<result.afterVz
        <<" peak_vz_cmps="<<result.maxVz<<" detached="<<result.detached<<std::endl;
    return result;
}
int main(){
    int failed=0;
    for(int role=0;role<2;++role)try{
        const auto j=trial(role,true),control=trial(role,false);
        check("jump and neutral control start from exact same actual support frame and world hash",
            j.frame==control.frame&&j.hash==control.hash&&j.beforeVz==control.beforeVz);
        const float deltaPawn=j.afterVz-control.afterVz;
        const float deltaBody=std::hypot(j.afterPayload.v.x-control.afterPayload.v.x,j.afterPayload.v.z-control.afterPayload.v.z);
        const float deltaOmega=j.afterPayload.omega-control.afterPayload.omega;
        std::cout<<"H_SUPPORT_EXIT_CONTROL role="<<role<<" delta_pawn_vz_cmps="<<deltaPawn
            <<" delta_payload_v_cmps="<<deltaBody<<" delta_payload_omega="<<deltaOmega
            <<" jump_lost_support="<<j.detached<<" neutral_lost_support="<<control.detached<<std::endl;
        check("bounded jump input has actual incremental acceleration and reciprocal payload effect vs no-jump",
            deltaPawn>10.f&&(deltaBody>1.f||std::abs(deltaOmega)>.01f));
        check("support loss observed after jump input (not causality of detachment)",j.detached);
    }catch(const std::exception& e){
        ++failed;std::cerr<<"H_SUPPORT_ACCESS_ABORT role="<<role<<" "<<e.what()<<std::endl;
    }
    std::cout<<"H_SUPPORT_ACCESS_RESULT roles="<<2-failed<<"/2 assertions="<<total-fail<<"/"<<total<<std::endl;
    return failed?1:0;
}
