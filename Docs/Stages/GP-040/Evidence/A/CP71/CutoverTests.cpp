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
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool inject:{false,true}){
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
    ActionDefinition def;def.id=188;def.revision=11;def.asset=94;def.assetRevision=3;
    def.profile=6;def.length=3;def.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
    def.supportRoles.fill(Role::Front);def.limits[0]=def.limits[1]={600,235440,500,12};
    def.gripOffsets[1]=t.hangCenter-Vec2{t.anchor.x,t.anchor.z};
    Plan plan;plan.scope=v.scope;plan.sequence=17;plan.startTick=world.tick()+1;plan.expiresTick=plan.startTick+300;
    plan.profile=def.profile;plan.targets[0]=t.ref;plan.required={1,1,0,0};plan.grips={0,1,0,0};
    const auto support=runtime.support(t.descriptor.feature,bundle);CHECK(support);
    auto make=[&](uint64_t tick,Phase phase){
        D::AcceptedTraversalFrame f;
        f.state.ticket={plan,phase,tick,plan.grips[unsigned(phase)],true};f.state.definition=def;
        f.state.clip={v.scope,17,94,3,1,0,tick,.2,3,1,0,ClipPhase::Playing};
        DriveCommand cmd;cmd.scope=v.scope;cmd.action=17;cmd.tick=tick;cmd.receipt=v.receipt;cmd.profile=6;
        cmd.mode=def.modes[unsigned(phase)];cmd.supportRole=Role::Front;cmd.support=t.ref;cmd.anchor=t.anchor;
        cmd.gripOffset=def.gripOffsets[unsigned(phase)];cmd.limits=def.limits[unsigned(phase)];
        f.drive=D::NativeTraversalDrive{cmd,*support,{float(t.anchor.x),float(t.anchor.z)}};
        return f;
    };
    CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,make(world.tick()+1,Phase::Approach)})==D::SubmitResult::Accepted);
    CHECK(runtime.step(clock.nextNative(),events).stepped);
    CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,make(world.tick()+1,Phase::Attached)})==D::SubmitResult::Accepted);
    CHECK(runtime.step(clock.nextNative(),events).stepped);
    CHECK(world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active&&world.traversalAction(p1)->ticket.held==1);
    auto req=J::Request{b->id.content.request,1,world.tick(),b->id.content.nextTx,{}};
    req.key.id=1;
    auto address=F::a2::addressFromLocalCm(cfg,b->id.content.origin,t.anchor.x-.1,t.anchor.z-.1);
    CHECK(address);auto chunk=b->finalRoot->chunks().at(address->chunk);auto material=chunk->at(address->x,address->z);
    CHECK(material&&reg->find(material)->solid);
    req.cells.push_back({*address,chunk->stamp(),material});
    CHECK(runtime.submit(req).code==J::Code::Pending);
    CHECK(task.joinable());task.join();CHECK(runtime.pump()==J::Code::Ok);CHECK(runtime.readyForCommit());
    const auto before=world.tick();
    // Old, authenticated current and future inputs must not cross a
    // successful CAS. On pre-CAS fault they must remain exactly usable.
    CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,make(before+1,Phase::Attached)})==D::SubmitResult::Accepted);
    CHECK(clock.submit(clock.nextNative()+1,{p1,0,0,false,make(before+2,Phase::Attached)})==D::SubmitResult::Accepted);
    std::vector<D::DriveSample> samples;
    auto cut=runtime.step(clock.nextNative(),events,&samples,nullptr,inject);
    std::cout<<"cut profile="<<side<<" inject="<<inject<<" code="<<int(cut.code)<<" stepped="<<cut.stepped<<" committed="<<cut.committed<<" healthy="<<runtime.healthy()<<std::endl;
    CHECK(cut.stepped&&runtime.healthy()&&world.tick()==before+1);
    if(inject){
        CHECK(!cut.committed&&runtime.bundle()==bundle&&world.bindingValid(*support));
        CHECK(world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active);
        CHECK(std::any_of(samples.begin(),samples.end(),[&](auto& x){return x.pawn==p1&&x.support==*support;}));
        CHECK(runtime.step(clock.nextNative(),events,&samples).stepped);
        CHECK(world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active);
    }else{
        CHECK(cut.committed&&runtime.bundle()!=bundle&&runtime.bundle()->bound->id.content.nextTx==2);
        CHECK(!runtime.support(t.descriptor.feature,bundle)&&!world.bindingValid(*support));
        CHECK(!world.traversalAction(p1));
        CHECK(std::none_of(samples.begin(),samples.end(),[&](auto& x){return x.pawn==p1&&x.support==*support;}));
        CHECK(runtime.step(clock.nextNative(),events,&samples).stepped&&runtime.healthy());
        CHECK(!world.traversalAction(p1));
        CHECK(std::none_of(samples.begin(),samples.end(),[&](auto& x){return x.pawn==p1&&x.support==*support;}));
        CHECK(!session.correct(before,{p1,0,0,false})); // history cannot replay through CAS
    }
    std::cout<<"CP70 profile "<<side<<" inject="<<inject<<" PASS"<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" CP70 cutover checks"<<std::endl;
}
