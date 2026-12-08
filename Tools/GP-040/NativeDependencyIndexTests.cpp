#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "WorldField/Traversal/NativeDependencyAdmission32.h"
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
    CHECK(world.capsule(p1,{-585,160},30,86,80)&&world.capsule(p2,{240,126},30,86,80));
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
    namespace TW=C::traversalwire;
    const auto b=runtime.bundle()->bound;const FeatureCoverage coverage{{-1200,-1200},{1200,1200}};
    CapsuleProfile cap{6,30,86,.01};Scope scope{17,9,1,1};
    auto frame=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    CHECK(frame.field);
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);CHECK(closure);
    const auto inventory=N::nativeObjectInventory(p->seed,ledger.objectOwners);CHECK(inventory&&inventory->size()==2);
    const auto moving=N::movingFrame(frame,p->seed,p1,coverage,*inventory,true,[&](D::Key k){return world.bindingValid(k);});CHECK(moving);
    C::TerrainActionDependency offer;offer.scope=scope;offer.sequence=1;offer.start=p->seed.frame+6;offer.expires=offer.start+300;
    offer.definition=189;offer.definitionRevision=10;offer.asset=94;offer.assetRevision=11;offer.profile=6;
    offer.initial=C::TerrainStartClip{1,0.,1.};
    C::NativeActionTarget32 t;t.activation=b->id;t.ref=inventory->front().ref;t.ref.parameter=1.;
    t.body=inventory->front().body;t.shapeRevision=1;t.capabilities=1;
    const auto local=moving->support(t.ref,moving->view);CHECK(local);t.localAnchor=local->second;offer.nativeFront=t;
    TW::Definition def;auto& a=def.action;
    a.id=offer.definition;a.revision=offer.definitionRevision;a.asset=offer.asset;a.assetRevision=offer.assetRevision;a.profile=offer.profile;
    a.length=1.;a.velocitySpace=RootVelocitySpace::World;
    a.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};a.supportRoles.fill(Role::Front);
    a.gripOffsets[0]={60,-60};a.gripOffsets[1]={60,-60};
    a.limits[0]={600.,235440.,20.,12.};a.limits[1]=a.limits[0];
    const auto front=bit(Role::Front);def.required={front,front,0,0};def.grips={0,front,0,0};
    CHECK(moving->sweepAtFrame(cap,frame.capsuleCenter,frame.capsuleCenter)==Availability::Valid);
    CHECK(moving->sweepAtFrame(cap,frame.capsuleCenter,{-820,160})!=Availability::Valid);
    CHECK(moving->sweepAtFrame(cap,frame.capsuleCenter,{t.localAnchor.x-700+60,250-60})==Availability::Valid);
    const auto bytes=TW::encode(offer,Mode);CHECK(bytes);
    TW::Dependencies legacy;
    TW::Dependencies index(Mode);
    CHECK(legacy.receiptMode()==W::TraversalReceipt::Version1&&index.receiptMode()==Mode);
    CHECK(legacy.admit(*bytes,roster,*closure,def)==TW::Admission::Rejected);
    CHECK(index.admit(*bytes,roster,*closure,def)==TW::Admission::Rejected);
    const auto binding=[&](D::Key k){return world.bindingValid(k);};
    const auto witness=TW::NativeFrontWitness::prove(offer,def,*closure,*admission,*p,roster,1,frame,coverage,binding);CHECK(witness);
    auto wrong=offer;wrong.nativeFront->localAnchor.x+=1.;
    CHECK(!TW::NativeFrontWitness::prove(wrong,def,*closure,*admission,*p,roster,1,frame,coverage,binding));
    auto wrongBytes=TW::encode(wrong,Mode);CHECK(wrongBytes);
    CHECK(index.admit(*wrongBytes,roster,*closure,def,&*witness)==TW::Admission::Rejected);
    auto wrongDef=def;wrongDef.action.gripOffsets[1].x+=1.;
    CHECK(index.admit(*bytes,roster,*closure,wrongDef,&*witness)==TW::Admission::Rejected);
    auto badRoster=roster;badRoster[0].capsule.id=2;
    CHECK(index.admit(*bytes,badRoster,*closure,def,&*witness)==TW::Admission::Rejected);
    wrong=offer;wrong.start=p->seed.frame;wrong.expires=wrong.start+300;
    CHECK(!TW::NativeFrontWitness::prove(wrong,def,*closure,*admission,*p,roster,1,frame,coverage,binding));
    CHECK(!TW::NativeFrontWitness::prove(offer,def,*closure,*admission,*p,roster,1,frame,coverage,
        [&](D::Key k){return k!=D::Key{9,4}&&binding(k);}));
    CHECK(!TW::NativeFrontWitness::prove(offer,def,*closure,*admission,*p,roster,1,frame,coverage,
        [&](D::Key k){return k!=p2&&binding(k);}));
    auto corrupt=*p;corrupt.seed.objectOwners.pop_back();
    CHECK(!TW::NativeFrontWitness::prove(offer,def,*closure,*admission,corrupt,roster,1,frame,coverage,binding));
    // The existing authority queue accepts only this exact value/tick.
    CHECK(witness->authorizes(*bytes,b,p->seed.frame));
    CHECK(!witness->authorizes(*bytes,b,p->seed.frame+1));
    CHECK(!witness->authorizes(*bytes,{},p->seed.frame));
    CHECK(!witness->authorizes(*wrongBytes,b,p->seed.frame));
    auto otherOffer=offer;++otherOffer.sequence;
    const auto otherBytes=TW::encode(otherOffer,Mode);CHECK(otherBytes);
    CHECK(!witness->authorizes(*otherBytes,b,p->seed.frame));
    CHECK(index.size()==0);
    CHECK(index.admit(*bytes,roster,*closure,def,&*witness)==TW::Admission::Accepted);
    CHECK(index.admit(*bytes,roster,*closure,def,&*witness)==TW::Admission::Duplicate);
    CHECK(index.size()==1);
    const auto member=p->seed.members.front();
    const auto pending=index.canonicalPending(p->geometry,member,offer.start-1,120,[](uint64_t){return true;});
    CHECK(pending&&TW::encode(*pending,Mode)==bytes);
    const auto start=index.canonicalStart(p->geometry,member,offer.start);
    CHECK(start&&TW::encode(*start,Mode)==bytes);
    auto wrongGeometry=p->geometry;++wrongGeometry.job;
    CHECK(!index.canonicalStart(wrongGeometry,member,offer.start));
    auto wrongMember=member;++wrongMember.generation;
    CHECK(!index.canonicalStart(p->geometry,wrongMember,offer.start));
    W::ActionStamp stamp{offer.sequence,offer.start,offer.expires,offer.definition,offer.definitionRevision,offer.asset,offer.assetRevision,offer.profile,1,0,0.,1.,0.,Phase::Approach,0,ClipPhase::Playing,true,false};
    const auto activeValue=index.canonicalTerrain(p->geometry,member,offer.start,stamp);
    CHECK(activeValue&&TW::encode(*activeValue,Mode)==bytes);
    const auto bound=index.resolve(p->geometry,member,offer.start,stamp);
    CHECK(bound&&D::sameRef(bound->plan.targets[0],t.ref));
    auto badStamp=stamp;++badStamp.assetRevision;
    CHECK(!index.canonicalTerrain(p->geometry,member,offer.start,badStamp));
    const auto hydrated=W::hydrateAction(p->geometry,member,offer.start,stamp,
        [&](const W::GeometryStamp& g,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action){return index.resolve(g,m,tick,action);});
    CHECK(hydrated&&W::actionStamp(*hydrated)==stamp);
    auto activePacket=*p;activePacket.seed.frame=offer.start;activePacket.seed.members.front().action=*hydrated;
    auto activeBytes=W::encode(activePacket,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    CHECK(activeBytes);
    C::ExactReceiptInbox inbox(W::Profile::Legacy,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,
        std::make_shared<const C::ObjectAdmission>(*admission));
    CHECK(inbox.offer(offer.start,*activeBytes,*activeBytes));
    CHECK(inbox.takeThrough(offer.start)==activeBytes);
    // NP9 compatibility is tested with actual immutable field descriptor,
    // not a hand-constructed invalid value or a reused native dependency.
    const auto& ownerManifest=b->source->owners.front();
    const auto contour=b->finalRoot->derived(ownerManifest.key);CHECK(contour&&!contour->runs.empty());
    const auto& run=contour->runs.front();
    auto oldOffer=offer;oldOffer.nativeFront.reset();
    oldOffer.targets[0]=TerrainTargetDescriptor{b->id,
        {b->id.content.request.fieldEpoch,ownerManifest.key,ownerManifest.halo,run.a,run.direction,b->id.content.origin.revision},run,0};
    const auto oldBytes=TW::encode(oldOffer);CHECK(oldBytes&&TW::encode(oldOffer,Mode)==oldBytes);
    CHECK(legacy.admit(*oldBytes,roster,*closure,def)==TW::Admission::Accepted);
    const auto legacyStart=legacy.canonicalStart(p->geometry,member,oldOffer.start);
    CHECK(legacyStart&&!legacyStart->nativeFront&&TW::encode(*legacyStart)==oldBytes);
    CHECK(legacy.resolve(p->geometry,member,oldOffer.start,stamp));
    const auto legacyReplay=legacy.canonicalTerrain(p->geometry,member,oldOffer.start,stamp);
    CHECK(legacyReplay&&TW::encode(*legacyReplay)==oldBytes);
    TW::Dependencies staged(index);
    CHECK(staged.receiptMode()==Mode&&staged.canonicalStart(p->geometry,member,offer.start));
    CHECK(index.retireBefore(offer.expires+1)&&index.size()==0);
    CHECK(!index.canonicalStart(p->geometry,member,offer.start));
    CHECK(index.admit(*bytes,roster,*closure,def,&*witness)==TW::Admission::Rejected);
    std::cout<<"NP10 historical index profile="<<side<<" dependency_bytes="<<bytes->size()<<" PASS\n";
 }
 std::cout<<"PASS "<<checks<<" focused index/fixture checks\n";
}
