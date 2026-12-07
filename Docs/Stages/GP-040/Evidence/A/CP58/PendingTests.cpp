#include "WorldField/Traversal/NativeTraversalField32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"
#include "Traversal/MovingFeatureView.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include <iostream>
#include <cstdlib>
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
int main(){
 for(uint16_t side:{uint16_t(128),uint16_t(256)}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    CHECK(world.capsule(p1,{-260,920},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    const J::Origin origin{{0,0},1,2};
    CHECK(runtime.begin(9,1,origin));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.initialReady());CHECK(runtime.attach(clock));
    std::vector<D::Event> events;
    auto step=runtime.step(clock.nextNative(),events);
    CHECK(step.stepped&&step.committed&&runtime.healthy());
    CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.bundle()&&runtime.interactive());
    auto bundle=runtime.bundle();const auto b=bundle->bound;
    CHECK(b&&b->finalRoot->tick()==world.tick());
    // Actual GP030 CAS and Box2D installed geometry. Render backend is portable mock.
    View v{{17,9,1,1},world.tick(),6,b->id.content.job,true};
    const FeatureCoverage coverage{{-1200,-1200},{1200,1200}};
    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    auto view=BoundFieldTraversal::build(v,b,b,world.tick(),coverage,materials);
    CHECK(view);
    namespace N=F::traversal32;
    auto hf=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,v.scope,{6,30,86,.1},coverage,materials);
    CHECK(hf.field&&hf.field->lease()==b);
    CHECK(!N::hostField({b,N::stampOf(b),world.tick()+1},runtime,p1,v.scope,{6,30,86,.1},coverage,materials).field);
    LedgeProfile p{{6,1,150,10,.9,{0,1}},{6,30,86,.1},40,80,1};
    const auto pose=world.pose(p1).p;
    const Vec2 center{pose.x,pose.z},hand{-320,1020};
    auto q=view->ledges(p,hand,center);
    std::cout<<"profile="<<side<<" status="<<int(q.status)<<" targets="<<q.targets.size()<<" runs="<<q.visited<<" edges="<<q.edgeVisits<<std::endl;
    for(const auto& t:q.targets)std::cout<<"corner="<<t.anchor.x<<","<<t.anchor.z<<" hang="<<t.hangCenter.x<<","<<t.hangCenter.z<<std::endl;
    CHECK(q.status==LedgeStatus::Ready&&!q.targets.empty());
    const auto t=q.targets.front();
    CHECK(t.anchor.x==-320&&t.anchor.z==1050&&t.anchor.nz==1);
    CHECK(t.hangCenter.x==-280&&t.hangCenter.z==970);
    CHECK(runtime.support(t.descriptor.feature,bundle).has_value()); // actual native binding
    CHECK(N::hostFieldSupport(*hf.field,t.descriptor,runtime)==runtime.support(t.descriptor.feature,bundle));
    namespace C=D::terrain::j3;namespace W=D::wire;
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);CHECK(closure);
    const auto ref=closure->targetRef(t.descriptor);CHECK(ref&&D::sameRef(*ref,t.ref));
    // Authored test parameters only. Actual terrain/Box2D/J3 receipts.
    // These are NOT AST chooser/montage or production animation evidence.
    ActionDefinition def;def.id=20;def.revision=1;def.asset=12;def.assetRevision=3;
    def.profile=6;def.length=3;def.modes.fill(DriveMode::Grip);def.supportRoles.fill(Role::Support);
    def.limits.fill({800,180000,100,12});def.gripOffsets.fill(t.hangCenter-Vec2{t.anchor.x,t.anchor.z});
    std::array<uint8_t,PhaseCount> masks;masks.fill(bit(Role::Support));
    const auto start=world.tick()+30;
    C::TerrainActionDependency offered{v.scope,17,start,start+300,def.id,def.revision,def.asset,def.assetRevision,def.profile};
    offered.targets[unsigned(Role::Support)]=t.descriptor;
    offered.initial=C::TerrainStartClip{1,.2,1.};
    namespace TW=C::traversalwire;
    auto packed=TW::encode(offered);CHECK(packed);
    C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    TW::Dependencies dependencies;TW::Definition trusted{def,masks,masks};
    CHECK(dependencies.admit(*packed,roster,*closure,trusted)==TW::Admission::Accepted);
    D::topology::Member m;m.player=1;m.generation=1;m.capsule=p1;
    auto accept=[](uint64_t asset){return asset==12;};
    auto pending=[&](uint64_t tick){return dependencies.canonicalPending(closure->stamp(),m,tick,30,accept);};
    CHECK(!pending(start-31));
    for(auto tick=start-30;tick<start;++tick){
        auto x=pending(tick);CHECK(x&&x->sequence==17&&x->start==start&&TW::encode(*x)==packed);
    }
    CHECK(!pending(start)&&!pending(start+1));
    CHECK(dependencies.canonicalStart(closure->stamp(),m,start).has_value());
    CHECK(!dependencies.canonicalStart(closure->stamp(),m,start-1));
    CHECK(!dependencies.canonicalPending(closure->stamp(),m,start-1,0,accept));
    CHECK(!dependencies.canonicalPending(closure->stamp(),m,start-1,121,accept));
    CHECK(!dependencies.canonicalPending(closure->stamp(),m,start-1,30,[](uint64_t){return false;}));
    auto foreign=m;foreign.generation=2;
    CHECK(!dependencies.canonicalPending(closure->stamp(),foreign,start-1,30,accept));
    foreign=m;foreign.capsule=p2;
    CHECK(!dependencies.canonicalPending(closure->stamp(),foreign,start-1,30,accept));
    auto geometry=closure->stamp();++geometry.job;
    CHECK(!dependencies.canonicalPending(geometry,m,start-1,30,accept));
    auto stale=m;stale.action=ActionState{};stale.action->ticket.active=true;
    CHECK(!dependencies.canonicalPending(closure->stamp(),stale,start-1,30,accept));
    stale.action->ticket.active=false;stale.action->ticket.plan.sequence=17;
    CHECK(!dependencies.canonicalPending(closure->stamp(),stale,start-1,30,accept));
    auto noStart=offered;noStart.sequence=18;noStart.start=start+1;noStart.initial.reset();
    auto n=TW::encode(noStart);CHECK(n&&dependencies.admit(*n,roster,*closure,trusted)==TW::Admission::Accepted);
    CHECK(pending(start-1).has_value());
    auto ambiguous=offered;ambiguous.sequence=19;ambiguous.start=start+2;
    auto other=TW::encode(ambiguous);CHECK(other&&dependencies.admit(*other,roster,*closure,trusted)==TW::Admission::Accepted);
    CHECK(!pending(start-1)); // cannot suppress input for ambiguous offers
    CHECK(dependencies.retireBefore(start-10));
    CHECK(!pending(start-11));
    std::cout<<"CP57 profile "<<side<<" pending exact identity/window/floor/ambiguity PASS"<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" CP57 focused pending checks"<<std::endl;
}
