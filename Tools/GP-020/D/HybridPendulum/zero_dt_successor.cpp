// Changed-risk physical probe only. Exact disposable CI friend exposes
// EXISTING private World::remove; not a new structural owner or production API.
#include "RetainedPhysicalWitness32.h"
#include "../GP020D32/Coordinator32.h"
#include <iostream>
using namespace d32;using namespace d32::hybrid;
namespace d32::hybrid {
struct BoundaryTestAccess {static bool remove(World& w,Key k){return w.remove(k);}};
}
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<std::endl;}
static Key k(uint64_t id){return {9,id};}
static Descriptor desc(){Descriptor d;d.epoch=9;d.first=10;d.group=7;d.generation=3;d.feature=61;d.geometryRevision=1;d.anchor={0,800};d.angle=.3f;return d;}
static bool stageFixture(World& w,const Descriptor& d,bool extra=false){
    if(!w.segment(k(1),{-5000,0},{5000,0})||!w.capsule(k(2),{-900,81},30,80,80)||!w.setPawn(k(2))||
       !w.capsule(k(3),{900,81},30,80,80)||!w.setPawn(k(3))||!stage(w,d,9))return false;
    if(extra&&!w.hinge(k(15),k(10),k(12),{0,0},{0,30}))return false;
    return true;
}
static bool advance(Coordinator& c,int n){
    std::vector<Event> ev;
    for(int i=0;i<n;++i)if(!c.advance(c.nextNative(),ev))return false;
    return true;
}
int main(){
    auto d=desc();World w(9,4,16*1024*1024,121);
    if(!stageFixture(w,d))return 2;
    Session s(w,9,{k(2),k(3)});Coordinator clock(s,9,500);
    if(!advance(clock,20))return 2;
    auto before=observeSuccessorPhysical(w,d,true);
    check("actual completed moving attached world and exact two body/two joint closure",before&&std::abs(before->bodies[0].pose.omega)>.01f);
    if(!before)return 1;
    const auto oldHash=w.stateHash(),frame=w.tick(),rev=w.rev(),high=w.highWater(),history=w.historyCount();
    const auto nextNative=clock.nextNative();
    auto oldEvents=w.pendingEvents();
    auto wrong=d;wrong.anchor.x+=10;
    check("wrong actual pivot position rejected",!observeSuccessorPhysical(w,wrong,true));
    wrong=d;wrong.payloadMass+=1;
    check("wrong retained physical descriptor rejected",!observeSuccessorPhysical(w,wrong,true));
    check("cannot observe detached layout before actual removal",!observeSuccessorPhysical(w,d,false));
    check("read-only witness has no state effect",w.stateHash()==oldHash&&w.tick()==frame&&w.rev()==rev&&w.highWater()==high&&w.historyCount()==history);
    check("actual existing World::remove pivot only at completed boundary",BoundaryTestAccess::remove(w,k(10)));
    auto after=observeSuccessorPhysical(w,d,false);
    check("exact retained 2/1 layout and valid bindings after removal",after&&!w.valid(k(10))&&!w.valid(k(13))&&
        w.bindingValid(k(11))&&w.bindingValid(k(12))&&w.bindingValid(k(14)));
    if(!after)return 1;
    check("same frame native clock and exact retained pose mass velocity",sameRetainedAtBoundary(*before,*after)&&w.rev()==rev+1&&
        w.highWater()==high&&w.tick()==frame&&clock.nextNative()==nextNative);
    const auto a=aggregate(*before),b=aggregate(*after);
    std::cout<<"zero_dt_deltaP_kgmps="<<b.px-a.px<<","<<b.pz-a.pz<<" deltaL_kgm2ps="<<b.angular-a.angular<<" deltaKE_J="<<b.kinetic-a.kinetic<<std::endl;
    check("zero elapsed time: exact linear angular momentum and kinetic energy",a.px==b.px&&a.pz==b.pz&&a.angular==b.angular&&a.kinetic==b.kinetic);
    check("no extra events or hidden physics step",w.pendingEvents()==oldEvents&&w.historyCount()==history);
    check("old attached witness no longer available",!observeSuccessorPhysical(w,d,true));
    // Exercise actual existing snapshot restoration before any external
    // publication. Not the D8 field CAS or postcommit history barrier.
    check("actual captured pre-boundary snapshot restores same completed frame",w.restore(frame));
    auto restored=observeSuccessorPhysical(w,d,true);
    check("exact native state and app key bindings restored",restored&&sameRetainedAtBoundary(*before,*restored)&&
          w.stateHash()==oldHash&&w.rev()==rev&&w.highWater()==high&&w.historyCount()==history&&w.pendingEvents()==oldEvents&&
          w.bindingValid(k(10))&&w.bindingValid(k(13)));
    check("one normal common tick follows rollback",advance(clock,1)&&w.tick()==frame+1&&clock.nextNative()==nextNative+1);
    World extra(9,4,16*1024*1024,121);
    if(!stageFixture(extra,d,true))return 2;
    Session xs(extra,9,{k(2),k(3)});Coordinator xc(xs,9,500);
    if(!advance(xc,1))return 2;
    auto hash=extra.stateHash();
    check("unexpected dependent joint rejects read-only detach witness without mutation",!observeSuccessorPhysical(extra,d,true)&&extra.stateHash()==hash&&extra.valid(k(15)));
    std::cout<<"HYBRID_ZERO_DT_SUCCESSOR_RESULT "<<total-fail<<"/"<<total<<(fail?" FAIL":" PASS")<<std::endl;
    return fail?1:0;
}
