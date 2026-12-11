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
template<class Binding>
std::optional<pwg::field::traversal32::NativeMovingFrame> TerrainCatchObstacles32(
    const pwg::field::traversal32::FieldFrame& Field,const d32::topology::Seed& Seed,
    d32::Key Pawn,pwg::traversal::FeatureCoverage Coverage,Binding&& IsBound){
    namespace F=pwg::field::traversal32;
    if(Seed.bodies.size()!=2||Seed.members.size()!=2||!Seed.joints.empty()||!Seed.groups.empty())return {};
    for(const auto& Body:Seed.bodies){
        if(Body.shape!=d32::topology::Shape::Capsule||Body.noContacts||
           std::count_if(Seed.members.begin(),Seed.members.end(),[&](const auto& M){
               return M.capsule==Body.key&&!M.rig;
           })!=1)return {};
    }
    return F::movingFrame(Field,Seed,Pawn,Coverage,{},true,std::forward<Binding>(IsBound));
}

int main(){
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool terrainOnly:{false,true}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2},platform{9,3},ball{9,4},wall{9,5};
    CHECK(world.capsule(p1,{-260,920},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
    if(!terrainOnly){
    CHECK(world.box(platform,{300,600},{100,15},20,false,.7f));
    CHECK(world.initialMotion(platform,{30,0},0,1));
    CHECK(world.circle(ball,{500,600},20,10));
    CHECK(world.box(wall,{700,600},{20,60},0,true,.7f));
    }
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
    D::topology::Registry ledger;ledger.bodies={p1,p2};if(!terrainOnly)ledger.bodies.insert(ledger.bodies.end(),{platform,ball,wall});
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
    auto h=TerrainCatchObstacles32(hf,seed,p1,coverage,[&](D::Key k){return world.bindingValid(k);});
    auto a=TerrainCatchObstacles32(frame,frozen->receipt(),p1,coverage,binding);
    CHECK(bool(h)==terrainOnly&&bool(a)==terrainOnly);
    if(terrainOnly){
        CHECK(h->obstacles.size()==1&&a->obstacles.size()==1);
        CHECK(h->obstacles[0].key==p2&&a->obstacles[0].key==p2);
        CHECK(h->sweep(cap,{-800,600},{-800,600},{},0,true)==Availability::Valid);
        CHECK(a->sweep(cap,{-800,600},{-800,600},{},0,true)==Availability::Valid);
        auto p=a->obstacles[0].pose.p;Vec2 other{p.x,p.z};
        CHECK(a->sweep(cap,other,other,{},0,true)==Availability::Unavailable);
        auto wrong=frozen->receipt();++wrong.frame;
        CHECK(!TerrainCatchObstacles32(frame,wrong,p1,coverage,binding));
        CHECK(!TerrainCatchObstacles32(frame,frozen->receipt(),p1,coverage,[&](D::Key k){return k!=p2&&binding(k);}));
    }
    std::cout<<"CP43 exact terrain-only admission "<<side<<" "<<terrainOnly<<" PASS"<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" CP43 focused checks"<<std::endl;
}
