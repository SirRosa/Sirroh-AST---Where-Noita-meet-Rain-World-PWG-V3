// Real Box2D floor contacts in disposable existing World/Session/Coordinator.
// Synthetic two-foot review fixture, not the complete authored AST rig.
#include "RigBoundary32.h"
#include "RecoverySupport32.h"
#include <iostream>
using namespace d32;using namespace d32::p3;
static int total=0,failed=0;
static void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t i){return {9,i};}
static bool step(World& w,Session& session,Coordinator& clock,int frames){
    std::vector<Event> ev;
    for(int i=0;i<frames;++i){
        const auto n=clock.nextNative();
        if(clock.submit(n,{k(2),0,0,false})!=SubmitResult::Accepted||!clock.advance(n,ev))return false;
    }
    session.confirm(w.tick());return true;
}
static void run(bool airborne){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1200,20},0)||!w.capsule(k(2),{-700,80.3f},30,80,80)||
       !w.setPawn(k(2))||!w.box(k(3),{-40,20.25f},{12,20},10,false,.4f)||
       !w.box(k(4),{40,airborne?600.f:20.25f},{12,20},10,false,.4f)){
        check("fixture constructed",false);return;
    }
    Session session(w,9,{k(2)});Coordinator clock(session,9,500);
    if(!step(w,session,clock,12)){check("shared clock confirmed",false);return;}
    const Stamp s{9,w.tick(),w.rev(),1,1,1};
    const std::vector<RecoveryStanceBody> stance{{k(3),0},{k(4),0}};
    const std::array<Key,2> feet{k(3),k(4)};
    const std::vector<Key> support{k(1)};
    // Synthetic policy, explicitly NOT calibrated native AST parameters.
    RecoverySupportPolicy p{.2,.5,.5,20,1,2,.8,.01,.05,30,10,20,.1};
    int calls=0;
    auto clear=[&](const World& world,const Stamp& stamp,XZ center,float radius,float half,const std::vector<Key>& exclude){
        ++calls;
        // Test the handoff contract only. This callback intentionally does
        // NOT claim actual field/foreign clearance of the synthetic capsule.
        return &world==&w&&stamp==s&&finite(center)&&radius==30&&half==80&&exclude==std::vector<Key>{k(3),k(4)};
    };
    const auto hash=w.stateHash();const auto tick=w.tick();const auto rev=w.rev();
    auto plan=planSupportedRecovery(w,s,s,session.confirmedTick(),true,stance,feet,support,20,30,80,p,clear);
    if(airborne){
        check("one actual foot unsupported: recovery refused before clearance",!plan&&calls==0&&w.ground(k(4)).normalImpulse==0);
        return;
    }
    check("two actual loaded floor contacts permit scoped COM handoff candidate",plan&&calls==1&&!plan->solverAdmission&&
          plan->contacts[0].support==k(1)&&plan->contacts[1].support==k(1)&&plan->comMarginCm>=10&&
          std::abs(plan->mass.total.massKg-20)<1e-6);
    if(plan)std::cout<<"RECOVERY_NATIVE tick="<<w.tick()<<" impulse_estimate_Ns="<<plan->verticalImpulseEstimateNs
                    <<" margin_cm="<<plan->comMarginCm<<"\n";
    auto stale=s;--stale.tick;
    check("stale stamp rejected before callback",!planSupportedRecovery(w,s,stale,session.confirmedTick(),true,stance,feet,support,20,30,80,p,clear)&&calls==1);
    check("unconfirmed and nonauthority refused",!planSupportedRecovery(w,s,s,tick-1,true,stance,feet,support,20,30,80,p,clear)&&
          !planSupportedRecovery(w,s,s,tick,false,stance,feet,support,20,30,80,p,clear)&&calls==1);
    auto wrong=stance;wrong[1].targetRad=1.;
    check("wrong mapped stance refused",!planSupportedRecovery(w,s,s,tick,true,wrong,feet,support,20,30,80,p,clear)&&calls==1);
    check("mass mismatch and internal or unapproved support refused",!planSupportedRecovery(w,s,s,tick,true,stance,feet,support,21,30,80,p,clear)&&
          !planSupportedRecovery(w,s,s,tick,true,stance,feet,std::vector<Key>{k(3)},20,30,80,p,clear)&&
          !planSupportedRecovery(w,s,s,tick,true,stance,feet,std::vector<Key>{k(2)},20,30,80,p,clear)&&calls==1);
    auto stricter=p;stricter.minComMarginCm=100;
    check("COM outside reviewed support margin refused",!planSupportedRecovery(w,s,s,tick,true,stance,feet,support,20,30,80,stricter,clear)&&calls==1);
    stricter=p;stricter.minFootImpulseNs=100;
    check("insufficient measured load refused",!planSupportedRecovery(w,s,s,tick,true,stance,feet,support,20,30,80,stricter,clear)&&calls==1);
    int denied=0;auto blocked=[&](const World&,const Stamp&,XZ,float,float,const std::vector<Key>&){++denied;return false;};
    check("canonical or foreign clearance denial blocks candidate",!planSupportedRecovery(w,s,s,tick,true,stance,feet,support,20,30,80,p,blocked)&&denied==1);
    check("every review leaves real world tick revision and state hash unchanged",w.tick()==tick&&w.rev()==rev&&w.stateHash()==hash);
}
// Test-only adapter of the existing D9 collision seam: one exact native
// polygon/capsule/circle per known foreign body, no new field or solver.
// The fixture roster is explicit and complete; production still requires
// D9's canonical Material Field and authoritative foreign membership.
static bool fixtureClear(const World& w,XZ center,float radius,float half,const std::vector<Key>& foreign){
    const float r=radius*.01f,h=(half-radius)*.01f;
    const b2Capsule cap{{0,-h},{0,h},r};
    const b2Transform x{meters(center),b2MakeRot(0)};
    for(const auto key:foreign){
        auto id=w.nativeBody(key);b2ShapeId shape;
        if(!b2Body_IsValid(id)||!w.bindingValid(key)||b2Body_GetShapes(id,&shape,1)!=1||
           !b2Shape_IsValid(shape))return false;
        const auto y=b2Body_GetTransform(id);b2LocalManifold m{};
        switch(b2Shape_GetType(shape)){
        case b2_polygonShape:{auto g=b2Shape_GetPolygon(shape);m=b2CollidePolygonAndCapsule(&g,&cap,b2InvMulTransforms(y,x));break;}
        case b2_circleShape:{auto g=b2Shape_GetCircle(shape);m=b2CollideCapsuleAndCircle(&cap,&g,b2InvMulTransforms(x,y));break;}
        case b2_capsuleShape:{auto g=b2Shape_GetCapsule(shape);m=b2CollideCapsules(&cap,&g,b2InvMulTransforms(x,y));break;}
        default:return false;
        }
        // Match existing RigBoundary native penetration review (5 mm);
        // this is not a new product threshold or canonical terrain proof.
        for(int i=0;i<m.pointCount;++i)if(m.points[i].separation<-.005f)return false;
    }
    return true;
}
static void counterMotion(){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1200,20},0)||!w.capsule(k(2),{-700,80.3f},30,80,80)||
       !w.setPawn(k(2))||!w.box(k(3),{-40,20.25f},{12,20},10,false,.4f)||
       !w.box(k(4),{40,20.25f},{12,20},10,false,.4f)||
       !w.circle(k(5),{-100,120},8,10,0)||!w.circle(k(6),{100,120},8,10,0)||
       !w.initialMotion(k(5),{-100,0})||!w.initialMotion(k(6),{100,0})){
        check("counter fixture constructed",false);return;
    }
    Session session(w,9,{k(2)});Coordinator clock(session,9,500);
    if(!step(w,session,clock,12)){check("counter fixture clock",false);return;}
    const Stamp s{9,w.tick(),w.rev(),1,1,1};
    const std::vector<RecoveryStanceBody> stance{{k(3),0},{k(4),0},{k(5),0},{k(6),0}};
    const std::array<Key,2> feet{k(3),k(4)};
    const std::vector<Key> support{k(1)};
    RecoverySupportPolicy permissive{.2,.5,.5,20,1,2,.8,.01,.05,30,10,200,30};
    int calls=0;
    auto clear=[&](const World&,const Stamp&,XZ,float,float,const std::vector<Key>&){++calls;return true;};
    const auto hash=w.stateHash();
    auto oldEquivalent=planSupportedRecovery(w,s,s,session.confirmedTick(),true,stance,feet,support,40,30,80,permissive,clear);
    check("actual opposing limb velocities cancel aggregate but retain residual energy",
          oldEquivalent&&calls==1&&std::abs(oldEquivalent->mass.total.vxCmS)<.01&&
          oldEquivalent->maxPartRelativeSpeedCmS>99&&oldEquivalent->discardedKineticJ>9.9&&oldEquivalent->discardedKineticJ<10.1);
    auto speed=permissive;speed.maxPartRelativeSpeedCmS=20;
    check("actual hidden counter-motion refused before clearance by per-body speed",
          !planSupportedRecovery(w,s,s,s.tick,true,stance,feet,support,40,30,80,speed,clear)&&calls==1);
    auto energy=permissive;energy.maxDiscardedKineticJ=.1;
    check("actual residual kinetic-energy loss refused even with permissive limb speed",
          !planSupportedRecovery(w,s,s,s.tick,true,stance,feet,support,40,30,80,energy,clear)&&calls==1);
    energy.maxDiscardedKineticJ=std::numeric_limits<double>::quiet_NaN();
    check("nonfinite loss envelope refuses before clearance",
          !planSupportedRecovery(w,s,s,s.tick,true,stance,feet,support,40,30,80,energy,clear)&&calls==1);
    if(oldEquivalent)std::cout<<"RECOVERY_COUNTER com_speed_cm_s="<<oldEquivalent->mass.total.vxCmS
        <<" part_speed_cm_s="<<oldEquivalent->maxPartRelativeSpeedCmS
        <<" discarded_J="<<oldEquivalent->discardedKineticJ<<"\n";
    check("counter-motion review has no solver mutation",w.stateHash()==hash&&w.tick()==s.tick&&w.rev()==s.revision);
}
static void clearanceCase(bool obstructed){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1200,20},0)||!w.capsule(k(2),{-700,80.3f},30,80,80)||
       !w.setPawn(k(2))||!w.box(k(3),{-40,50.25f},{12,50},5,false,.4f)||
       !w.box(k(4),{40,50.25f},{12,50},5,false,.4f)||
       !w.box(k(5),{0,120.25f},{45,20},50,false,.4f)||
       // Floating test obstacle starts below the torso but between the legs.
       // It obstructs the would-be capsule without supporting the rig.
       (obstructed&&!w.box(k(6),{0,55},{8,10},0))||
       !w.hinge(k(7),k(3),k(5),{0,50},{-40,-20})||
       !w.hinge(k(8),k(4),k(5),{0,50},{40,-20})){
        check("joined clearance fixture constructed",false);return;
    }
    Session session(w,9,{k(2)});Coordinator clock(session,9,500);
    if(!step(w,session,clock,45)){check("joined clearance fixture clock",false);return;}
    const Stamp s{9,w.tick(),w.rev(),1,1,1};
    const std::vector<RecoveryStanceBody> stance{{k(3),0},{k(4),0},{k(5),0}};
    const std::array<Key,2> feet{k(3),k(4)};
    const std::vector<Key> support{k(1)};
    const std::vector<Key> foreign=obstructed?std::vector<Key>{k(1),k(2),k(6)}:std::vector<Key>{k(1),k(2)};
    RecoverySupportPolicy p{.2,.5,.5,20,1,2,.8,.01,.05,30,10,20,.2};
    int calls=0;bool actualClear=false;
    auto clear=[&](const World& world,const Stamp& stamp,XZ center,float radius,float half,const std::vector<Key>& keys){
        ++calls;
        actualClear=&world==&w&&stamp==s&&keys==std::vector<Key>{k(3),k(4),k(5)}&&fixtureClear(w,center,radius,half,foreign);
        std::cout<<"RECOVERY_CLEARANCE obstruction="<<obstructed<<" capsule_center_z_cm="<<center.z<<" clear="<<actualClear<<"\n";
        return actualClear;
    };
    const auto hash=w.stateHash();
    auto candidate=planSupportedRecovery(w,s,s,s.tick,true,stance,feet,support,60,30,80,p,clear);
    check(obstructed?"actual foreign obstruction rejects otherwise stable capsule candidate":
          "joined loaded stance passes actual floor and foreign capsule clearance",
          calls==1&&actualClear==!obstructed&&bool(candidate)==!obstructed&&
          (!candidate||(!candidate->solverAdmission&&candidate->mass.capsuleCenterCm.z>80)));
    check("joined clearance review retains exact world state",w.stateHash()==hash&&w.tick()==s.tick&&w.rev()==s.revision);
}
int main(){run(false);run(true);counterMotion();clearanceCase(false);clearanceCase(true);std::cout<<"RECOVERY_SUPPORT_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;}
