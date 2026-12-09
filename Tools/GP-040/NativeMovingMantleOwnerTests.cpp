#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "WorldField/Traversal/NativeObjectInventory32.h"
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
    CHECK(world.capsule(p1,{-240,126},30,86,80)&&world.capsule(p2,{240,126},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    auto admission=C::authoredNativeBodyAdmission32(17,9,roster);CHECK(admission);
    CHECK(admission->objects.size()==2);
    auto wrongRoster=roster;wrongRoster[1].capsule.id=5;
    CHECK(!C::authoredNativeBodyAdmission32(17,9,wrongRoster));
    // Recorded CP432 actual source values, only for a portable native
    // reproduction, not a second authored owner or runtime asset substitute.
    D::topology::Body crate;crate.key={9,5};crate.shape=D::topology::Shape::Box;
    crate.half=D::cm(D::meters({100.099998474f,100.125f}));crate.pose.p={0,150};
    crate.mass=60;crate.friction=.25f;crate.lock=false;
    admission->objects.push_back({{crate.key,crate.shape,crate.half,1,0},crate});
    for(uint64_t j=1;j<=2;++j){
        const double x=j==1?-100.:99.6000019;
        C::ObjectAdmission::POIFeature f{"CP432-real-placement","BP_Pushable_U_Crate_C_0",
            {Source::POI,5138664556722274644ULL,9,j,0xe32138287ef6ULL,0},crate.key,1,4,
            {x,crate.half.z},{x,crate.half.z},{0,1}};
        f.lane=C::ObjectAdmission::POIFeature::LaneSource{j==1?"ParkourActor2":"ParkourActor3",2,0,{x,100}};
        admission->poiFeatures.push_back(f);
    }
    CHECK(admission->valid());
    for(const auto& e:admission->objects){
        const auto& b=e.body;
        CHECK(world.highWater()+1==b.key.id);
        CHECK(world.box(b.key,b.pose.p,b.half,b.mass,b.lock,b.friction));
        const auto canonical=D::cm(D::meters(b.half));
        CHECK(canonical.x==e.owner.half.x&&canonical.z==e.owner.half.z);
        CHECK(world.bindingValid(b.key));
    }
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
    // Real native force on a portable single-owner fixture. Do not write
    // positions, angles, receipt samples or the feature provider by hand.
    const auto body=world.nativeBody(crate.key);CHECK(b2Body_IsValid(body));
    const auto initialPose=world.pose(crate.key);
    const auto oldTyped=N::nativeObjectInventory(p->seed,*admission);
    CHECK(oldTyped);
    const auto oldMoving=N::movingFrame(frame,p->seed,p1,coverage,*oldTyped,true,[&](D::Key k){return world.bindingValid(k);});CHECK(oldMoving);
    b2Body_ApplyLinearImpulse(body,{30.f,120.f},b2Body_GetWorldPoint(body,{.8f,0.f}),true);
    for(int tick=0;tick<6;++tick){
        events.clear();const auto next=runtime.step(clock.nextNative(),events);
        CHECK(next.stepped&&runtime.healthy());const auto pumped=runtime.pump();CHECK(pumped==J::Code::Ok||pumped==J::Code::Pending||pumped==J::Code::NotReady);CHECK(runtime.healthy());
    }
    const auto nowPose=world.pose(crate.key);
    CHECK(std::hypot(nowPose.p.x-initialPose.p.x,nowPose.p.z-initialPose.p.z)>1.);
    CHECK(std::abs(nowPose.angle-initialPose.angle)>.01);
    ledger.members.clear();ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed()){
        const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
        ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    }
    const auto q=runtime.capture(ledger,1,Mode);CHECK(q&&admission->descriptor(*q,roster,1));
    CHECK(q->seed.frame==p->seed.frame+6&&q->seed.objectOwners==p->seed.objectOwners);
    const auto current=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    CHECK(current.field);
    const auto typed=N::nativeObjectInventory(q->seed,*admission);CHECK(typed&&typed->size()==4);
    const auto full=N::movingFrame(current,q->seed,p1,coverage,*typed,true,[&](D::Key k){return world.bindingValid(k);});CHECK(full);
    // Independently restore the actual authority receipt. The AP view uses
    // the same immutable field lease and explicit source owner contract.
    const auto restored=D::topology::FrozenDomain::fromAuthority(q->seed);CHECK(restored);
    auto replica=*q;replica.seed=restored->receipt();
    const auto apField=N::seedField({b,N::stampOf(b),q->seed.frame},b,replica.seed,p1,scope,cap,coverage,
        [](const F::Material& m){return uint64_t(m.traversal);},[&](D::Key k){return restored->binding(k);});
    CHECK(apField.field);
    const auto apInventory=N::nativeObjectInventory(replica.seed,*admission);CHECK(apInventory);
    const auto ap=N::movingFrame(apField,replica.seed,p1,coverage,*apInventory,true,[&](D::Key k){return restored->binding(k);});CHECK(ap);
    for(const auto& feature:admission->poiFeatures){
        C::NativeActionTarget32 t{b->id,feature.ref,feature.body,feature.shapeRevision,feature.capabilities,feature.a};
        const auto e=N::historicalNativeTarget(t,*admission,*q,*full,scope,6);
        const auto a=N::historicalNativeTarget(t,*admission,replica,*ap,scope,6);
        const auto old=N::historicalNativeTarget(t,*admission,*p,*oldMoving,scope,6);
        CHECK(e&&a&&old);
        const auto point=b2Body_GetWorldPoint(body,D::meters({float(feature.a.x),float(feature.a.z)}));
        const auto velocity=b2Body_GetWorldPointVelocity(body,point);
        const auto pos=D::cm(point),vel=D::cm(velocity);
        const auto rot=b2Body_GetRotation(body);
        CHECK(std::hypot(e->anchor.x-pos.x,e->anchor.z-pos.z)<.01);
        CHECK(std::hypot(e->anchor.vx-vel.x,e->anchor.vz-vel.z)<.02);
        CHECK(std::hypot(e->anchor.nx+rot.s,e->anchor.nz-rot.c)<1.e-4);
        CHECK(D::sameAnchor(e->anchor,a->anchor));
        CHECK(std::hypot(e->anchor.x-old->anchor.x,e->anchor.z-old->anchor.z)>1.);
        CHECK(oldMoving->targets->resolve(t.ref,full->view).status!=Availability::Valid);
        CHECK(!N::historicalNativeTarget(t,*admission,*p,*full,scope,6));
        // New CP440: exact authored pair, no alias to Body Catch.
        const int outward=feature.a.x<0?-1:1;
        CHECK(N::nativeMantleFeature(*admission,t,outward));
        CHECK(!N::nativeMantleFeature(*admission,t,-outward));
        const auto pawn=world.pose(outward<0?p1:p2);
        const Vec2 center{pawn.p.x,pawn.p.z};
        const auto measure=N::nativeMantleMeasure(t,*admission,*q,*full,scope,6,center,86,outward);
        const auto restoredMeasure=N::nativeMantleMeasure(t,*admission,replica,*ap,scope,6,center,86,outward);
        CHECK(measure&&restoredMeasure);
        CHECK(D::sameAnchor(measure->front,restoredMeasure->front));
        CHECK(D::sameAnchor(measure->back,restoredMeasure->back));
        CHECK(measure->depthCm>150.&&measure->depthCm<200.);
        CHECK(std::abs(measure->depthCm-199.6000019*rot.c)<.01);
        CHECK(std::abs(measure->heightCm-(e->anchor.z-center.z+86.))<1.e-6);
        CHECK(!N::nativeMantleMeasure(t,*admission,*p,*full,scope,6,center,86,outward));
        CHECK(!N::nativeMantleMeasure(t,*admission,*q,*full,scope,6,center,86,-outward));
        auto wrongKind=t;wrongKind.capabilities=1;
        CHECK(!N::nativeMantleMeasure(wrongKind,*admission,*q,*full,scope,6,center,86,outward));
        auto missing=*admission;
        missing.poiFeatures.erase(std::remove_if(missing.poiFeatures.begin(),missing.poiFeatures.end(),
            [&](const auto& x){return x.ref.feature!=feature.ref.feature;}),missing.poiFeatures.end());
        CHECK(!N::nativeMantleMeasure(t,missing,*q,*full,scope,6,center,86,outward));
        if(outward<0){
            namespace TW=C::traversalwire;
            const auto closure=C::GeometryClosure::deriveVerified(b,*active);CHECK(closure);
            C::TerrainActionDependency offer;offer.scope=scope;offer.sequence=1;offer.start=q->seed.frame+1;offer.expires=offer.start+300;
            offer.definition=2;offer.definitionRevision=10;offer.asset=1;offer.assetRevision=11;offer.profile=6;
            offer.initial=C::TerrainStartClip{1,0.,1.};offer.nativeFront=t;
            // Synthetic definition solely to exercise the shared dependency
            // and moving-owner path, not evidence for the original montage.
TW::Definition def;auto& action=def.action;
            action.id=offer.definition;action.revision=offer.definitionRevision;action.asset=offer.asset;action.assetRevision=offer.assetRevision;action.profile=offer.profile;
            action.length=1.;action.velocitySpace=RootVelocitySpace::World;
            action.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};action.supportRoles.fill(Role::Front);
            action.gripOffsets[0]={-60,-60};action.gripOffsets[1]={-60,-60};
            action.limits[0]={600.,235440.,20.,12.};action.limits[1]=action.limits[0];
            const auto front=bit(Role::Front);def.required={front,front,0,0};def.grips={0,front,0,0};
            const auto bytes=TW::encode(offer,Mode);CHECK(bytes);
            CHECK(TW::bindNativeFront(offer,def,*closure));
            auto wrong=offer;wrong.nativeFront->capabilities=1;
            CHECK(!TW::bindNativeFront(wrong,def,*closure));
            auto catchDef=def;catchDef.action.asset=94;catchDef.action.id=188;
            auto catchOffer=offer;catchOffer.asset=94;catchOffer.definition=188;
            CHECK(!TW::bindNativeFront(catchOffer,catchDef,*closure));
            const auto binding=[&](D::Key k){return world.bindingValid(k);};
            const auto witness=TW::NativeFrontWitness::prove(offer,def,*closure,*admission,*q,roster,1,current,coverage,binding);
            CHECK(witness);
            TW::Dependencies index(Mode);
            CHECK(index.admit(*bytes,roster,*closure,def)==TW::Admission::Rejected);
            CHECK(index.admit(*bytes,roster,*closure,def,&*witness)==TW::Admission::Accepted);
            const auto prepared=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*q,roster,1,p1,current,coverage,nullptr,binding);
            CHECK(prepared);
            const auto apBinding=[&](D::Key k){return restored->binding(k);};
            const auto predicted=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,replica,roster,1,p1,apField,coverage,nullptr,apBinding);
            CHECK(predicted&&D::sameAnchor(prepared->anchor(),predicted->anchor()));
            W::ActionStamp stamp{offer.sequence,offer.start,offer.expires,offer.definition,offer.definitionRevision,offer.asset,offer.assetRevision,offer.profile,1,0,0.,1.,0.,Phase::Approach,0,ClipPhase::Playing,true,false};
            const auto hydrated=W::hydrateAction(q->geometry,q->seed.members.front(),offer.start,stamp,
                [&](const W::GeometryStamp& g,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action){return index.resolve(g,m,tick,action);});
            CHECK(hydrated);
            const auto motor=prepared->accept(beginAction(prepared->plan(),prepared->definition(),hydrated->clip,prepared->view(),*prepared));
            const auto predictedMotor=predicted->accept(beginAction(predicted->plan(),predicted->definition(),hydrated->clip,predicted->view(),*predicted));
            CHECK(motor&&predictedMotor&&*motor==*predictedMotor);
            CHECK(D::validAcceptedTraversal(*motor,p1,offer.start));
            std::cout<<"NEW CP440 native Mantle owner/ACK/motor fixture PASS profile="<<side<<"\n";
        }
        CHECK(!N::nativeCatchStyle(current,*full,t,86,-1));
        auto wrong=t;wrong.localAnchor.z=feature.lane->authoredPoint.z;
        CHECK(!N::historicalNativeTarget(wrong,*admission,*q,*full,scope,6));
        std::cout<<"profile="<<side<<" feature="<<t.ref.feature<<" bodyAngle="<<nowPose.angle
                 <<" anchor="<<e->anchor.x<<","<<e->anchor.z<<" velocity="<<e->anchor.vx<<","<<e->anchor.vz<<"\n";
    }
    std::cout<<"NP10 actual rotating measured crate native anchor and AP reconstruction profile="<<side<<" PASS\n";
 }
 std::cout<<"PASS "<<checks<<" focused native moving POI anchor/Mantle measurement checks\n";
}
