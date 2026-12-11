#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "WorldField/Traversal/NativeCatchGraph32.h"
#include "Traversal/MovingFeatureView.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include <iostream>
#include <cstdlib>
#include <chrono>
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
#include "Physics2D/GP020Terrain/J3NativeObjectSpawn32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"
namespace C=D::terrain::j3;namespace W=D::wire;namespace N=F::traversal32;
int main(){
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(int style:{0,1}){
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
        auto active=A::scaledfixture::SelectFixture(cfg,resolution);CHECK(active);
        auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(reg);
        const int cm=int(cfg.cellCmNumerator),bottom=style?220:30;
        F::Chunks chunks;
        for(auto k:active->resident()){
            std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
            for(int z=0;z<cfg.side;++z)for(int x=0;x<cfg.side;++x){
                const int wx=int(k.x)*1280+x*cm,wz=int(k.z)*1280+z*cm;
                const bool platform=((wx>=-330&&wx<-130)||(wx>=130&&wx<330))&&wz>=bottom&&wz<240;
                cells[size_t(z)*cfg.side+x]=(platform||(wz>=20&&wz<30))?7:0;
            }
            auto ch=F::Chunk::create({k,1,1},cfg.side,std::move(cells),*reg);CHECK(ch);
            chunks.emplace(k,std::move(ch));
        }
        std::thread task;
        auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
        CHECK(owner);auto initial=owner->diagnosticRoot();
        D::World world(9);D::Key p1{9,1},p2{9,2};
        CHECK(world.capsule(p1,{-280,336},30,86,80)&&world.capsule(p2,{280,336},30,86,80));
        CHECK(world.setPawn(p1)&&world.setPawn(p2));
        D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
        auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
        D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
            [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
            A::scaledfixture::FixtureLimits(*active),*active);
        CHECK(runtime.begin(9,1,{{0,0},1,2}));task.join();CHECK(runtime.pump()==J::Code::Ok);
        CHECK(runtime.initialReady()&&runtime.attach(clock));
        std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
        CHECK(step.stepped&&step.committed&&runtime.pump()==J::Code::Ok);
        for(int i=0;i<60;++i){CHECK(runtime.step(clock.nextNative(),events).stepped);CHECK(runtime.healthy());}
        const auto b=runtime.bundle()->bound;
        std::optional<LocalDropRoute> oldRoute;
        std::optional<LedgeCapability> oldRow;
        for(int side:{-1,1}){
            const auto pawn=side<0?p1:p2;const auto player=side<0?1u:2u;
            const auto pose=world.pose(pawn);const auto ground=world.ground(pawn);
            CHECK(ground.support.id&&ground.nz>=.9f&&std::hypot(pose.v.x,pose.v.z)<=20.);
            const uint64_t profile=uint64_t(6+style);
            const FeatureCoverage coverage{{-900,-300},{900,650}};
            const CapsuleProfile cap{profile,30,86,.01};const Scope scope{17,9,player,1};
            const auto field=N::hostField({b,N::stampOf(b),world.tick()},runtime,pawn,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
            CHECK(field.field);
            ActionDefinition def;def.asset=uint64_t(78+style);def.id=def.asset*2+uint64_t(side>0);
            def.revision=10;def.assetRevision=11;def.profile=profile;def.length=1.;
            def.velocitySpace=RootVelocitySpace::World;
            def.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};def.supportRoles.fill(Role::Front);
            def.gripOffsets[0]={double(side*60),-60};def.gripOffsets[1]=def.gripOffsets[0];
            def.limits[0]={600.,235440.,20.,12.};def.limits[1]=def.limits[0];
            const auto front=bit(Role::Front);
            const auto row=ledgeCapabilityForShape(def,cap,{front,front,0,0},{0,front,0,0},side,style,30,86);CHECK(row);
            const Vec2 center{pose.p.x,pose.p.z};
            const auto query=lowerDropGeometry(*field.field,*row,center,ground.point.z);
            std::cout<<"DROP profile="<<resolution<<" style="<<style<<" side="<<side<<" center="<<center.x<<","<<center.z<<" query="<<int(query.status)<<" ground="<<ground.point.z<<"\n";
            CHECK(query.status==Availability::Valid&&query.target);
            const auto support=N::hostFieldSupport(*field.field,query.target->descriptor,runtime);
            CHECK(support&&*support==ground.support);
            const auto route=localDropRoute(*field.field,*row,query.target->descriptor,center,ground.point.z);
            CHECK(route&&route->graph.edges().size()==1&&route->graph.nodes().size()==2);
            if(side<0){oldRoute=*route;oldRow=*row;}
            std::vector<double> timings;timings.reserve(100);
            for(int trial=0;trial<100;++trial){
                const auto start=std::chrono::steady_clock::now();
                const auto measured=localDropRoute(*field.field,*row,query.target->descriptor,center,ground.point.z);
                const auto finish=std::chrono::steady_clock::now();CHECK(measured);
                timings.push_back(std::chrono::duration<double,std::micro>(finish-start).count());
            }
            std::sort(timings.begin(),timings.end());
            std::cout<<"DROP_GRAPH_COST resolution="<<resolution<<" style="<<style<<" side="<<side<<" p95_us="<<timings[94]<<"\n";
            CHECK(route->graph.nodes()[0].kind==LocalNodeKind::Stand&&route->graph.nodes()[1].kind==LocalNodeKind::Hang);
            CHECK(route->graph.edges()[0].from==0&&route->graph.edges()[0].to==1);
            // Real support and current snapshot witness only; no AST root
            // evaluator in this portable test, so action permission is denied.
            bool called=false;
            CHECK(route->revalidate(*field.field,[&](const LedgeCapability&,const StandSample& actual,const LedgeTarget& target,const BoundFieldTraversal& frame){
                called=true;
                CHECK(actual.center.x==center.x&&actual.center.z==center.z);
                CHECK(exactTerrainTarget(target.descriptor,query.target->descriptor));
                CHECK(frame.view().tick==world.tick()&&frame.lease()==b);
                return Availability::Unavailable;
            })==Availability::Unavailable);
            CHECK(called);
            CHECK(!localDropRoute(*field.field,*row,query.target->descriptor,center,ground.point.z+10));
            auto wrong=query.target->descriptor;wrong.parameter=ParameterOne/2;
            CHECK(!localDropRoute(*field.field,*row,wrong,center,ground.point.z));
            CHECK(!localDropRoute(*field.field,*row,query.target->descriptor,{center.x+side*400,center.z},ground.point.z));
        }
        CHECK(oldRoute&&oldRow);
        const auto address=A::addressFromLocalCm(b->finalRoot->config(),b->id.content.origin,-325.,235.);
        CHECK(address);
        const auto chunk=b->finalRoot->chunks().find(address->chunk);CHECK(chunk!=b->finalRoot->chunks().end());
        const auto material=chunk->second->at(address->x,address->z);
        CHECK(b->finalRoot->registry().find(material)&&b->finalRoot->registry().find(material)->solid);
        J::Request req;req.key=b->id.content.request;req.key.id=1;req.authorityPlayer=1;
        req.intentTick=clock.tick();req.baseTransaction=1;req.cells.push_back({*address,chunk->second->stamp(),material});
        CHECK(runtime.submit(req).code==J::Code::Pending);task.join();
        CHECK(runtime.pump()==J::Code::Ok&&runtime.readyForCommit());
        const auto changed=runtime.step(clock.nextNative(),events);
        CHECK(changed.stepped&&changed.committed&&runtime.healthy()&&runtime.pump()==J::Code::Ok);
        const auto next=runtime.bundle()->bound;CHECK(next->id.content.nextTx==2);
        const auto after=N::hostField({next,N::stampOf(next),world.tick()},runtime,p1,{17,9,1,1},oldRow->capsule,
            {{-900,-300},{900,650}},[](const F::Material& m){return uint64_t(m.traversal);});
        CHECK(after.field);
        CHECK(oldRoute->graph.edgeFreshness(0,*after.field)==GraphFreshness::Dirty);
        bool ran=false;
        CHECK(oldRoute->revalidate(*after.field,[&](const LedgeCapability&,const StandSample&,const LedgeTarget&,const BoundFieldTraversal&){
            ran=true;return Availability::Valid;
        })==Availability::Stale);
        CHECK(!ran);
        std::cout<<"DROP_GRAPH_DIRTY resolution="<<resolution<<" style="<<style<<" tx2 PASS\n";

    }
    std::cout<<"PASS "<<checks<<" actual standing graph checks (portable, no AST root permission)\n";
}
