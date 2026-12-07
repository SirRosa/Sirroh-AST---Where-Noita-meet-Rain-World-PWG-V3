#include "WorldField/Traversal/NativeTraversalField32.h"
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
    CHECK(view->validateLedge(t.descriptor,p,hand,center).status==LedgeStatus::Ready);
    CHECK(view->resolve(t.descriptor).status==Availability::Valid);
    auto bad=t.descriptor;++bad.feature.halo[0].revision;
    CHECK(view->resolve(bad).status==Availability::Stale);
    bad=t.descriptor;++bad.run.ghostBefore.x;
    CHECK(view->resolve(bad).status==Availability::Stale);
    bad=t.descriptor;++bad.activation.content.geometryRevision;
    CHECK(view->resolve(bad).status==Availability::Stale);
    bad=t.descriptor;bad.parameter=ParameterOne+1;
    CHECK(view->resolve(bad).status==Availability::Stale);
    bad=t.descriptor;bad.parameter=ParameterOne/2;
    CHECK(view->validateLedge(bad,p,hand,center).status==LedgeStatus::NoTarget);
    auto wrong=v;++wrong.tick;
    CHECK(!BoundFieldTraversal::build(wrong,b,b,world.tick(),coverage,materials));
    auto foreign=std::make_shared<const J::BoundView>(*b);
    CHECK(!BoundFieldTraversal::build(v,b,foreign,world.tick(),coverage,materials));
    auto denied=BoundFieldTraversal::build(v,b,b,world.tick(),coverage,[](const F::Material&){return uint64_t(0);});
    CHECK(denied&&denied->ledges(p,hand,center).status==LedgeStatus::NoTarget);
    CHECK(view->ledges(p,hand,center,1).status==LedgeStatus::Incomplete);
    CHECK(view->ledges(p,hand,center,512,32,1).status==LedgeStatus::Incomplete);
    CHECK(view->ledges(p,{1200,1020},center).status==LedgeStatus::Unavailable);
    auto blocked=p;blocked.hangOutwardCm=5;
    CHECK(view->validateLedge(t.descriptor,blocked,hand,center).status==LedgeStatus::NoTarget);
    CHECK(encodeParameter(1)==ParameterOne&&encodeParameter(0)==0&&encodeParameter(.5)==ParameterOne/2);
    MovingFeature mf{{Source::Body,100,2,1,3,0},{-10,0},{10,0},{0,1},{5,20},{3,4},0,2,1};
    auto seg=movingSegment(mf);CHECK(seg&&seg->a.x==-5&&seg->a.vz==-16&&seg->b.vz==24);
    auto mv=movingFeatureView(v,b,{mf},true,coverage,{{Source::Body,100,2,3,true}});
    CHECK(mv&&mv->resolve(mf.identity,v).status==Availability::Valid);
    auto stale=mf.identity;++stale.generation;
    CHECK(mv->resolve(stale,v).status==Availability::Stale);
    CHECK(mv->resolve(mf.identity,wrong).status==Availability::Unavailable);
    mf.identity.source=Source::POI;
    CHECK(movingSegment(mf).has_value());
    CHECK(sweepMovingDisk(p.capsule,{0,0},{100,0},{0,200},{100,200},20,0)==Availability::Valid);
    CHECK(sweepMovingDisk(p.capsule,{0,0},{100,0},{50,0},{50,0},20,0)==Availability::Unavailable);
    CHECK(sweepMovingDisk(p.capsule,{0,0},{0,0},{0,200},{0,200},20,-1)==Availability::Invalid);
    // Long low platform: bounding disk would reject this genuinely clear path.
    CHECK(sweepMovingDisk(p.capsule,{0,150},{100,150},{0,0},{100,0},500,0)==Availability::Unavailable);
    CHECK(sweepMovingBox(p.capsule,{0,150},{100,150},{0,0},{100,0},{500,10},0,0,0)==Availability::Valid);
    CHECK(sweepMovingBox(p.capsule,{0,90},{100,90},{0,0},{100,0},{500,10},0,0,0)==Availability::Unavailable);
    CHECK(sweepMovingBox(p.capsule,{0,150},{100,150},{0,0},{100,0},{500,10},0,.2,0)==Availability::Unavailable);
    CHECK(sweepMovingBox(p.capsule,{0,150},{100,150},{0,0},{100,0},{500,10},0,0,60)==Availability::Unavailable);
    CHECK(sweepMovingBox(p.capsule,{0,150},{100,150},{0,0},{100,0},{500,10},0,-1,0)==Availability::Invalid);
    CHECK(sweepMovingBox(p.capsule,{-200,0},{200,0},{0,0},{0,0},{10,500},0,0,0)==Availability::Unavailable);
    // Capture the real admitted host seed, not a fabricated geometry receipt.
    D::topology::Registry ledger;ledger.bodies={p1,p2};ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed()){
        const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
        ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    }
    const auto packet=runtime.capture(ledger,1);CHECK(packet);
    const auto& seed=packet->seed;
    auto frozen=D::topology::FrozenDomain::fromAuthority(seed);CHECK(frozen);
    auto binding=[&](D::Key k){return frozen->binding(k);};
    N::FrameRequest original{b,N::stampOf(b),seed.frame};
    auto historical=N::seedField(original,b,frozen->receipt(),p1,v.scope,p.capsule,coverage,materials,binding);
    CHECK(historical.field&&historical.field->lease()==b);
    CHECK(N::seedFieldSupport(*historical.field,t.descriptor,frozen->receipt(),binding)==runtime.support(t.descriptor.feature,bundle));
    const auto oldHash=frozen->hash();
    std::vector<D::Input> inputs;
    for(const auto& m:seed.members)inputs.push_back(m.last);
    CHECK(frozen->step(seed.frame+1,inputs));
    CHECK(!N::seedField(original,b,frozen->receipt(),p1,v.scope,p.capsule,coverage,materials,binding).field);
    CHECK(frozen->restore(seed.frame)&&frozen->hash()==oldHash);
    historical=N::seedField(original,b,frozen->receipt(),p1,v.scope,p.capsule,coverage,materials,binding);
    CHECK(historical.field&&historical.field->resolve(t.descriptor).status==Availability::Valid);
    CHECK(!N::seedField(original,foreign,frozen->receipt(),p1,v.scope,p.capsule,coverage,materials,binding).field);
    CHECK(N::seedFieldSupport(*historical.field,t.descriptor,frozen->receipt(),binding)==runtime.support(t.descriptor.feature,bundle));
    // Lease selection is explicit; never substitute a current frame for a historical one.
    std::cout<<"PASS actual JointRuntime CAS + showcase edge + native feature key + capsule clearance "<<side<<"/"<<cfg.cellCmNumerator<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" checks; standalone actual Box2D / mock renderer; not UE/AST/MP acceptance"<<std::endl;
}
