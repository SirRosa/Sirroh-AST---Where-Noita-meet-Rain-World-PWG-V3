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
    const auto b=runtime.bundle()->bound;const FeatureCoverage coverage{{-1200,-1200},{1200,1200}};
    CapsuleProfile cap{6,30,86,.1};Scope scope{17,9,1,1};
    auto frame=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    CHECK(frame.field);
    const auto inventory=N::nativeObjectInventory(p->seed,ledger.objectOwners);CHECK(inventory&&inventory->size()==2);
    const auto moving=N::movingFrame(frame,p->seed,p1,coverage,*inventory,true,[&](D::Key k){return world.bindingValid(k);});CHECK(moving);
    // Portable contract fixture only. Names are independently authored
    // test values, not a claim that the real generator exports a POI.
    auto authored=*admission;
    const auto& body=authored.objects.front();
    const double hz=body.owner.half.z;
    C::ObjectAdmission::POIFeature feature{"fixture-placement-A","fixture-object-A",
        {Source::POI,901,3,7,5,0},body.owner.key,body.owner.shapeRevision,4,{-20,hz},{20,hz},{0,1}};
    authored.poiFeatures={feature};CHECK(authored.valid());
    const auto withPOI=N::nativeObjectInventory(p->seed,authored);CHECK(withPOI&&withPOI->size()==3);
    const auto typed=N::movingFrame(frame,p->seed,p1,coverage,*withPOI,true,[&](D::Key k){return world.bindingValid(k);});CHECK(typed);
    C::NativeActionTarget32 t;t.activation=b->id;t.ref=feature.ref;t.ref.parameter=.25;
    t.body=feature.body;t.shapeRevision=feature.shapeRevision;t.capabilities=feature.capabilities;
    const auto local=typed->support(t.ref,typed->view);CHECK(local);t.localAnchor=local->second;
    CHECK(N::historicalNativeTarget(t,authored,*p,*typed,scope,6));
    // The very same geometrically valid POI view does NOT grant an action
    // when the independently admitted contract is Body-only.
    CHECK(!N::historicalNativeTarget(t,*admission,*p,*typed,scope,6));
    auto wrong=t;wrong.ref.owner+=1;CHECK(!N::historicalNativeTarget(wrong,authored,*p,*typed,scope,6));
    wrong=t;wrong.ref.generation+=1;CHECK(!N::historicalNativeTarget(wrong,authored,*p,*typed,scope,6));
    wrong=t;wrong.ref.bundle+=1;CHECK(!N::historicalNativeTarget(wrong,authored,*p,*typed,scope,6));
    wrong=t;wrong.shapeRevision+=1;CHECK(!N::historicalNativeTarget(wrong,authored,*p,*typed,scope,6));
    wrong=t;wrong.capabilities=1;CHECK(!N::historicalNativeTarget(wrong,authored,*p,*typed,scope,6));
    wrong=t;wrong.body.id=4;CHECK(!N::historicalNativeTarget(wrong,authored,*p,*typed,scope,6));
    wrong=t;wrong.localAnchor.x+=1;CHECK(!N::historicalNativeTarget(wrong,authored,*p,*typed,scope,6));
    auto tampered=*withPOI;tampered.back().a.x-=2;tampered.back().b.x+=2;
    const auto falseView=N::movingFrame(frame,p->seed,p1,coverage,tampered,true,[&](D::Key k){return world.bindingValid(k);});CHECK(falseView);
    wrong=t;wrong.localAnchor=falseView->support(t.ref,falseView->view)->second;
    CHECK(!N::historicalNativeTarget(wrong,authored,*p,*falseView,scope,6));
    auto bad=authored;bad.poiFeatures[0].instanceId.clear();CHECK(!bad.valid());
    bad=authored;bad.poiFeatures[0].normal={0,-1};CHECK(!bad.valid());
    bad=authored;bad.poiFeatures[0].a.z-=1;CHECK(!bad.valid());
    bad=authored;bad.poiFeatures[0].body.id=99;CHECK(!bad.valid());
    bad=authored;bad.poiFeatures[0].shapeRevision+=1;CHECK(!bad.valid());
    bad=authored;bad.poiFeatures.push_back(feature);CHECK(!bad.valid());
    bad=authored;auto duplicate=feature;duplicate.ref.feature=8;duplicate.localId="other-object";bad.poiFeatures.push_back(duplicate);CHECK(!bad.valid());
    bad=authored;duplicate=feature;duplicate.ref.owner=902;duplicate.ref.feature=8;bad.poiFeatures.push_back(duplicate);CHECK(!bad.valid());
    bad=authored;duplicate=feature;duplicate.ref.feature=8;duplicate.ref.generation=4;bad.poiFeatures.push_back(duplicate);CHECK(!bad.valid());
    bad=authored;duplicate=feature;duplicate.ref.feature=8;bad.poiFeatures.push_back(duplicate);CHECK(bad.valid());
    auto wrongPacket=*p;wrongPacket.seed.objectOwners[0].ledgeCapabilities=2;
    CHECK(!N::nativeObjectInventory(wrongPacket.seed,authored));
    CHECK(!N::historicalNativeTarget(t,authored,wrongPacket,*typed,scope,6));
    // A transverse authored source spline crosses XZ at a POINT, never
    // an artificial segment. Check the exact contract, canonical ref and
    // historical support, with no new Body permission or motor activation.
    auto pointContract=*admission;
    auto point=feature;point.ref.feature=9;point.a=point.b={20,hz};
    point.lane=C::ObjectAdmission::POIFeature::LaneSource{"fixture-edge",2,0,{20,hz-.125}};
    pointContract.poiFeatures={point};CHECK(pointContract.valid());
    auto noSource=pointContract;noSource.poiFeatures[0].lane.reset();CHECK(!noSource.valid());
    auto wrongKind=pointContract;wrongKind.poiFeatures[0].lane->kind=0;CHECK(!wrongKind.valid());
    auto wrongAnchor=pointContract;wrongAnchor.poiFeatures[0].lane->authoredPoint.z-=1;CHECK(!wrongAnchor.valid());
    const auto pointInventory=N::nativeObjectInventory(p->seed,pointContract);CHECK(pointInventory&&pointInventory->size()==3);
    const auto pointFrame=N::movingFrame(frame,p->seed,p1,coverage,*pointInventory,true,[&](D::Key k){return world.bindingValid(k);});CHECK(pointFrame);
    auto pointTarget=t;pointTarget.ref=point.ref;pointTarget.localAnchor=point.a;
    CHECK(N::historicalNativeTarget(pointTarget,pointContract,*p,*pointFrame,scope,6));
    CHECK(pointFrame->support(point.ref,pointFrame->view));
    CHECK(pointFrame->targets->capabilities(point.ref,pointFrame->view)==point.capabilities);
    auto alias=pointTarget;alias.ref.parameter=.5;
    CHECK(pointFrame->targets->resolve(alias.ref,pointFrame->view).status==Availability::Invalid);
    CHECK(!pointFrame->targets->capabilities(alias.ref,pointFrame->view));
    CHECK(!pointFrame->support(alias.ref,pointFrame->view));
    CHECK(!N::historicalNativeTarget(alias,pointContract,*p,*pointFrame,scope,6));
    auto tiny=pointContract;tiny.poiFeatures[0].b.x+=.1;CHECK(!tiny.valid());
    auto floating=pointContract;floating.poiFeatures[0].a.z-=1;floating.poiFeatures[0].b.z-=1;CHECK(!floating.valid());
    auto falseBinding=*pointInventory;falseBinding.back().a.x+=1;falseBinding.back().b.x+=1;
    const auto otherPoint=N::movingFrame(frame,p->seed,p1,coverage,falseBinding,true,[&](D::Key k){return world.bindingValid(k);});CHECK(otherPoint);
    auto spoof=pointTarget;spoof.localAnchor.x+=1;
    CHECK(!N::historicalNativeTarget(spoof,pointContract,*p,*otherPoint,scope,6));
    auto bodyPoint=*inventory;bodyPoint.front().b=bodyPoint.front().a;
    CHECK(!N::movingFrame(frame,p->seed,p1,coverage,bodyPoint,true,[&](D::Key k){return world.bindingValid(k);}));
    CHECK(!N::nativeCatchStyle(frame,*pointFrame,pointTarget,86,-1));
    // POI motor/chooser remains intentionally closed pending the actual
    // generator and world binding; never alias this fixture as a Body Catch.
    CHECK(!N::nativeCatchStyle(frame,*typed,t,86,-1));
    std::cout<<"NP10 authored POI contract only profile="<<side<<" PASS\n";
 }
 std::cout<<"PASS "<<checks<<" focused POI ownership checks\n";
}
