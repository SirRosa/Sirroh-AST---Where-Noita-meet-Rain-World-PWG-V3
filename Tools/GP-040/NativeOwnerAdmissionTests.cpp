#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "WorldField/Traversal/NativeObjectInventory32.h"
#include "Traversal/MovingFeatureView.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include <iostream>
#include <cstdlib>
#include <chrono>
namespace F=pwg::field;namespace A=F::a2;namespace J=pwg::j1;namespace D=d32;
using namespace pwg::traversal;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using R=A::J1RenderOwner;
 uint64_t count=0;
 J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
 R::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<::Batch>()};}
 J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
 J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return J::Code::Ok;}
 J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
 J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
 J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
#include "Physics2D/GP020Terrain/J3NativeObjectSpawn32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"
namespace C=D::terrain::j3;namespace W=D::wire;namespace N=F::traversal32;
int main(){
 constexpr auto Mode=W::TraversalReceipt::Version2Owners;
 for(uint16_t side:{uint16_t(128),uint16_t(256)}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,9,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),9,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    CHECK(world.capsule(p1,{-240,126},30,86,80)&&world.capsule(p2,{240,126},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    const auto admission=C::authoredNativeBodyAdmission32(17,9,roster);CHECK(admission);
    CHECK(admission->objects.size()==2);
    auto wrongRoster=roster;wrongRoster[1].capsule.id=5;
    CHECK(!C::authoredNativeBodyAdmission32(17,9,wrongRoster));
    for(const auto& spec:C::AuthoredNativeBoxes32)
        CHECK(world.box({9,spec.id},spec.center,spec.half,spec.mass,false,.25f));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    CHECK(runtime.begin(9,9,{{0,0},1,2}));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.initialReady());CHECK(runtime.attach(clock));
    std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
    CHECK(step.stepped&&step.committed&&runtime.healthy());CHECK(runtime.pump()==J::Code::Ok);CHECK(runtime.bundle());
    D::topology::Registry ledger;ledger.bodies={p1,p2};
    for(const auto& o:admission->objects){ledger.bodies.push_back(o.owner.key);ledger.objectOwners.push_back(o.owner);}
    ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed()){
        const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
        ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    }
    const auto p=runtime.capture(ledger,1,Mode);CHECK(p);
    CHECK(admission->descriptor(*p,roster,1));
    CHECK(!runtime.capture(ledger,1,W::TraversalReceipt::Version1));
    auto pin=std::make_shared<const C::ObjectAdmission>(*admission);
    C::FixedProfile fixed({17,9,9,1,1,0,0},{},W::Profile::Legacy,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,Mode,
        [](const W::GeometryStamp&,const D::topology::Member&,uint64_t,const W::ActionStamp&){return std::optional<W::ActionDependency>{};},pin);
    auto bytes=W::encode(*p,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(bytes);
    CHECK(fixed.decode(*bytes,roster));
    C::ExactReceiptInbox inbox(W::Profile::Legacy,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,pin);
    CHECK(inbox.offer(p->seed.frame,*bytes,*bytes));
    CHECK(inbox.takeThrough(p->seed.frame)==bytes);
    auto bad=*p;bad.seed.objectOwners[0].ledgeCapabilities=2;
    CHECK(!admission->descriptor(bad,roster,1));
    auto badBytes=W::encode(bad,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(badBytes);
    CHECK(!fixed.decode(*badBytes,roster));
    C::ExactReceiptInbox badInbox(W::Profile::Legacy,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,pin);
    CHECK(!badInbox.offer(p->seed.frame,*badBytes,*badBytes));
    const auto b=runtime.bundle()->bound;const FeatureCoverage coverage{{-1200,-1200},{1200,1200}};
    CapsuleProfile cap{6,30,86,.1};Scope scope{17,9,1,1};
    auto frame=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    CHECK(frame.field);
    const auto inventory=N::nativeObjectInventory(p->seed,ledger.objectOwners);CHECK(inventory&&inventory->size()==2);
    const auto moving=N::movingFrame(frame,p->seed,p1,coverage,*inventory,true,[&](D::Key k){return world.bindingValid(k);});CHECK(moving);
    C::NativeActionTarget32 t;t.activation=b->id;t.ref=inventory->front().ref;t.ref.parameter=.25;
    t.body=inventory->front().body;t.shapeRevision=1;t.capabilities=1;
    const auto local=moving->support(t.ref,moving->view);CHECK(local);t.localAnchor=local->second;
    CHECK(N::historicalNativeTarget(t,*admission,*p,*moving,scope,6));
    auto wrong=t;wrong.localAnchor.x+=1;CHECK(!N::historicalNativeTarget(wrong,*admission,*p,*moving,scope,6));
    wrong=t;wrong.capabilities=2;CHECK(!N::historicalNativeTarget(wrong,*admission,*p,*moving,scope,6));
    wrong=t;wrong.body.id=4;CHECK(!N::historicalNativeTarget(wrong,*admission,*p,*moving,scope,6));
    CHECK(!N::historicalNativeTarget(t,*admission,bad,*moving,scope,6));
    std::cout<<"NP10 actual native owner admission profile="<<side<<" bytes="<<bytes->size()<<" PASS\n";
 }
 std::cout<<"PASS "<<checks<<" focused native admission checks\n";
}
