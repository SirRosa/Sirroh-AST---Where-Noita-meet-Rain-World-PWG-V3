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
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,0,0,true}});
    CHECK(reg);
    // Real immutable terrain and installed native geometry. All coordinates
    // are physically identical for 128/10 and 256/5.
    F::Chunks chunks;
    const int cm=int(cfg.cellCmNumerator);
    for(auto k:active->resident()){
        std::vector<F::MaterialId> cells(size_t(side)*side);
        for(int z=0;z<side;++z)for(int x=0;x<side;++x){
            int xx=int(k.x)*1280+x*cm,zz=int(k.z)*1280+z*cm;
            const auto rect=[&](int l,int r,int b,int t){return xx>=l&&xx<r&&zz>=b&&zz<t;};
            F::MaterialId m=0;
            if(rect(-2560,2560,20,30)||rect(-1000,-800,30,240)||
               rect(-600,-400,30,240)||rect(-340,-320,90,280)||
               rect(100,300,30,240)||rect(500,510,30,240)||
               rect(700,800,30,240)||rect(800,820,240,260)||
               rect(-1020,-1000,240,260)||rect(-200,0,-400,-300)||
               rect(-200,0,-800,-700)||rect(0,20,-700,-680)||
               rect(-200,200,-1050,-1050+cm)||rect(1080,1280,-300,-200))m=7;
            if(rect(180,220,80,120))m=0;
            // A collinear top run spans both climbable and non-climbable solid.
            if(rect(200,300,230,240))m=42;
            cells[size_t(z)*side+x]=m;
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
    // Resolve actual endpoints, never manufacture a feature or normal.
    const auto desc=[&](double x,double z)->std::optional<TerrainTargetDescriptor>{
        for(size_t i=0;i<b->source->owners.size();++i){
            const auto& ownerManifest=b->source->owners[i];
            auto c=b->finalRoot->derived(ownerManifest.key);
            for(size_t k=0;k<c->runs.size();++k)for(double u:{0.,1.}){
                Ref r{Source::Terrain,uint64_t(i+1),ownerManifest.owner.revision,uint64_t(k+1),b->id.content.job,u};
                auto q=view->describe(r);if(!q||q->run.direction!=2)continue;
                auto ev=view->resolve(*q);
                if(ev.status==Availability::Valid&&ev.anchor.x==x&&ev.anchor.z==z)return q;
            }
        }
        return {};
    };
    LedgeProfile profile{{6,1,50,30,.99,{0,1}},{6,30,86,.1},60,60,1};
    CHECK(profile.valid());
    const auto probe=[&](const char* name,double x,double z,LedgeStatus expected){
        const auto d=desc(x,z);
        CHECK(d);
        const auto q=view->validateLedge(*d,profile,{x,z},{x+60,z-60});
        std::cout<<"C14 "<<name<<" profile="<<side<<" status="<<int(q.status)
                 <<" targets="<<q.targets.size()<<" edgeVisits="<<q.edgeVisits<<std::endl;
        CHECK(q.status==expected);
        CHECK(q.targets.size()==(expected==LedgeStatus::Ready?1u:0u));
    };
    probe("cross-chunk-positive",0,-300,LedgeStatus::Ready);
    probe("cross-chunk-diagonal",0,-700,LedgeStatus::NoTarget);
    // Straight top of a one-cell bridge crossing the seam is not a corner.
    const auto seam=desc(0,-1050+cm);CHECK(seam);
    auto either=profile;either.outwardSide=0;
    const auto noGrip=view->validateLedge(*seam,either,{0,double(-1050+cm)},{60,double(-1110+cm)});
    CHECK(noGrip.status==LedgeStatus::NoTarget&&noGrip.targets.empty());
    // Actual resident halo exists but is not an admitted owner of this view.
    const auto edge=desc(1280,-200);CHECK(edge);
    CHECK(view->geometry().interior({1280+cm*.5,-200-cm*.5},v)==Interior::Unknown);
    const auto missing=view->validateLedge(*edge,profile,{1280,-200},{1340,-260});
    std::cout<<"C14 missing-owner profile="<<side<<" status="<<int(missing.status)<<std::endl;
    CHECK(missing.status==LedgeStatus::Unavailable&&missing.targets.empty());
    probe("control",-800,240,LedgeStatus::Ready);
    probe("obstructed-clearance",-400,240,LedgeStatus::NoTarget);
    probe("mixed-material",300,240,LedgeStatus::NoTarget);
    probe("insufficient-grip-width",510,240,LedgeStatus::NoTarget);
    // Diagonally touching solid occupies the adjacent quadrant. Actual
    // topology may remove the convex corner or clearance must reject it.
    const auto diagonal=desc(800,240);
    if(diagonal){
        const auto q=view->validateLedge(*diagonal,profile,{800,240},{860,180});
        std::cout<<"C14 diagonal profile="<<side<<" status="<<int(q.status)<<std::endl;
        CHECK(q.status==LedgeStatus::NoTarget&&q.targets.empty());
    }else{
        std::cout<<"C14 diagonal profile="<<side<<" no horizontal endpoint"<<std::endl;
        CHECK(view->geometry().interior({805,245},v)==Interior::Solid);
    }
    auto left=profile;left.outwardSide=-1;
    const auto leftControl=desc(-600,240);CHECK(leftControl);
    const auto leftReady=view->validateLedge(*leftControl,left,{-600,240},{-660,180});
    CHECK(leftReady.status==LedgeStatus::Ready&&leftReady.targets.size()==1);
    const auto mirror=desc(-1000,240);
    if(mirror){
        const auto q=view->validateLedge(*mirror,left,{-1000,240},{-1060,180});
        std::cout<<"C14 mirrored diagonal profile="<<side<<" status="<<int(q.status)<<std::endl;
        CHECK(q.status==LedgeStatus::NoTarget&&q.targets.empty());
    }else{
        CHECK(view->geometry().interior({-1005,245},v)==Interior::Solid);
    }
    const auto hole=desc(220,80);CHECK(hole);
    CHECK(view->geometry().interior({200,100},v)==Interior::Air);
    const auto qHole=view->validateLedge(*hole,profile,{220,80},{280,20});
    std::cout<<"C14 enclosed hole profile="<<side<<" status="<<int(qHole.status)<<std::endl;
    CHECK(qHole.status==LedgeStatus::NoTarget&&qHole.targets.empty());
    // Both inward-facing corners of the real 200cm gap are reachable
    // from a single unobstructed center. Truncation must never expose the
    // first sorted candidate as a complete authoritative answer.
    auto bulk=profile;bulk.outwardSide=0;bulk.query.reachCm=150.;
    const Vec2 bulkHand{-700,240},bulkCenter{-700,180};
    const auto complete=view->ledges(bulk,bulkHand,bulkCenter);
    std::cout<<"C14 bulk profile="<<side<<" status="<<int(complete.status)<<" targets="<<complete.targets.size()<<" visits="<<complete.visited<<" edges="<<complete.edgeVisits<<std::endl;
    CHECK(complete.status==LedgeStatus::Ready&&complete.targets.size()==2);
    CHECK(complete.targets[0].distanceSquared==complete.targets[1].distanceSquared);
    const auto candidateCap=view->ledges(bulk,bulkHand,bulkCenter,512,1,65536);
    CHECK(candidateCap.status==LedgeStatus::Incomplete&&candidateCap.targets.empty());
    const auto runCap=view->ledges(bulk,bulkHand,bulkCenter,1,32,65536);
    CHECK(runCap.status==LedgeStatus::Incomplete&&runCap.targets.empty()&&runCap.visited==1);
    const auto edgeCap=view->ledges(bulk,bulkHand,bulkCenter,512,32,complete.edgeVisits-1);
    CHECK(edgeCap.status==LedgeStatus::Incomplete&&edgeCap.targets.empty());
    const auto repeat=view->ledges(bulk,bulkHand,bulkCenter);
    CHECK(repeat.status==LedgeStatus::Ready&&repeat.targets.size()==complete.targets.size());
    for(size_t i=0;i<repeat.targets.size();++i){
        CHECK(D::sameRef(repeat.targets[i].ref,complete.targets[i].ref));
        CHECK(repeat.targets[i].descriptor.activation==complete.targets[i].descriptor.activation);
        CHECK(repeat.targets[i].descriptor.feature==complete.targets[i].descriptor.feature);
        CHECK(repeat.targets[i].descriptor.parameter==complete.targets[i].descriptor.parameter);
    }
    CHECK(repeat.edgeVisits==complete.edgeVisits&&repeat.visited==complete.visited);
    const auto exactBudget=view->ledges(bulk,bulkHand,bulkCenter,complete.visited,complete.targets.size(),complete.edgeVisits);
    CHECK(exactBudget.status==LedgeStatus::Ready&&exactBudget.targets.size()==2);
    const auto uncovered=view->ledges(bulk,{1240,-200},{1180,-260});
    CHECK(uncovered.status==LedgeStatus::Unavailable&&uncovered.targets.empty());
    CHECK(!BoundFieldTraversal::build(v,b,b,world.tick(),coverage,materials,1));
    CHECK(!BoundFieldTraversal::build(v,b,b,world.tick(),coverage,materials,512,1));
    const auto control=desc(-800,240);CHECK(control);
    const auto exhausted=view->validateLedge(*control,profile,{-800,240},{-740,180},1);
    CHECK(exhausted.status==LedgeStatus::Incomplete&&exhausted.targets.empty());
    auto wrong=*control;++wrong.feature.originRevision;
    const auto stale=view->validateLedge(wrong,profile,{-800,240},{-740,180});
    CHECK(stale.status==LedgeStatus::Unavailable&&stale.targets.empty());
    std::cout<<"C14 scoped native field negatives profile="<<side<<" PASS"<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" focused C14 native field checks"<<std::endl;
}
