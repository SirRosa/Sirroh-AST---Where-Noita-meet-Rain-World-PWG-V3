// CP143: canonical field projection and byte-local NP11 successor receipt.
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/J3FieldWireA.h"
#include "Physics2D/GP020Terrain/J3NPCompact32.h"
#include "Physics2D/GP020Terrain/J3CutoverReceipt32.h"
#include "WorldField/GP050/StepCourse.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include <iostream>
#include <thread>
#include <cstdlib>
namespace F=pwg::field; namespace A=F::a2; namespace J=pwg::j1;
namespace D=d32; namespace W=D::wire; namespace C=D::terrain::j3;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using R=A::J1RenderOwner;uint64_t count=0;
 J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
 R::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<::Batch>()};}
 J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
 J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return J::Code::Ok;}
 J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
 J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
 J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
int run(uint16_t side){
 using namespace std::chrono;
 F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=0x4a314632;cfg.seed=847;
 auto selected=A::scaledfixture::SelectFixture(cfg,side);CHECK(selected);const auto active=*selected;const auto scale=10/cfg.cellCmNumerator;
 auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(reg);
 auto chunks=A::j1prep::fixture(cfg,*reg,1,2*scale,scale,7,42,active);CHECK(pwg::gp050::stepcourse::Prepare(cfg,*reg,chunks));CHECK(pwg::gp050::stepcourse::PrepareMutationLanding(cfg,*reg,chunks));
 auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,active);CHECK(owner);
 auto anchor=owner->diagnosticRoot();
 D::World world(1,4,16*1024*1024,121,true);D::Key p1{1,1},p2{1,2};
 CHECK(world.capsule(p1,{-550,126},30,86,80)&&world.capsule(p2,{-45,126},30,86,80));CHECK(world.setPawn(p1)&&world.setPawn(p2));
 D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,1);
 auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),active);
 D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),anchor,[&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),active);},A::scaledfixture::FixtureLimits(active),active);
 auto until=steady_clock::now()+seconds(30);
 auto pump=[&](){CHECK(steady_clock::now()<until);auto s=runtime.pump();if(!runtime.healthy()||(s!=J::Code::Ok&&s!=J::Code::Pending&&s!=J::Code::NotReady))std::cerr<<"pump failure code="<<int(s)<<" tick="<<clock.tick()<<" side="<<side<<std::endl;CHECK(runtime.healthy()&&(s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady));};
 CHECK(runtime.begin(1,1,{{0,0},1,2}));while(!runtime.initialReady()){pump();std::this_thread::sleep_for(milliseconds(1));}
 CHECK(runtime.attach(clock));std::vector<D::Event> events;
 while(!runtime.interactive()){pump();if(runtime.initialStepReady()){auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());}std::this_thread::sleep_for(milliseconds(1));}
 auto b=runtime.bundle()->bound;auto closure=C::GeometryClosure::deriveVerified(b,active);CHECK(closure);
 const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
 constexpr auto mode=W::TraversalReceipt::Version3Steps;
 constexpr auto tp=W::transport::Profile::Scaled;
 C::traversalwire::Dependencies index(mode);
 auto resolver=[&](const W::GeometryStamp& stamp,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action){return index.resolve(stamp,m,tick,action);};
 C::ClientDomain ap(1,{},W::Profile::Legacy,W::Profile::Legacy,tp,mode,mode,resolver);
 C::InstalledField installed{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
 // Capture an active native remote stance, then remove the exact supporting
 // canonical cell through the ordinary JointRuntime field owner.
 std::optional<W::Packet> oldRemote;std::optional<C::ClientDomain::RemoteStepVisual> oldView;
 auto step=[&](float v){
    CHECK(clock.submit(clock.nextNative(),{p1,-v,0,v!=0})==D::SubmitResult::Accepted);
    CHECK(clock.submit(clock.nextNative(),{p2,v,0,v!=0})==D::SubmitResult::Accepted);
    auto result=runtime.step(clock.nextNative(),events);CHECK(result.stepped&&runtime.healthy());return result;
 };
 auto capture=[&](uint64_t player){
    D::topology::Registry ledger;ledger.bodies={p1,p2};ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed())ledger.members.push_back({u.input.pawn==p1?1u:2u,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    auto p=runtime.capture(ledger,player,mode);CHECK(p&&p->steps);return *p;
 };
 for(int i=0;i<60;++i)step(0);
 auto old=capture(1);auto oldBytes=W::encode(old,W::Profile::Legacy,tp,mode);CHECK(oldBytes);
 CHECK(ap.receive(*oldBytes,roster,installed)==C::Receive::Reseeded);
 CHECK(ap.alignExact(*oldBytes,roster,installed));
 CHECK(std::abs(world.pose(p2).p.z-116.)<2.);
 J::Request req;req.key=b->id.content.request;req.key.id=1;req.authorityPlayer=2;
 req.intentTick=clock.tick();req.baseTransaction=1;
 // The native removal ledger requires chunk, then row, then column order.
 for(int owner=-1;owner<=0;++owner)for(int z=20;z<30;z+=cfg.cellCmNumerator)for(int x=owner*120;x<(owner+1)*120;x+=cfg.cellCmNumerator){
    auto a=A::addressFromLocalCm(cfg,b->id.content.origin,x+.1f,z+.1f);CHECK(a);
    auto ch=b->finalRoot->chunks().at(a->chunk);auto m=ch->at(a->x,a->z);CHECK(m);
    req.cells.push_back({*a,ch->stamp(),m});
 }
 CHECK(runtime.submit(req).code==J::Code::Pending);
 until=steady_clock::now()+seconds(30);
 D::terrain::JointStep update;
 do{pump();update=step(0);std::this_thread::sleep_for(milliseconds(1));}while(!update.committed);
 while(!runtime.interactive()){pump();if(!runtime.interactive())step(0);}
 const auto final=runtime.bundle()->bound;CHECK(final->id.content.nextTx==2);
 namespace Compact=C::npcompact;
 using Codec=A::J3FieldCodec;using Kind=A::j3wire::Kind;using Status=A::j3wire::Status;
 const A::j3wire::Identity identity{cfg,reg,final->id.content.request.fieldEpoch,final->id.content.request.domainEpoch,final->id.content.origin,active};
 auto canonical=Codec::encode(final,Kind::Delta,active);CHECK(canonical);
 auto projection=Codec::projectDelta(*canonical,active);CHECK(projection);
 auto packed=Compact::packTransfer(*projection,Compact::ProjectedFieldMagic,8,Compact::LocalCap);CHECK(packed);
 auto unpack=Compact::unpackTransfer(*packed,Compact::ProjectedFieldMagic,8,Compact::LocalCap);CHECK(unpack&&*unpack==*projection);
 auto decoded=Codec::decode(*unpack,identity,b->finalRoot,false,true);CHECK(decoded.status==Status::Ok&&decoded.value);
 CHECK(decoded.value->packetHash()==A::j3wire::hash(*canonical));
 CHECK(Codec::encode(decoded.value->bound(),Kind::Delta,active)==canonical);
 CHECK(A::j3wire::rootHash(*decoded.value->bound()->finalRoot)==A::j3wire::rootHash(*final->finalRoot));
 auto bad=*unpack;bad.back()^=1;CHECK(Codec::decode(bad,identity,b->finalRoot,false,true).status!=Status::Ok);
 CHECK(Codec::decode(*unpack,identity,final->finalRoot,false,true).status!=Status::Ok);
 CHECK(Codec::decode(*unpack,identity,b->finalRoot,true,true).status!=Status::Ok);
 auto packet=capture(1);auto bytes=W::encode(packet,W::Profile::Legacy,tp,mode);CHECK(bytes&&packet.steps);
 auto cut=Compact::packTransfer(*bytes,Compact::CutoverMagic,W::HeaderBytes,pwg::j3transport::cutover(tp));CHECK(cut);
 auto unc=Compact::unpackTransfer(*cut,Compact::CutoverMagic,W::HeaderBytes,pwg::j3transport::cutover(tp));CHECK(unc&&*unc==*bytes);
 auto rec=W::decode(*unc,W::Profile::Legacy,tp,mode,resolver);CHECK(rec&&rec->steps&&W::validStepSidecar(*rec));
 CHECK(!W::decode(*unc,W::Profile::Legacy,tp,W::TraversalReceipt::Version1,resolver));
 CHECK(Compact::transferScope(W::Profile::Legacy,tp,mode,2));
 CHECK(!Compact::transferScope(W::Profile::Legacy,tp,mode,1));
 CHECK(!Compact::transferScope(W::Profile::Attached,tp,mode,2));
 CHECK(!Compact::transferScope(W::Profile::Legacy,W::transport::Profile::Legacy,mode,2));
 CHECK(!Compact::transferScope(W::Profile::Legacy,tp,W::TraversalReceipt::Version1,2));
 CHECK(!Compact::ownerTransferScope(W::Profile::Legacy,tp,mode,2));
 CHECK(Compact::ownerTransferScope(W::Profile::Legacy,tp,W::TraversalReceipt::Version2Owners,2));
 // Actual transfer-local cutover admission, exact channel and canonical bytes.
 C::TransferId transfer{cfg.world,identity.fieldEpoch,identity.domainEpoch,1,1,2,2};
 CHECK(transfer.valid());
 C::PartHeader head{transfer,uint32_t(packed->size()),0,1,C::payloadHash(*packed),tp};
 C::CutoverReceipt admitted(transfer,{},W::Profile::Legacy,W::Profile::Legacy,tp,mode);
 CHECK(admitted.part(head,*cut,roster));
 C::FieldAssembler assembled(transfer,tp);
 CHECK(assembled.accept(head,*packed)==C::PartStatus::Complete);
 CHECK(assembled.take()==packed);
 auto alteredWire=*packed;alteredWire.back()^=1;
 C::FieldAssembler badAssembly(transfer,tp);
 CHECK(badAssembly.accept(head,alteredWire)==C::PartStatus::Conflict);
 auto retained=admitted.forTransfer(transfer);
 CHECK(retained.size()==bytes->size()&&std::equal(retained.begin(),retained.end(),bytes->begin()));
 C::CutoverReceipt oldMode(transfer,{},W::Profile::Legacy,W::Profile::Legacy,tp,W::TraversalReceipt::Version1);
 CHECK(!oldMode.part(head,*cut,roster));
 auto wrong=head;++wrong.id.pawnGeneration;
 CHECK(!admitted.part(wrong,*cut,roster));
 auto stale=head;stale.id.transaction=1;
 CHECK(!admitted.part(stale,*cut,roster));
 auto truncated=*cut;truncated.resize(8);
 CHECK(!admitted.part(head,truncated,roster));
 std::cout<<"CP143 COMPACT SUCCESSOR side="<<side<<" canonical_delta="<<canonical->size()<<" projected="<<projection->size()<<" packed="<<packed->size()<<" canonical_cutover="<<bytes->size()<<" packed_cutover="<<cut->size()<<" exact_roundtrip=1 production_scope=1 UE=NOT_RUN\n";

 return 0;
}
int main(){return run(128)||run(256);}