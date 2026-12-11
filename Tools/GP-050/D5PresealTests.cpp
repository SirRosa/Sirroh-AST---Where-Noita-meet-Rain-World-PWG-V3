#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "WorldField/ScaledFixtureA.h"
#pragma warning(push)
#pragma warning(disable:4244)
#include "WorldField/Visual/ShowcaseField.h"
#pragma warning(pop)
#include "WorldField/GP050/IntentQueue.h"
#include "Integration/GP050ToolIntake.h"
#include <iostream>
#include <cstdlib>

namespace F=pwg::field;namespace A=F::a2;namespace W=A::j3wire;
namespace J=pwg::j1;namespace D=d32;namespace Q=A::f5;
namespace G=pwg::gp050;namespace P=PWGv3Persistence;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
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
static bool policy(const Q::fs::path& p){
 auto a=::GetFileAttributesW(p.c_str());
 if(a==INVALID_FILE_ATTRIBUTES){auto e=::GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
 return !(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
static W::Identity identity(bool product){
 W::Identity id;id.config.world=17;id.config.generatorVersion=1;id.config.generatorHash=F::visual::ShowcaseGeneratorHash;id.config.seed=847;
 id.fieldEpoch=1;id.domainEpoch=1;id.origin={{0,0},1,2};
 std::vector<F::Material> materials{{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}};
 if(product)materials.push_back({123,3,1,1500,15,2,0,true});
 id.registry=F::Registry::create(std::move(materials));
 auto active=A::scaledfixture::SelectFixture(id.config,128);CHECK(active);id.active=*active;
 id.generalizedMaterials=product;CHECK(id.valid());return id;
}
static std::unique_ptr<A::J1FieldOwner> makeOwner(const W::Identity& id){
 auto chunks=F::visual::showcase::chunks(id.config,*id.registry,1,id.active,2,1,12);CHECK(chunks.size()==16);
 if(id.generalizedMaterials){
   F::Key k{-1,0};const auto& ch=*chunks.at(k);
   std::vector<F::MaterialId> cells;cells.reserve(128*128);
   for(uint16_t z=0;z<128;++z)for(uint16_t x=0;x<128;++x)cells.push_back(ch.at(x,z));
   CHECK(cells[2*128+126]==7);cells[2*128+126]=123;
   auto changed=F::Chunk::create(ch.stamp(),128,std::move(cells),*id.registry);CHECK(changed);chunks[k]=std::move(changed);
 }
 auto owner=A::J1FieldOwner::create(id.config,id.registry,std::move(chunks),1,
 [](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,id.active);
 CHECK(owner);return owner;
}
static uint64_t count(const J::Root& root,F::MaterialId material){
 uint64_t n=0;for(const auto& [key,ch]:root->chunks()){
   (void)key;for(uint16_t z=0;z<ch->side();++z)for(uint16_t x=0;x<ch->side();++x)n+=ch->at(x,z)==material;
 }return n;
}

int main(int argc,char** argv){
 CHECK(argc==2);auto dir=Q::fs::absolute(argv[1]).lexically_normal();
 CHECK(!Q::fs::exists(dir)&&Q::fs::create_directory(dir));
 const auto access=P::Access::ServerInternal;
 auto id=identity(true);auto owner=makeOwner(id);auto anchor=owner->diagnosticRoot();
 auto* field=owner.get();
 Q::Receipt witness;
 {
   Q::AsyncCommitGate durable(dir,policy,id,anchor,90);
   CHECK(durable.startNew(access,anchor)==Q::Status::Ok);
   D::World world(1);D::Key p1{1,1},p2{1,2};
   CHECK(world.capsule(p1,{-440,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
   CHECK(world.setPawn(p1)&&world.setPawn(p2));
   D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,1);
   auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
   D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),anchor,
   [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},A::scaledfixture::FixtureLimits(id.active),id.active,&durable);
   using namespace std::chrono;
   auto until=steady_clock::now()+seconds(60);
   auto pump=[&](){auto s=runtime.pump();CHECK(runtime.healthy()&&(s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady));};
   auto tick=[&](){
     CHECK(steady_clock::now()<until);pump();
     if(runtime.initialStepReady()){std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());}
     std::this_thread::sleep_for(milliseconds(2));
   };
   CHECK(runtime.begin(1,1,id.origin));
   while(!runtime.initialReady()){CHECK(steady_clock::now()<until);pump();std::this_thread::sleep_for(milliseconds(1));}
   CHECK(runtime.attach(clock));while(!runtime.interactive())tick();
   CHECK(runtime.bundle()->bound->finalRoot->transaction()==1);
   G::RequestIdentity<> adapter(17,1,"session-1",1);
   G::IntentQueue<> queue;
   G::GameplayRequestKey trusted{1,"connection-1",1,1,"session-1",1};
   G::GameplayRequestKey other{2,"connection-2",1,1,"session-1",1};
   CHECK(adapter.bind(G::scopeOf(trusted))&&adapter.bind(G::scopeOf(other)));
   std::array<G::ValidatedIntent,3> intents;
   for(size_t n=0;n<3;++n){
      auto& i=intents[n];i.key=n==1?other:trusted;i.key.sequence=n==2?2:1;
      i.world=17;i.fieldEpoch=1;i.baseTx=1;i.acceptedTick=clock.tick();
      i.target.cell={{0,0},uint16_t(n*2),2};i.target.offsetXmm=i.target.offsetZmm=50;
      CHECK(queue.room(i));auto a=adapter.admitValidated(i,i.key);
      CHECK(a.execute&&queue.push(i,a)&&a.outcome.j1.id==n+1);
      for(int repeat=0;repeat<10;++repeat)CHECK(!adapter.classifySeenValidated(i,i.key)->execute);
   }
   CHECK(queue.count()==3);
   std::map<F::MaterialId,uint64_t> removed;
   for(size_t n=0;n<3;++n){
      const auto* entry=queue.front();CHECK(entry&&entry->request.id==n+1&&!runtime.busy());
      const auto key=entry->key;const auto request=entry->request;
      auto prep=queue.prepare(runtime.bundle()->bound->finalRoot,id.active);
      CHECK(prep.code==G::RasterCode::Ready&&prep.request&&prep.request->baseTransaction==n+1);
      CHECK(prep.request->intentTick==intents[n].acceptedTick);
      if(n==0)CHECK(prep.sink.size()==3);
      for(const auto& sink:prep.sink)removed[sink.id]+=sink.removed;
      auto req=std::move(*prep.request);
      CHECK(adapter.beginDurable(key,request));
      auto meta=adapter.durableMetadata(key,request);CHECK(meta&&durable.setRequestMetadata(*meta));
      CHECK(runtime.submit(req).code==J::Code::Pending);
      CHECK(runtime.busy());
      CHECK(adapter.classifySeenValidated(intents[n],intents[n].key)->outcome.status==G::RequestStatus::Pending);
      while(!runtime.interactive()||!runtime.bundle()||runtime.bundle()->bound->id.content.request!=request)tick();
      auto bound=runtime.bundle()->bound;
      CHECK(bound->finalRoot->transaction()==n+2);
      CHECK(bound->source->owners.size()==id.active.owners().size());
      CHECK(bound->source->sink.size()==prep.sink.size());
      for(size_t j=0;j<prep.sink.size();++j)CHECK(bound->source->sink[j].id==prep.sink[j].id&&bound->source->sink[j].removed==prep.sink[j].removed);
      const auto retained=field->submit(req);CHECK(retained.code==J::Code::DuplicateCommitted);
      CHECK(durable.publishedMetadata(bound)==meta);
      CHECK(adapter.publish(key,request,retained,bound,durable,0));
      auto receipt=durable.publishedReceipt(bound);CHECK(receipt&&receipt->ledger.isV2());
      auto g=receipt->ledger.generalized();CHECK(g&&g->count==removed.size());
      size_t j=0;for(auto [mat,total]:removed){CHECK(g->entries[j].id==mat&&g->entries[j].removed==total);++j;}
      CHECK(queue.pop(request));
      std::cout<<"D4 LIVE tx="<<receipt->tx<<" id="<<request.id<<" cells="<<req.cells.size()<<" full_owner_closure="<<bound->source->owners.size()<<std::endl;
      witness=*receipt;
   }
   CHECK(queue.count()==0&&queue.bytes()==0&&witness.tx==4);
   auto no=intents[0];no.key.sequence=3;no.baseTx=4;no.acceptedTick=clock.tick();
   auto na=adapter.admitValidated(no,no.key);CHECK(na.execute&&queue.push(no,na));
   CHECK(queue.prepare(runtime.bundle()->bound->finalRoot,id.active).code==G::RasterCode::NoChange);
   CHECK(adapter.noChange(queue.front()->key,queue.front()->request)&&queue.pop(queue.front()->request));
   CHECK(runtime.bundle()->bound->finalRoot->transaction()==4&&adapter.classifySeenValidated(no,no.key)->outcome.status==G::RequestStatus::NoChange);
   // A valid request can lose permission before the first durable reservation.
   auto revoke=intents[0];revoke.key.sequence=4;revoke.baseTx=4;revoke.acceptedTick=clock.tick();revoke.target.cell.x=20;
   auto r=adapter.admitValidated(revoke,revoke.key);CHECK(r.execute&&queue.push(revoke,r));
   const auto entry=*queue.front();
   auto prep=queue.prepare(runtime.bundle()->bound->finalRoot,id.active);CHECK(prep.request);
   const auto before=runtime.bundle()->bound;
   CHECK(adapter.beginDurable(entry.key,entry.request));
   auto meta=adapter.durableMetadata(entry.key,entry.request);CHECK(meta&&durable.setRequestMetadata(*meta));
   CHECK(runtime.submit(*prep.request).code==J::Code::Pending);
   size_t calls=0;
   while(runtime.busy()){
       CHECK(steady_clock::now()<until);
       auto status=runtime.pump([&](J::RequestKey key){CHECK(key==entry.request);++calls;return false;});
       CHECK(runtime.healthy()&&(status==J::Code::Ok||status==J::Code::Pending||status==J::Code::NotReady||status==J::Code::Cancelled));
       if(runtime.initialStepReady()){std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());}
       std::this_thread::sleep_for(milliseconds(2));
   }
   CHECK(calls==1&&runtime.bundle()->bound==before&&before->finalRoot->transaction()==4);
   CHECK(durable.discardRequestMetadata(entry.request)&&adapter.confirmPreDurableAbort(entry.key,entry.request)&&queue.pop(entry.request));
   CHECK(adapter.classifySeenValidated(revoke,revoke.key)->outcome.status==G::RequestStatus::Reject);
   CHECK(!Q::fs::exists(dir/"5.record"));
   std::cout<<"PASS D5 preseal revoke: exact request cancelled once, Tx4 intact, no Tx5 WAL"<<std::endl;
   auto recovered=durable.inspect(access,&witness);
   CHECK(recovered.status==Q::Status::Ok&&recovered.highestRequest==3&&recovered.requests.size()==3);
   for(auto [mat,total]:removed)CHECK(count(anchor,mat)==count(recovered.root,mat)+total);
 }
 std::cout<<"PASS D4 actual portable J1/F5 v2: three intersecting ordered mutations, three material totals, duplicate gating, Tx4, zero-Tx NoChange (volatile)"<<std::endl;
}
