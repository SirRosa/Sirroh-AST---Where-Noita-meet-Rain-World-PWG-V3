#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5DurableRotationSupervisor.h"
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
 CHECK(argc==3);auto base=Q::fs::absolute(argv[1]).lexically_normal();
 const std::string mode=argv[2];CHECK(mode=="before"||mode=="after");
 CHECK(!Q::fs::exists(base)&&Q::fs::create_directory(base));
 auto dir=base/"TerrainJournal",trustDir=base/"R4-Trust";CHECK(Q::fs::create_directory(dir)&&Q::fs::create_directory(trustDir));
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
   witness=*receipt;
   // Independently created test authority namespace; not the game's WAL.
   Q::DurableRotationTrustSupervisor supervisor(trustDir,policy,id);
   CHECK(!supervisor.Load(id));
   CHECK(supervisor.ProvisionFresh());auto zero=supervisor.Load(id);CHECK(zero&&zero->generation==0&&zero->canonical.empty());
   CHECK(!supervisor.ProvisionFresh());
   Q::DurableRotationTrustSupervisor competing(trustDir,policy,id);CHECK(!competing.Load(id));
   auto fence=durable.retentionFence();CHECK(fence);auto reader=fence->retain(1);CHECK(reader&&!fence->freeze());
   reader.reset();auto lease=fence->freeze();CHECK(lease&&durable.queueRotationPrepare(access,bound,*receipt,std::move(lease)));
   auto limit=steady_clock::now()+seconds(30);
   std::optional<Q::AsyncCommitGate::RotationPrepared> prepared;
   while(!(prepared=durable.pollRotationPrepared())){CHECK(steady_clock::now()<limit);std::this_thread::sleep_for(milliseconds(2));}
   CHECK(prepared->status==Q::Status::Ok&&prepared->pin);
   Q::RotationTrustRecord prepTrust{1,{{},prepared->pin}};
   auto desired=Q::EncodeSupervisorSnapshot(prepTrust,id);CHECK(desired&&supervisor.SubmitCAS(id,*zero,*desired));
   Q::IRotationTrustSupervisor::Reply reply;
   do{CHECK(steady_clock::now()<limit);reply=supervisor.PollCAS();std::this_thread::sleep_for(milliseconds(2));}while(reply.result==Q::IRotationTrustSupervisor::Result::Pending);
   CHECK(reply.result==Q::IRotationTrustSupervisor::Result::Verified&&reply.observed==*desired);
   CHECK(Q::fs::exists(trustDir/"0.generation")&&Q::fs::exists(trustDir/"1.generation")&&Q::fs::exists(trustDir/"1.pins"));
   CHECK(durable.rotationPending()&&!fence->retain(1)&&durable.publishedReceipt(bound)==*receipt);
   if(mode=="after"){
     CHECK(durable.queueRotationCommit(access,prepTrust));
     std::optional<Q::Status> done;
     while(!(done=durable.pollRotationCommit())){CHECK(steady_clock::now()<limit);std::this_thread::sleep_for(milliseconds(2));}
     CHECK(*done==Q::Status::Ok&&durable.rotationPending()&&!fence->retain(1));
   }
   CHECK(supervisor.Load(id)==desired);
 } // close actual journal and supervisor; no ACTIVE was written
 {
   Q::DurableRotationTrustSupervisor reopened(trustDir,policy,id);
   auto observed=reopened.Load(id);CHECK(observed&&observed->generation==1);
   auto prepared=Q::DecodeSupervisorSnapshot(*observed,id);CHECK(prepared&&prepared->pins.prepared&&prepared->pins.prepared->head==witness);
   auto wrong=witness;wrong.record[0]^=1;
   CHECK(!Q::ResolvePreparedCold(dir,policy,id,anchor,reopened,wrong));
   CHECK(reopened.Load(id)==observed);
   auto resolved=Q::ResolvePreparedCold(dir,policy,id,anchor,reopened,witness);
   CHECK(resolved&&resolved->generation==2&&!resolved->pins.prepared);
   CHECK(resolved->pins.active==(mode=="after"?prepared->pins.prepared:prepared->pins.active));
   CHECK(reopened.Load(id)==Q::EncodeSupervisorSnapshot(*resolved,id));
   CHECK(Q::fs::exists(trustDir/"2.generation")&&Q::fs::exists(trustDir/"2.pins"));
 }
 {
   Q::DurableRotationTrustSupervisor reopened(trustDir,policy,id);
   auto observed=reopened.Load(id);CHECK(observed&&observed->generation==2);
   auto record=Q::DecodeSupervisorSnapshot(*observed,id);CHECK(record&&!record->pins.prepared);
   Q::AsyncCommitGate durable(dir,policy,id,anchor,90,{}, {},*record);
   auto actual=durable.inspect(access,&witness);
   CHECK(actual.status==Q::Status::Ok&&actual.root&&actual.root->transaction()==2&&actual.witnesses.back()==witness);
   CHECK(actual.requests.size()==1&&actual.requests.back().receipt==witness);
   CHECK(actual.rotation==record->pins.active);
   CHECK(!durable.readyForAdmission()); // detached recovery is NOT native activation
   // Exact generation CAS rejects a stale expected snapshot after reopen.
   CHECK(reopened.SubmitCAS(id,Q::IRotationTrustSupervisor::Snapshot{},*observed));
   auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(30);
   Q::IRotationTrustSupervisor::Reply result;
   do{CHECK(std::chrono::steady_clock::now()<limit);result=reopened.PollCAS();std::this_thread::sleep_for(std::chrono::milliseconds(2));}while(result.result==Q::IRotationTrustSupervisor::Result::Pending);
   CHECK(result.result==Q::IRotationTrustSupervisor::Result::ConflictOrUnknown);
 }
 {
   Q::DurableRotationTrustSupervisor reopened(trustDir,policy,id);
   auto observed=reopened.Load(id);CHECK(observed&&observed->generation==2);
   // Unexpected artifact (e.g. partial external write) must deny recovery
   // rather than falling back to an older generation.
   Q::Bytes unexpected{1};CHECK(Q::writeFile(trustDir/"3.pins.pending",unexpected));
   CHECK(!reopened.Load(id));
 }
 std::cout<<"CP82_R4_DURABLE_COLD_PASS mode="<<mode<<" generation=2 exact_ack_dedup=1 stale_cas=denied pending=denied native_activation=0"<<std::endl;
}
