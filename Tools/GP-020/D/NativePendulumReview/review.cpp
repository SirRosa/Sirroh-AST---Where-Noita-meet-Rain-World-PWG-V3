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
// Separate scoped portable fixture. Session is the sole ticking owner here;
// mutation is supplied directly to its journal, NOT through UE/Coordinator
// ingress (the latter currently has no native-anchor mutation API).
static void anchorLossFixture(){
    World w(9,4,8*1024*1024,61);
    const XZ h{100.1f,100.125f};
    const bool built=w.segment(k(1),{-5000,0},{5000,0})&&w.capsule(k(2),{800,85},30,80,80)&&
        w.box(k(3),{0,550},{5,5},0,true,0,true)&&w.box(k(4),{0,400},{4,150},3,false,0,true)&&
        w.box(k(5),{0,150},h,60,false,.25f)&&w.hinge(k(6),k(3),k(4),{0,0},{0,150})&&
        w.hinge(k(7),k(4),k(5),{0,-150},{0,100})&&w.setPawn(k(2))&&w.initialMotion(k(5),{100,0},0,1);
    check("anchor-loss fixture created in existing solver",built);if(!built)return;
    const auto p=w.pose(k(5));
    const auto pv=w.pointVelocity(k(5),{p.p.x+50,p.p.z-20});
    check("actual support point velocity contains angular term once",near(pv.x,p.v.x+20*p.omega,.001f)&&near(pv.z,p.v.z+50*p.omega,.001f));
    const auto before=w.stateHash();const auto revision=w.rev();const auto high=w.highWater();const auto history=w.historyCount();
    const float comBefore=(3*w.pose(k(4)).p.z+60*w.pose(k(5)).p.z)/63;
    const d32::Frame invalid{9,1,revision,{{k(2),0,0,false}},{{Command::Remove,k(3)},{Command::Remove,k(6)}}};
    // World batch validation is nonmutating. Session::apply instead latches
    // failed on ANY world.step refusal, so invalid requests must be filtered
    // before submitting to Session. Test that separate limitation at the end.
    check("actual joint and endpoint removal rejected before mutation",!w.step(1,invalid.mutations)&&w.healthy()&&w.stateHash()==before&&w.tick()==0&&w.rev()==revision&&w.historyCount()==history&&w.valid(k(3))&&w.valid(k(6)));
    Session owner(w,9,{k(2)});
    const d32::Frame loss{9,1,revision,{{k(2),0,0,false}},{{Command::Remove,k(3)}}};
    if(!owner.advance(loss)){check("actual single-anchor removal",false);return;}
    check("actual anchor and hingeA retired; rod bob and hingeB survive",!w.valid(k(3))&&!w.valid(k(6))&&w.bindingValid(k(4))&&w.bindingValid(k(5))&&w.bindingValid(k(7))&&w.bindingValid(k(2))&&w.rev()==revision+1&&w.highWater()==high);
    const auto mRod=readPhysical(w,k(4)),mBob=readPhysical(w,k(5));
    const float fall=comBefore-(3*w.pose(k(4)).p.z+60*w.pose(k(5)).p.z)/63;
    check("detached physical mass remains in domain and falls",mRod&&mBob&&near(mRod->mass+mBob->mass,63,.001f)&&fall>0);
    std::cout<<"FIXTURE_ANCHOR_LOSS_FALL_CM "<<fall<<" MASS_KG "<<(mRod&&mBob?mRod->mass+mBob->mass:0)<<"\n";
    const auto after=w.stateHash(),afterRevision=w.rev();
    check("duplicate journal frame rejected without mutation",!owner.advance(loss)&&w.stateHash()==after&&w.rev()==afterRevision);
    std::vector<uint64_t> replay;
    check("exact local unconfirmed anchor-loss replay",owner.correct(1,{k(2),0,0,false},&replay)&&replay.size()==1&&replay[0]==after&&w.stateHash()==after&&!w.valid(k(3))&&w.bindingValid(k(7)));
    owner.confirm(1);
    check("confirmed anchor loss cannot replay across watermark",!owner.correct(1,{k(2),0,0,false})&&w.stateHash()==after);
    const d32::Frame repeated{9,2,afterRevision,{{k(2),0,0,false}},{{Command::Remove,k(3)}}};
    check("world refuses repeated removal without state mutation",!w.step(2,repeated.mutations)&&w.healthy()&&w.tick()==1&&w.stateHash()==after);
    check("current Session latches failed on invalid mutation despite intact solver",!owner.advance(repeated)&&!owner.healthy()&&w.healthy()&&w.tick()==1&&w.stateHash()==after);
}
int main(){
    // Values come from synthetic vertices with observed-like dimensions; this
    // exercises the old union helper as input to the new cross-stage check.
    std::vector<d32::native::XYZ> vertices,outer;
    for(double x:{-100.,100.})for(double y:{-100.,100.})for(double z:{-100.,100.})vertices.push_back({x,y,z});
    for(double x:{-100.1,100.1})for(double y:{-100.12,100.12})for(double z:{-100.125,100.125})outer.push_back({x,y,z});
    const auto projection=d32::native::crate(vertices,outer,60);
    if(!projection)return 2;
    const Descriptor descriptor{"fixture.mesh","fixture.setup","fixture.template",*projection,.01f,500};
    check("template/live same measured projection and fingerprint",descriptorMatches(descriptor,descriptor));
    auto mismatch=descriptor;mismatch.bodySetupFingerprint="other";
    check("live BodySetup mismatch refused",!descriptorMatches(descriptor,mismatch));
    mismatch=descriptor;mismatch.rootTemplate="other";
    check("live root template mismatch refused",!descriptorMatches(descriptor,mismatch));
    mismatch=descriptor;mismatch.projection.half.x+=1;
    check("live extent or inertia mismatch refused",!descriptorMatches(descriptor,mismatch));
    mismatch=descriptor;mismatch.angularDamping=0;
    check("authored damping mismatch refused",!descriptorMatches(descriptor,mismatch));
    mismatch=descriptor;mismatch.projection.authoredMass=std::numeric_limits<double>::quiet_NaN();
    check("nonfinite live descriptor refused",!descriptorMatches(descriptor,mismatch));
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
    PairFrame f{9,10,3,1,id,{{0,400},{100,0},0,0},{{0,150},{100,0},0,0}};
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
    const auto measured=readPhysical(w,k(5)); // synthetic reference only
    check("independent reference and approval required",referenceGateV1(w,k(5),h,60,measured,true)&&
        !referenceGateV1(w,k(5),h,60,std::nullopt,true)&&!referenceGateV1(w,k(5),h,60,measured,false));
    auto nonEquivalent=*measured;nonEquivalent.linearDamping=.01f;nonEquivalent.angularDamping=500;
    check("non-equivalent reference damping cannot be silently mapped",!referenceGateV1(w,k(5),h,60,nonEquivalent,true));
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
    anchorLossFixture();
    std::cout<<"PENDULUM_REVIEW_RESULT "<<total-failed<<"/"<<total<<" PASS\n";return failed?1:0;
}
