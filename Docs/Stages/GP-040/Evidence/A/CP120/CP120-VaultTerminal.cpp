// CP113: static Vault geometry evidence on both actual admitted terrain profiles.
// Query only. Original AST traces and exact landing descriptor, NOT gameplay/MP.
#include "WorldField/Traversal/NativeTraversalField32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "NativeVaultMeasure.h"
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
static std::optional<TerrainTargetDescriptor> exactFront(const BoundFieldTraversal& frame,Vec2 point,int side){
    const auto& b=frame.lease();std::optional<TerrainTargetDescriptor> found;
    for(size_t i=0;i<b->source->owners.size();++i){
        const auto& o=b->source->owners[i];const auto c=b->finalRoot->derived(o.key);
        if(!c)return {};
        for(size_t k=0;k<c->runs.size();++k)for(double u:{0.,1.}){
            const Ref r{Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(k+1),frame.view().receipt,u};
            const auto d=frame.describe(r);if(!d)return {};
            if(vaultOutwardSide(*d)!=side)continue;
            const auto e=frame.resolve(*d);
            if(e.status!=Availability::Valid)return {};
            if(e.anchor.x==point.x&&e.anchor.z==point.z){if(found)return {};found=*d;}
        }
    }
    return found;
}
static void checkEmpty(const VaultLandingMeasure& m){
    CHECK(m.status!=Availability::Valid);
    CHECK(!m.front&&!m.back&&!m.landing);
}
int main(){
 for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(int variant:{0,1,2}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,resolution);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,1,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    const int width=variant==1?80:50,top=variant==2?90:120;
    for(int kx:{-1,0}){
       F::Key key{kx,0};auto it=chunks.find(key);CHECK(it!=chunks.end()&&it->second);
       const auto& old=*it->second;
       std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
       const int left=kx<0?-210-width:210,right=left+width,cm=cfg.cellCmNumerator;
       const int ceilLeft=kx<0?-330:300,ceilRight=ceilLeft+30;
       for(uint16_t z=0;z<cfg.side;++z)for(uint16_t x=0;x<cfg.side;++x){
          const int wx=kx*1280+x*cm,wz=z*cm;
          auto m=old.at(x,z);
          if((wx>=left&&wx<right&&wz>=30&&wz<top)||
             (variant==2&&wx>=ceilLeft&&wx<ceilRight&&wz>=140&&wz<160)){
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
    const FeatureCoverage coverage{{-600,-300},{600,650}};
    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    for(int side:{-1,1}){
       const D::Key pawn=side>0?p1:p2;
       const uint64_t player=side>0?1:2;
       const double x=side>0?-210.:210.;
       const Vec2 center{x+side*50.,116.};
       View v{{17,9,player,1},world.tick(),6,b->id.content.job,true};
       CapsuleProfile capsule{6,30,86,.01};
       const auto hf=F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},runtime,pawn,v.scope,capsule,coverage,materials);
       CHECK(hf.field&&hf.field->lease()==b);
       const auto front=exactFront(*hf.field,{x,double(top)},side);CHECK(front);
       const auto m=measureNativeVaultLanding(*hf.field,*front,center,capsule);
       if(variant==0){
          CHECK(m.status==Availability::Valid&&m.front&&m.back&&m.landing);
          CHECK(m.side==side&&m.wallHeightCm==90.&&m.wallDepthCm==50.&&m.vaultHeightCm==90.);
          CHECK(m.frontPoint.x==x&&m.frontPoint.z==120.);
          CHECK(m.backPoint.x==x-side*50.&&m.backPoint.z==120.);
          CHECK(m.floorPoint.x==x-side*105.&&m.floorPoint.z==30.);
          CHECK(m.landingCenter.x==m.floorPoint.x&&std::abs(m.landingCenter.z-116.02)<1.e-6);
          CHECK(vaultOutwardSide(*m.back)==-side&&vaultOutwardSide(*m.landing)==0);
          for(const auto* d:{&*m.front,&*m.back,&*m.landing}){
              const auto ref=hf.field->localRef(*d);CHECK(ref);
              CHECK(hf.field->resolve(*d).status==Availability::Valid);
              CHECK(F::traversal32::hostFieldSupport(*hf.field,*d,runtime));
          }
          const auto same=hf.field->nextSameLease(b,b,v.tick+1);CHECK(same);
          const auto again=measureNativeVaultLanding(*same,*front,center,capsule);
          CHECK(again.status==Availability::Valid&&again.back&&again.landing);
          CHECK(again.frontPoint.x==m.frontPoint.x&&again.backPoint.x==m.backPoint.x&&again.floorPoint.x==m.floorPoint.x&&again.floorPoint.z==m.floorPoint.z);
          CHECK(again.back->feature==m.back->feature&&again.back->parameter==m.back->parameter);
          CHECK(again.landing->feature==m.landing->feature&&again.landing->parameter==m.landing->parameter);
          // Actual CP117 type11 authored curve difference, not trace offset55.
          constexpr double Travel=62.283802032470703125;
          const auto warped=bindNativeVaultWarpFloor(*hf.field,m,Travel,capsule);
          CHECK(warped.status==Availability::Valid&&warped.descriptor);
          CHECK(std::abs(warped.floor.x-(x-side*(50.+Travel)))<1.e-5&&warped.floor.z==30.);
          CHECK(warped.descriptor->feature==m.landing->feature&&warped.descriptor->parameter!=m.landing->parameter);
          CHECK(F::traversal32::hostFieldSupport(*hf.field,*warped.descriptor,runtime));
          const auto repeat=bindNativeVaultWarpFloor(*same,again,Travel,capsule);
          CHECK(repeat.status==Availability::Valid&&repeat.descriptor&&repeat.descriptor->parameter==warped.descriptor->parameter);
          CHECK(bindNativeVaultWarpFloor(*hf.field,m,0.,capsule).status==Availability::Invalid);
          CHECK(bindNativeVaultWarpFloor(*hf.field,m,301.,capsule).status==Availability::Invalid);
          CHECK(bindNativeVaultWarpFloor(*hf.field,m,1.,capsule).status==Availability::Removed);
          auto tamper=m;tamper.backPoint.x+=1.;
          CHECK(bindNativeVaultWarpFloor(*hf.field,tamper,Travel,capsule).status==Availability::Invalid);
          tamper=m;++tamper.landing->activation.content.job;
          CHECK(bindNativeVaultWarpFloor(*hf.field,tamper,Travel,capsule).status==Availability::Stale);
          // The original tail also travels past the authored floor target.
          const auto tail=bindNativeVaultWarpFloor(*hf.field,m,79.976185,capsule);
          CHECK(tail.status==Availability::Valid&&tail.descriptor&&tail.descriptor->parameter!=warped.descriptor->parameter);
          // CP120 geometry-only terminal recovery hypothesis: the actual
          // authored tail's supported X and exact capsule floor Z, NOT a pose write.
          // Reuse capped supported feedback policy from Lower Drop, including
          // full path checks. Actual Box2D acceleration/landing still unverified.
          for(const auto& observed:std::array<Vec2,2>{{{108.718783,130.823384},{101.398748,147.857468}}}){
              const Vec2 start{x-side*observed.x,30.+observed.z};
              const Vec2 dest=tail.center;
              const auto before=world.stateHash();
              const auto witness=[&](auto&& other){
                  Vec2 pos=start;
                  for(int i=0;i<120;++i){
                      const Vec2 error=dest-pos;
                      const double dist=std::hypot(error.x,error.z);
                      if(dist<.1)return i;
                      const double speed=std::min({600.,12.*dist,std::sqrt(2.*981.*dist)});
                      const auto delta=error*(std::min(dist,speed/60.)/dist);
                      if(sweepCapsulePath(v,capsule,{{pos,0},{pos+delta,0}},hf.field->geometry(),1).evidence.status!=Availability::Valid||
                         !other(pos,pos+delta))return -1;
                      pos=pos+delta;
                  }
                  return -1;
              };
              const int first=witness([](Vec2,Vec2){return true;});
              CHECK(first>0&&first<120);
              CHECK(witness([](Vec2,Vec2){return true;})==first);
              CHECK(witness([](Vec2,Vec2){return false;})==-1);
              CHECK(world.stateHash()==before);
              std::cout<<"CP120 profile="<<resolution<<" side="<<side<<" start="<<observed.x<<","<<observed.z<<" recovery_intervals="<<first<<" PASS geometry only\n";
          }

          checkEmpty(measureNativeVaultLanding(*hf.field,*front,{x-side*50.,116.},capsule));
          checkEmpty(measureNativeVaultLanding(*hf.field,*front,{center.x,300.},capsule));
          auto stale=*front;++stale.activation.content.job;
          CHECK(measureNativeVaultLanding(*hf.field,stale,center,capsule).status==Availability::Stale);
          auto wrong=capsule;++wrong.revision;
          CHECK(measureNativeVaultLanding(*hf.field,*front,center,wrong).status==Availability::Invalid);
          CHECK(measureNativeVaultLanding(*hf.field,*front,center,capsule,1).status==Availability::Unavailable);
          CHECK(measureNativeVaultLanding(*hf.field,*front,center,capsule,512,1).status==Availability::Unavailable);
          checkEmpty(measureNativeVaultLanding(*hf.field,*front,center,capsule,512,512,1));
       }else{
          checkEmpty(m);
          if(variant==1)CHECK(m.status==Availability::Removed);
          if(variant==2){
              // Original traces have a real back and floor hit, but the
              // full-height standing capsule is obstructed above the sphere.
              const auto back=sweepGroundSphere(*hf.field,{x-side*150.,double(top)},{x,double(top)},35.);
              const auto floor=sweepGroundSphere(*hf.field,{x-side*105.,double(top)},{x-side*105.,double(top)-250.},35.);
              CHECK(back.status==Availability::Valid&&back.hit&&back.time>0&&back.impact.x==x-side*50.);
              CHECK(floor.status==Availability::Valid&&floor.hit&&floor.time>0&&floor.impact.z==30.);
              CHECK(m.status==Availability::Removed);
          }
       }
       std::cout<<"profile="<<resolution<<" variant="<<variant<<" side="<<side<<" status="<<int(m.status)<<" runs="<<m.descriptorRuns<<" clearance="<<m.clearanceEdges<<" PASS\n";
    }
 }
 std::cout<<"checks="<<checks<<" PASS\n";
}
