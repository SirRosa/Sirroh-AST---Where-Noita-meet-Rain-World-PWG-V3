// GP050 M2: actual J1 owner + domain runtime, actual J3 codec and framing.
// Portable renderer only; no UE or network-runtime claim.
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "Physics2D/GP020Terrain/J3TransferWindow32.h"
#include "Physics2D/GP020Terrain/J3GP050Subscription32.h"
#include "Physics2D/GP020Terrain/J3RepairPacking32.h"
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
namespace G=pwg::gp050;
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
 // Third material right next to seam, inside first disk.
 auto k=F::Key{-1,0};auto ch=chunks.at(k);auto cells=ch->copyCells();
 cells[size_t(floor)*side+side-1]=123;
 chunks[k]=F::Chunk::create(ch->stamp(),side,std::move(cells),*id.registry);
 auto owner=A::J1FieldOwner::create(id.config,id.registry,std::move(chunks),1,
 [](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,id.active);
 CHECK(owner);auto anchor=owner->diagnosticRoot();
 D::World world(1);D::Key p1{1,1},p2{1,2};
 CHECK(world.capsule(p1,{-440,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
 CHECK(world.setPawn(p1)&&world.setPawn(p2));
 D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,1);
 auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
 D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),anchor,
   [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},
   A::scaledfixture::FixtureLimits(id.active),id.active);
 using namespace std::chrono;
 auto until=steady_clock::now()+seconds(60);
 auto pump=[&](){auto s=runtime.pump();if(!runtime.healthy()||(s!=J::Code::Ok&&s!=J::Code::Pending&&s!=J::Code::NotReady))std::cerr<<"profile="<<side<<" pump="<<int(s)<<" tick="<<clock.tick()<<"\n";CHECK(runtime.healthy()&&(s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady));};
 auto tick=[&](){
   CHECK(steady_clock::now()<until);pump();
   if(runtime.initialStepReady()){std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());}
   std::this_thread::sleep_for(milliseconds(2));
 };
 CHECK(runtime.begin(1,1,id.origin));
 while(!runtime.initialReady()){CHECK(steady_clock::now()<until);pump();std::this_thread::sleep_for(milliseconds(1));}
 CHECK(runtime.attach(clock));while(!runtime.interactive())tick();
 std::array<J::ActivationId,5> hostIds;
 std::array<J::Digest,5> hostHashes;
 std::array<size_t,5> hostOwners{};
 std::array<std::vector<uint8_t>,5> packet;
 std::vector<uint8_t> repair;
 auto capture=[&](size_t n){
   auto host=runtime.bundle()->bound;
   hostIds[n]=host->id;hostHashes[n]=W::rootHash(*host->finalRoot);
   hostOwners[n]=host->source->owners.size();
   CHECK(host->finalRoot->transaction()==n+1);
   CHECK(hostOwners[n]==id.active.owners().size());
   auto p=A::J3FieldCodec::encode(host,n?W::Kind::Delta:W::Kind::Snapshot,id.active,true);
   CHECK(p);packet[n]=std::move(*p);
   if(n==3){auto s=A::J3FieldCodec::encode(host,W::Kind::Snapshot,id.active,true);CHECK(s);repair=std::move(*s);}
 };
 capture(0);
 for(size_t n=0;n<4;++n){
   auto base=runtime.bundle()->bound->finalRoot;
   G::ValidatedIntent intent;intent.key={1,"conn",1,n+1,"session",1};
   intent.world=17;intent.fieldEpoch=1;intent.baseTx=base->transaction();intent.acceptedTick=clock.tick();
   intent.target.cell={{0,0},uint16_t(n*(600/mm)),floor};
   intent.target.offsetXmm=n?uint16_t(mm/2):0;intent.target.offsetZmm=uint16_t(mm/2);
   auto prep=G::prepareRemovalRequest(intent,base,id.active,n+1);
   CHECK(prep.code==G::RasterCode::Ready&&prep.request);
   if(n==0){CHECK(prep.sink.size()==3);CHECK(prep.request->cells.front().address.chunk.x==-1);
     CHECK(prep.request->cells.back().address.chunk.x==0);}
   CHECK(runtime.submit(*prep.request).code==J::Code::Pending);
   while(!runtime.interactive()||!runtime.bundle()||runtime.bundle()->bound->id.content.request!=prep.request->key)tick();
   capture(n+1);std::cout<<"host profile="<<side<<" tx="<<hostIds[n+1].content.nextTx<<std::endl;
 }
 // Only wire bytes and digests retained; authority lease budget stays bounded.
 auto first=A::J3FieldCodec::decode(packet[0],id,{},true);CHECK(first.status==W::Status::Ok&&first.value);
 auto client=first.value->bound()->finalRoot;
 CHECK(W::rootHash(*client)==hostHashes[0]);
 const auto gap=A::J3FieldCodec::decode(packet[2],id,client,false);
 CHECK(gap.status==W::Status::NeedSnapshot&&!gap.value&&client->transaction()==1);
 for(size_t n=1;n<5;++n){
   auto old=client;
   auto dec=A::J3FieldCodec::decode(packet[n],id,client,false);
   CHECK(dec.status==W::Status::Ok&&dec.value&&dec.value->expectedLocal()==old);
   CHECK(dec.value->bound()->id==hostIds[n]);
   client=dec.value->bound()->finalRoot;
   CHECK(W::rootHash(*client)==hostHashes[n]);
   CHECK(dec.value->bound()->source->owners.size()==hostOwners[n]);
   CHECK(dec.value->bound()->id.content.digest==hostIds[n].content.digest);
   auto dup=A::J3FieldCodec::decode(packet[n],id,client,false);
   CHECK(dup.status==W::Status::Stale&&!dup.value);
   auto altered=packet[n];altered.back()^=1;
   CHECK(!A::J3FieldCodec::decode(altered,id,old,false).value);
   auto badBase=packet[n];
   W::Reader r{badBase};r.u(4);r.u(2);r.u(1);r.u(1);(void)W::activation(r);(void)r.digest();(void)r.u(8);
   CHECK(r.ok&&r.pos<badBase.size());badBase[r.pos]^=1;
   auto bad=A::J3FieldCodec::decode(badBase,id,old,false);
   CHECK(bad.status==W::Status::Conflict&&!bad.value);
   std::cout<<"M2 profile="<<side<<" tx="<<client->transaction()<<" canonical_bytes="<<packet[n].size()
       <<" owners="<<dec.value->bound()->source->owners.size()<<" equal_root_geometry=1\n";
 }
 // Skip Tx2/Tx3 entirely; snapshot carries actual base and successor.
 CHECK(!repair.empty());
 auto denied=A::J3FieldCodec::decode(repair,id,first.value->bound()->finalRoot,false);
 CHECK(denied.status==W::Status::NeedSnapshot&&!denied.value);
 auto resynced=A::J3FieldCodec::decode(repair,id,first.value->bound()->finalRoot,true);
 CHECK(resynced.status==W::Status::Ok&&resynced.value&&resynced.value->bound()->id==hostIds[3]);
 CHECK(W::rootHash(*resynced.value->bound()->finalRoot)==hostHashes[3]);
 // Real snapshot bytes through the existing bounded compression/framing path.
 auto packed=T::packRepairField(repair,true,T::transport::Profile::Scaled);CHECK(packed);
 // Actual J3 resubscription fence: initial install, interrupted delta,
 // new generation's full snapshot on the same pawn/field/domain.
 T::gp050::SubscriptionFence hostSub,clientSub;
 const auto& owners=id.active.owners();const auto& halo=id.active.resident();
 CHECK(hostSub.BeginSubscription(1,1,id.active,owners,halo)&&clientSub.BeginSubscription(1,1,id.active,owners,halo));
 auto env=[](uint64_t tx,const std::vector<uint8_t>& b){
     return T::gp050::TransferEnvelope{tx,uint32_t(b.size()),uint16_t((b.size()+T::PartMax-1)/T::PartMax),T::payloadHash(b)};
 };
 CHECK(hostSub.observeWire(1,env(1,packet[0]))&&clientSub.observeWire(1,env(1,packet[0])));
 CHECK(hostSub.installedWire(1,true)&&clientSub.installedWire(1,true));
 auto interrupted=env(2,packet[1]);
 CHECK(hostSub.observeWire(2,interrupted)&&clientSub.observeWire(2,interrupted));
 CHECK(hostSub.resubscribeWire(2,id.active)&&clientSub.resubscribeWire(2,id.active));
 CHECK(hostSub.generation()==2&&clientSub.generation()==2);
 CHECK(hostSub.observeWire(3,env(4,*packed))&&clientSub.observeWire(3,env(4,*packed)));
 CHECK(clientSub.inspectWire(2,interrupted)==T::gp050::SubscriptionAdmission::Stale);
 T::TransferId tag{17,1,1,2,1,3,4};
 T::FieldAssembler assembly(tag,T::transport::Profile::Scaled);
 std::vector<std::pair<T::PartHeader,std::vector<uint8_t>>> fragments;
 CHECK(T::emitField(tag,*packed,[&](auto h,auto b){fragments.emplace_back(h,std::vector<uint8_t>(b.begin(),b.end()));return true;},T::transport::Profile::Scaled));
 CHECK(!fragments.empty());
 auto accept=[&](size_t n){auto& [h,b]=fragments[n];return assembly.accept(h,b);};
 auto status=accept(0);
 if(fragments.size()>1){
    CHECK(status==T::PartStatus::Pending);
    CHECK(accept(0)==T::PartStatus::Duplicate);
    for(size_t n=fragments.size();n-->1;)status=accept(n);
 }
 CHECK(status==T::PartStatus::Complete);
 auto payload=assembly.take();CHECK(payload);
 auto unpacked=T::unpackRepairField(std::move(*payload),true,T::transport::Profile::Scaled);
 CHECK(unpacked&&*unpacked==repair);
 auto full=A::J3FieldCodec::decode(*unpacked,id,first.value->bound()->finalRoot,true);
 CHECK(full.status==W::Status::Ok&&full.value&&full.value->bound()->id==hostIds[3]);
 CHECK(!clientSub.installedWire(3,false)&&clientSub.needsSnapshot());
 CHECK(clientSub.installedWire(3,true)&&hostSub.installedWire(3,true));
 CHECK(hostSub.observeWire(4,env(5,packet[4]))&&clientSub.observeWire(4,env(5,packet[4])));
 auto successor=A::J3FieldCodec::decode(packet[4],id,full.value->bound()->finalRoot,false);
 CHECK(successor.status==W::Status::Ok&&successor.value&&successor.value->bound()->id==hostIds[4]);
 CHECK(W::rootHash(*successor.value->bound()->finalRoot)==W::rootHash(*client));
 CHECK(hostSub.installedWire(4,false)&&clientSub.installedWire(4,false));
 CHECK(!clientSub.needsSnapshot()&&clientSub.generation()==2&&clientSub.highSerial()==4);
 std::cout<<"M3 subscription + codec gap snapshot profile="<<side<<" from=1 to=4 then=5 fragments="<<fragments.size()<<" equal_root_geometry=1\n";
}
int main(){profile(128);profile(256);std::cout<<"PASS checks="<<checks<<"\n";}
