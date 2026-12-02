// H-2: same-frame canonical prepared loss + loaded physical witness.
// Same pinned common owner, canonical terrain, clock, body and wire profile.
// No native action, new transport, force-spawn or runtime H3 authorization.
#include "support_fixture.h"
#include "J3AttachedFixture32.h"
#include "J3FixedProfile32.h"
#include "LoadedMountEvidence32.h"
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
    bool leftFloor=false;float minSide=1000.f;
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
            if(streak>=15)break; // exploratory consecutive quarter-second gate; no product SLA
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
    check("actual continuous moving support for 15 completed common ticks",longest>=15&&maxPointSpeed>1.f&&maxPointError<=.02f);
    // Reuse the verified approach solely as prerequisite to a distinct
    // read-only field preparation. No field mutation, detach, or new solver.
    namespace h3=d32::terrain::j3::h3review;
    auto active=h.runtime->bundle();auto root=active->bound->finalRoot;
    const auto* admitted=h.runtime->selectedAttached();
    check("actual attached owner and committed canonical root retained",admitted&&h.owner->diagnosticRoot()==root);
    auto registry=h.registry();for(auto& m:registry.members)m.lastCommand=h.w.tick();
    const auto frame=h.w.tick(),hash=h.w.stateHash(),revision=h.w.rev(),high=h.w.highWater(),history=h.w.historyCount();
    const auto native=h.clock->nextNative();
    auto events=h.w.pendingEvents();
    auto before=h.runtime->captureSelected(registry,256+role,roster);
    auto bytes=before?wire::encode(*before,P::Attached):std::nullopt;
    check("actual loaded frame receipt",bytes&&before->seed.frame==frame);
    const auto disposition=[&](int kind){
        j::Request req;req.key={17,1,9,uint64_t(kind+1)};req.authorityPlayer=256;req.intentTick=frame;
        req.baseTransaction=root->transaction();
        auto add=[&](f::Key chunk,uint16_t cx,uint16_t cz){
            auto old=root->chunks().at(chunk);req.cells.push_back({{chunk,cx,cz},old->stamp(),old->at(cx,cz)});
        };
        if(kind==0)add({-1,0},30,2);
        if(kind==1)add({-1,0},30,spec.overhead);
        if(kind==2){add({-1,0},63,spec.overhead);add({-1,0},64,spec.overhead);}
        if(kind==3)add({-1,0},64,spec.overhead);
        add({0,0},100,2);
        // Actual existing canonical worker on the current owner's immutable
        // root. Disposable preview-only seam, never submits or commits.
        auto candidate=h.owner->previewRemovalForHReview(req);
        check("actual canonical candidate prepared from SAME committed root",
            candidate&&candidate->base==root&&h.owner->diagnosticRoot()==root);
        auto evidence=hybrid::reviewLoadedMount(h.w,*h.runtime,a->descriptor,registry,roster,256+role,candidate);
        check("canonical classification bound to same actual moving loaded assembly",bool(evidence));
        auto wanted=kind==0?h3::Disposition::RebindIdenticalRun:
                    kind==2?h3::Disposition::AnchorMaterialRemoved:h3::Disposition::ChangedRunUnsupported;
        check("existing D9 classifier alone selects conservative disposition",evidence->canonical.disposition==wanted);
        check("same-frame rider dependency remains present in read-only evidence",
            evidence->loadedMembers[role]==who&&evidence->physical.frame==frame);
        auto wrong=a->descriptor;++wrong.generation;
        check("stale descriptor generation rejected",
            !hybrid::reviewLoadedMount(h.w,*h.runtime,wrong,registry,roster,256+role,candidate));
        auto forged=std::make_shared<j::ContentView>(*candidate);forged->invalidated.clear();
        check("tampered canonical invalidation rejected by existing owner classifier",
            !hybrid::reviewLoadedMount(h.w,*h.runtime,a->descriptor,registry,roster,256+role,forged));
        auto after=h.runtime->captureSelected(registry,256+role,roster);
        check("read-only preview preserves physical state, clock, history, field, receipt and actual support",
            h.w.stateHash()==hash&&h.w.tick()==frame&&h.w.rev()==revision&&h.w.highWater()==high&&
            h.w.historyCount()==history&&h.clock->nextNative()==native&&h.w.pendingEvents()==events&&
            h.runtime->bundle()==active&&h.owner->diagnosticRoot()==root&&
            h.w.ground(who).support==bob&&after&&wire::encode(*after,P::Attached)==bytes);
        std::cout<<"H_LOADED_MOUNT role="<<role<<" kind="<<kind<<" disposition="<<int(evidence->canonical.disposition)
            <<" frame="<<frame<<" loaded="<<evidence->loadedMembers[role].id
            <<" payload_vz="<<evidence->physical.bodies[1].pose.v.z
            <<" payload_omega="<<evidence->physical.bodies[1].pose.omega<<std::endl;
    };
    for(int kind=0;kind<4;++kind)disposition(kind);
}
int main(){
    int failed=0;
    for(int role=0;role<2;++role)try{trial(role);}catch(const std::exception& e){
        ++failed;std::cerr<<"H_LOADED_MOUNT_ABORT role="<<role<<" "<<e.what()<<std::endl;
    }
    std::cout<<"H_LOADED_MOUNT_RESULT roles="<<2-failed<<"/2 assertions="<<total-fail<<"/"<<total<<std::endl;
    return failed?1:0;
}
