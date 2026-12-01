#include "fixture.h"
#include "J3AttachedFixture32.h"
using namespace d32::topology;
enum class Alter{None,CapsuleCOM,CapsuleInertia,BoxCOM,BoxInertia,CircleCOM,CircleInertia,EquivalentMass};
static void scenario(Alter alteration){
    World w(9,4,8*1024*1024,61);
    check("actual primitive fixture created",
        w.capsule(k(1),{0,160},30,80,80)&&w.capsule(k(2),{400,160},30,80,80)&&
        w.setPawn(k(1))&&w.setPawn(k(2))&&w.box(k(3),{-600,300},{20,45},30,false,.25f)&&
        w.circle(k(4),{800,300},25,60)&&w.segment(k(5),{-1200,0},{1200,0}));
    // Deliberate native fixture modification before construction of the
    // real common Session/history. No unauthorized runtime mutation.
    Key key=alteration==Alter::CapsuleCOM||alteration==Alter::CapsuleInertia?k(1):
        alteration==Alter::CircleCOM||alteration==Alter::CircleInertia?k(4):k(3);
    const auto body=w.nativeBody(key);auto m=b2Body_GetMassData(body);
    if(alteration!=Alter::None&&alteration!=Alter::CapsuleInertia){
        if(alteration==Alter::CapsuleCOM||alteration==Alter::BoxCOM||alteration==Alter::CircleCOM)m.center.x=.05f;
        else if(alteration==Alter::EquivalentMass){m.mass*=1.125f;m.rotationalInertia*=1.125f;}
        else m.rotationalInertia=m.rotationalInertia>0?m.rotationalInertia*1.125f:1.f;
        b2Body_SetMassData(body,m);
    }
    Session session(w,9,{k(1),k(2)});Coordinator clock(session,9,500);
    std::vector<Event> ev;
    check("one actual common authority tick",clock.advance(clock.nextNative(),ev)&&w.tick()==1);
    Registry reg;reg.geometryRevision=1;reg.originId=1;reg.terrain={k(5)};reg.bodies={k(1),k(2),k(3),k(4)};
    const auto& used=clock.lastUsed();check("actual member input ledger",used.size()==2);
    for(size_t i=0;i<2;++i)reg.members.push_back({256+i,1,used[i].input.pawn,0,used[i].input,0});
    // Pinned b2Body_SetMassData itself explicitly prioritizes motion
    // locks and zeros inertia/invInertia on fixed rotation. This is a
    // normalization control, NOT a persisted custom inertia defect.
    if(alteration==Alter::CapsuleInertia){
        auto bad=b2Body_GetMassData(body);bad.rotationalInertia=1.f;b2Body_SetMassData(body,bad);
    }
    const auto hash=w.stateHash();const auto history=w.historyCount();const auto actual=b2Body_GetMassData(body);
    const bool com=alteration==Alter::CapsuleCOM||alteration==Alter::BoxCOM||alteration==Alter::CircleCOM;
    const bool inertia=alteration==Alter::CapsuleInertia||alteration==Alter::BoxInertia||alteration==Alter::CircleInertia;
    const auto baseMass=alteration==Alter::CapsuleInertia?0.f:m.rotationalInertia;
    std::cout<<"CP84_NATIVE_MASS kind="<<int(alteration)<<" mass="<<actual.mass<<" center_x_m="<<actual.center.x
             <<" inertia="<<actual.rotationalInertia<<" intended_inertia="<<baseMass<<std::endl;
    if(com)check("actual custom COM persists at capture",std::abs(actual.center.x-.05f)<1e-6f);
    if(inertia&&alteration!=Alter::CapsuleInertia)check("actual custom free-body inertia persists at capture",
        std::abs(actual.rotationalInertia-m.rotationalInertia)<1e-5f);
    if(alteration==Alter::CapsuleInertia)check("native fixed rotation normalizes unsupported inertia before receipt",actual.rotationalInertia==0.f);
    auto seed=AuthorityReceipt::capture(clock,reg,257);
    const auto after=b2Body_GetMassData(body);
    check("receipt inspection never mutates native mass/history/state",w.stateHash()==hash&&w.historyCount()==history&&w.tick()==1&&
        actual.mass==after.mass&&actual.rotationalInertia==after.rotationalInertia&&actual.center.x==after.center.x&&actual.center.y==after.center.y);
    const bool representable=alteration==Alter::None||alteration==Alter::EquivalentMass||alteration==Alter::CapsuleInertia;
#if defined(PWG_CP84_BASELINE_OBSERVATION_ONLY)
    // This is a deliberately demonstrated limitation of the previous
    // receipt (not a desired success case or a runtime safety waiver).
    check("previous receipt actually accepts centered geometry even with omitted custom mass properties",bool(seed));
#else
    check(representable?"uniform centered primitive remains accepted":"unrepresented native COM/inertia rejected",bool(seed)==representable);
#endif
    if(seed){
        auto clone=FrozenDomain::fromAuthority(*seed);
        check("accepted old representation reconstructs centered primitive only",bool(clone));
        check("receipt retains actual scalar mass",std::abs(std::find_if(seed->bodies.begin(),seed->bodies.end(),[&](const auto& b){return b.key==key;})->mass-actual.mass)<.001f);
    }
}
int main(){try{
    for(auto a:{Alter::None,Alter::CapsuleCOM,Alter::CapsuleInertia,Alter::BoxCOM,Alter::BoxInertia,Alter::CircleCOM,Alter::CircleInertia,Alter::EquivalentMass})
        scenario(a);
#if defined(PWG_CP84_BASELINE_OBSERVATION_ONLY)
    std::cout<<"CP84_BASELINE_LIMITATION_OBSERVED "<<total<<"/"<<total<<"\n";
#else
    std::cout<<"CP84_MASS_GUARD_RESULT "<<total<<"/"<<total<<" PASS\n";
#endif
    return 0;
}catch(const std::exception& e){std::cerr<<"CP84_ABORT "<<e.what()<<"\n";return 1;}}
