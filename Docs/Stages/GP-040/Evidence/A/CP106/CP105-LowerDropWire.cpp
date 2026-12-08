// CP105: Lower Drop wire v2 admission and action hydration on verified leases.
// Portable only; no live UE gameplay or MP transport.
#include "WorldField/Traversal/NativeTraversalField32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "Traversal/GroundObstacleMeasure.h"
#include <iostream>
#include <cstdlib>
namespace F=pwg::field;namespace A=F::a2;namespace J=pwg::j1;namespace D=d32;
namespace C=D::terrain::j3;namespace W=D::wire;namespace TW=C::traversalwire;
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
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    for(int kx:{-1,0}){
       F::Key key{kx,0};auto it=chunks.find(key);CHECK(it!=chunks.end()&&it->second);
       const auto& old=*it->second;
       std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
       const int left=kx<0?-290:210,right=left+80,cm=cfg.cellCmNumerator;
       for(uint16_t z=0;z<cfg.side;++z)for(uint16_t x=0;x<cfg.side;++x){
          const int wx=kx*1280+x*cm,wz=z*cm;
          auto m=old.at(x,z);
          if(wx>=left&&wx<right&&((wz>=30&&wz<240)||(wz>=250&&wz<340))){
              CHECK(m==0);m=7;
          }
          cells[size_t(z)*cfg.side+x]=m;
       }
       auto next=F::Chunk::create(old.stamp(),cfg.side,std::move(cells),*reg);CHECK(next);
       it->second=std::move(next);
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    CHECK(world.capsule(p1,{-158,163},30,86,80)&&world.capsule(p2,{158,163},30,86,80));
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
    CHECK(step.stepped&&step.committed&&runtime.healthy());CHECK(runtime.pump()==J::Code::Ok);
    auto bundle=runtime.bundle();CHECK(bundle&&runtime.interactive());const auto b=bundle->bound;
    CHECK(b&&b->finalRoot->tick()==world.tick());
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);CHECK(closure);
    const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    const FeatureCoverage coverage{{-600,-200},{600,650}};
    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    for(int side:{-1,1}){
       const D::Key pawn=side>0?p1:p2;
       const uint64_t player=side>0?1:2;
       const double x=side>0?-210.:210.;
       // Query-only synthetic grounded center on the actual admitted top.
       const Vec2 center{x-side*40.,428.};
       View v{{17,9,player,1},world.tick(),6,b->id.content.job,true};
       CapsuleProfile capsule{6,30,86,.01};
       const auto hf=F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},runtime,pawn,v.scope,capsule,coverage,materials);
       CHECK(hf.field&&hf.field->lease()==b);
       LedgeProfile lp{{6,1,100,0,.99,{0,1}},capsule,51.93,78.23,side};
       auto q=hf.field->lowerDropLedges(lp,center,75.);
       CHECK(q.status==LedgeStatus::Ready&&!q.targets.empty());
       const auto& t=q.targets.front();
       CHECK(t.anchor.x==x&&t.anchor.z==340);
       CHECK(F::traversal32::hostFieldSupport(*hf.field,t.descriptor,runtime));
       CHECK(hf.field->localRef(t.descriptor)&&D::sameRef(*hf.field->localRef(t.descriptor),t.ref));
       for(uint64_t asset:{78ULL,79ULL}){
          ActionDefinition def;def.id=asset*2+uint64_t(side>0);def.revision=11;def.asset=asset;def.assetRevision=3;
          def.profile=6;def.length=1.1;def.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
          def.supportRoles.fill(Role::Front);def.limits[0]=def.limits[1]={600,235440,20,12};
          def.gripOffsets[1]=t.hangCenter-Vec2{t.anchor.x,t.anchor.z};
          const std::array<uint8_t,PhaseCount> a{1,1,0,0},g{0,1,0,0};
          const auto start=world.tick()+30;
          C::TerrainActionDependency offer{v.scope,17,start,start+300,def.id,def.revision,def.asset,def.assetRevision,def.profile};
          offer.targets[0]=t.descriptor;offer.initial=C::TerrainStartClip{1,.02,1.};
          auto bytes=TW::encode(offer);CHECK(bytes&&bytes->at(4)==TW::VersionWithStart);
          auto decoded=TW::decode(*bytes);CHECK(decoded&&decoded->asset==asset&&!decoded->predecessor);
          TW::Dependencies deps;
          CHECK(deps.admit(*bytes,roster,*closure,{def,a,g})==TW::Admission::Accepted);
          CHECK(deps.admit(*bytes,roster,*closure,{def,a,g})==TW::Admission::Duplicate);
          D::topology::Member m;m.player=player;m.generation=1;m.capsule=pawn;
          CHECK(deps.canonicalStart(closure->stamp(),m,start));
          CHECK(!deps.canonicalStart(closure->stamp(),m,start+1));
          CHECK(!deps.canonicalSuccessorStart(closure->stamp(),m,start));
          const auto bound=C::bindTerrainAction(offer,def,a,g,*closure);CHECK(bound);
          ActionState state;state.ticket={bound->plan,Phase::Approach,start,0,true};state.definition=def;
          state.clip.scope=v.scope;state.clip.action=17;state.clip.asset=asset;state.clip.assetRevision=3;
          state.clip.section=1;state.clip.simTick=start;state.clip.position=.02;state.clip.length=1.1;
          state.clip.rate=1.;state.clip.phase=ClipPhase::Playing;
          CHECK(D::validActionState(state,pawn,start));
          auto hydrated=W::hydrateAction(closure->stamp(),m,start,W::actionStamp(state),
             [&](const W::GeometryStamp& stamp,const D::topology::Member& member,uint64_t tt,const W::ActionStamp& as){return deps.resolve(stamp,member,tt,as);});
          CHECK(hydrated&&D::sameAction(*hydrated,state));
          m.action=state;CHECK(!deps.canonicalStart(closure->stamp(),m,start));
          auto bad=offer;bad.predecessor=16;CHECK(!TW::encode(bad));
          bad=offer;bad.initial.reset();CHECK(!TW::encode(bad));
          bad=offer;bad.targets[3]=t.descriptor;CHECK(!TW::encode(bad));
          bad=offer;bad.initial->position=def.length;auto late=TW::encode(bad);CHECK(late);
          TW::Dependencies reject;CHECK(reject.admit(*late,roster,*closure,{def,a,g})==TW::Admission::Rejected);
          auto wrong=def;wrong.modes[1]=DriveMode::Supported;
          CHECK(reject.admit(*bytes,roster,*closure,{wrong,a,g})==TW::Admission::Rejected);
          auto wrongMask=a;wrongMask[0]=9;
          CHECK(reject.admit(*bytes,roster,*closure,{def,wrongMask,g})==TW::Admission::Rejected);
          CHECK(reject.size()==0);
          std::cout<<"LOWER_DROP_WIRE profile="<<resolution<<" side="<<side<<" asset="<<asset<<" PASS\n";
       }
    }
 }
 std::cout<<"checks="<<checks<<" PASS\n";
}
