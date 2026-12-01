// D8 local overlay only. Actual existing World, Session, Coordinator,
// AuthorityReceipt and FrozenDomain. No fabricated field stamp / network.
#include "GripQuery32.h"
#include "AuthorityReceipt32.h"
#include <iostream>
using namespace d32;
using namespace d32::topology;
using namespace d32::hybrid;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t i){return {9,i};}
int main(){
    Descriptor d;d.epoch=9;d.first=10;d.group=10;d.generation=3;d.feature=42;d.geometryRevision=2;d.anchor={0,450};
    World w(9,4,16*1024*1024,121);
    if(!w.segment(k(1),{-5000,0},{5000,0})||!w.capsule(k(2),{-180,81},30,80,80)||!w.setPawn(k(2))||
       !w.capsule(k(3),{180,81},30,80,80)||!w.setPawn(k(3))||!stage(w,d,9))return 2;
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    Registry reg;reg.geometryRevision=d.geometryRevision;reg.originId=1;reg.terrain={k(1)};
    reg.bodies={k(2),k(3),k(10),k(11),k(12)};reg.joints={k(13),k(14)};
    reg.groups={{d.group,Assembly::HybridPendulum,{k(10),k(11),k(12)},{k(13),k(14)}}};
    reg.members={{256,1,k(2),0,{k(2),0,0,false},0},{257,1,k(3),0,{k(3),0,0,false},0}};
    auto seed=AuthorityReceipt::capture(clock,reg,256);
    check("actual authority registry accepts full-contact layout",seed&&seed->groups.size()==1&&seed->bodies.size()==5);
    if(!seed)return 1;
    auto id=[&](const Seed& s){return CommittedIdentity{s.epoch,s.frame,s.revision,s.geometryRevision,s.originId,d.group,d.generation,d.feature,s.ownPlayer,s.nativeOrigin};};
    check("presentation from actual owner receipt",bool(projectCommitted(d,*seed,id(*seed),Assembly::HybridPendulum)));
    check("explicit legacy profile refused even with valid hybrid receipt",!projectCommitted(d,*seed,id(*seed),Assembly::NativePendulum));
    check("passive rig profile refused even with valid hybrid receipt",!projectCommitted(d,*seed,id(*seed),Assembly::PassiveRig));
    auto old=reg;old.groups[0].kind=Assembly::NativePendulum;
    check("legacy native identity cannot admit hybrid world",!AuthorityReceipt::capture(clock,old,256));
    auto replica=FrozenDomain::fromAuthority(*seed);check("existing reconstructed complete domain",bool(replica));if(!replica)return 1;
    float c1=0,c2=0,rc1=0,rc2=0,delta=0,closure=0;bool ok=true;std::vector<Event> ev;
    float gripOmega=0,gripPosError=0,gripVelError=0;size_t gripMovingSamples=0;bool gripSamplesValid=true;
    for(uint64_t f=1;f<=90;++f){
        Input a{k(2),f<=65?350.f:0.f,0,f<=65},b{k(3),f<=65?-350.f:0.f,0,f<=65};
        auto n=clock.nextNative();
        if(clock.submit(n,a)!=SubmitResult::Accepted||clock.submit(n,b)!=SubmitResult::Accepted||
           !clock.advance(n,ev)||!replica->step(f,{a,b})){ok=false;break;}
        reg.members[0].last=a;reg.members[0].lastCommand=f;
        reg.members[1].last=b;reg.members[1].lastCommand=f;
        const auto actual=w.pose(k(12));
        gripOmega=std::max(gripOmega,std::abs(actual.omega));
        if(std::abs(actual.omega)>.05f){
            auto live=AuthorityReceipt::capture(clock,reg,257);
            if(!live){gripSamplesValid=false;}
            else for(uint8_t slot=0;slot<2;++slot){
                auto obs=observeGrip(d,*live,id(*live),Assembly::HybridPendulum,GripKey{d.group,d.generation,d.feature,k(12),slot});
                const auto native=w.nativeBody(k(12));
                const auto worldPoint=b2Body_GetWorldPoint(native,meters(gripLocal(d)[slot]));
                const auto pos=cm(worldPoint);
                const auto vel=cm(b2Body_GetWorldPointVelocity(native,worldPoint));
                if(!obs){gripSamplesValid=false;continue;}
                gripPosError=std::max(gripPosError,std::hypot(obs->position.x-pos.x,obs->position.z-pos.z));
                gripVelError=std::max(gripVelError,std::hypot(obs->pointVelocity.x-vel.x,obs->pointVelocity.z-vel.z));
                ++gripMovingSamples;
            }
        }
        c1+=w.pair(k(2),k(12)).impulse;c2+=w.pair(k(3),k(12)).impulse;
        rc1+=replica->contact(k(2),k(12)).impulse;rc2+=replica->contact(k(3),k(12)).impulse;
        auto at=w.pose(k(12)),rt=replica->receipt().bodies.back().pose;
        delta=std::max(delta,std::hypot(at.p.x-rt.p.x,at.p.z-rt.p.z));
        closure=std::max({closure,w.jointErrorCm(k(13)),w.jointErrorCm(k(14)),replica->jointError(k(13)),replica->jointError(k(14))});
    }
    std::cout<<"contacts authority="<<c1<<","<<c2<<" replica="<<rc1<<","<<rc2<<" matched_frame_max_payload_delta_cm="<<delta<<" closure_cm="<<closure<<"\n";
    check("two real portable pawns contact both domains",ok&&c1>0&&c2>0&&rc1>0&&rc2>0&&closure<=5);
    std::cout<<"moving_grip_samples="<<gripMovingSamples<<" max_omega_radps="<<gripOmega<<" max_position_error_cm="<<gripPosError<<" max_velocity_error_cmps="<<gripVelError<<"\n";
    check("actual rotating grip observations match solver point and velocity",gripSamplesValid&&gripMovingSamples>=2&&gripOmega>.05f&&gripPosError<=.01f&&gripVelError<=.01f);
    auto now=AuthorityReceipt::capture(clock,reg,257);
    check("actual post-step second recipient receipt",now&&now->frame==90&&now->ownPlayer==257);
    if(!now)return 1;
    const auto expected=id(*now);
    auto pair=projectCommitted(d,*now,expected,Assembly::HybridPendulum);
    check("committed pair matches real solver poses",pair&&nearXZ(pair->rod.p,w.pose(k(11)).p)&&nearXZ(pair->payload.p,w.pose(k(12)).p));
    auto deny=[&](const char* msg,auto change){auto x=expected;change(x);check(msg,!projectCommitted(d,*now,x,Assembly::HybridPendulum));};
    deny("old frame refused",[](auto& x){--x.frame;});deny("wrong epoch refused",[](auto& x){++x.epoch;});
    deny("stale geometry refused",[](auto& x){--x.geometryRevision;});deny("wrong topology refused",[](auto& x){++x.topologyRevision;});
    deny("wrong origin refused",[](auto& x){++x.origin;});deny("wrong generation refused",[](auto& x){++x.generation;});
    deny("wrong anchor feature refused",[](auto& x){++x.feature;});deny("wrong group refused",[](auto& x){++x.group;});
    deny("wrong recipient refused",[](auto& x){++x.recipient;});deny("wrong native origin refused",[](auto& x){++x.nativeOrigin;});
    auto bad=*now;bad.bodies[4].mass+=1;check("different physical descriptor refused",!projectCommitted(d,bad,expected,Assembly::HybridPendulum));
    bad=*now;bad.joints[1].localB.x+=1;check("changed local hinge refused",!projectCommitted(d,bad,expected,Assembly::HybridPendulum));
    const auto hashBeforeGrip=w.stateHash();
    const auto native=w.nativeBody(k(12));
    auto gripKey=GripKey{d.group,d.generation,d.feature,k(12),0};
    for(uint8_t slot=0;slot<2;++slot){
        gripKey.slot=slot;
        const auto g=observeGrip(d,*now,expected,Assembly::HybridPendulum,gripKey);
        const auto local=gripLocal(d)[slot];
        const auto pos=cm(b2Body_GetWorldPoint(native,meters(local)));
        const auto vel=cm(b2Body_GetWorldPointVelocity(native,b2Body_GetWorldPoint(native,meters(local))));
        const float errP=g?std::hypot(g->position.x-pos.x,g->position.z-pos.z):10000;
        const float errV=g?std::hypot(g->pointVelocity.x-vel.x,g->pointVelocity.z-vel.z):10000;
        std::cout<<"actual_grip_slot="<<int(slot)<<" pos_error_cm="<<errP<<" vel_error_cmps="<<errV<<" omega="<<w.pose(k(12)).omega<<"\n";
        check("semantic grip point agrees with actual native world point",g&&errP<=.01f);
        check("semantic grip velocity agrees with actual native point velocity once",g&&errV<=.01f);
    }
    gripKey.slot=0;
    auto wrongGrip=gripKey;++wrongGrip.generation;
    check("stale grip generation refused",!observeGrip(d,*now,expected,Assembly::HybridPendulum,wrongGrip));
    wrongGrip=gripKey;wrongGrip.payload=k(11);
    check("rod cannot masquerade as payload grip",!observeGrip(d,*now,expected,Assembly::HybridPendulum,wrongGrip));
    wrongGrip=gripKey;wrongGrip.slot=2;
    check("unknown semantic grip slot refused",!observeGrip(d,*now,expected,Assembly::HybridPendulum,wrongGrip));
    auto staleGrip=expected;--staleGrip.frame;
    check("old current-frame grip witness refused",!observeGrip(d,*now,staleGrip,Assembly::HybridPendulum,gripKey));
    const auto hostReceipt=AuthorityReceipt::capture(clock,reg,256);
    const GripActorWitness hostActor{9,256,1,k(2)},clientActor{9,257,1,k(3)};
    auto hostGrip=hostReceipt?reviewGripSelection(d,*hostReceipt,id(*hostReceipt),Assembly::HybridPendulum,gripKey,hostActor):std::nullopt;
    auto clientGrip=reviewGripSelection(d,*now,expected,Assembly::HybridPendulum,gripKey,clientActor);
    check("both real portable actor bindings observe same committed semantic target",
        hostGrip&&clientGrip&&nearXZ(hostGrip->grip.position,clientGrip->grip.position)&&
        hostGrip->grip.identity.frame==clientGrip->grip.identity.frame);
    auto nativeDistance=[&](const GripSelectionReview& q){
        const auto n=w.nativeBody(q.actor.capsule);b2ShapeId shape{};
        if(b2Body_GetShapes(n,&shape,1)!=1||b2Shape_GetType(shape)!=b2_capsuleShape)return 100000.f;
        const auto cap=b2Shape_GetCapsule(shape);
        const auto a=b2Body_GetWorldPoint(n,cap.center1),b=b2Body_GetWorldPoint(n,cap.center2);
        const auto p=meters(q.grip.position),edge=b2Sub(b,a);
        const auto len2=b2Dot(edge,edge);if(!(len2>0))return 100000.f;
        const auto t=std::clamp(b2Dot(b2Sub(p,a),edge)/len2,0.f,1.f);
        return 100*std::max(0.f,b2Length(b2Sub(p,b2MulAdd(a,t,edge)))-cap.radius);
    };
    check("both selection distances match actual Box2D capsule geometry",
        hostGrip&&clientGrip&&nearScalar(nativeDistance(*hostGrip),hostGrip->capsuleDistanceCm,.01f)&&
        nearScalar(nativeDistance(*clientGrip),clientGrip->capsuleDistanceCm,.01f));
    if(hostGrip&&clientGrip)std::cout<<"actual_capsule_grip_distance_cm host="<<hostGrip->capsuleDistanceCm<<" client="<<clientGrip->capsuleDistanceCm<<"\n";
    check("host actor cannot use client's recipient receipt",!reviewGripSelection(d,*now,expected,Assembly::HybridPendulum,gripKey,hostActor));
    auto wrongActor=clientActor;++wrongActor.generation;
    check("stale actual actor generation refused",!reviewGripSelection(d,*now,expected,Assembly::HybridPendulum,gripKey,wrongActor));
    wrongActor=clientActor;wrongActor.capsule=k(2);
    check("mismatched actual actor capsule refused",!reviewGripSelection(d,*now,expected,Assembly::HybridPendulum,gripKey,wrongActor));
    check("query observation leaves existing common world intact",w.stateHash()==hashBeforeGrip);
    auto h=session.hash();std::vector<uint64_t> hashes;
    check("existing Session journal exact 20-frame replay",session.correct(71,{k(2),0,0,false},&hashes)&&hashes.size()==20&&session.hash()==h);
    std::cout<<"HYBRID_RECEIPT_RESULT "<<total-fail<<"/"<<total<<(fail?" FAIL":" PASS")<<"\n";return fail?1:0;
}
