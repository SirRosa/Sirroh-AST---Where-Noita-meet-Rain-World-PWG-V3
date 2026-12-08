// CP131: actual grounded dependency plus negative receiver/codec cases.
// Query only. Original AST traces and exact landing descriptor, NOT gameplay/MP.
#include "WorldField/Traversal/NativeTraversalField32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "WorldField/Traversal/NativeVaultDependency32.h"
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
    // Actual admitted native capsules start above the near floor.
    // Let the same coordinator/owner settle them, without new commands.
    if(variant==0)for(int i=0;i<60;++i){
        auto next=runtime.step(clock.nextNative(),events);
        CHECK(next.stepped&&runtime.healthy());const auto poll=runtime.pump();
        CHECK(poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady);
        CHECK(runtime.interactive());
    }
    CHECK(runtime.bundle()->bound==b);
    const FeatureCoverage coverage{{-600,-300},{600,650}};
    auto materials=[](const F::Material& m){return uint64_t(m.traversal);};
    for(int side:{-1,1}){
       const D::Key pawn=side>0?p1:p2;
       const uint64_t player=side>0?1:2;
       const double x=side>0?-210.:210.;
       const Vec2 center{x+side*50.,116.};
       const uint64_t profile=side>0?16430690573493050774ULL:9054610317095688263ULL;
       View v{{17,9,player,1},world.tick(),profile,b->id.content.job,true};
       CapsuleProfile capsule{profile,30,86,.01};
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
          namespace V11=F::traversal32::vault11;
          TW::Definition trusted;auto& a=trusted.action;
          a.id=22+uint64_t(side>0);a.asset=11;a.assetRevision=3182085087622785984ULL;a.revision=profile;a.profile=profile;
          a.length=double(float(106./60.));a.velocitySpace=RootVelocitySpace::World;a.modes.fill(DriveMode::Supported);
          a.supportRoles.fill(Role::Landing);a.limits.fill({600,80.*981.*3.,20,12});
          trusted.required.fill(V11::Roles);
          const auto ground=world.ground(pawn);const auto actual=hf.capsuleCenter;
          const auto native=world.pose(pawn);
          CHECK(ground.support.id&&ground.nz>=.9f&&std::abs(ground.point.z-30.)<.1&&std::hypot(native.v.x,native.v.z)<1.);
          CHECK(std::abs(actual.z-116.)<.05&&side*(actual.x-x)>=49.99&&side*(actual.x-x)<=75.01);
          const auto dep=V11::dependency(*hf.field,*front,actual,capsule,Travel,79.976185,trusted,1,v.tick+30,v.tick+270);
          CHECK(dep&&dep->targets[0]&&dep->targets[1]&&dep->targets[2]&&!dep->targets[3]);
          CHECK(V11::sameTarget(*dep->targets[2],*tail.descriptor));
          const auto bytes=TW::encode(*dep);CHECK(bytes&&bytes->size()<TW::MaxBytes);
          const auto decoded=TW::decode(*bytes);CHECK(decoded);
          // CP142: preserve exact observed float sample over the complete
          // canonical wire/geometry path; reject nearby unproven values.
          const auto observed=V11::dependency(*hf.field,*front,actual,capsule,Travel,79.976185,trusted,2,v.tick+30,v.tick+270,C::Vault11ObservedStart);
          CHECK(observed&&observed->initial&&observed->initial->position==C::Vault11ObservedStart);
          const auto observedBytes=TW::encode(*observed);CHECK(observedBytes);
          const auto observedDecoded=TW::decode(*observedBytes);CHECK(observedDecoded&&observedDecoded->initial->position==C::Vault11ObservedStart);
          CHECK(V11::verify(*observedDecoded,*closure,*hf.field,actual,capsule,Travel,79.976185,trusted));
          C::Roster observedRoster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
          TW::Dependencies observedDeps;
          CHECK(observedDeps.admit(*observedBytes,observedRoster,*closure,trusted)==TW::Admission::Accepted);
          auto notProven=*observedDecoded;notProven.initial->position=2./60.;
          CHECK(!TW::encode(notProven)&&!V11::verify(notProven,*closure,*hf.field,actual,capsule,Travel,79.976185,trusted));
          notProven=*observedDecoded;notProven.initial->position=std::nextafter(C::Vault11ObservedStart,1.);
          CHECK(!TW::encode(notProven)&&!V11::verify(notProven,*closure,*hf.field,actual,capsule,Travel,79.976185,trusted));

          const auto bound=V11::verify(*decoded,*closure,*hf.field,actual,capsule,Travel,79.976185,trusted);
          CHECK(bound&&bound->plan.valid()&&bound->plan.required==trusted.required);
          for(unsigned i=0;i<3;++i){
              const auto ref=hf.field->localRef(*dep->targets[i]);CHECK(ref);
              CHECK(D::sameRef(*ref,bound->plan.targets[i]));
          }
          C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
          TW::Dependencies deps;
          CHECK(deps.admit(*bytes,roster,*closure,trusted)==TW::Admission::Accepted);
          CHECK(deps.admit(*bytes,roster,*closure,trusted)==TW::Admission::Duplicate);
          CHECK(deps.size()==1);
          // Exercise the common receiver boundary, not just the scoped geometry helper.
          auto invalid=*decoded;invalid.initial.reset();
          CHECK(!TW::encode(invalid)&&!C::bindTerrainAction(invalid,a,trusted.required,trusted.grips,*closure));
          invalid=*decoded;invalid.initial->section=2;
          CHECK(!TW::encode(invalid));
          invalid=*decoded;invalid.initial->position=.066667;
          CHECK(!TW::encode(invalid)&&!C::bindTerrainAction(invalid,a,trusted.required,trusted.grips,*closure));
          invalid=*decoded;invalid.targets[2].reset();
          CHECK(!TW::encode(invalid));
          invalid=*decoded;std::swap(invalid.targets[0],invalid.targets[1]);
          CHECK(!TW::encode(invalid));
          invalid=*decoded;invalid.targets[2]=invalid.targets[0];
          CHECK(!TW::encode(invalid));
          invalid=*decoded;invalid.expires=invalid.start+179;
          CHECK(!TW::encode(invalid));
          invalid=*decoded;invalid.expires=invalid.start+301;
          CHECK(!TW::encode(invalid));
          auto wrongDef=a;wrongDef.supportRoles.fill(Role::Front);
          CHECK(!C::bindTerrainAction(*decoded,wrongDef,trusted.required,trusted.grips,*closure));
          wrongDef=a;wrongDef.limits[0].maxSpeedCmS=601.;
          CHECK(!C::bindTerrainAction(*decoded,wrongDef,trusted.required,trusted.grips,*closure));
          auto wrongMasks=trusted.required;wrongMasks[1]=bit(Role::Front);
          CHECK(!C::bindTerrainAction(*decoded,a,wrongMasks,trusted.grips,*closure));
          auto wrongGrips=trusted.grips;wrongGrips[1]=bit(Role::Front);
          CHECK(!C::bindTerrainAction(*decoded,a,trusted.required,wrongGrips,*closure));
          CHECK(deps.size()==1);
          auto altered=*decoded;altered.targets[2]=warped.descriptor;
          CHECK(TW::encode(altered)&&!V11::verify(altered,*closure,*hf.field,center,capsule,Travel,79.976185,trusted));
          altered=*decoded;std::swap(altered.targets[0],altered.targets[1]);
          CHECK(!V11::verify(altered,*closure,*hf.field,center,capsule,Travel,79.976185,trusted));
          altered=*decoded;altered.initial->position=.066667;
          CHECK(!V11::verify(altered,*closure,*hf.field,center,capsule,Travel,79.976185,trusted));
          altered=*decoded;altered.targets[2]->activation.content.job++;
          CHECK(!V11::verify(altered,*closure,*hf.field,center,capsule,Travel,79.976185,trusted));
          altered=*decoded;altered.assetRevision++;
          CHECK(!V11::verify(altered,*closure,*hf.field,center,capsule,Travel,79.976185,trusted));
          CHECK(!V11::verify(*decoded,*closure,*hf.field,{center.x,center.z+3.},capsule,Travel,79.976185,trusted));
          CHECK(V11::verify(*decoded,*closure,*hf.field,{center.x,center.z-.006866},capsule,Travel,79.976185,trusted));
          CHECK(!V11::verify(*decoded,*closure,*hf.field,center,capsule,Travel,80.976185,trusted));
          CHECK(!V11::dependency(*hf.field,*front,{x+side*100.,116.},capsule,Travel,79.976185,trusted,1,v.tick+30,v.tick+270));
          CHECK(!V11::dependency(*hf.field,*front,center,capsule,Travel,79.976185,trusted,1,v.tick+30,v.tick+60));
          std::cout<<"CP128 actual grounded triple profile="<<resolution<<" side="<<side<<" bytes="<<bytes->size()<<" center="<<actual.x<<","<<actual.z<<" support="<<ground.support.id<<" PASS\n";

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
