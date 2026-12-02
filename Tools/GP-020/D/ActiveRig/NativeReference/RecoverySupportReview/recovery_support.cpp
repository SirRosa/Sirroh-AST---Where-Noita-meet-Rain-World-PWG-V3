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
    RecoverySupportPolicy p{.2,.5,.5,20,1,2,.8,.01,.05,30,10};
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
int main(){run(false);run(true);std::cout<<"RECOVERY_SUPPORT_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;}
