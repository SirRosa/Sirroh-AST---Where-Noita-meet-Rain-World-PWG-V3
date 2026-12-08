#include "WorldField/Traversal/NativeMovingTraversal32.h"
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
    CHECK(world.capsule(p1,{-85,126},30,86,80)&&world.capsule(p2,{115,126},30,86,80));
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
    D::topology::Registry ledger;ledger.bodies={p1,p2};
    ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed()){
        const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
        ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    }
    const auto packet=runtime.capture(ledger,1);CHECK(packet);
    const auto& seed=packet->seed;
    auto frozen=D::topology::FrozenDomain::fromAuthority(seed);CHECK(frozen);
    auto binding=[&](D::Key k){return frozen->binding(k);};
    N::FrameRequest original{b,N::stampOf(b),seed.frame};
    CapsuleProfile cap{6,30,86,.1};
    auto frame=N::seedField(original,b,frozen->receipt(),p1,v.scope,cap,coverage,materials,binding);
    CHECK(frame.field);
    const auto moving=N::movingFrame(frame,frozen->receipt(),p1,coverage,{},true,binding);
    CHECK(moving&&moving->obstacles.size()==1);
    const Vec2 c{moving->obstacles[0].pose.p.x,moving->obstacles[0].pose.p.z};
    CHECK(moving->sweep(cap,{c.x-200,c.z},{c.x-190,c.z},{},0,true)==Availability::Invalid);
    CHECK(moving->sweepFrozenCapsulePair(cap,{c.x-200,c.z},{c.x-190,c.z})==Availability::Valid);
    CHECK(moving->sweepFrozenCapsulePair(cap,{c.x-100,c.z},{c.x+100,c.z})==Availability::Removed);
    CHECK(moving->sweepFrozenCapsulePair(cap,{c.x,c.z+180},{c.x,c.z+180})==Availability::Valid);
    CHECK(moving->sweepFrozenCapsulePair(cap,{c.x,c.z+171},{c.x,c.z+171})==Availability::Removed);
    CHECK(moving->sweepFrozenCapsulePair(cap,{c.x-60,c.z},{c.x-60,c.z})==Availability::Valid);
    CHECK(moving->sweepFrozenCapsulePair(cap,{c.x-59,c.z},{c.x-59,c.z})==Availability::Removed);
    auto wrong=cap;++wrong.revision;
    CHECK(moving->sweepFrozenCapsulePair(wrong,c,c)==Availability::Invalid);
    auto invalid=*moving;invalid.obstacles.clear();
    CHECK(invalid.sweepFrozenCapsulePair(cap,c,c)==Availability::Invalid);
    invalid=*moving;invalid.obstacles[0].pose.angle=.1f;
    CHECK(invalid.sweepFrozenCapsulePair(cap,c,c)==Availability::Unavailable);
    invalid=*moving;invalid.obstacles[0].noContacts=true;
    CHECK(invalid.sweepFrozenCapsulePair(cap,c,c)==Availability::Unavailable);
    const auto before=frozen->hash();
    CHECK(moving->sweepFrozenCapsulePair(cap,c,c)==Availability::Removed&&frozen->hash()==before);
    std::cout<<"CP115 exact current capsule pair "<<side<<" PASS\n";
 }
 std::cout<<"PASS "<<checks<<" checks\n";
}
