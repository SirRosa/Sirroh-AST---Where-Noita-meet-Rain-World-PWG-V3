#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "WorldField/Traversal/NativeCatchGraph32.h"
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
#include "Physics2D/GP020Terrain/J3GripCutover32.h"
namespace C=D::terrain::j3;namespace W=D::wire;namespace N=F::traversal32;
int main(){
 constexpr auto Mode=W::TraversalReceipt::Version2Owners;
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool dense:{false,true}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,9,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    if(dense){
        auto k=F::Key{0,0};const auto it=chunks.find(k);CHECK(it!=chunks.end());
        std::vector<F::MaterialId> cells(size_t(side)*side);
        const int cm=int(cfg.cellCmNumerator);
        for(int z=0;z<side;++z)for(int x=0;x<side;++x){
            int xx=x*cm,zz=z*cm;
            const bool extra=xx>=200&&xx<1000&&zz>=800&&zz<1200&&xx%100<40&&zz%100<40;
            cells[size_t(z)*side+x]=extra?7:it->second->at(uint16_t(x),uint16_t(z));
        }
        auto ch=F::Chunk::create({k,9,1},side,std::move(cells),*reg);CHECK(ch);
        chunks[k]=std::move(ch);
    }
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
    C::TerrainActionDependency offer;offer.scope=scope;offer.sequence=1;offer.start=p->seed.frame+1;offer.expires=offer.start+300;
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
    CHECK(N::nativeCatchStyle(frame,*moving,t,cap.halfHeightCm,1)==std::optional<int>(0));
    CHECK(!N::nativeCatchStyle(frame,*moving,t,cap.halfHeightCm,-1));


    // This is a syntax-only fixture, not actual held physics. Real TX1
    // geometry and native inventory; intentionally unresolved action in TX2.
    const auto binding=[&](D::Key k){return world.bindingValid(k);};
    const auto witness=TW::NativeFrontWitness::prove(offer,def,*closure,*admission,*p,roster,1,frame,coverage,binding);
    const auto bytes=TW::encode(offer,Mode);CHECK(witness&&bytes);
    TW::Dependencies index(Mode);CHECK(index.admit(*bytes,roster,*closure,def,&*witness)==TW::Admission::Accepted);
    const auto plan=TW::bindNativeFront(offer,def,*closure);CHECK(plan);
    const auto p0=W::Profile::Legacy;const auto tp=W::transport::Profile::Scaled;
    const auto resolve=[&](const auto& g,const auto& m,uint64_t tick,const auto& st){return index.resolve(g,m,tick,st);};
    C::FixedProfile contract({17,9,9,1,1,1,1},{},p0,p0,tp,Mode,Mode,resolve,std::make_shared<const C::ObjectAdmission>(*admission));
    auto future=*p;
    const auto tick=offer.start+2;
    future.seed.frame=tick;
    ++future.seed.revision;++future.seed.geometryRevision;
    ++future.geometry.transaction;++future.geometry.job;future.geometry.activationTick=tick-1;
    future.geometry.digest[0]^=1;
    ActionState state;
    state.ticket={plan->plan,Phase::Attached,tick,front,true};state.definition=a;
    state.clip={scope,offer.sequence,offer.asset,offer.assetRevision,1,0,tick,.05,1.,1.,0.,ClipPhase::Playing};
    CHECK(D::validActionState(state,p1,tick));
    future.seed.members.front().action=state;
    const auto raw=W::encode(future,p0,tp,Mode);CHECK(raw);
    C::NPStamp stamp{int32_t(future.seed.epoch),int32_t(tick),int32_t(future.seed.revision),int32_t(future.seed.geometryRevision),int32_t(future.seed.nativeOrigin),int32_t(p1.id),true};
    CHECK(!contract.decodeNP(*raw,10,stamp,roster));
    CHECK(contract.awaitsGripDependency(*raw,10,stamp,roster,b,p->seed.frame));
    CHECK(!contract.awaitsGripDependency(*raw,9,stamp,roster,b,p->seed.frame));
    CHECK(!contract.awaitsGripDependency(*raw,10,stamp,roster,b,future.geometry.activationTick));
    auto badStamp=stamp;badStamp.authority=false;
    CHECK(!contract.awaitsGripDependency(*raw,10,badStamp,roster,b,p->seed.frame));
    auto badRoster=roster;++badRoster.front().generation;
    CHECK(!contract.awaitsGripDependency(*raw,10,stamp,badRoster,b,p->seed.frame));
    auto wrong=future; ++wrong.geometry.transaction;
    const auto wrongBytes=W::encode(wrong,p0,tp,Mode);CHECK(wrongBytes);
    CHECK(!contract.awaitsGripDependency(*wrongBytes,10,stamp,roster,b,p->seed.frame));
    auto wrongOwner=future;++wrongOwner.seed.objectOwners.front().shapeRevision;
    const auto wrongOwnerBytes=W::encode(wrongOwner,p0,tp,Mode);CHECK(wrongOwnerBytes);
    CHECK(!contract.awaitsGripDependency(*wrongOwnerBytes,10,stamp,roster,b,p->seed.frame));
    auto noAction=future;noAction.seed.members.front().action.reset();
    const auto noActionBytes=W::encode(noAction,p0,tp,Mode);CHECK(noActionBytes);
    CHECK(!contract.awaitsGripDependency(*noActionBytes,10,stamp,roster,b,p->seed.frame));
    CHECK(contract.decodeNP(*noActionBytes,10,stamp,roster));
    std::cout<<"NP10_WAIT_SYNTAX profile="<<side<<" dense="<<dense<<" PASS\n";
 }
 std::cout<<"PASS "<<checks<<" focused wait checks\n";
}
