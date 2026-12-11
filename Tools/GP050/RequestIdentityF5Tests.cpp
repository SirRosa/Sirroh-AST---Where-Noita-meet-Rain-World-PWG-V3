#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "WorldField/ScaledFixtureA.h"
#pragma warning(push)
#pragma warning(disable:4244) // existing C22 fixture narrowing, not adapter
#include "WorldField/Visual/ShowcaseField.h"
#pragma warning(pop)
#include "WorldField/GP050/RequestIdentity.h"
#include "Integration/GP050ToolIntake.h"
#include <iostream>
#include <cstdlib>

namespace F=pwg::field; namespace A=F::a2; namespace W=A::j3wire;
namespace J=pwg::j1; namespace D=d32; namespace Q=A::f5;
namespace G=pwg::gp050; namespace P=PWGv3Persistence;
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
int main(int argc,char** argv){
 CHECK(argc==2);auto dir=Q::fs::absolute(argv[1]).lexically_normal();
 CHECK(!Q::fs::exists(dir)&&Q::fs::create_directory(dir));
 W::Identity id;id.config.world=17;id.config.generatorVersion=1;id.config.generatorHash=F::visual::ShowcaseGeneratorHash;id.config.seed=847;
 id.fieldEpoch=1;id.domainEpoch=1;id.origin={{0,0},1,2};
 id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto active=A::scaledfixture::SelectFixture(id.config,128);CHECK(active);id.active=*active;
 auto chunks=F::visual::showcase::chunks(id.config,*id.registry,1,id.active,2,1,12);CHECK(chunks.size()==16);
 auto owner=A::J1FieldOwner::create(id.config,id.registry,std::move(chunks),1,
  [](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,id.active);
 CHECK(owner);auto initial=owner->diagnosticRoot();auto* field=owner.get();
 Q::AsyncCommitGate durable(dir,policy,id,initial,90);
 CHECK(durable.startNew(P::Access::ServerInternal,initial)==Q::Status::Ok);
 D::World world(1);D::Key p1{1,1},p2{1,2};
 CHECK(world.capsule(p1,{-440,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
 CHECK(world.setPawn(p1)&&world.setPawn(p2));
 D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,1);
 auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
 D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
 [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},A::scaledfixture::FixtureLimits(id.active),id.active,&durable);
 using namespace std::chrono;
 auto until=steady_clock::now()+seconds(40);
 auto pump=[&](){auto s=runtime.pump();CHECK(runtime.healthy()&&(s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady));};
 auto tick=[&](){
   CHECK(steady_clock::now()<until);pump();
   if(runtime.initialStepReady()){std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());}
   std::this_thread::sleep_for(milliseconds(2));
 };
 CHECK(runtime.begin(1,1,id.origin));
 while(!runtime.initialReady()){CHECK(steady_clock::now()<until);pump();std::this_thread::sleep_for(milliseconds(1));}
 CHECK(runtime.attach(clock));
 while(!runtime.interactive())tick();
 auto base=runtime.bundle()->bound->finalRoot;CHECK(base->transaction()==1);
 G::RequestIdentity<> adapter(17,1,"session-1",1);
 G::GameplayRequestKey trusted{1,"connection-1",1,1,"session-1",1};
 CHECK(adapter.bind(G::scopeOf(trusted)));
 G::ValidatedIntent intent;intent.key=trusted;intent.world=17;intent.fieldEpoch=1;
 intent.target.cell={{-1,0},127,2};intent.baseTx=base->transaction();intent.acceptedTick=clock.tick();
 auto key=G::keyOf(intent.key);
 J::Request req;
 unsigned submissions=0,costs=0;
 auto dispatch=[&](const G::RequestAdmission& a){
   if(!a.execute)return;
   ++submissions;
   req.key=a.outcome.j1;req.authorityPlayer=1;req.intentTick=clock.tick();req.baseTransaction=base->transaction();
   const auto& cell=intent.target.cell;auto ch=base->chunks().at(cell.chunk);
   auto material=ch->at(cell.x,cell.z);
   CHECK(base->registry().find(material)&&base->registry().find(material)->solid);
   req.cells.push_back({cell,ch->stamp(),material});
   CHECK(runtime.submit(req).code==J::Code::Pending);
   CHECK(adapter.beginDurable(key,req.key));
 };
 auto first=adapter.admitValidated(intent,trusted);
 CHECK(first.execute&&first.outcome.status==G::RequestStatus::Pending);dispatch(first);
 CHECK(!adapter.publish(key,req.key,{J::Code::Pending,{}},runtime.bundle()->bound,durable,3));
 for(int n=0;n<10;++n){auto dup=adapter.admitValidated(intent,trusted);CHECK(!dup.execute&&dup.outcome.status==G::RequestStatus::Pending);dispatch(dup);}
 ++intent.target.offsetXmm;CHECK(adapter.admitValidated(intent,trusted).outcome.status==G::RequestStatus::Conflict);--intent.target.offsetXmm;
 while(!runtime.interactive()||!runtime.bundle()||runtime.bundle()->bound->id.content.request!=req.key)tick();
 auto bound=runtime.bundle()->bound;
 CHECK(bound->finalRoot->transaction()==2&&bound->source->sink.size()==1&&bound->source->sink[0].removed==1);
 auto retained=field->submit(req);
 CHECK(retained.code==J::Code::DuplicateCommitted&&retained.committed==bound->id);
 // Exact existing J1 and F5 receipts, not constructed success evidence.
 CHECK(!adapter.publish(key,req.key,retained,std::make_shared<const J::BoundView>(*bound),durable,3));
 if(adapter.publish(key,req.key,retained,bound,durable,3))++costs;else CHECK(false);
 CHECK(!adapter.publish(key,req.key,retained,bound,durable,3));
 for(int n=0;n<10;++n){auto dup=adapter.admitValidated(intent,trusted);CHECK(!dup.execute&&dup.outcome.status==G::RequestStatus::Success&&dup.outcome.cost==3&&dup.outcome.receipt==durable.publishedReceipt(bound));dispatch(dup);}
 CHECK(submissions==1&&costs==1&&field->diagnosticRoot()->transaction()==2);
 const auto receipt=durable.publishedReceipt(bound);CHECK(receipt);
 auto recovered=durable.inspect(P::Access::ServerInternal,&*receipt);
 CHECK(recovered.status==Q::Status::Ok&&recovered.highestRequest==req.key.id&&recovered.root->transaction()==2&&W::rootHash(*recovered.root)==receipt->root);
 std::cout<<"PASS D3 actual portable J1/F5 initialTx=1 finalTx=2 submissions="<<submissions<<" costDispatches="<<costs<<" highwater="<<recovered.highestRequest<<" pendingDuplicates=10 committedDuplicates=10\n";
}
