// GP050 J2 exact CP37 portable integration; no UE login/native join claim.
// Actual J1/Box2D/F5 canonical record/receipt bytes, real J3 framing/window,
// synthetic opaque native receipt and barrier callback; no native join proof.
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "Physics2D/GP020Terrain/J3GP050JoinTransport32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/GP050RemovalRaster.h"
#pragma warning(push)
#pragma warning(disable:4244)
#include "WorldField/Visual/ShowcaseField.h"
#pragma warning(pop)
#include <iostream>
#include <cstdlib>
namespace F=pwg::field;namespace A=F::a2;namespace W=A::j3wire;
namespace J=pwg::j1;namespace D=d32;namespace T=D::terrain::j3;
namespace G=pwg::gp050;namespace C=G::catchup;namespace Q=A::f5;namespace X=T::gp050join;
using namespace std::chrono;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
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
static void profile(uint16_t side){
 W::Identity id;id.config.world=17;id.config.generatorVersion=1;id.config.generatorHash=F::visual::ShowcaseGeneratorHash;id.config.seed=847;
 id.fieldEpoch=1;id.domainEpoch=1;id.origin={{0,0},1,2};
 id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},
     {42,2,1,1000,10,1,0,true},{123,3,1,1500,15,2,0,true}});
 auto active=A::scaledfixture::SelectFixture(id.config,side);CHECK(active);id.active=*active;
 id.generalizedMaterials=true;CHECK(id.valid());
 const auto mm=uint16_t(id.config.cellCmNumerator*10);
 const uint16_t floor=uint16_t(200/mm);
 auto chunks=F::visual::showcase::chunks(id.config,*id.registry,1,id.active,floor,uint16_t(100/mm),uint16_t(1200/mm));
 CHECK(chunks.size()==id.active.resident().size());
 auto k=F::Key{-1,0};auto ch=chunks.at(k);auto cells=ch->copyCells();
 cells[size_t(floor)*side+side-1]=123;
 chunks[k]=F::Chunk::create(ch->stamp(),side,std::move(cells),*id.registry);
 auto owner=A::J1FieldOwner::create(id.config,id.registry,std::move(chunks),1,
 [](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,id.active);
 CHECK(owner);auto anchor=owner->diagnosticRoot();
 D::World world(1);D::Key p1{1,1},p2{1,2};
 CHECK(world.capsule(p1,{-650,126},30,86,80)&&world.capsule(p2,{-450,126},30,86,80));
 CHECK(world.setPawn(p1)&&world.setPawn(p2));
 D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,1);
 auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
 D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),anchor,
   [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},
   A::scaledfixture::FixtureLimits(id.active),id.active);
 auto until=steady_clock::now()+seconds(60);
 auto pump=[&](){auto s=runtime.pump();CHECK(runtime.healthy()&&(s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady));};
 auto tick=[&](){CHECK(steady_clock::now()<until);pump();
   if(runtime.initialStepReady()){std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());}
   std::this_thread::sleep_for(milliseconds(2));};
 CHECK(runtime.begin(1,1,id.origin));
 while(!runtime.initialReady()){CHECK(steady_clock::now()<until);pump();std::this_thread::sleep_for(milliseconds(1));}
 CHECK(runtime.attach(clock));while(!runtime.interactive())tick();
 const auto t=X::Clock::time_point{}+seconds(1000);
 X::Pin pin{{G::ExactIdentity("J2-session"),1,1,3,9},{1,{1,41},18},17,41,7,10};
 CHECK(pin.matches(id)&&pin.scope.generation!=pin.pawnGeneration);
 C::Capture capture(id,{16*1024*1024,4*1024*1024,7});
 Q::Receipt head{};head.ledger=Q::emptyLedger(id);
 auto receipt=[&](const J::BoundLease& b,const std::optional<Q::RequestMetadata>& meta){
    auto old=head;
    auto record=Q::encode(b,id,meta,head.record);CHECK(record);
    auto decoded=Q::decode(*record,id,b->source->base,head.record);CHECK(decoded&&decoded->bound->id==b->id);
    auto next=Q::accumulate(head.ledger,b->source->sink,id);CHECK(next);
    head={b->id.content.nextTx,W::hash(*record),W::rootHash(*b->finalRoot),*next};
    CHECK(decoded->recordHash==head.record);
    auto marker=Q::encodeWitnessV2(head,*id.registry);CHECK(marker&&Q::decodeWitnessV2(*marker,*id.registry)==head);
    CHECK(head.tx==old.tx+1);
 };
 std::shared_ptr<const Q::Bytes> initial;
 {
   auto b=runtime.bundle()->bound;receipt(b,{});
   auto a=runtime.accounting();CHECK(a);
   CHECK(capture.capture(pin.scope,b,head,*a)==C::Result::Accepted);
   auto bytes=C::Codec::encode(b,W::Kind::Snapshot,id.active,true);CHECK(bytes);
   initial=std::make_shared<const Q::Bytes>(std::move(*bytes));
   CHECK(capture.snapshot(pin.scope,initial)==C::Result::Accepted);
 }
 const auto baseReceipt=head;const auto baseContent=capture.base()->id;
 X::Sender sender(pin,id,capture,t);X::Receiver client(pin,id,baseReceipt,t);
 auto wrong=pin;wrong.connection.incarnation++;auto stale=pin;stale.scope.generation--;
 auto early=X::Ready{pin,head,baseContent,pin.firstWireSerial};
 CHECK(sender.acceptReady(early,head,t)==X::Result::Rejected);
 CHECK(!client.ready(pin)&&!client.prepared(pin)&&!sender.abort(wrong)&&!client.abort(stale));
 unsigned nativeCalls=0;bool nativeOK=true;
 const Q::Bytes native{0x4e,0x50,0x39,1,2,3,4}; // synthetic opaque activation fixture
 auto verifyNative=[&](const X::Barrier& b,const J::Root& root,std::span<const uint8_t> bytes){
    ++nativeCalls;return nativeOK&&Q::equal(bytes,native)&&W::rootHash(*root)==b.ready.head.root;
 };
 size_t peak=0;uint64_t retiredSerial=0;T::PartHeader retired{};Q::Bytes retiredBytes;
 auto deliver=[&](X::Receiver& to, bool activation=false){
   auto v=sender.peek(pin,t);CHECK(v);const auto serial=v->header.id.serial;
   auto f=v->header;f.id.serial++;CHECK(to.part(pin,f,v->bytes,verifyNative,t)==X::Result::Rejected);
   CHECK(to.part(wrong,v->header,v->bytes,verifyNative,t)==X::Result::Stale);
   CHECK(to.part(stale,v->header,v->bytes,verifyNative,t)==X::Result::Stale);
   CHECK(!sender.sent(wrong,v->header,t));
   if(retiredSerial)CHECK(to.part(pin,retired,retiredBytes,verifyNative,t)==X::Result::Stale);
   size_t parts=0;
   while(auto part=sender.peek(pin,t)){
     const auto h=part->header;Q::Bytes bytes(part->bytes.begin(),part->bytes.end());
     CHECK(sender.sent(pin,h,t));peak=std::max(peak,sender.wireCapacity()+to.wireCapacity());
     auto r=to.part(pin,h,bytes,verifyNative,t);
     CHECK(r==(h.index+1==h.count?X::Result::Accepted:X::Result::Pending));
     if(r==X::Result::Pending)CHECK(to.part(pin,h,bytes,verifyNative,t)==X::Result::Duplicate);
     CHECK(sender.ack(wrong,h.id.serial,h.index,t)==T::AckProgress::Ignored);
     CHECK(sender.ack(pin,h.id.serial,h.index,t)==(h.index+1==h.count?T::AckProgress::Complete:T::AckProgress::Progress));
     ++parts;
     if(h.index==0){retired=h;retiredBytes=std::move(bytes);retiredSerial=serial;}
   }
   CHECK(parts&&sender.wireCapacity()==0);
   CHECK(!to.prepared(pin)==!activation);
 };
 CHECK(sender.pumpContent(pin,t)==X::Result::Accepted);deliver(client);
 auto baseReady=client.ready(pin);CHECK(baseReady&&baseReady->head==baseReceipt&&baseReady->content==baseContent);
 CHECK(sender.acceptReady(*baseReady,head,t)==X::Result::Accepted);
 CHECK(sender.acceptReady(*baseReady,head,t)==X::Result::Duplicate);
 CHECK(nativeCalls==0&&!sender.ownerCommitted()&&!client.prepared(pin));
 // Host continues simulation and commits tail while remote is quarantined.
 for(size_t n=0;n<2;++n){
   auto base=runtime.bundle()->bound->finalRoot;
   G::ValidatedIntent intent;intent.key={40,"host-conn",7,n+1,"J2-session",1};
   intent.world=17;intent.fieldEpoch=1;intent.baseTx=base->transaction();intent.acceptedTick=clock.tick();
   intent.target.cell={{0,0},uint16_t(n*(600/mm)),floor};
   intent.target.offsetXmm=n?uint16_t(mm/2):0;intent.target.offsetZmm=uint16_t(mm/2);
   auto prep=G::prepareRemovalRequest(intent,base,id.active,n+1);
   CHECK(prep.code==G::RasterCode::Ready&&prep.request);
   CHECK(runtime.submit(*prep.request).code==J::Code::Pending);
   while(!runtime.interactive()||!runtime.bundle()||runtime.bundle()->bound->id.content.request!=prep.request->key)tick();
   auto b=runtime.bundle()->bound;
   Q::RequestMetadata meta;meta.key=G::keyOf(intent.key);meta.request=b->id.content.request;
   meta.acceptedTick=intent.acceptedTick;meta.cost=0;meta.payload=G::canonicalPayload(intent);
   receipt(b,meta);
   auto delta=C::Codec::encode(b,W::Kind::Delta,id.active,true);CHECK(delta);
   CHECK(capture.observe(pin.scope,b,head,std::make_shared<const Q::Bytes>(std::move(*delta)))==C::Result::Accepted);
   CHECK(sender.acceptReady(*baseReady,head,t)==X::Result::Rejected);
   CHECK(sender.pumpContent(pin,t)==X::Result::Accepted);deliver(client);
   CHECK(client.ready(pin)->head==head&&!client.prepared(pin));
 }
 CHECK(capture.tail().size()==2&&head.tx==3&&nativeCalls==0);
 auto ready=client.ready(pin);CHECK(ready&&ready->head==head);
 auto badReady=*ready;badReady.head.root[0]^=1;
 CHECK(sender.acceptReady(badReady,head,t)==X::Result::Rejected);
 CHECK(sender.acceptReady(*ready,head,t)==X::Result::Accepted);
 CHECK(!sender.ownerCommitted()&&sender.state()==X::State::ReadyForBarrier);
 X::Barrier barrier{*ready,clock.tick(),19,clock.nextNative()-1,T::payloadHash(native)};
 auto badBarrier=barrier;badBarrier.ready.head.root[0]^=1;
 CHECK(!sender.prepareBarrier(badBarrier,native,head,t)&&!client.expectBarrier(badBarrier,t));
 CHECK(!client.prepared(pin)&&!sender.ownerCommitted());
 // This fixture observes actual already-active pair topology; only this
 // test call stands for MAIN's future common membership barrier.
 CHECK(sender.prepareBarrier(barrier,native,head,t)&&sender.barrierPrepared(pin,barrier,head,t));
 CHECK(!sender.peek(pin,t)&&!sender.ownerCommitted());
 CHECK(sender.ownerPublished(pin,&barrier,head,t)==X::Result::Accepted&&sender.ownerCommitted());
 CHECK(client.expectBarrier(barrier,t));CHECK(!client.prepared(pin)&&!client.ready(pin));
 CHECK(!sender.finish(barrier,t));deliver(client,true);
 auto prepared=client.prepared(pin);CHECK(prepared&&prepared->barrier==barrier&&prepared->lastWireSerial==13);
 CHECK(nativeCalls==1&&W::rootHash(*prepared->root)==head.root&&prepared->native.size()==native.size());
 CHECK(!client.prepared(wrong)&&!sender.finish(badBarrier,t)&&!client.finish(badBarrier,t));
 CHECK(capture.open());CHECK(client.finish(barrier,t)&&sender.finish(barrier,t));
 CHECK(!capture.open()&&!capture.retainedMinTx()&&!capture.chargedBytes()&&client.wireCapacity()==0);
 CHECK(sender.state()==X::State::Finished&&client.state()==X::State::Finished&&!client.prepared(pin));
 // Missing checkpoint, malformed/unknown framing, wrong base witness.
 auto encoded=X::encode(pin,id,pin.firstWireSerial,X::Kind::Checkpoint,nullptr,baseReceipt,baseContent,*initial);CHECK(encoded);
 auto feed=[&](X::Receiver& receiver,const Q::Bytes& data,const X::Pin& p,uint64_t serial,uint64_t tx){
   X::Result result=X::Result::Pending;
   CHECK(T::emitField(p.id(serial-p.firstWireSerial,tx),data,[&](auto h,auto bytes){result=receiver.part(p,h,bytes,verifyNative,t);return true;},X::Profile));
   return result;
 };
 X::Receiver missing(pin,id,baseReceipt,t);
 auto txWrong=pin.id(1,2);
 CHECK(!missing.ready(pin)&&!missing.prepared(pin));
 CHECK(T::emitField(txWrong,*encoded,[&](auto h,auto bytes){CHECK(missing.part(pin,h,bytes,verifyNative,t)==X::Result::Rejected);return true;},X::Profile));
 CHECK(missing.poll(pin,t+seconds(31))==false&&missing.state()==X::State::Aborted);
 auto malformed=*encoded;malformed[4]++;
 X::Receiver malformedRx(pin,id,baseReceipt,t);
 CHECK(feed(malformedRx,malformed,pin,pin.firstWireSerial,baseReceipt.tx)==X::Result::Abort);
 CHECK(!malformedRx.ready(pin)&&malformedRx.wireCapacity()==0);
 auto wrongBase=baseReceipt;wrongBase.record[0]^=1;
 X::Receiver wrongRx(pin,id,wrongBase,t);
 CHECK(feed(wrongRx,*encoded,pin,pin.firstWireSerial,baseReceipt.tx)==X::Result::Abort);
 CHECK(!wrongRx.prepared(pin)&&wrongRx.wireCapacity()==0);
 // Same current transfer conflicts abort, old reservation cannot cancel new.
 auto nextPin=pin;nextPin.scope.generation++;nextPin.scope.serial++;nextPin.firstWireSerial=14;
 X::Receiver fresh(nextPin,id,baseReceipt,t);
 CHECK(!fresh.abort(pin)&&!fresh.poll(pin,t)&&fresh.state()==X::State::Transferring);
 auto freshBytes=X::encode(nextPin,id,14,X::Kind::Checkpoint,nullptr,baseReceipt,baseContent,*initial);CHECK(freshBytes);
 CHECK(feed(fresh,*freshBytes,nextPin,14,1)==X::Result::Accepted);
 CHECK(!fresh.abort(pin)&&fresh.ready(nextPin));CHECK(fresh.abort(nextPin)&&!fresh.ready(nextPin)&&fresh.wireCapacity()==0);
 std::cout<<"J2 profile="<<side<<" checkpoint=1 tail=2 head=3 activation_serial=13 peak_sender_receiver_wire="<<peak<<" PASS\n";
}
int main(){profile(128);profile(256);std::cout<<"PASS checks="<<checks<<"\n";}
