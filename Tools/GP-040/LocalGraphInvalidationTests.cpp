#include "Traversal/GroundObstacleMeasure.h"
#include "Traversal/LocalDropGraph.h"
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
// C18: independent canonical idle cutover, disjoint owner+halo dependency.
// Uses two explicitly admitted non-adjacent owners in an isolated fixture.
// No claim of live game, real AST montage, active-grip mutation or MP.
int main(int argc,char** argv){
 const bool projectionOnly=argc==2&&std::string(argv[1])=="--projection-only";
 const bool approachOnly=argc==2&&std::string(argv[1])=="--approach-only";
 CHECK(argc==1||projectionOnly||approachOnly);
 for(uint16_t side:{uint16_t(128),uint16_t(256)}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    cfg.side=side;cfg.cellCmNumerator=side==256?5:10;cfg.cellCmDenominator=1;
    auto active=A::ActiveSet::create(cfg,{{0,0},{2,0}},512);CHECK(active&&active->resident().size()==15);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true}});
    CHECK(reg);
    F::Chunks chunks;const int cm=int(cfg.cellCmNumerator);
    for(auto k:active->resident()){
        std::vector<F::MaterialId> cells(size_t(side)*side);
        for(int z=0;z<side;++z)for(int x=0;x<side;++x){
            const int wx=int(k.x)*1280+x*cm,wz=int(k.z)*1280+z*cm;
            const bool solid=(wz>=20&&wz<30)||
                (((wx>=400&&wx<600)||(wx>=2960&&wx<3160))&&wz>=30&&wz<240);
            cells[size_t(z)*side+x]=solid?7:0;
        }
        auto ch=F::Chunk::create({k,1,1},side,std::move(cells),*reg);CHECK(ch);
        chunks.emplace(k,std::move(ch));
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    CHECK(world.capsule(p1,{220,400},30,86,80)&&world.capsule(p2,{2780,400},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    const J::Origin origin{{0,0},1,3};
    CHECK(runtime.begin(9,1,origin));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.initialReady()&&runtime.attach(clock));
    std::vector<D::Event> events;
    const auto step=runtime.step(clock.nextNative(),events);
    CHECK(step.stepped&&step.committed&&runtime.healthy()&&runtime.pump()==J::Code::Ok);
    CHECK(runtime.bundle()&&runtime.interactive());
    const CapsuleProfile cap{610,30,86,.1};
    ActionDefinition def;def.id=157;def.revision=def.profile=610;def.asset=78;def.assetRevision=3;def.length=1;
    def.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
    def.supportRoles.fill(Role::Front);def.limits[0]=def.limits[1]={600,235440,20,12};
    def.gripOffsets[1]={55.,-75.};
    const auto row=ledgeCapabilityForShape(def,cap,{1,1,0,0},{0,1,0,0},1,0,30,86);CHECK(row);
    const Scope scope{17,9,1,1};
    auto frame=[&](int i){
        const auto lease=runtime.bundle()->bound;
        const double x=2560.*i;
        const FeatureCoverage coverage{{x+100.,0.},{x+1100.,700.}};
        const View v{scope,world.tick(),cap.revision,lease->id.content.job,true};
        return BoundFieldTraversal::build(v,lease,lease,v.tick,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    };
    auto build=[&](const BoundFieldTraversal& f,int i)->std::optional<LocalDropRoute>{
        const Vec2 center{540.+2560.*i,326.};
        const auto q=lowerDropGeometry(f,*row,center,240.);
        if(q.status!=Availability::Valid||!q.target)return {};
        return localDropRoute(f,*row,q.target->descriptor,center,240.);
    };
    auto f0=frame(0),f1=frame(1);CHECK(f0&&f1);
    auto left=build(*f0,0),right=build(*f1,1);CHECK(left&&right);
    if(approachOnly){
        // Only structural projection contract; accept/refuse callbacks
        // are intentionally synthetic, not a real AST owner root proof.
        const auto& hang=left->graph.nodes()[1];
        const Bounds2 coverage{{100.,0.},{1100.,700.}};
        const auto anchor=f0->resolve(hang.feature);CHECK(anchor.status==Availability::Valid);
        auto catchDef=def;catchDef.asset=94;catchDef.id=189;
        const Vec2 air{anchor.anchor.x+100.,anchor.anchor.z-50.};
        unsigned calls=0;
        auto denied=[&](){++calls;return false;};
        auto acceptedFixtureCallback=[&](){++calls;return true;};
        CHECK(!witnessLocalApproach(*f0,cap,std::nullopt,hang.feature,air,hang.centerA,coverage,catchDef,1,denied)&&calls==1);
        const auto route=witnessLocalApproach(*f0,cap,std::nullopt,hang.feature,air,hang.centerA,coverage,catchDef,1,acceptedFixtureCallback);
        CHECK(route&&calls==2&&route->nodes[0].kind==LocalNodeKind::Air&&route->nodes[1].kind==LocalNodeKind::Hang);
        CHECK(route->edge.from==0&&route->edge.to==1&&route->predecessor==0&&route->sequence==1);
        CHECK(route->terrainFreshness(*f0)==GraphFreshness::Current&&exactTerrainTarget(route->nodes[1].feature,hang.feature));
        auto wrong=catchDef;wrong.id=188;
        CHECK(!witnessLocalApproach(*f0,cap,std::nullopt,hang.feature,air,hang.centerA,coverage,wrong,1,acceptedFixtureCallback)&&calls==2);
        CHECK(!witnessLocalApproach(*f0,cap,std::nullopt,hang.feature,air,{hang.centerA.x+1.,hang.centerA.z},coverage,catchDef,1,acceptedFixtureCallback)&&calls==2);
        CHECK(!witnessLocalApproach(*f0,cap,left->stand,hang.feature,air,hang.centerA,coverage,catchDef,1,acceptedFixtureCallback)&&calls==2);
        // Select an exact *different* floor feature from the existing
        // canonical root; the test does not claim actual native contact.
        const auto lease=f0->lease();const auto key=F::Key{0,0};const auto contour=lease->finalRoot->derived(key);CHECK(contour);
        std::optional<StandSample> ground;
        const Vec2 floorCenter{anchor.anchor.x+140.,116.};
        for(const auto& run:contour->runs){
            if(run.direction!=2)continue;
            TerrainTargetDescriptor floor{lease->id,J::FeatureKey{lease->id.content.request.fieldEpoch,key,contour->dependencies,run.a,run.direction,lease->id.content.origin.revision},run,0};
            auto other=floor;other.parameter=ParameterOne;
            const auto a=f0->resolve(floor),b=f0->resolve(other);
            if(a.status!=Availability::Valid||b.status!=Availability::Valid||a.anchor.z!=30.||
               floorCenter.x<=b.anchor.x+cap.radiusCm||floorCenter.x>=a.anchor.x-cap.radiusCm)continue;
            const auto u=encodeParameter((a.anchor.x-floorCenter.x)/(a.anchor.x-b.anchor.x));CHECK(u);
            floor.parameter=*u;ground=StandSample{floor,floorCenter};break;
        }
        CHECK(ground&&localStandNode(*f0,cap,*ground));
        auto mantle=catchDef;mantle.asset=1;mantle.id=3;
        CHECK(!witnessLocalApproach(*f0,cap,std::nullopt,hang.feature,floorCenter,hang.centerA,coverage,mantle,1,acceptedFixtureCallback)&&calls==2);
        CHECK(!witnessLocalApproach(*f0,cap,ground,hang.feature,floorCenter,hang.centerA,coverage,mantle,1,denied)&&calls==3);
        const auto groundRoute=witnessLocalApproach(*f0,cap,ground,hang.feature,floorCenter,hang.centerA,coverage,mantle,1,acceptedFixtureCallback);
        CHECK(groundRoute&&calls==4&&groundRoute->nodes[0].kind==LocalNodeKind::Stand&&groundRoute->nodes[1].kind==LocalNodeKind::Hang);
        CHECK(exactTerrainTarget(groundRoute->nodes[0].feature,ground->support)&&groundRoute->predecessor==0);
        const auto later=f0->nextSameLease(lease,lease,f0->view().tick+1);CHECK(later);
        CHECK(route->terrainFreshness(*later)==GraphFreshness::NeedsRecheck&&groundRoute->terrainFreshness(*later)==GraphFreshness::NeedsRecheck);
        std::cout<<"LOCAL_GRAPH_APPROACH profile="<<side<<" air=1 stand=1 callbacks="<<calls<<" root=NOT_RUN PASS"<<std::endl;
        continue;
    }
    if(projectionOnly){
        // Unit contract on canonical geometry, not an actual AST root
        // witness or physical Hop/Climb result.
        const auto& hang=left->graph.nodes()[1];
        const Bounds2 coverage{{100.,0.},{1100.,700.}};
        unsigned calls=0;
        auto denied=[&](){++calls;return false;};
        auto acceptedFixtureCallback=[&](){++calls;return true;};
        CHECK(!witnessLocalClimb(*f0,cap,hang.feature,hang.centerA,left->stand.center,coverage,25,2,1,denied)&&calls==1);
        const auto climb=witnessLocalClimb(*f0,cap,hang.feature,hang.centerA,left->stand.center,coverage,25,2,1,acceptedFixtureCallback);
        CHECK(climb&&calls==2&&climb->nodes[0].kind==LocalNodeKind::Hang&&climb->nodes[1].kind==LocalNodeKind::Stand);
        CHECK(climb->edge.from==0&&climb->edge.to==1&&climb->terrainFreshness(*f0)==GraphFreshness::Current);
        CHECK(climb->asset==25&&climb->predecessor==1&&climb->sequence==2);
        CHECK(exactTerrainTarget(climb->nodes[1].feature,left->stand.support));
        CHECK(!witnessLocalClimb(*f0,cap,hang.feature,hang.centerA,left->stand.center,coverage,78,2,1,acceptedFixtureCallback)&&calls==2);
        CHECK(!witnessLocalClimb(*f0,cap,hang.feature,hang.centerA,{600.,326.},coverage,25,2,1,acceptedFixtureCallback)&&calls==2);
        auto opposite=hang.feature;opposite.parameter=ParameterOne;
        const Vec2 otherHang{345.,165.};
        auto hop=witnessLocalHop(*f0,cap,hang.feature,opposite,hang.centerA,otherHang,coverage,80,2,1,denied);
        CHECK(!hop.ownerAccepted&&!hop.graph&&calls==3);
        hop=witnessLocalHop(*f0,cap,hang.feature,opposite,hang.centerA,otherHang,coverage,25,2,1,acceptedFixtureCallback);
        CHECK(hop.ownerAccepted&&!hop.graph&&calls==4);
        hop=witnessLocalHop(*f0,cap,hang.feature,opposite,hang.centerA,otherHang,coverage,80,2,1,acceptedFixtureCallback);
        CHECK(hop.ownerAccepted&&hop.graph&&calls==5);
        CHECK(hop.graph->nodes[0].kind==LocalNodeKind::Hang&&hop.graph->nodes[1].kind==LocalNodeKind::Hang);
        CHECK(hop.graph->edge.from==0&&hop.graph->edge.to==1&&hop.graph->terrainFreshness(*f0)==GraphFreshness::Current);
        auto later=f0->nextSameLease(f0->lease(),f0->lease(),f0->view().tick+1);CHECK(later);
        CHECK(climb->terrainFreshness(*later)==GraphFreshness::NeedsRecheck&&hop.graph->terrainFreshness(*later)==GraphFreshness::NeedsRecheck);
        std::cout<<"LOCAL_GRAPH_PROJECTION profile="<<side<<" callbacks=5 directed_climb=1 directed_hop=1 root=NOT_RUN PASS"<<std::endl;
        continue;
    }
    CHECK(left->graph.edges().size()==1&&right->graph.edges().size()==1);
    CHECK(left->graph.edges()[0].dependencies.size()==1&&right->graph.edges()[0].dependencies.size()==1);
    CHECK((left->graph.edges()[0].dependencies[0].key==F::Key{0,0}));
    CHECK((right->graph.edges()[0].dependencies[0].key==F::Key{2,0}));
    CHECK(left->graph.edgeFreshness(0,*f0)==GraphFreshness::Current&&right->graph.edgeFreshness(0,*f1)==GraphFreshness::Current);
    std::weak_ptr<const BoundFieldTraversal> w0=f0,w1=f1;f0.reset();f1.reset();CHECK(w0.expired()&&w1.expired());
    auto cut=[&](double x,uint64_t id){
        const auto b=runtime.bundle()->bound;
        const auto address=A::addressFromLocalCm(cfg,origin,x+.1,239.9);CHECK(address);
        const auto ch=b->finalRoot->chunks().at(address->chunk);
        const auto mat=ch->at(address->x,address->z);CHECK(mat&&reg->find(mat)->solid);
        J::Request req;req.key=b->id.content.request;req.key.id=id;req.authorityPlayer=1;
        req.intentTick=clock.tick();req.baseTransaction=b->id.content.nextTx;
        req.cells.push_back({*address,ch->stamp(),mat});
        CHECK(runtime.submit(req).code==J::Code::Pending);CHECK(task.joinable());task.join();
        CHECK(runtime.pump()==J::Code::Ok&&runtime.readyForCommit());
        const auto s=runtime.step(clock.nextNative(),events);
        CHECK(s.stepped&&s.committed&&runtime.healthy()&&runtime.pump()==J::Code::Ok&&runtime.interactive());
        CHECK(runtime.bundle()->bound->id.content.nextTx==id+1);
    };
    // Right owner is two chunks away: left graph's owner+halo unchanged.
    cut(3100.,1);
    f0=frame(0);f1=frame(1);CHECK(f0&&f1);
    CHECK(left->graph.edgeFreshness(0,*f0)==GraphFreshness::NeedsRecheck);
    CHECK(left->graph.nodeFreshness(0,*f0)==GraphFreshness::NeedsRecheck);
    CHECK(right->graph.edgeFreshness(0,*f1)==GraphFreshness::Dirty);
    unsigned calls=0;
    CHECK(left->revalidate(*f0,[&](auto&&...){++calls;return Availability::Valid;})==Availability::Stale&&calls==0);
    CHECK(right->revalidate(*f1,[&](auto&&...){++calls;return Availability::Valid;})==Availability::Stale&&calls==0);
    auto newLeft=build(*f0,0);CHECK(newLeft&&newLeft->graph.edgeFreshness(0,*f0)==GraphFreshness::Current);
    CHECK(!build(*f1,1));
    CHECK(newLeft->graph.edges()[0].launch.x==left->graph.edges()[0].launch.x);
    CHECK(newLeft->graph.edges()[0].terminal.x==left->graph.edges()[0].terminal.x);
    CHECK(newLeft->revalidate(*f0,[&](auto&&...){++calls;return Availability::Unavailable;})==Availability::Unavailable&&calls==1);
    f0.reset();f1.reset();
    // Same physical edit in the left dependency itself must dirty it.
    cut(540.,2);f0=frame(0);CHECK(f0);
    CHECK(newLeft->graph.edgeFreshness(0,*f0)==GraphFreshness::Dirty);
    CHECK(!build(*f0,0));
    CHECK(!world.traversalAction(p1)&&!world.traversalAction(p2));
    std::cout<<"LOCAL_GRAPH_DIRTY profile="<<side<<" disjoint=NeedsRecheck affected=Dirty fresh_rebuild=1 stale_witness_calls=0 tx=3 PASS"<<std::endl;
 }
 std::cout<<"PASS "<<checks<<(approachOnly?" approach projection contract checks":projectionOnly?" projection contract checks":" selective graph invalidation checks")<<std::endl;
}
