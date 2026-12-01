#include "ReviewGate.h"
#include <iostream>
using namespace pendulum_review;
static int total=0,failed=0;
static void check(const char* label,bool ok){++total;failed+=!ok;std::cout<<(ok?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t id){return {9,id};}
static Manifest fixture(){
    // Synthetic identity strings, not real Unreal export or child proof.
    Manifest m;
    m.actors={{"crate","","fixture.external.crate",false,false},{"crate/child","crate","fixture.child",false,false},
        {"crate/child/grand","crate/child","fixture.grand",false,false}};
    m.parts={{"crate","PullPushObject","fixture.mesh","root-template",Role::Root,Collision::Query,Pawn::Ignore,false}};
    for(auto n:{"ObjeBackTrigger","ObjeFrontTrigger","ObjeLeftTrigger","ObjeRightTrigger"})
        m.parts.push_back({"crate",n,"fixture.trigger",std::string(n)+"-template",Role::Trigger,Collision::Query,Pawn::Overlap,false});
    m.parts.push_back({"crate/child/grand","deep","fixture.mesh","deep-template",Role::Other,Collision::Query,Pawn::Ignore,false});
    return m;
}
int main(){
    const auto m=fixture();const Identity id{k(3),k(4),k(5),k(6),k(7)};
    check("independent identical fixture closure",closure(m,m));
    auto reject=[&](const char* n,auto edit){auto x=m;edit(x);PairGate g(id,9);
        check(n,!g.activate(m,m,x,true,true,true)&&g.activate(m,m,m,true,true,true));};
    reject("deep child omitted; failed admission leaves gate untouched",[](auto& x){x.actors.pop_back();x.parts.pop_back();});
    reject("deep child physics",[](auto& x){x.parts.back().simulate=true;});
    reject("deep child movement replication",[](auto& x){x.actors.back().movementRep=true;});
    reject("deep child native intent side effect",[](auto& x){x.actors.back().nativeIntent=true;});
    reject("same name wrong class",[](auto& x){x.parts[1].exactClass="substitute";});
    reject("same name wrong template identity",[](auto& x){x.parts[1].templateId="substitute";});
    reject("extra overlap",[](auto& x){x.parts.back().pawn=Pawn::Overlap;});
    reject("missing trigger",[](auto& x){x.parts.erase(x.parts.begin()+1);});
    reject("root blocks Pawn",[](auto& x){x.parts.front().pawn=Pawn::Block;});
    auto bad=m;bad.actors.back().parent=bad.actors.back().path;
    check("cycle rejected even in alleged trusted closure",!closure(bad,bad));
    bad=m;bad.parts.back().pawn=Pawn::Overlap;
    check("nontrigger overlap rejected even in alleged trusted closure",!closure(bad,bad));
    PairGate gate(id,9);
    check("approval gates independent",!gate.activate(m,m,m,false,true,true)&&!gate.activate(m,m,m,true,false,true)&&!gate.activate(m,m,m,true,true,false));
    check("no partial pair before admission",gate.publish({9,0,1,1,id,{},{}})==Result::Rejected);
    check("two-role logical admission",gate.activate(m,m,m,true,true,true));
    check("second admission rejected",!gate.activate(m,m,m,true,true,true));
    Frame f{9,10,3,1,id,{{0,400},{100,0},0,0},{{0,150},{100,0},0,0}};
    check("one coherent pair accepted",gate.publish(f)==Result::Accepted);
    check("identical duplicate no-op",gate.publish(f)==Result::Duplicate);
    auto conflict=f;conflict.bob.p.x=1;
    check("conflicting duplicate rejected without replacing pair",gate.publish(conflict)==Result::Rejected&&gate.sample(id.bob,9,10,3)->bob.p.x==0);
    auto wrong=f;wrong.frame++;wrong.sequence++;wrong.identity.bob=k(8);
    check("wrong stable support identity rejected",gate.publish(wrong)==Result::Rejected);
    wrong=f;wrong.frame++;wrong.sequence++;wrong.revision++;
    check("revision change requires external barrier",gate.publish(wrong)==Result::Rejected);
    check("provider exact epoch frame revision and support only",gate.sample(id.bob,9,10,3)&&!gate.sample(id.bob,9,9,3)&&!gate.sample(id.bob,10,10,3)&&!gate.sample(id.bob,9,10,4)&&!gate.sample(id.rod,9,10,3));
    check("client or stale loss cannot retire owner",gate.anchorLost(id.anchor,11,4,false)==Result::Rejected&&gate.anchorLost(id.anchor,10,4,true)==Result::Rejected);
    check("authority loss invalidates support",gate.anchorLost(id.anchor,11,4,true)==Result::Accepted&&!gate.sample(id.bob,9,10,3));
    check("loss event idempotent and conflicting replay rejected",gate.anchorLost(id.anchor,11,4,true)==Result::Duplicate&&gate.anchorLost(id.anchor,12,4,true)==Result::Rejected);
    f.frame=12;f.sequence=2;
    check("delayed pair and reactivation cannot resurrect anchor",gate.publish(f)==Result::Rejected&&!gate.activate(m,m,m,true,true,true));
    // Actual pinned Box2D world, synthetic crate geometry only. Test changed risk:
    // v1 omits COM/inertia; exact authority capture currently rejects damping.
    World w(9,4,8*1024*1024,61);
    const XZ h{100.1f,100.125f};
    if(!w.segment(k(1),{-5000,0},{5000,0})||!w.capsule(k(2),{800,85},30,80,80)||
       !w.box(k(3),{0,550},{5,5},0,true,0,true)||!w.box(k(4),{0,400},{4,150},3,false,0,true)||
       !w.box(k(5),{0,150},h,60,false,.25f)||!w.hinge(k(6),k(3),k(4),{0,0},{0,150})||
       !w.hinge(k(7),k(4),k(5),{0,-150},{0,100})||!w.setPawn(k(2)))return 2;
    Session session(w,9,{k(2)});Coordinator clock(session,9,500);
    topology::Registry reg;reg.geometryRevision=1;reg.originId=1;reg.terrain={k(1)};reg.bodies={k(2),k(3),k(4),k(5)};
    reg.joints={k(6),k(7)};reg.groups={{3,topology::Assembly::NativePendulum,{k(3),k(4),k(5)},{k(6),k(7)}}};
    reg.members={{256,1,k(2),0,{k(2),0,0,false},0}};
    const auto body=w.nativeBody(k(5));const auto original=b2Body_GetMassData(body);
    check("actual box mass/inertia/COM representable by current v1 fixture",representableV1(w,k(5),h,60));
    std::cout<<"FIXTURE_MASS "<<original.mass<<" INERTIA "<<original.rotationalInertia<<" COM "<<original.center.x<<","<<original.center.y<<"\n";
    auto altered=original;altered.rotationalInertia*=1.25f;b2Body_SetMassData(body,altered);
    check("actual custom inertia rejected by review oracle",!representableV1(w,k(5),h,60));
    check("current authority receipt alone misses custom inertia",bool(topology::AuthorityReceipt::capture(clock,reg,256)));
    altered=original;altered.center.x=.05f;b2Body_SetMassData(body,altered);
    check("actual custom COM rejected by review oracle",!representableV1(w,k(5),h,60));
    b2Body_SetMassData(body,original);b2Body_SetAngularDamping(body,500.f);
    check("actual nondefault damping rejected by v1 and receipt",!representableV1(w,k(5),h,60)&&!topology::AuthorityReceipt::capture(clock,reg,256));
    b2Body_SetAngularDamping(body,0);
    check("restored fixture mass data representable",representableV1(w,k(5),h,60));
    std::cout<<"PENDULUM_REVIEW_RESULT "<<total-failed<<"/"<<total<<" PASS\n";return failed?1:0;
}
