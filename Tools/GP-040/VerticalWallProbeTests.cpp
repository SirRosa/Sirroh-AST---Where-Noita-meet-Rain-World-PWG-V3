#include "Traversal/VerticalWallProbe.h"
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
 for(uint16_t resolution:{uint16_t(128),uint16_t(256)}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,resolution);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    CHECK(reg);
    F::Chunks chunks;const int cm=int(cfg.cellCmNumerator);
    for(auto k:active->resident()){
        std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
        for(int z=0;z<cfg.side;++z)for(int x=0;x<cfg.side;++x){
            int xx=int(k.x)*1280+x*cm,zz=int(k.z)*1280+z*cm;
            const bool wall=xx>=-100&&xx<100&&zz>=30&&zz<240;
            const bool blocker=((xx>=300&&xx<360)||(xx>=-360&&xx<-300))&&zz>=30&&zz<240;
            cells[size_t(z)*cfg.side+x]=blocker?42:(wall||(zz>=20&&zz<30)?7:0);
        }
        auto ch=F::Chunk::create({k,1,1},cfg.side,std::move(cells),*reg);CHECK(ch);
        chunks.emplace(k,std::move(ch));
    }
    CHECK(chunks.size()==16);
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    CHECK(world.capsule(p1,{-200,126},30,86,80)&&world.capsule(p2,{200,126},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    const J::Origin origin{{0,0},1,2};
    CHECK(runtime.begin(9,1,origin));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.initialReady()&&runtime.attach(clock));
    std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
    CHECK(step.stepped&&step.committed&&runtime.healthy()&&runtime.pump()==J::Code::Ok);
    auto bundle=runtime.bundle();CHECK(bundle&&runtime.interactive());
    const auto b=bundle->bound;
    View v{{17,9,1,1},world.tick(),6,b->id.content.job,true};
    const FeatureCoverage coverage{{-600,-300},{600,650}};
    // The test mapping explicitly grants Parkour ONLY to material 7.
    auto materials=[](const F::Material& m){return uint64_t(m.id==7?1:0);};
    auto frame=BoundFieldTraversal::build(v,b,b,world.tick(),coverage,materials);
    CHECK(frame);
    const CapsuleProfile capsule{6,30,86,.01};
    for(int dir:{-1,1}){
        for(double dist:{99.,100.,101.}){
            const auto probe=probeVerticalWall(*frame,capsule,{dir*(100.+dist),116},dir,150.,1);
            CHECK(probe.status==LedgeStatus::Ready&&probe.wall);
            CHECK(std::abs(probe.facePoint.x-dir*100.)<1.e-6&&std::abs(probe.frontLocation.x-dir*100.)<1.e-6&&std::abs(probe.frontLocation.z-90.)<1.e-5);
            CHECK(probe.travelCm==dist-25.&&probe.far==(dist>100.));
            const auto actual=frame->resolve(*probe.wall);
            CHECK(actual.status==Availability::Valid&&actual.anchor.nx==dir&&actual.anchor.nz==0&&
                  std::abs(actual.anchor.z-probe.frontLocation.z)<1.e-7);
        }
        // The closer non-Parkour blocker must never be skipped.
        CHECK(probeVerticalWall(*frame,capsule,{dir*400.,116},dir,320.,1).status==LedgeStatus::NoTarget);
        CHECK(probeVerticalWall(*frame,capsule,{dir*200.,116},-dir,40.,1).status==LedgeStatus::NoTarget);
        CHECK(probeVerticalWall(*frame,capsule,{dir*120.,116},dir,80.,1).status==LedgeStatus::NoTarget);
        CHECK(probeVerticalWall(*frame,capsule,{dir*200.,260},dir,150.,1).status==LedgeStatus::NoTarget);
        CHECK(probeVerticalWall(*frame,capsule,{dir*200.,116},dir,150.,2).status==LedgeStatus::NoTarget);
        CHECK(probeVerticalWall(*frame,capsule,{dir*200.,116},dir,150.,1,1).status==LedgeStatus::Incomplete);
        CHECK(probeVerticalWall(*frame,capsule,{dir*200.,116},dir,3000.,1).status==LedgeStatus::Unavailable);
        auto wrong=capsule;++wrong.revision;
        CHECK(probeVerticalWall(*frame,wrong,{dir*200.,116},dir,150.,1).status==LedgeStatus::Invalid);
        std::cout<<"VERTICAL_WALL profile="<<resolution<<" side="<<dir<<" near/far/first-blocker/corner/coverage PASS"<<std::endl;
    }
 }
 std::cout<<"PASS "<<checks<<" canonical vertical wall checks"<<std::endl;
}
