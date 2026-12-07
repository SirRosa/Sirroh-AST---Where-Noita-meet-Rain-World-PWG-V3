#include "Traversal/GroundObstacleMeasure.h"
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
    // Actual J1 immutable field: isolated rectangles, one spanning a
    // chunk seam, a finite rectangle entirely inside one chunk, and an
    // obstacle extending into a resident but non-admitted owner.
    F::Chunks chunks;
    const int cm=int(cfg.cellCmNumerator);
    for(auto k:active->resident()){
        std::vector<F::MaterialId> cells(size_t(side)*side);
        for(int z=0;z<side;++z)for(int x=0;x<side;++x){
            int xx=int(k.x)*1280+x*cm,zz=int(k.z)*1280+z*cm;
            bool solid=(zz>=20&&zz<30)||
                (xx>=-100&&xx<100&&zz>=180&&zz<240)||
                (xx>=300&&xx<360&&zz>=30&&zz<140)||
                (xx>=1180&&xx<1400&&zz>=30&&zz<340);
            cells[size_t(z)*side+x]=solid?7:0;
        }
        auto ch=F::Chunk::create({k,1,1},side,std::move(cells),*reg);CHECK(ch);
        chunks.emplace(k,std::move(ch));
    }
    CHECK(chunks.size()==16);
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
    const CapsuleProfile cap{6,30,86,.01};
    for(int outward:{-1,1}){
        const Vec2 front{outward*100.,240.},center{outward*(100.+28.91167),115.99301};
        const Vec2 delta{-outward*318.528/60.,0};
        auto q=constrainGroundApproach(v,cap,view->geometry(),center,delta,front,outward);
        CHECK(q.status==Availability::Removed&&!q.blocked);
        q=constrainGroundApproach(v,cap,view->geometry(),center,delta,front,outward,false,true);
        CHECK(q.status==Availability::Valid&&q.blocked==3&&q.delta.x==0.&&q.delta.z==0.);
        CHECK(sweepCapsulePath(v,cap,{{center,0},{center+q.delta,0}},view->geometry(),1).evidence.status==Availability::Valid);
        // Positive authored Z can move around the same rounded corner.
        q=constrainGroundApproach(v,cap,view->geometry(),center,{-outward*1.,3.},front,outward,false,true);
        CHECK(q.status==Availability::Valid&&q.blocked==1&&q.delta.x*outward>0&&q.delta.z>0);
        CHECK(sweepCapsulePath(v,cap,{{center,0},{center+q.delta,0}},view->geometry(),1).evidence.status==Availability::Valid);
        // CP68 tick863: authored X already points outward, yet Z
        // still enters the lower vertex. Must project radially.
        q=constrainGroundApproach(v,cap,view->geometry(),center,{outward*25.977/60.,116.943/60.},front,outward,false,true);
        CHECK(q.status==Availability::Valid&&q.blocked==1&&q.delta.x*outward>25.977/60.&&q.delta.z>0.);
        CHECK(sweepCapsulePath(v,cap,{{center,0},{center+q.delta,0}},view->geometry(),1).evidence.status==Availability::Valid);
        // Outward and downward motion already away from the contact is untouched.
        q=constrainGroundApproach(v,cap,view->geometry(),center,{outward*1.,0.},front,outward,false,true);
        CHECK(q.status==Availability::Valid&&!q.blocked&&q.delta.x==outward);
        // No arbitrary lower corner bypass with wrong front or penetrating start.
        q=constrainGroundApproach(v,cap,view->geometry(),center,delta,{front.x,front.z+5.},outward,false,true);
        CHECK(q.status==Availability::Removed&&!q.blocked);
        q=constrainGroundApproach(v,cap,view->geometry(),{outward*125.,116.},delta,front,outward,false,true);
        CHECK(q.status==Availability::Removed&&!q.blocked);
        q=constrainGroundApproach(v,cap,view->geometry(),{outward*132.,130.},{-outward*1.,2.},front,outward,false,true);
        CHECK(q.status==Availability::Valid&&!q.blocked);
    }
    auto unknown=constrainGroundApproach(v,cap,view->geometry(),{1260.,550.},{1.,1.},{1280.,550.},-1,false,true);
    CHECK(unknown.status==Availability::Unavailable);
    std::cout<<"CP69A profile "<<side<<" actual free lower-corner projection PASS"<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" CP69A lower-corner checks"<<std::endl;
}
