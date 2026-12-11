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
int main(){
 for(uint16_t side:{uint16_t(128),uint16_t(256)}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    CHECK(reg);
    // Actual J1 immutable field: solid columns (Braced) and suspended
    // slabs (Free), mirrored in X. No synthetic FeatureProvider.
    F::Chunks chunks;
    const int cm=int(cfg.cellCmNumerator);
    for(auto k:active->resident()){
        std::vector<F::MaterialId> cells(size_t(side)*side);
        for(int z=0;z<side;++z)for(int x=0;x<side;++x){
            int xx=int(k.x)*1280+x*cm,zz=int(k.z)*1280+z*cm;
            bool solid=(zz>=20&&zz<30)||
                (xx>=-100&&xx<100&&zz>=30&&zz<240)||
                (xx>=300&&xx<360&&zz>=30&&zz<240)||
                (xx>=-360&&xx<-300&&zz>=220&&zz<240)||
                (xx>=600&&xx<800&&zz>=220&&zz<240)||
                (xx>=-800&&xx<-600&&zz>=220&&zz<240);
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
    // C04: actual captured two-capsule inventory, not a synthetic obstacle.
    D::topology::Registry ledger;ledger.bodies={p1,p2};ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed()){
        const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
        ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    }
    const auto packet=runtime.capture(ledger,1);CHECK(packet);
    const auto h=N::movingFrame(hf,packet->seed,p1,coverage,{},true,[&](D::Key k){return world.bindingValid(k);});
    CHECK(h&&h->obstacles.size()==1&&h->obstacles.front().key==p2);
    const CapsuleProfile ingressCap{6,30,86,.1};
    const auto pos=h->obstacles.front().pose.p;
    const Vec2 other{pos.x,pos.z},clearStart{pos.x+200.,pos.z},clearEnd{pos.x+200.,pos.z+90.};
    CHECK(h->sweep(ingressCap,clearStart,clearEnd,{},0,true)==Availability::Invalid);
    CHECK(h->sweepFrozenCapsulePair(ingressCap,clearStart,clearEnd)==Availability::Valid);
    CHECK(h->sweepFrozenCapsulePair(ingressCap,{other.x-200.,other.z},{other.x+200.,other.z})==Availability::Removed);
    auto staleCap=ingressCap;++staleCap.revision;
    CHECK(h->sweepFrozenCapsulePair(staleCap,clearStart,clearEnd)==Availability::Invalid);
    std::cout<<"HOP_INGRESS_SWEEP profile="<<side<<" PASS"<<std::endl;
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
    std::vector<std::pair<LocalDropGraph,StandSample>> graphs;
    CapsuleProfile cap{6,30,86,.1};
    for(int dir:{-1,1}){
        for(int style:{0,1}){
            const double x=dir*(style?800.:100.);
            const Vec2 center{x-dir*60.,326.};
            // Intentionally distinct offsets exercise profile-specific geometry.
            const double outward=style?65.:55.,down=style?70.:75.;
            LedgeProfile p{{6,1,100.,0,.99,{0,1}},cap,outward,down,dir};
            const auto q=view->lowerDropLedges(p,center,75.,512,32,65536,style);
            CHECK(q.status==LedgeStatus::Ready&&!q.targets.empty());
            const auto& t=q.targets.front();
            CHECK(t.anchor.x==x&&t.anchor.z==240.);
            CHECK(t.hangCenter.x==x+dir*outward&&t.hangCenter.z==240.-down);
            CHECK(view->geometry().interior({x-dir,240.-cap.halfHeightCm},v)==
                (style?Interior::Air:Interior::Solid));
            const auto wrong=view->lowerDropLedges(p,center,75.,512,32,65536,1-style);
            CHECK(wrong.status==LedgeStatus::NoTarget&&wrong.targets.empty());
            const auto invalid=view->lowerDropLedges(p,center,75.,512,32,65536,2);
            CHECK(invalid.status==LedgeStatus::Invalid&&invalid.targets.empty());
            const auto exhausted=view->lowerDropLedges(p,center,75.,1,32,65536,style);
            CHECK(exhausted.status==LedgeStatus::Incomplete&&exhausted.targets.empty());
            std::cout<<"LOWER_DROP_STYLE profile="<<side<<" dir="<<dir<<" style="<<style<<" PASS"<<std::endl;
            // Separate capability profiles, not terrain resolutions. Test
            // rows deliberately use fixture offsets, not claimed AST
            // measurements. Production uses the actual captured row.
            const uint64_t revision=610+style*2+uint64_t(dir>0);
            ActionDefinition d;
            d.id=uint64_t(78+style)*2+uint64_t(dir>0);d.revision=d.profile=revision;
            d.asset=78+style;d.assetRevision=3;d.length=1;
            d.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
            d.supportRoles.fill(Role::Front);d.limits[0]=d.limits[1]={600,235440,20,12};
            d.gripOffsets[1]={dir*outward,-down};
            auto profileCap=cap;profileCap.revision=revision;
            const auto row=ledgeCapabilityForShape(d,profileCap,{1,1,0,0},{0,1,0,0},dir,style,30,86);CHECK(row);
            CHECK(!ledgeCapabilityForShape(d,profileCap,{1,1,0,0},{0,1,0,0},dir,style,30,60));
            CHECK(!ledgeCapability(d,profileCap,{1,1,0,0},{0,1,0,0},dir,1-style));
            CHECK(!ledgeCapability(d,cap,{1,1,0,0},{0,1,0,0},dir,style));
            auto profileView=v;profileView.profile=revision;
            auto current=BoundFieldTraversal::build(profileView,b,b,profileView.tick,coverage,materials);CHECK(current);
            auto support=t.descriptor;
            const double length=std::abs(t.descriptor.run.a.x-t.descriptor.run.b.x)*cm;
            auto u=encodeParameter(dir>0?60./length:1.-60./length);CHECK(u);
            support.parameter=*u;
            StandSample sample{support,center};
            auto graph=LocalDropGraph::build(*current,*row,{sample});CHECK(graph);
            CHECK(graph->nodes().size()==2&&graph->edges().size()==1);
            const auto& edge=graph->edges().front();
            CHECK(edge.from==0&&edge.to==1&&graph->nodes()[0].kind==LocalNodeKind::Stand&&graph->nodes()[1].kind==LocalNodeKind::Hang);
            CHECK(graph->nodes()[0].first<graph->nodes()[0].last&&graph->nodes()[1].first==graph->nodes()[1].last);
            CHECK(edge.terminal.z<edge.launch.z&&edge.terminal.x==t.hangCenter.x&&edge.terminal.z==t.hangCenter.z);
            CHECK(graph->nodeFreshness(0,*current)==GraphFreshness::Current&&graph->edgeFreshness(0,*current)==GraphFreshness::Current);
            CHECK(graph->edgeFreshness(0,*view)==GraphFreshness::Unavailable);
            CHECK(lowerDropTargetGeometry(*current,*row,t.descriptor,center,240.));
            unsigned calls=0;
            const auto needRoot=[&](const LedgeCapability&,const StandSample&,const LedgeTarget&,const BoundFieldTraversal&){
                ++calls;return Availability::Unavailable;
            };
            CHECK(graph->revalidate(0,*current,sample,needRoot)==Availability::Unavailable&&calls==1);
            auto wrongStart=sample;wrongStart.center.x+=1.;
            CHECK(graph->revalidate(0,*current,wrongStart,needRoot)==Availability::Removed&&calls==1);
            CHECK(graph->revalidate(0,*view,sample,needRoot)==Availability::Stale&&calls==1);
            CHECK(graph->revalidate(1,*current,sample,needRoot)==Availability::Invalid&&calls==1);
            CHECK(!LocalDropGraph::build(*current,*row,{sample,sample},1));
            graphs.emplace_back(std::move(*graph),sample);
            std::cout<<"DIRECTED_DROP_GRAPH profile="<<side<<" capability="<<revision<<" nodes=2 candidates=1 reverse=0 root=NOT_RUN"<<std::endl;

        }
    }
    // New style regression, not a repeat of CP237 motor/replay.
    for(int fromSide:{-1,1}){
        auto front=desc(fromSide*100.,240);CHECK(front);
        const Vec2 center{fromSide*155.,165.};
        const int style=fromSide<0?1:0;
        const double outward=style?65.:55.,down=style?70.:75.;
        ActionDefinition d;d.asset=style?82:80;d.assetRevision=3;
        d.id=d.asset*2+uint64_t(fromSide<0);d.revision=d.profile=6;d.length=1;
        d.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
        d.supportRoles.fill(Role::Front);d.limits[0]=d.limits[1]={600,235440,20,12};
        d.gripOffsets[1]={-fromSide*outward,-down};
        auto row=ledgeCapabilityForShape(d,cap,{9,1,0,0},{0,1,0,0},-fromSide,style,30,86);CHECK(row);
        CHECK(!ledgeCapabilityForShape(d,cap,{9,1,0,0},{0,1,0,0},-fromSide,1-style,30,86));
        auto p=row->queryProfile();
        const auto q=view->backHopLedges(p,*front,center,512,32,65536,style);
        CHECK(q.status==LedgeStatus::Ready&&!q.targets.empty());
        const auto& t=q.targets.front();
        CHECK(t.anchor.x==fromSide*300.&&t.anchor.z==240.);
        CHECK(t.hangCenter.x==fromSide*(300.-outward)&&t.hangCenter.z==240.-down);
        const auto wrong=view->backHopLedges(p,*front,center,512,32,65536,1-style);
        CHECK(wrong.status==LedgeStatus::NoTarget&&wrong.targets.empty());
        std::cout<<"BACKHOP_STYLE profile="<<side<<" from="<<fromSide<<" style="<<style<<" PASS"<<std::endl;
    }
    // Real independent J1 commit: remove the solid cell directly beneath
    // the sampled launch of the right Braced drop. This is a graph
    // invalidation test, not the prohibited active-grip cutover test.
    CHECK(graphs.size()==4);
    const auto& selected=graphs[2];
    CHECK(selected.first.capability().style==0&&selected.first.capability().side==1);
    auto address=F::a2::addressFromLocalCm(cfg,b->id.content.origin,selected.second.center.x+.1,239.9);
    CHECK(address);auto chunk=b->finalRoot->chunks().at(address->chunk);
    const auto material=chunk->at(address->x,address->z);CHECK(material&&reg->find(material)->solid);
    auto req=J::Request{b->id.content.request,1,world.tick(),b->id.content.nextTx,{}};
    req.key.id=1;req.cells.push_back({*address,chunk->stamp(),material});
    CHECK(runtime.submit(req).code==J::Code::Pending);
    CHECK(task.joinable());task.join();CHECK(runtime.pump()==J::Code::Ok&&runtime.readyForCommit());
    const auto cut=runtime.step(clock.nextNative(),events);
    CHECK(cut.committed&&cut.stepped&&runtime.healthy());
    CHECK(runtime.pump()==J::Code::Ok&&runtime.interactive());
    const auto next=runtime.bundle()->bound;CHECK(next&&next->id.content.nextTx==2);
    size_t dirty=0;
    for(const auto& item:graphs){
        auto nv=v;nv.profile=item.first.capability().capsule.revision;nv.tick=world.tick();nv.receipt=next->id.content.job;
        auto nf=BoundFieldTraversal::build(nv,next,next,nv.tick,coverage,materials);CHECK(nf);
        const auto status=item.first.edgeFreshness(0,*nf);
        CHECK(status==GraphFreshness::Dirty||status==GraphFreshness::NeedsRecheck);
        if(status==GraphFreshness::Dirty)++dirty;
        unsigned calls=0;
        CHECK(item.first.revalidate(0,*nf,item.second,[&](auto&&...){++calls;return Availability::Unavailable;})==Availability::Stale&&calls==0);
        CHECK(!LocalDropGraph::build(*nf,item.first.capability(),{item.second}));
    }
    CHECK(dirty>=1);
    auto destroyedView=v;destroyedView.profile=selected.first.capability().capsule.revision;
    destroyedView.tick=world.tick();destroyedView.receipt=next->id.content.job;
    auto destroyed=BoundFieldTraversal::build(destroyedView,next,next,destroyedView.tick,coverage,materials);CHECK(destroyed);
    // The edit shortens the destination top to <=60 cm: re-evaluation on
    // the new exact activation must reject, not merely discard a stale ID.
    auto fresh=lowerDropGeometry(*destroyed,selected.first.capability(),selected.second.center,240.);
    CHECK(fresh.status==Availability::Removed&&!fresh.target);
    std::cout<<"DROP_GRAPH_REAL_MUTATION profile="<<side<<" tx="<<next->id.content.nextTx<<" dirty="<<dirty<<" of "<<graphs.size()<<" stale_rejected PASS"<<std::endl;
 }
 std::cout<<"PASS "<<checks<<" canonical Lower Drop, BackHop and directed graph checks"<<std::endl;
}
