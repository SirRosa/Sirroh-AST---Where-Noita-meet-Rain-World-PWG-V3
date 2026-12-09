// Far Hop: actual two-profile field closure, shared production target proof,
// exact preview and revocation syntax; no montage or live MP claims.
#include "WorldField/Traversal/NativeTraversalField32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "Traversal/GroundObstacleMeasure.h"
#include "Physics2D/GP020D32/NativeVerticalHopTarget32.h"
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
 for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(int defect:{0,1,2}){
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
          if(wx>=left&&wx<right&&((wz>=30&&wz<240)||(wz>=250&&wz<370))){
              CHECK(m==0);m=7;
          }
          // Diagonal solid touches only the outward top quadrant of the
          // source (1) or destination (2). Same physical geometry both profiles.
          const int top=defect==1?240:370;
          const bool outward=kx<0?(wx>=right&&wx<right+10):(wx>=left-10&&wx<left);
          if(defect&&outward&&wz>=top&&wz<top+10){CHECK(m==0);m=7;}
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
    const FeatureCoverage coverage{{-600,-200},{600,650}};
    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    for(int side:{-1,1}){
       const D::Key pawn=side>0?p1:p2;
       const uint64_t player=side>0?1:2;
       const double x=side>0?-210.:210.;
       const double cx=x+side*52.321854;
       const Vec2 center{cx,240.-77.519867};
       View v{{17,9,player,1},world.tick(),6,b->id.content.job,true};
       CapsuleProfile capsule{6,30,86,.01};
       const auto hf=F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},runtime,pawn,v.scope,capsule,coverage,materials);
       CHECK(hf.field&&hf.field->lease()==b);
       const auto desc=[&](double z)->std::optional<TerrainTargetDescriptor>{
          for(size_t oi=0;oi<b->source->owners.size();++oi){
              const auto& ownerManifest=b->source->owners[oi];
              const auto contour=b->finalRoot->derived(ownerManifest.key);
              for(size_t k=0;k<contour->runs.size();++k)for(double u:{0.,1.}){
                  Ref ref{Source::Terrain,uint64_t(oi+1),ownerManifest.owner.revision,uint64_t(k+1),b->id.content.job,u};
                  auto q=hf.field->describe(ref);if(!q||q->run.direction!=2)continue;
                  auto ev=hf.field->resolve(*q);
                  if(ev.status==Availability::Valid&&ev.anchor.x==x&&ev.anchor.z==z)return q;
              }
          }
          return {};
       };
       const auto source=desc(240),target=desc(370);
       CHECK(source&&target);
       CHECK(F::traversal32::hostFieldSupport(*hf.field,*source,runtime));
       CHECK(F::traversal32::hostFieldSupport(*hf.field,*target,runtime));
       LedgeProfile lp{{6,1,56,0,.99,{0,1}},capsule,52.321854,77.519867,side};
       const auto sourceQ=hf.field->validateLedge(*source,lp,{x,240},center);
       const Vec2 highCenter{x+side*52.321854,370.-77.519867};
       const auto targetQ=hf.field->validateLedge(*target,lp,{x,370},highCenter);
       CHECK((sourceQ.status==LedgeStatus::Ready)==(defect!=1));
       CHECK((targetQ.status==LedgeStatus::Ready)==(defect!=2));
       const bool up=d32::catchmotor::VerticalHopTarget32(*hf.field,*source,*target,capsule,side,center,0,false,true);
       const bool down=d32::catchmotor::VerticalHopTarget32(*hf.field,*target,*source,capsule,side,highCenter,0,true,true);
       std::cout<<"HOP CORNER profile="<<resolution<<" side="<<side<<" defect="<<defect<<" up="<<up<<" down="<<down<<std::endl;
       CHECK(up==(defect==0));
       CHECK(down==(defect==0));
    }
 }
 std::cout<<"PASS "<<checks<<" direct native hop corner checks"<<std::endl;
}
