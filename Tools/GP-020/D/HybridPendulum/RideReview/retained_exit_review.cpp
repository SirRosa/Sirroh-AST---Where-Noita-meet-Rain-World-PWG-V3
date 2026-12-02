// H-2: ordinary supported inward movement followed by a jump, not R03.
// Compose two proven actions, not a phase/tuning sweep. Real support and
// original action limits. Test the reduced off-center recoil hypothesis.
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
static void trial(int role){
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
    std::unique_ptr<c::ClientReplica> retained;
    auto capture=[&](){auto r=h.registry();for(auto& m:r.members)m.lastCommand=h.w.tick();return h.runtime->captureSelected(r,256+role,roster);};
    auto tick=[&](float speed=0,float jump=0,bool motor=false){
        if(retained)check("one same-input retained client step",retained->advance({who,speed,jump,motor||std::abs(speed)>0},roster));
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
    using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
    auto bound=h.runtime->bundle()->bound;
    auto snap=Codec::encode(bound,Kind::Snapshot);
    f::a2::j3wire::Identity identity{bound->finalRoot->config(),reg,1,9,{{0,0},1,2}};
    auto makeReplica=[&](const wire::Packet& packet){
        auto bytes=wire::encode(packet,P::Attached);
        auto verified=snap?Codec::decode(*snap,identity,{},true):Codec::Decoded{};
        auto p=std::make_unique<c::ClientReplica>(256+role,std::make_unique<R>(std::make_unique<Mock>()),true,true,
            contract.attached(),P::Attached,P::Attached);
        check("independent canonical field installs and actual receipt aligns",bytes&&verified.value&&
            p->stage(verified.value,*bytes,roster)==j::Code::Pending&&
            p->pump(roster)==j::Code::Pending&&p->pump(roster)==j::Code::Ok&&
            p->alignAuthority(*bytes,roster)&&p->interactive()&&p->confirmedFrame()==packet.seed.frame);
        return p;
    };
    auto poseIn=[](const topology::Seed& seed,Key key)->Pose{
        auto i=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& b){return b.key==key;});
        if(i==seed.bodies.end())throw std::runtime_error("missing retained body");
        return i->pose;
    };
    auto distance=[](XZ a,XZ b){return std::hypot(a.x-b.x,a.z-b.z);};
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
    bool leftFloor=false;float minSide=1000.f;
    for(int i=0;i<180;++i){
        auto q=h.w.pose(who),p=h.w.pose(bob);auto g=h.w.ground(who);
        // Predeclared common117, TWO ticks before previously measured first
        // contact119. No artificial support, no correction after touchdown.
        if(h.w.tick()==117){
            auto packet=capture();
            check("actual airborne authority packet at fixed precontact frame",packet&&!g.support.id&&packet->seed.frame==117);
            retained=makeReplica(*packet);
            check("cold initial airborne replica does not claim support",!retained->ground(who,roster).support.id);
        }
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
            if(streak>=1)break; // exact first actual support, before proven six-tick inward drive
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
    check("actual initial moving point support",longest>=1&&maxPointSpeed>1.f&&maxPointError<=.02f);
    check("retained actual precontact owner exists",bool(retained));
    unsigned loaded=0;float maxPreError=0;
    for(int i=1;i<=6;++i){
        tick(-sign*250.f,0,true);
        const auto g=h.w.ground(who),pg=retained->ground(who,roster);
        check("authority keeps actual loaded support during verified drive",g.support==bob&&g.nz>=.7f&&g.normalImpulse>0);
        const auto* ps=retained->gameplay(roster);
        check("retained local common frame exactly matches completed authority frame",ps&&ps->frame==h.w.tick());
        loaded+=pg.support==bob&&pg.normalImpulse>0;
        maxPreError=std::max(maxPreError,distance(poseIn(*ps,who).p,h.w.pose(who).p));
        std::cout<<"H_RETAINED_DRIVE role="<<role<<" frame="<<h.w.tick()<<" local_support="<<pg.support.id
            <<" local_load="<<pg.normalImpulse<<" pawn_error_cm="<<distance(poseIn(*ps,who).p,h.w.pose(who).p)<<std::endl;
    }
    const auto at=h.w.tick();
    auto packet=capture();
    const auto* pre=retained->gameplay(roster);
    check("exact jump boundary and retained load",at==125&&packet&&pre&&pre->frame==at&&loaded==6&&
        retained->ground(who,roster).support==bob&&retained->ground(who,roster).normalImpulse>0);
    // Cold peer from the actual identical authority boundary, not a local
    // seed retag. This is diagnostic comparison, not another runtime owner.
    auto cold=makeReplica(*packet);
    check("cold receipt does not fabricate current cached ground",!cold->ground(who,roster).support.id);
    const auto before=poseIn(*pre,who);
    const auto authBefore=h.w.pose(who);
    const auto authBobBefore=h.w.pose(bob);
    const auto preBob=poseIn(*pre,bob);
    const auto preGround=retained->ground(who,roster);
    const auto authGround=h.w.ground(who);
    const auto authHash=h.w.stateHash();
    check("both real worlds use same legal single jump",cold->advance({who,0,700,false},roster));
    tick(0,700,false);
    const auto* cs=cold->gameplay(roster);const auto* rs=retained->gameplay(roster);
    check("three independently completed actual common next frames",cs&&rs&&cs->frame==at+1&&rs->frame==at+1&&h.w.tick()==at+1);
    const auto aPawn=h.w.pose(who),aBob=h.w.pose(bob);
    const auto cPawn=poseIn(*cs,who),cBob=poseIn(*cs,bob);
    const auto rPawn=poseIn(*rs,who),rBob=poseIn(*rs,bob);
    const float coldReaction=std::abs(cBob.v.z-aBob.v.z),warmReaction=std::abs(rBob.v.z-aBob.v.z);
    const float coldPawnError=distance(cPawn.p,aPawn.p),warmPawnError=distance(rPawn.p,aPawn.p);
    const float coldBobError=distance(cBob.p,aBob.p),warmBobError=distance(rBob.p,aBob.p);
    std::cout<<"H_RETAINED_JUMP role="<<role<<" frame="<<at<<" load_ticks="<<loaded
        <<" local_before_vz="<<before.v.z<<" authority_before_vz="<<authBefore.v.z
        <<" local_support_vz="<<preGround.pointVelocity.z<<" authority_support_vz="<<authGround.pointVelocity.z
        <<" local_payload_vz_before="<<preBob.v.z<<" authority_payload_vz_before="<<authBobBefore.v.z
        <<" local_jump_vz="<<rPawn.v.z<<" authority_jump_vz="<<aPawn.v.z<<" cold_jump_vz="<<cPawn.v.z
        <<" warm_payload_vz_error="<<warmReaction<<" cold_payload_vz_error="<<coldReaction
        <<" warm_pawn_cm_error="<<warmPawnError<<" cold_pawn_cm_error="<<coldPawnError
        <<" warm_payload_cm_error="<<warmBobError<<" cold_payload_cm_error="<<coldBobError
        <<" pre_max_pawn_cm_error="<<maxPreError<<std::endl;
    // Keep distinct hypotheses separate: actual jump/airborne response,
    // whether continuous local history improves reaction over cold, and
    // exact local replay/correction. No fabricated product network SLA.
    bool positive=rPawn.v.z>10.f&&aPawn.v.z>10.f&&!retained->ground(who,roster).support.id&&!h.w.ground(who).support.id;
    bool better=warmReaction<coldReaction;
    // Preserve the actual admitted attached binding when encoding local
    // history for byte comparison. Local history bytes never become authority.
    auto localPacket=*packet;localPacket.seed=*rs;
    auto rbytes=wire::encode(localPacket,P::Attached);
    check("local comparison encoding retains actual attached profile binding",bool(rbytes));
    const auto hostAfter=h.w.stateHash();
    check("authority actually advanced exactly once",h.w.tick()==at+1&&hostAfter!=authHash);
    check("retained exact history restores without new authority tick",retained->restore(at,packet->geometry,roster));
    auto restored=retained->gameplay(roster);auto restoredGround=retained->ground(who,roster);
    std::cout<<"H_RETAINED_RESTORE role="<<role<<" frame="<<(restored?restored->frame:0)
        <<" support="<<restoredGround.support.id<<" load="<<restoredGround.normalImpulse<<std::endl;
    check("restored actual loaded contact and frame, no authority mutation",
        restored&&restored->frame==at&&restoredGround.support==bob&&restoredGround.normalImpulse>0&&
        h.w.tick()==at+1&&h.w.stateHash()==hostAfter);
    check("same retained history advances replay exactly once",retained->advance({who,0,700,false},roster)&&retained->gameplay(roster));
    localPacket.seed=*retained->gameplay(roster);
    check("same retained history reproduces exact next seed and reaction",
        wire::encode(localPacket,P::Attached)==rbytes&&h.w.stateHash()==hostAfter);
    auto actual=capture();auto bytes=actual?wire::encode(*actual,P::Attached):std::nullopt;
    check("actual fresh receipt corrects same retained owner exactly",
        bytes&&retained->alignAuthority(*bytes,roster)&&retained->confirmedFrame()==at+1&&retained->gameplay(roster)&&
        distance(poseIn(*retained->gameplay(roster),who).p,aPawn.p)<.001f&&
        distance(poseIn(*retained->gameplay(roster),bob).p,aBob.p)<.001f);
    retained->closeMembership();cold->closeMembership();
    check("terminal close denies gameplay and further local motion",!retained->gameplay(roster)&&
        !retained->advance({who,0,0,false},roster)&&!cold->gameplay(roster));
    check("real retained and authority upward jump and support separation",positive);
    check("retained contact improves actual first payload reaction over cold",better);
}
int main(){
    int failed=0;
    for(int role=0;role<2;++role)try{trial(role);}catch(const std::exception& e){++failed;std::cerr<<"H_RETAINED_JUMP_ABORT role="<<role<<" "<<e.what()<<std::endl;}
    std::cout<<"H_RETAINED_JUMP_RESULT roles="<<2-failed<<"/2 assertions="<<total-fail<<"/"<<total<<std::endl;
    return failed?1:0;
}
