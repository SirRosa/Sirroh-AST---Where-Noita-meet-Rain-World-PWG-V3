// CP88: actual field closure and native static bindings, not montage/gameplay/MP.
// Independently exercises dependency wire v3 and exact predecessor on two
// physical resolutions. CP78 cutover test is not used.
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
       const auto t=std::find_if(tq.targets.begin(),tq.targets.end(),[&](const auto& k){return k.anchor.x==x&&k.anchor.z==340;});
       CHECK(s!=sq.targets.end()&&t!=tq.targets.end()&&!D::sameRef(s->ref,t->ref));
       CHECK(F::traversal32::hostFieldSupport(*hf.field,s->descriptor,runtime));
       CHECK(F::traversal32::hostFieldSupport(*hf.field,t->descriptor,runtime));
       CHECK(hf.field->geometry().interior({x-side,340.-86},hf.field->view())==Interior::Solid);
       const CapsuleProfile gap{6,35,88,.01};const Vec2 gapCenter{x+side*55.,340.-75.};
       CHECK(sweepCapsulePath(hf.field->view(),gap,{{gapCenter,0},{gapCenter,0}},hf.field->geometry(),1).evidence.status==Availability::Valid);
       bool witness=false;
       for(int i=-3;i<=3;++i){
          const double z=240.+90.+16.*i;
          auto hit=sweepGroundSphere(*hf.field,{cx-side*25.,z},{cx-side*85.,z},8.);
          CHECK(hit.status==Availability::Valid);
          if(hit.hit&&hit.time>0&&std::hypot(hit.impact.x-x,hit.impact.z-340.)<=8.)witness=true;
       }
       CHECK(witness);
       for(uint64_t asset:{36ULL,38ULL}){
          const uint64_t facing=side>0?1:0;
          ActionDefinition prior;prior.id=94*2+facing;prior.revision=11;prior.asset=94;prior.assetRevision=3;
          prior.profile=6;prior.length=3;prior.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
          prior.supportRoles.fill(Role::Front);prior.limits[0]=prior.limits[1]={600,235440,20,12};
          prior.gripOffsets[1]=s->hangCenter-Vec2{s->anchor.x,s->anchor.z};
          auto next=prior;next.id=asset*2+facing;next.revision=12;next.asset=asset;next.assetRevision=4;
          next.gripOffsets[1]=t->hangCenter-Vec2{t->anchor.x,t->anchor.z};
          const std::array<uint8_t,PhaseCount> a{1,1,0,0},g{0,1,0,0},n{9,1,0,0};
          const auto start=world.tick()+30,tick=start+60;
          C::TerrainActionDependency first{v.scope,17,start,start+300,prior.id,prior.revision,prior.asset,prior.assetRevision,prior.profile};
          first.targets[0]=s->descriptor;first.initial=C::TerrainStartClip{1,.2,1.};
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
          offer.targets[0]=t->descriptor;offer.targets[3]=s->descriptor;offer.initial=C::TerrainStartClip{1,.1,1.};
          auto encoded=TW::encode(offer);CHECK(encoded&&encoded->at(4)==TW::VersionWithHop);
          auto decoded=TW::decode(*encoded);CHECK(decoded&&decoded->predecessor==17&&decoded->asset==asset);
          auto wrong=offer;wrong.predecessor=0;CHECK(!TW::encode(wrong));
          wrong=offer;wrong.predecessor=18;auto wrongBytes=TW::encode(wrong);CHECK(wrongBytes);
          CHECK(deps.admit(*wrongBytes,roster,*closure,{next,n,g})==TW::Admission::Rejected);
          wrong=offer;wrong.targets[3]=t->descriptor;wrongBytes=TW::encode(wrong);CHECK(wrongBytes);
          CHECK(deps.admit(*wrongBytes,roster,*closure,{next,n,g})==TW::Admission::Rejected);
          TW::Dependencies missing;CHECK(missing.admit(*encoded,roster,*closure,{next,n,g})==TW::Admission::Rejected);
          // Independent indexes: impossible successor offers must be rejected
          // before ACK and must not consume the sequence or the entry budget.
          auto reject=[&](const char* label,C::TerrainActionDependency candidate,const TW::Definition& trusted,
                          C::TerrainActionDependency previous,const TW::Definition& oldTrusted){
              TW::Dependencies probe;
              const auto oldBytes=TW::encode(previous);const auto candidateBytes=TW::encode(candidate);
              CHECK(oldBytes&&candidateBytes);
              CHECK(probe.admit(*oldBytes,roster,*closure,oldTrusted)==TW::Admission::Accepted);
              const auto result=probe.admit(*candidateBytes,roster,*closure,trusted);
              if(result!=TW::Admission::Rejected)std::cerr<<"IMPOSSIBLE_ACK "<<label<<" admission="<<int(result)<<" size="<<probe.size()<<std::endl;
              CHECK(result==TW::Admission::Rejected);
              CHECK(probe.size()==1);
              return 0;
          };
          wrong=offer;wrong.targets[0]=s->descriptor;
          CHECK(reject("same-front",wrong,{next,n,g},first,{prior,a,g})==0);
          auto wrongDef=next;wrongDef.id^=1;
          wrong=offer;wrong.definition=wrongDef.id;
          CHECK(reject("opposite-facing",wrong,{wrongDef,n,g},first,{prior,a,g})==0);
          auto wrongPrevious=first;auto wrongPrior=prior;
          wrongPrior.asset=95;wrongPrior.id=95*2+facing;wrongPrevious.asset=95;wrongPrevious.definition=wrongPrior.id;
          CHECK(reject("free-source",offer,{next,n,g},wrongPrevious,{wrongPrior,a,g})==0);
          auto wrongMask=n;wrongMask[1]=9;
          CHECK(reject("source-required-after-attach",offer,{next,wrongMask,g},first,{prior,a,g})==0);
          wrongDef=next;wrongDef.modes[1]=DriveMode::Supported;
          CHECK(reject("no-terminal-grip",offer,{wrongDef,n,g},first,{prior,a,g})==0);
          wrongPrior=prior;wrongPrior.modes[1]=DriveMode::Supported;
          CHECK(reject("source-no-grip",offer,{next,n,g},first,{wrongPrior,a,g})==0);
          CHECK(deps.admit(*encoded,roster,*closure,{next,n,g})==TW::Admission::Accepted);
          CHECK(!deps.canonicalStart(closure->stamp(),m,tick));
          CHECK(!deps.canonicalHangUpStart(closure->stamp(),m,tick));
          CHECK(deps.canonicalHopStart(closure->stamp(),m,tick).has_value());
          CHECK(deps.canonicalSuccessorStart(closure->stamp(),m,tick).has_value());
          CHECK(!deps.canonicalHopStart(closure->stamp(),m,tick+1));
          auto bound=C::bindTerrainAction(offer,next,n,g,*closure);CHECK(bound);
          ActionState state;state.ticket={bound->plan,Phase::Approach,tick,0,true};state.definition=next;
          state.clip=old.clip;state.clip.action=19;state.clip.asset=asset;state.clip.assetRevision=4;
          state.clip.position=.1;state.clip.simTick=tick;
          CHECK(D::validActionState(state,pawn,tick));CHECK(D::continuesTraversal(old,state));
          auto hydrated=W::hydrateAction(closure->stamp(),m,tick,W::actionStamp(state),
             [&](const W::GeometryStamp& stamp,const D::topology::Member& member,uint64_t tt,const W::ActionStamp& as){return deps.resolve(stamp,member,tt,as);});
          CHECK(hydrated&&D::sameAction(*hydrated,state));
          // Real ClientDomain::receive/advance/alignExact on the canonical
          // two-profile lease. Two separate native replicas stand for the
          // speculative AP and the authority's alternative (ACK withheld).
          // This is a portable receipt test, not network transport.
          D::topology::Registry registry;
          registry.geometryRevision=b->id.content.geometryRevision;
          registry.originId=b->id.content.origin.revision;
          registry.transportProfile=closure->transportProfile();
          registry.bodies={p1,p2};
          for(const auto& item:roster){
              D::topology::Member member;
              member.player=item.player;member.generation=item.generation;member.capsule=item.capsule;
              member.last={item.capsule,0,0,false};registry.members.push_back(member);
          }
          // Native J1 geometry bindings from the existing runtime.
          registry.terrain=bundle->keys;
          auto initialSeed=D::topology::AuthorityReceipt::capture(clock,registry,player);CHECK(initialSeed);
          auto seed=*initialSeed;seed.frame=tick-1;
          for(auto& mm:seed.members)if(mm.player==player)mm.action=old;
          CHECK(D::topology::valid(seed));
          const auto oldSupport=F::traversal32::hostFieldSupport(*hf.field,s->descriptor,runtime);
          const auto newSupport=F::traversal32::hostFieldSupport(*hf.field,t->descriptor,runtime);
          CHECK(oldSupport&&newSupport);
          auto resolver=[&](const W::GeometryStamp& stamp,const D::topology::Member& member,uint64_t tt,const W::ActionStamp& as){return deps.resolve(stamp,member,tt,as);};
          const auto tp=closure->transportProfile();const auto profile=W::Profile::Legacy;const auto receipt=W::TraversalReceipt::Version1;
          C::InstalledField installed{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
          auto encode=[&](const D::topology::Seed& seedValue){return W::encode({closure->stamp(),seedValue,{}},profile,tp,receipt);};
          const auto baseline=encode(seed);CHECK(baseline);
          C::ClientDomain ap(player,{},profile,profile,tp,receipt,receipt,resolver);
          C::ClientDomain auth(player,{},profile,profile,tp,receipt,receipt,resolver);
          CHECK(ap.receive(*baseline,roster,installed)==C::Receive::Reseeded);
          CHECK(auth.receive(*baseline,roster,installed)==C::Receive::Reseeded);
          CHECK(ap.ready()&&auth.ready());
          auto in=[&](const ActionState& value,D::Key support,const Anchor& anchor){
              DriveCommand drive;drive.scope=value.ticket.plan.scope;drive.action=value.ticket.plan.sequence;drive.tick=value.ticket.lastTick;
              drive.receipt=b->id.content.job;drive.profile=value.ticket.plan.profile;
              drive.mode=value.definition.modes[unsigned(value.ticket.phase)];drive.supportRole=Role::Front;drive.support=value.ticket.plan.targets[0];
              drive.anchor=anchor;drive.gripOffset=value.definition.gripOffsets[unsigned(value.ticket.phase)];
              drive.limits=value.definition.limits[unsigned(value.ticket.phase)];
              drive.relativeVelocity=value.ticket.phase==Phase::Approach?Vec2{0,120}:Vec2{};
              D::AcceptedTraversalFrame f{value,D::NativeTraversalDrive{drive,support,{float(anchor.x),float(anchor.z)}}};
              CHECK(D::validAcceptedTraversal(f,pawn,value.ticket.lastTick));
              return D::Input{pawn,0,0,false,f};
          };
          auto heldNext=old;heldNext.ticket.lastTick=tick;heldNext.clip.simTick=tick;
          const auto* apOld=ap.gameplay(roster,installed);CHECK(apOld);
          const auto apMember=std::find_if(apOld->members.begin(),apOld->members.end(),[&](const auto& member){return member.player==player;});
          CHECK(apMember!=apOld->members.end()&&deps.canonicalSuccessorStart(closure->stamp(),*apMember,tick));
          CHECK(ap.advance(in(state,*newSupport,{x,340,0,1,0,0}),roster,installed));
          CHECK(auth.advance(in(heldNext,*oldSupport,{x,240,0,1,0,0}),roster,installed));
          auto spec=encode(*ap.receipt()),denied=encode(*auth.receipt());CHECK(spec&&denied&&*spec!=*denied);
          CHECK(!ap.confirmExact(*denied,roster,installed));
          CHECK(ap.receive(*denied,roster,installed)==C::Receive::Reseeded);
          CHECK(ap.ready()&&ap.receipt()->frame==tick);
          CHECK(encode(*ap.receipt())==denied);
          const auto corrected=std::find_if(ap.receipt()->members.begin(),ap.receipt()->members.end(),[&](const auto& member){return member.player==player;});
          CHECK(corrected!=ap.receipt()->members.end()&&corrected->action&&D::sameAction(*corrected->action,heldNext));
          CHECK(!deps.canonicalSuccessorStart(closure->stamp(),*corrected,tick+1));
          CHECK(!ap.alignExact(*spec,roster,installed));
          CHECK(!ap.restoreLocal(tick-1,closure->stamp(),roster,installed));
          CHECK(ap.receive(*spec,roster,installed)==C::Receive::Rejected); // conflicting same authoritative tick
          CHECK(ap.ready()&&encode(*ap.receipt())==denied);
          // Continue the retained grip from corrected data; no stale Hop can
          // reappear on a later frame, even though its dependency remains.
          auto continueOld=heldNext;continueOld.ticket.lastTick=tick+1;continueOld.clip.simTick=tick+1;
          CHECK(ap.advance(in(continueOld,*oldSupport,{x,240,0,1,0,0}),roster,installed));
          CHECK(ap.receipt()->frame==tick+1);
          CHECK(ap.restoreLocal(tick,closure->stamp(),roster,installed));
          CHECK(encode(*ap.receipt())==denied);
          // Actual accepted path also restores exact predicted receipt.
          C::ClientDomain accepted(player,{},profile,profile,tp,receipt,receipt,resolver);
          CHECK(accepted.receive(*baseline,roster,installed)==C::Receive::Reseeded);
          CHECK(accepted.advance(in(state,*newSupport,{x,340,0,1,0,0}),roster,installed));
          CHECK(accepted.confirmExact(*spec,roster,installed));
          CHECK(accepted.receive(*spec,roster,installed)==C::Receive::Duplicate);
          CHECK(!accepted.alignExact(*denied,roster,installed));
          std::cout<<"CP94 correction profile="<<resolution<<" facing="<<side<<" asset="<<asset<<" speculative_then_denied=1 retained=1 accepted_exact=1 PASS"<<std::endl;
          auto bad=state;bad.ticket.plan.predecessor=18;CHECK(!D::continuesTraversal(old,bad));
          auto stale=m;stale.action->suspended=true;CHECK(!deps.canonicalHopStart(closure->stamp(),stale,tick));
          stale.action.reset();CHECK(!deps.canonicalHopStart(closure->stamp(),stale,tick));
          std::cout<<"profile="<<resolution<<" facing="<<side<<" asset="<<asset<<" source="<<s->anchor.x<<","<<s->anchor.z<<" target="<<t->anchor.x<<","<<t->anchor.z<<" wire_bytes="<<encoded->size()<<" PASS\n";
       }
    }
 }
 std::cout<<"CP88 exact two-profile Hop dependency checks="<<checks<<" PASS\n";
}
