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
 CHECK(argc==2);auto base=Q::fs::absolute(argv[1]).lexically_normal();
 auto dir=base/"TerrainJournal",trustDir=base/"R4-Trust";
 const auto access=P::Access::ServerInternal;
 auto id=identity(true);auto owner=makeOwner(id);auto anchor=owner->diagnosticRoot();
 auto* field=owner.get();
 Q::DurableRotationTrustSupervisor supervisor(trustDir,policy,id);
 auto snapshot=supervisor.Load(id);CHECK(snapshot&&snapshot->generation==2);
 auto trust=Q::DecodeSupervisorSnapshot(*snapshot,id);
 CHECK(trust&&trust->pins.active&&!trust->pins.prepared);
 const auto witness=trust->pins.active->head;
 Q::AsyncCommitGate durable(dir,policy,id,anchor,90,{}, {},*trust);
 auto wrong=witness;wrong.record[0]^=1;
 CHECK(!durable.queueCompactedOpen(access,wrong));
 CHECK(durable.queueCompactedOpen(access,witness));
 CHECK(!durable.queueCompactedOpen(access,witness));
 CHECK(durable.startNew(access,anchor)==Q::Status::Denied);
 CHECK(durable.inspect(access,&witness).status==Q::Status::Denied);
 CHECK(!durable.queueVerifiedReplay(access,anchor,witness,1,3600));
 CHECK(!durable.readyForAdmission());
 using namespace std::chrono;
 auto deadline=steady_clock::now()+seconds(30);
 std::optional<Q::Recovery> recovered;
 while(!(recovered=durable.pollCompactedOpen())){CHECK(steady_clock::now()<deadline);std::this_thread::sleep_for(milliseconds(2));}
 CHECK(recovered->status==Q::Status::Ok&&recovered->root&&recovered->compactedBound);
 auto bound=recovered->compactedBound;
 CHECK(recovered->root==bound->finalRoot&&recovered->requests.size()==1&&recovered->requests.back().receipt==witness);
 CHECK(durable.compactedReady(bound,witness)&&!durable.compactedReady(bound,wrong));
 auto copy=std::make_shared<const J::BoundView>(*bound);
 CHECK(!durable.compactedReady(copy,witness)&&!durable.queueCompactedInstall(access,witness,copy));
 D::World world(1);D::Key p1{1,1},p2{1,2};
 CHECK(world.capsule(p1,{-440,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
 CHECK(world.setPawn(p1)&&world.setPawn(p2));
 D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,5000);
 auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
 D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),anchor,
 [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},A::scaledfixture::FixtureLimits(id.active),id.active,&durable);
 CHECK(runtime.stageCompacted(copy,witness,id)==J::Code::NotReady);
 CHECK(runtime.stageCompacted(bound,witness,id)==J::Code::Pending);
 CHECK(!runtime.begin(1,1,id.origin)&&!runtime.attach(clock)&&!runtime.initialStepReady());
 CHECK(runtime.compactedStageReady()==J::Code::Ok);
 CHECK(!runtime.compactedDisplayedBound()&&!runtime.bundle()&&!runtime.interactive());
 auto install=runtime.installCompacted(clock);std::cout<<"install_code="<<int(install)<<" healthy="<<runtime.healthy()<<std::endl;CHECK(install==J::Code::Ok);
 CHECK(field->diagnosticRoot()==bound->finalRoot&&field->diagnosticRoot()->tick()==bound->id.activationTick);
 auto keys=runtime.nativeCommittedKeys();CHECK(keys&&!keys->empty());
 for(auto key:*keys)CHECK(world.bindingValid(key));
 CHECK(clock.tick()==0&&world.tick()==0);
 std::vector<D::Event> events;CHECK(!runtime.step(clock.nextNative(),events).stepped);
 CHECK(!runtime.bundle()&&!runtime.interactive()&&!runtime.authorityWorld());
 J::BoundLease displayed;
 while(!(displayed=runtime.compactedDisplayedBound())){
   CHECK(steady_clock::now()<deadline&&runtime.healthy());runtime.pump();std::this_thread::sleep_for(milliseconds(2));
 }
 CHECK(displayed==bound&&!durable.readyForAdmission());
 CHECK(durable.queueCompactedInstall(access,witness,displayed));
 CHECK(!durable.queueCompactedInstall(access,witness,displayed));
 std::optional<Q::Status> installed;
 while(!(installed=durable.pollCompactedInstall())){CHECK(steady_clock::now()<deadline);std::this_thread::sleep_for(milliseconds(2));}
 CHECK(*installed==Q::Status::Ok&&durable.recoveredHead(bound)&&durable.publishedReceipt(bound)==witness);
 CHECK(durable.publishedMetadata(bound)==recovered->requests.back().metadata);
 CHECK(runtime.compactedDisplayedBound()==bound&&!runtime.bundle()&&!runtime.interactive()&&!runtime.authorityWorld());
 CHECK(!runtime.step(clock.nextNative(),events).stepped&&clock.tick()==0&&world.tick()==0);
 auto inspected=durable.inspect(access,&witness);
 CHECK(inspected.status==Q::Status::Ok&&inspected.requests.size()==recovered->requests.size()&&inspected.witnesses==recovered->witnesses);
 for(size_t i=0;i<inspected.requests.size();++i){
   const auto& a=inspected.requests[i];const auto& b=recovered->requests[i];
   CHECK(a.metadata==b.metadata&&a.activation==b.activation&&a.receipt==b.receipt);
 }
 std::cout<<"CP85_R4_DORMANT_PASS tx="<<witness.tx<<" colliders="<<keys->size()<<" steps=0 gameplay=0 ack_dedup=1"<<std::endl;
}
