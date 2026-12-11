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
          if(wx>=left&&wx<right&&((wz>=30&&wz<240)||(wz>=250&&wz<370))){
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
       const double cx=x+side*52.321854;
       const Vec2 center{cx,240.-77.519867};
       View v{{17,9,player,1},world.tick(),6,b->id.content.job,true};
       CapsuleProfile capsule{6,30,86,.01};
       const auto hf=F::traversal32::hostField({b,F::traversal32::stampOf(b),world.tick()},runtime,pawn,v.scope,capsule,coverage,materials);
       CHECK(hf.field&&hf.field->lease()==b);
       LedgeProfile lp{{6,1,56,0,.99,{0,1}},capsule,52.321854,77.519867,side};
       auto sq=hf.field->ledges(lp,{x,240},center),tq=hf.field->ledges(lp,{x,330},center);
       CHECK(sq.status==LedgeStatus::Ready&&tq.status==LedgeStatus::Ready);
       const auto s=std::find_if(sq.targets.begin(),sq.targets.end(),[&](const auto& k){return k.anchor.x==x&&k.anchor.z==240;});
       const auto t=std::find_if(tq.targets.begin(),tq.targets.end(),[&](const auto& k){return k.anchor.x==x&&k.anchor.z==370;});
       CHECK(s!=sq.targets.end()&&t!=tq.targets.end()&&!D::sameRef(s->ref,t->ref));
       CHECK(F::traversal32::hostFieldSupport(*hf.field,s->descriptor,runtime));
       CHECK(F::traversal32::hostFieldSupport(*hf.field,t->descriptor,runtime));
       CHECK(d32::catchmotor::VerticalHopTarget32(*hf.field,s->descriptor,t->descriptor,capsule,side,center,0,false,true));
       CHECK(!d32::catchmotor::VerticalHopTarget32(*hf.field,s->descriptor,t->descriptor,capsule,side,center,0,false,false));
       CHECK(!d32::catchmotor::VerticalHopTarget32(*hf.field,s->descriptor,t->descriptor,capsule,side,center,0,true,true));
       const Vec2 highCenter{x+side*52.321854,370.-77.519867};
       CHECK(d32::catchmotor::VerticalHopTarget32(*hf.field,t->descriptor,s->descriptor,capsule,side,highCenter,0,true,true));
       CHECK(!d32::catchmotor::VerticalHopTarget32(*hf.field,t->descriptor,s->descriptor,capsule,side,highCenter,0,true,false));
       auto altered=t->descriptor;++altered.feature.halo[0].revision;
       CHECK(!d32::catchmotor::VerticalHopTarget32(*hf.field,s->descriptor,altered,capsule,side,center,0,false,true));
       for(uint64_t asset:{36ULL,40ULL}){
          const uint64_t facing=side>0?1:0;
          const auto& source=asset==40?*t:*s;
          const auto& target=asset==40?*s:*t;
          ActionDefinition prior;prior.id=94*2+facing;prior.revision=11;prior.asset=94;prior.assetRevision=3;
          prior.profile=6;prior.length=3;prior.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
          prior.supportRoles.fill(Role::Front);prior.limits[0]=prior.limits[1]={600,235440,20,12};
          prior.gripOffsets[1]=source.hangCenter-Vec2{source.anchor.x,source.anchor.z};
          auto next=prior;next.id=asset*2+facing;next.revision=12;next.asset=asset;next.assetRevision=4;
          next.gripOffsets[1]=target.hangCenter-Vec2{target.anchor.x,target.anchor.z};
          const std::array<uint8_t,PhaseCount> a{1,1,0,0},g{0,1,0,0},n{9,1,0,0};
          const auto start=world.tick()+30,tick=start+60;
          C::TerrainActionDependency first{v.scope,17,start,start+300,prior.id,prior.revision,prior.asset,prior.assetRevision,prior.profile};
          first.targets[0]=source.descriptor;first.initial=C::TerrainStartClip{1,.2,1.};
          auto bytes=TW::encode(first);CHECK(bytes&&bytes->at(4)==TW::VersionWithStart);
          TW::Dependencies deps;
          CHECK(deps.admit(*bytes,roster,*closure,{prior,a,g})==TW::Admission::Accepted);
          const auto oldBound=C::bindTerrainAction(first,prior,a,g,*closure);CHECK(oldBound);
          ActionState old;old.ticket={oldBound->plan,Phase::Attached,tick-1,1,true};old.definition=prior;
          old.clip.scope=v.scope;old.clip.action=17;old.clip.asset=94;old.clip.assetRevision=3;
          old.clip.section=1;old.clip.simTick=tick-1;old.clip.position=3;old.clip.length=3;old.clip.rate=1;old.clip.phase=ClipPhase::Playing;
          CHECK(D::validActionState(old,pawn,tick-1));
          D::topology::Member m;m.player=player;m.generation=1;m.capsule=pawn;m.action=old;
          auto offer=first;offer.sequence=19;offer.predecessor=17;offer.start=tick;offer.expires=tick+300;
          offer.definition=next.id;offer.definitionRevision=next.revision;offer.asset=asset;offer.assetRevision=next.assetRevision;
          offer.targets[0]=target.descriptor;offer.targets[3]=source.descriptor;offer.initial=C::TerrainStartClip{1,.1,1.};
          auto preview=offer;preview.sequence=18;preview.start=tick;preview.expires=tick+120;
          const auto pv=TW::encodeReachPreview(preview);CHECK(pv&&pv->size()<TW::MaxBytes);
          CHECK(!TW::decode(*pv)&&!TW::decodeReachCancel(*pv));
          const auto dp=TW::decodeReachPreview(*pv);CHECK(dp&&dp->sequence==18&&dp->predecessor==17);
          const auto before=deps.size();
          CHECK(deps.validateReachPreview(*dp,roster,*closure,{next,n,g}));
          CHECK(deps.size()==before&&!deps.canonicalHopStart(closure->stamp(),m,tick));
          CHECK(deps.admit(*pv,roster,*closure,{next,n,g})==TW::Admission::Rejected);
          auto invalid=preview;invalid.predecessor=16;
          CHECK(!deps.validateReachPreview(invalid,roster,*closure,{next,n,g}));
          invalid=preview;invalid.targets[3]=target.descriptor;
          CHECK(!deps.validateReachPreview(invalid,roster,*closure,{next,n,g}));
          invalid=preview;invalid.expires=first.expires+1;
          CHECK(!deps.validateReachPreview(invalid,roster,*closure,{next,n,g}));
          const auto cancel=TW::encodeReachCancel({preview.scope,preview.sequence});CHECK(cancel&&cancel->size()==TW::ReachCancelBytes);
          const auto dc=TW::decodeReachCancel(*cancel);
          CHECK(dc&&dc->scope==preview.scope&&dc->sequence==preview.sequence);
          CHECK(!TW::decode(*cancel)&&!TW::decodeReachPreview(*cancel));
          CHECK(deps.admit(*cancel,roster,*closure,{next,n,g})==TW::Admission::Rejected);
          CHECK(!TW::encodeReachCancel({preview.scope,0}));
          auto badCancel=*cancel;badCancel.push_back(0);CHECK(!TW::decodeReachCancel(badCancel));
          CHECK(deps.size()==before);
          auto encoded=TW::encode(offer);CHECK(encoded&&encoded->at(4)==TW::VersionWithHop);
          auto decoded=TW::decode(*encoded);CHECK(decoded&&decoded->predecessor==17&&decoded->asset==asset);
          auto wrong=offer;wrong.predecessor=0;CHECK(!TW::encode(wrong));
          wrong=offer;wrong.predecessor=18;auto wrongBytes=TW::encode(wrong);CHECK(wrongBytes);
          CHECK(deps.admit(*wrongBytes,roster,*closure,{next,n,g})==TW::Admission::Rejected);
          wrong=offer;wrong.targets[3]=target.descriptor;wrongBytes=TW::encode(wrong);CHECK(wrongBytes);
          CHECK(deps.admit(*wrongBytes,roster,*closure,{next,n,g})==TW::Admission::Rejected);
          TW::Dependencies missing;CHECK(missing.admit(*encoded,roster,*closure,{next,n,g})==TW::Admission::Rejected);
          CHECK(deps.admit(*encoded,roster,*closure,{next,n,g})==TW::Admission::Accepted);
          CHECK(!deps.canonicalStart(closure->stamp(),m,tick));
          CHECK(!deps.canonicalHangUpStart(closure->stamp(),m,tick));
          CHECK(deps.canonicalHopStart(closure->stamp(),m,tick).has_value());
          CHECK(deps.canonicalSuccessorStart(closure->stamp(),m,tick).has_value());
          CHECK(!deps.canonicalHopStart(closure->stamp(),m,tick+1));
          // Admitted successor 19 may fail its actual ACK/start; the
          // retained source 17 can still request a fresh read-only preview.
          auto retry=preview;retry.sequence=20;retry.start=tick+1;retry.expires=tick+121;
          const auto retryBytes=TW::encodeReachPreview(retry);CHECK(retryBytes);
          CHECK(deps.validateReachPreview(retry,roster,*closure,{next,n,g}));
          CHECK(!deps.validateReachPreview(preview,roster,*closure,{next,n,g}));
          auto premature=retry;premature.start=tick-1;CHECK(!deps.validateReachPreview(premature,roster,*closure,{next,n,g}));
          auto wrongSource=retry;wrongSource.predecessor=16;CHECK(!deps.validateReachPreview(wrongSource,roster,*closure,{next,n,g}));
          CHECK(deps.size()==before+1&&!deps.canonicalSuccessorStart(closure->stamp(),m,tick+1));
          CHECK(deps.admit(*retryBytes,roster,*closure,{next,n,g})==TW::Admission::Rejected);
          auto bound=C::bindTerrainAction(offer,next,n,g,*closure);CHECK(bound);
          ActionState state;state.ticket={bound->plan,Phase::Approach,tick,0,true};state.definition=next;
          state.clip=old.clip;state.clip.action=19;state.clip.asset=asset;state.clip.assetRevision=4;
          state.clip.position=.1;state.clip.simTick=tick;
          CHECK(D::validActionState(state,pawn,tick));CHECK(D::continuesTraversal(old,state));
          auto hydrated=W::hydrateAction(closure->stamp(),m,tick,W::actionStamp(state),
             [&](const W::GeometryStamp& stamp,const D::topology::Member& member,uint64_t tt,const W::ActionStamp& as){return deps.resolve(stamp,member,tt,as);});
          CHECK(hydrated&&D::sameAction(*hydrated,state));
          auto bad=state;bad.ticket.plan.predecessor=18;CHECK(!D::continuesTraversal(old,bad));
          auto stale=m;stale.action->suspended=true;CHECK(!deps.canonicalHopStart(closure->stamp(),stale,tick));
          stale.action.reset();CHECK(!deps.canonicalHopStart(closure->stamp(),stale,tick));
          std::cout<<"profile="<<resolution<<" facing="<<side<<" asset="<<asset<<" source="<<source.anchor.x<<","<<source.anchor.z<<" target="<<target.anchor.x<<","<<target.anchor.z<<" wire_bytes="<<encoded->size()<<" PASS\n";
       }
    }
 }
 std::cout<<"Far Hop geometry + preview + cancellation two-profile checks="<<checks<<" PASS\n";
}