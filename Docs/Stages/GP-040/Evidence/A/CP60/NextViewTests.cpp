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
#include <chrono>
#include <algorithm>
#include <numeric>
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
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool dense:{false,true}){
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
                (xx>=-100&&xx<100&&zz>=30&&zz<240)||
                (xx>=300&&xx<360&&zz>=30&&zz<140)||
                (xx>=1180&&xx<1400&&zz>=30&&zz<340)||
                (dense&&xx>=480&&xx<1080&&zz>=100&&zz<600&&
                 (xx-480)%100<40&&(zz-100)%100<40);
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
    using Clock=std::chrono::steady_clock;
    const CapsuleProfile cap{6,30,86,.1};
    const Vec2 center{-160.,116.},probe{-100.,190.};
    const FeatureCoverage queryCoverage{{-280.,10.},{80.,370.}};
    const LedgeProfile ledge{{6,1,100,0,.99,{0,1}},cap,52.38,77.87,-1};
    auto current=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,v.scope,cap,queryCoverage,materials);
    CHECK(current.field);
    const auto tick=world.tick();
    auto next=v;next.tick=tick+1;
    auto foreign=std::make_shared<const J::BoundView>(*b);
    CHECK(!current.field->nextSameLease(b,b,tick));
    CHECK(!current.field->nextSameLease(b,b,tick+2));
    CHECK(!current.field->nextSameLease(b,foreign,tick+1));
    CHECK(!current.field->nextSameLease(foreign,foreign,tick+1));
    CHECK(!current.field->nextSameLease({},b,tick+1));
    std::vector<double> rebuilt,cloned;
    for(int sample=-5;sample<120;++sample){
        const auto start=Clock::now();
        auto fresh=BoundFieldTraversal::build(next,b,b,tick+1,queryCoverage,materials);
        const auto mid=Clock::now();
        auto copy=current.field->nextSameLease(b,b,tick+1);
        const auto end=Clock::now();
        CHECK(fresh&&copy&&copy->lease()==b);
        CHECK(copy->view().scope==next.scope&&copy->view().tick==next.tick&&copy->view().receipt==next.receipt);
        const auto qa=fresh->ledges(ledge,probe,center),qb=copy->ledges(ledge,probe,center);
        CHECK(qa.status==LedgeStatus::Ready&&qa.status==qb.status&&qa.targets.size()==qb.targets.size()&&qa.visited==qb.visited&&qa.edgeVisits==qb.edgeVisits);
        CHECK(!qa.targets.empty());
        const auto& ta=qa.targets.front();const auto& tb=qb.targets.front();
        CHECK(D::sameRef(ta.ref,tb.ref)&&ta.descriptor.activation==tb.descriptor.activation&&ta.descriptor.feature==tb.descriptor.feature&&equalRun(ta.descriptor.run,tb.descriptor.run));
        CHECK(ta.anchor.x==tb.anchor.x&&ta.anchor.z==tb.anchor.z&&ta.hangCenter.x==tb.hangCenter.x&&ta.hangCenter.z==tb.hangCenter.z);
        CHECK(copy->resolve(tb.descriptor).status==Availability::Valid);
        CHECK(copy->geometry().features()->resolve(tb.ref,v).status==Availability::Unavailable);
        CHECK(current.field->geometry().features()->resolve(tb.ref,next).status==Availability::Unavailable);
        CHECK(copy->geometry().coverage({queryCoverage.min,queryCoverage.max},v)==Availability::Unavailable);
        CHECK(copy->geometry().interior({0,50},v)==Interior::Unknown);
        CHECK(copy->geometry().interior({0,50},next)==Interior::Solid);
        CHECK(copy->geometry().edges().size()==fresh->geometry().edges().size());
        auto m=measureGroundObstacle(*copy,tb.descriptor,center,cap);
        CHECK(m.status==Availability::Valid&&m.heightCm==210&&m.depthCm==200);
        if(sample>=0){
            auto ms=[](auto a,auto z){return std::chrono::duration<double,std::milli>(z-a).count();};
            rebuilt.push_back(ms(start,mid));cloned.push_back(ms(mid,end));
        }
    }
    auto stats=[](const char* name,std::vector<double> x){
        std::sort(x.begin(),x.end());
        std::cout<<" "<<name<<"_p50="<<x[x.size()/2]<<" "<<name<<"_p95="<<x[size_t(std::ceil(.95*x.size()))-1]<<" "<<name<<"_max="<<x.back();
    };
    std::cout<<"PERF side="<<side<<" dense="<<dense<<" runs="<<b->source->totalRuns<<" samples="<<rebuilt.size();
    stats("rebuild_ms",rebuilt);stats("clone_ms",cloned);std::cout<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" CP59 adjacent exact view checks"<<std::endl;
}
