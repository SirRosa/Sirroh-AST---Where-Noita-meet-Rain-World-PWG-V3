#include "WorldField/BackHopFixtureA.h"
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
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool ap:{false,true})for(int defect:{0,1,2}){
    const auto layout=F::backhopfixture::select(ap);
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,0,0,true}});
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
            auto material=F::MaterialId(layout.material(xx,zz));
            const int rel=xx-layout.center;
            if(defect==1&&zz>=240&&zz<250&&((rel>=100&&rel<110)||(rel>=-110&&rel<-100)))material=7;
            if(defect==2&&zz>=230&&zz<240&&rel>=-100&&rel<100)material=42;
            cells[size_t(z)*side+x]=material;
        }
        auto ch=F::Chunk::create({k,1,1},side,std::move(cells),*reg);CHECK(ch);
        chunks.emplace(k,std::move(ch));
    }
    CHECK(chunks.size()==16);
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    CHECK(world.capsule(p1,{0,126},30,86,80)&&world.capsule(p2,{200,126},30,86,80));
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
    // Resolve real descriptors using the actual sorted owner inventory.
    const auto desc=[&](double x,double z)->std::optional<TerrainTargetDescriptor>{
        for(size_t i=0;i<b->source->owners.size();++i){
            const auto& ownerManifest=b->source->owners[i];
            auto c=b->finalRoot->derived(ownerManifest.key);
            for(size_t k=0;k<c->runs.size();++k)for(double u:{0.,1.}){
                Ref r{Source::Terrain,uint64_t(i+1),ownerManifest.owner.revision,uint64_t(k+1),b->id.content.job,u};
                auto d=view->describe(r);if(!d||d->run.direction!=2)continue;
                auto ev=view->resolve(*d);
                if(ev.status==Availability::Valid&&ev.anchor.x==x&&ev.anchor.z==z)return d;
            }
        }
        return {};
    };
    CapsuleProfile cap{6,30,86,.1};
    for(double x:{0.,200.})CHECK(sweepCapsulePath(view->view(),cap,{{{x,126.},0},{{x,126.},0}},view->geometry(),1).evidence.status==Availability::Valid);
    for(int fromSide:{-1,1}){
        auto front=desc(layout.center+fromSide*100.,240);CHECK(front);
        const Vec2 center{layout.center+fromSide*155.,165.};
        LedgeProfile p{{6,1,300.,0,.99,{0,1}},cap,55.,75.,-fromSide};
        const auto corner=view->convexGripCorner(*front,fromSide);
        CHECK(corner==(defect?LedgeStatus::NoTarget:LedgeStatus::Ready));
        const auto q=view->backHopLedges(p,*front,center);
        std::cout<<"BACKHOP SOURCE profile="<<side<<" ap="<<ap<<" facing="<<fromSide<<" defect="<<defect<<" status="<<int(q.status)<<" targets="<<q.targets.size()<<std::endl;
        if(defect){CHECK(q.status==LedgeStatus::NoTarget&&q.targets.empty());continue;}
        CHECK(q.status==LedgeStatus::Ready&&!q.targets.empty());
        CHECK(q.targets.front().anchor.x==layout.center+fromSide*300.&&q.targets.front().anchor.z==240.);
        CHECK(q.targets.front().hangCenter.x==layout.center+fromSide*245.&&q.targets.front().hangCenter.z==165.);
    }
 }
 std::cout<<"PASS "<<checks<<" BackHop source validity checks"<<std::endl;
}
