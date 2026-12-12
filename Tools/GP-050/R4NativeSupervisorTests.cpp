#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5RotationSupervisor.h"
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
   // One committed portable transaction solely to obtain a real F5 bound.
   G::ValidatedIntent intent;intent.key=trusted;intent.world=17;intent.fieldEpoch=1;
   intent.baseTx=1;intent.acceptedTick=clock.tick();intent.target.cell={{0,0},0,2};
   intent.target.offsetXmm=intent.target.offsetZmm=50;
   auto admit=adapter.admitValidated(intent,intent.key);CHECK(admit.execute&&queue.push(intent,admit));
   auto request=queue.front()->request;auto key=queue.front()->key;
   auto prep=queue.prepare(runtime.bundle()->bound->finalRoot,id.active);CHECK(prep.code==G::RasterCode::Ready&&prep.request);
   auto req=*prep.request;CHECK(adapter.beginDurable(key,request));
   auto meta=adapter.durableMetadata(key,request);CHECK(meta&&durable.setRequestMetadata(*meta));
   CHECK(runtime.submit(req).code==J::Code::Pending);
   while(!runtime.interactive()||runtime.bundle()->bound->id.content.request!=request)tick();
   auto bound=runtime.bundle()->bound;
   auto receipt=durable.publishedReceipt(bound);CHECK(receipt&&receipt->tx==2);
   CHECK(adapter.publish(key,request,field->submit(req),bound,durable,0));
   CHECK(queue.pop(request));
   // In-memory double represents an EXTERNAL authority for orchestration
   // only. This test makes no independent durable storage claim.
   struct Supervisor final:Q::IRotationTrustSupervisor{
      Snapshot actual{},staged{};bool waiting=false,allow=false;
      int writes=0;
      std::optional<Snapshot> Load(const W::Identity&)override{return actual;}
      bool SubmitCAS(const W::Identity&,const Snapshot& expected,const Snapshot& next)override{
        CHECK(!waiting&&expected==actual&&next.generation==actual.generation+1);
        staged=next;waiting=true;allow=false;++writes;return true;
      }
      Reply PollCAS()override{
        CHECK(waiting);if(!allow)return {};
        actual=staged;waiting=false;return {Result::Verified,actual};
      }
   } supervisor;
   auto trust=Q::DecodeSupervisorSnapshot(*supervisor.Load(id),id);CHECK(trust&&trust->generation==0);
   CHECK(!Q::DecodeSupervisorSnapshot({1,{}},id));
   Q::NativeRotationMaintenance rotation(durable,supervisor,id,*trust);
   auto fence=durable.retentionFence();CHECK(fence);
   auto reader=fence->retain(1);CHECK(reader&&!rotation.begin(bound,*receipt));
   reader.reset();
   auto wrong=*receipt;wrong.record[0]^=1;CHECK(!rotation.begin(bound,wrong));
   CHECK(rotation.begin(bound,*receipt)&&rotation.pending()&&!fence->retain(1));
   using Phase=Q::NativeRotationMaintenance::Phase;
   auto stepTo=[&](Phase want){
      auto limit=steady_clock::now()+seconds(30);
      while(rotation.phase()!=want){CHECK(steady_clock::now()<limit&&rotation.phase()!=Phase::Failed);rotation.pump();std::this_thread::sleep_for(milliseconds(2));}
   };
   stepTo(Phase::PersistPrepared);
   CHECK(supervisor.writes==1&&supervisor.staged.generation==1&&rotation.trust().generation==0);
   auto staged=Q::DecodeSupervisorSnapshot(supervisor.staged,id);CHECK(staged&&staged->pins.prepared&&!staged->pins.active);
   CHECK(staged->pins.prepared->head==*receipt);
   CHECK(rotation.pump()==Phase::PersistPrepared&&rotation.pending()&&!fence->retain(1));
   CHECK(!durable.setRequestMetadata(*meta)&&durable.publishedReceipt(bound)==*receipt);
   supervisor.allow=true;stepTo(Phase::PersistActive);
   CHECK(supervisor.writes==2&&supervisor.staged.generation==2&&rotation.trust().generation==1);
   auto active=Q::DecodeSupervisorSnapshot(supervisor.staged,id);
   CHECK(active&&active->pins.active==staged->pins.prepared&&!active->pins.prepared);
   auto stale=supervisor.staged;stale.generation=1;CHECK(!Q::DecodeSupervisorSnapshot(stale,id));
   CHECK(rotation.pump()==Phase::PersistActive&&rotation.pending()&&!fence->retain(1));
   CHECK(!durable.setRequestMetadata(*meta)&&durable.publishedReceipt(bound)==*receipt);
   supervisor.allow=true;stepTo(Phase::Complete);
   CHECK(!rotation.pending()&&rotation.trust()==*active&&fence->retain(2));
   auto recovered=durable.inspect(access,&*receipt);
   CHECK(recovered.status==Q::Status::Ok&&recovered.rotation==active->pins.active&&recovered.root&&recovered.root->transaction()==2);
   CHECK(recovered.requests.size()==1&&recovered.requests.back().metadata==*meta&&recovered.requests.back().receipt==*receipt);
   CHECK(durable.publishedReceipt(bound)==*receipt&&!rotation.begin(bound,*receipt));
   std::cout<<"CP80_R4_ORCHESTRATION_PASS prepared_generation=1 active_generation=2 tx=2 exact_ack_dedup=1 shared_reader_gate=1"<<std::endl;
 }
 return 0;
}
