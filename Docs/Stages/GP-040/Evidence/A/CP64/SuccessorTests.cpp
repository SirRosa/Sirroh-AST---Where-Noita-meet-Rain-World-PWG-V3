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
    namespace TW=C::traversalwire;
    C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    for(uint64_t oldAsset:{1ULL,2ULL,3ULL,4ULL,94ULL,95ULL}){
        const auto asset=(oldAsset==1||oldAsset==2||oldAsset==94)?25ULL:26ULL;
        ActionDefinition prior;prior.id=oldAsset*2+1;prior.revision=11;prior.asset=oldAsset;prior.assetRevision=3;
        prior.profile=6;prior.length=3;prior.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
        prior.supportRoles.fill(Role::Front);prior.limits[0]=prior.limits[1]={600,235440,20,12};
        prior.gripOffsets[1]=t.hangCenter-Vec2{t.anchor.x,t.anchor.z};
        std::array<uint8_t,PhaseCount> required{1,1,0,0},grips{0,1,0,0};
        const auto start=world.tick()+30,tick=start+60;
        C::TerrainActionDependency first{v.scope,17,start,start+300,prior.id,prior.revision,prior.asset,prior.assetRevision,prior.profile};
        first.targets[0]=t.descriptor;first.initial=C::TerrainStartClip{1,.2,1.};
        auto bytes=TW::encode(first);CHECK(bytes);
        TW::Dependencies deps;
        CHECK(deps.admit(*bytes,roster,*closure,{prior,required,grips})==TW::Admission::Accepted);
        const auto oldBound=C::bindTerrainAction(first,prior,required,grips,*closure);CHECK(oldBound);
        ActionState old;old.ticket={oldBound->plan,Phase::Attached,tick-1,1,true};old.definition=prior;
        old.clip.scope=v.scope;old.clip.action=17;old.clip.asset=oldAsset;old.clip.assetRevision=3;
        old.clip.section=1;old.clip.simTick=tick-1;old.clip.position=3;old.clip.length=3;old.clip.rate=1;old.clip.phase=ClipPhase::Playing;
        CHECK(D::validActionState(old,p1,tick-1));
        D::topology::Member m;m.player=1;m.generation=1;m.capsule=p1;m.action=old;
        ActionDefinition up=prior;up.id=asset*2+1;up.asset=asset;up.revision=12;up.profile=7;up.assetRevision=4;
        up.modes.fill(DriveMode::Supported);up.limits.fill({600,235440,20,12});
        up.gripOffsets.fill({-60,87});
        std::array<uint8_t,PhaseCount> all{1,1,1,1},none{};
        auto next=first;next.sequence=18;next.start=tick;next.expires=tick+300;next.definition=up.id;
        next.definitionRevision=up.revision;next.profile=up.profile;next.asset=up.asset;next.assetRevision=up.assetRevision;
        next.initial=C::TerrainStartClip{1,.1,1.};
        const auto encoded=TW::encode(next);CHECK(encoded);
        CHECK(!deps.canonicalHangUpStart(closure->stamp(),m,tick));
        CHECK(deps.admit(*encoded,roster,*closure,{up,all,none})==TW::Admission::Accepted);
        CHECK(!deps.canonicalStart(closure->stamp(),m,tick));
        CHECK(deps.canonicalHangUpStart(closure->stamp(),m,tick).has_value());
        CHECK(!deps.canonicalHangUpStart(closure->stamp(),m,tick-1));
        CHECK(!deps.canonicalHangUpStart(closure->stamp(),m,tick+1));
        auto bound=C::bindTerrainAction(next,up,all,none,*closure);CHECK(bound);
        ActionState state;state.ticket={bound->plan,Phase::Approach,tick,0,true};state.definition=up;
        state.clip=old.clip;state.clip.action=18;state.clip.asset=asset;state.clip.assetRevision=4;
        state.clip.position=.1;state.clip.simTick=tick;
        CHECK(D::validActionState(state,p1,tick));
        CHECK(D::continuesTraversal(old,state));
        auto ended=m;ended.action->ticket.active=false;ended.action->ticket.held=0;
        ended.action->clip.phase=ClipPhase::Finished;
        CHECK(!D::continuesTraversal(*ended.action,state));
        CHECK(!deps.canonicalStart(closure->stamp(),ended,tick));
        ended.action.reset();CHECK(!deps.canonicalStart(closure->stamp(),ended,tick));
        auto hydrated=W::hydrateAction(closure->stamp(),m,tick,W::actionStamp(state),
            [&](const W::GeometryStamp& g,const D::topology::Member& mm,uint64_t t,const W::ActionStamp& a){return deps.resolve(g,mm,t,a);});
        CHECK(hydrated&&D::sameAction(*hydrated,state));
        auto bad=state;bad.ticket.plan.targets[0].parameter=.5;
        CHECK(!D::continuesTraversal(old,bad));
        bad=state;++bad.ticket.plan.scope.pawnEpoch;CHECK(!D::continuesTraversal(old,bad));
        bad=state;bad.ticket.phase=Phase::Attached;CHECK(!D::continuesTraversal(old,bad));
        bad=state;bad.definition.id^=1;CHECK(!D::continuesTraversal(old,bad));
        bad=state;bad.definition.asset=asset==25?26:25;CHECK(!D::continuesTraversal(old,bad));
        bad=state;bad.ticket.plan.grips[1]=1;CHECK(!D::continuesTraversal(old,bad));
        bad=state;bad.definition.modes[1]=DriveMode::Grip;CHECK(!D::continuesTraversal(old,bad));
        bad=state;bad.ticket.plan.startTick++;CHECK(!D::continuesTraversal(old,bad));
        auto stale=m;stale.action->ticket.phase=Phase::Approach;CHECK(!deps.canonicalHangUpStart(closure->stamp(),stale,tick));
        stale=m;stale.action->suspended=true;CHECK(!deps.canonicalHangUpStart(closure->stamp(),stale,tick));
        stale=m;stale.generation++;CHECK(!deps.canonicalHangUpStart(closure->stamp(),stale,tick));
        auto g=closure->stamp();++g.job;CHECK(!deps.canonicalHangUpStart(g,m,tick));
        TW::Dependencies missing;CHECK(missing.admit(*encoded,roster,*closure,{up,all,none})==TW::Admission::Accepted);
        CHECK(!missing.canonicalHangUpStart(closure->stamp(),m,tick)); // old exact dependency mandatory
    }
    std::cout<<"CP64 profile "<<side<<" successor identity/authenticated dependency PASS"<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" CP64 attached successor checks"<<std::endl;
}
