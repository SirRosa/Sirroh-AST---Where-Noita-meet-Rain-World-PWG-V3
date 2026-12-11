#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "WorldField/ScaledFixtureA.h"
#pragma warning(push)
#pragma warning(disable:4244)
#include "WorldField/Visual/ShowcaseField.h"
#pragma warning(pop)
#include "WorldField/GP050/RequestIdentity.h"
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
static Q::Bytes bytes(const Q::fs::path& p){
 std::ifstream in(p,std::ios::binary);CHECK(in);return Q::Bytes(std::istreambuf_iterator<char>(in),{});
}
int main(int argc,char** argv){
 CHECK(argc==3);auto dir=Q::fs::absolute(argv[1]).lexically_normal();
 CHECK(!Q::fs::exists(dir)&&Q::fs::create_directory(dir));
 const auto oldDir=Q::fs::absolute(argv[2]).lexically_normal();
 const auto access=P::Access::ServerInternal;
 auto id=identity(true);auto owner=makeOwner(id);auto anchor=owner->diagnosticRoot();
 auto *field=owner.get();Q::Receipt witness;J::BoundLease initialBound;std::array<Q::RequestMetadata,3> records{};
 std::array<J::BoundLease,3> bounds{};
 const std::array<F::Address,3> cells{{{{-1,0},127,2},{{0,0},0,2},{{-1,0},126,2}}};
 const std::array<F::MaterialId,3> ids{7,42,123};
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
   G::GameplayRequestKey trusted{1,"connection-1",1,1,"session-1",1};
   CHECK(adapter.bind(G::scopeOf(trusted)));
   for(size_t n=0;n<3;++n){
      auto base=runtime.bundle()->bound->finalRoot;
      G::ValidatedIntent intent;intent.key=trusted;intent.key.sequence=n+1;intent.world=17;intent.fieldEpoch=1;
      intent.target.cell=cells[n];intent.baseTx=base->transaction();intent.acceptedTick=clock.tick();
      CHECK(!adapter.classifySeenValidated(intent,trusted));
      auto before=adapter.requestHighwater();auto a=adapter.admitValidated(intent,trusted);CHECK(a.execute);
      CHECK(adapter.classifySeenValidated(intent,trusted)->outcome==a.outcome&&adapter.requestHighwater()==*before+1);
      J::Request req;req.key=a.outcome.j1;req.authorityPlayer=1;req.intentTick=intent.acceptedTick;req.baseTransaction=base->transaction();
      auto ch=base->chunks().at(cells[n].chunk);CHECK(ch->at(cells[n].x,cells[n].z)==ids[n]);
      req.cells.push_back({cells[n],ch->stamp(),ids[n]});
      CHECK(runtime.submit(req).code==J::Code::Pending);
      CHECK(adapter.beginDurable(G::keyOf(intent.key),req.key));
      auto metadata=adapter.durableMetadata(G::keyOf(intent.key),req.key);CHECK(metadata);auto meta=*metadata;records[n]=meta;
      CHECK(meta.payload==G::canonicalPayload(intent)&&meta.cost==0);
      CHECK(durable.setRequestMetadata(meta));CHECK(!durable.setRequestMetadata(meta));
      while(!runtime.interactive()||!runtime.bundle()||runtime.bundle()->bound->id.content.request!=req.key)tick();
      auto bound=runtime.bundle()->bound;bounds[n]=bound;
      CHECK(bound->finalRoot->transaction()==n+2&&bound->source->sink.size()==1&&bound->source->sink[0].id==ids[n]&&bound->source->sink[0].removed==1);
      auto retained=field->submit(req);CHECK(retained.code==J::Code::DuplicateCommitted);
      CHECK(durable.publishedMetadata(bound)==meta);
      CHECK(!adapter.publish(meta.key,req.key,retained,bound,durable,1));
      CHECK(adapter.publish(meta.key,req.key,retained,bound,durable,0));
      auto receipt=durable.publishedReceipt(bound);CHECK(receipt&&receipt->ledger.isV2());
      auto g=receipt->ledger.generalized();CHECK(g&&g->count==n+1);
      for(size_t j=0;j<=n;++j)CHECK(g->entries[j].id==ids[j]&&g->entries[j].removed==1);
      witness=*receipt;
      std::cout<<"R1 LIVE tx="<<witness.tx<<" id="<<req.key.id<<" material="<<ids[n]<<" sink=1"<<std::endl;
   }
   CHECK(witness.tx==4&&field->diagnosticRoot()==bounds.back()->finalRoot);
   auto witnessBytes=Q::encodeWitnessV2(witness,*id.registry);
   CHECK(witnessBytes&&Q::decodeWitnessV2(*witnessBytes,*id.registry)==witness);
   auto corrupt=*witnessBytes;corrupt.back()^=1;CHECK(!Q::decodeWitnessV2(corrupt,*id.registry));
   CHECK(!Q::decodeWitnessV2(*witnessBytes,*identity(false).registry));
   auto state=durable.inspect(access,&witness);
   CHECK(state.status==Q::Status::Ok&&state.highestRequest==3&&state.requests.size()==3);
   CHECK(state.sequenceHighwater(G::scopeOf(trusted))==3);
   for(size_t n=0;n<3;++n){
       auto* r=state.find(records[n].key);CHECK(r&&r->metadata==records[n]&&r->activation==bounds[n]->id&&r->receipt.tx==n+2);
       CHECK(count(state.root,ids[n])+1==count(anchor,ids[n]));
   }
 }
 // New owner/process-equivalent reopen. Existing WAL root and exact receipt,
 // including all committed gameplay metadata and stable-ID counts.
 {
    auto reopen=makeOwner(id);auto initial=reopen->diagnosticRoot();
    Q::DurableOwner durable(dir,policy,id,initial,true);
    auto state=durable.inspect(access,&witness);
    CHECK(state.status==Q::Status::Ok&&!state.tail&&!state.needsManifest&&state.root->transaction()==4&&state.highestRequest==3);
    CHECK(state.ledger==witness.ledger&&state.lastRecord==witness.record&&W::rootHash(*state.root)==witness.root);
    CHECK(state.requests.size()==3&&state.sequenceHighwater(records[0].key.scope)==3);
    G::RequestIdentity<> newSession(17,1,"session-2",1,state.highestRequest);
    auto fresh=records[0].key.scope;fresh.sessionEpoch=G::ExactIdentity("session-2");fresh.pawnGeneration=2;
    CHECK(newSession.bind(fresh));
    CHECK(!newSession.admit(records[0].key,records[0].key.scope,records[0].payload,100).execute);
    CHECK(newSession.classifySeen(records[0].key,fresh,records[0].payload)->outcome.status==G::RequestStatus::Expired);
    CHECK(newSession.requestHighwater()==3);
    for(size_t n=0;n<3;++n){
      CHECK(count(state.root,ids[n])+1==count(initial,ids[n]));
      auto* r=state.find(records[n].key);CHECK(r&&r->metadata==records[n]&&r->receipt.tx==n+2);
    }
    // Existing durable owner replay reads all four canonical records in order.
    CHECK(durable.beginReplay(access,initial,&witness)==Q::Status::Ok);
    auto prior=initial;
    for(uint64_t tx=1;tx<=4;++tx){
      auto r=durable.nextReplay(access);CHECK(r&&r->bound->source->base==prior&&r->receipt.tx==tx);
      CHECK(bool(r->metadata)==(tx>1));if(tx>1)CHECK(*r->metadata==records[size_t(tx-2)]);
      if(tx==1)initialBound=r->bound;
      Q::Receipt replayed;CHECK(durable.persistBound(access,prior,r->bound,replayed)==Q::Status::Ok&&replayed==r->receipt);
      CHECK(durable.observePublished(access,r->bound,r->bound->finalRoot,replayed)==Q::Status::Ok);
      prior=r->bound->finalRoot;
    }
    CHECK(!durable.replaying()&&durable.readyForAdmission()&&W::rootHash(*prior)==witness.root);
    std::cout<<"R1 COLD tx=4 replay=4 highwater=3 exact root, ledger, material counts, metadata PASS"<<std::endl;
 }
 // Independent WAL defense: an attempted reuse of gameplay sequence under a
 // fresh J1 ID must be atomically rejected even if the caller bypassed D3.
 {
    auto duplicateDir=dir.parent_path()/(dir.filename().string()+"-duplicate");
    CHECK(!Q::fs::exists(duplicateDir)&&Q::fs::create_directory(duplicateDir));
    Q::Journal journal(duplicateDir,policy,id,initialBound->source->base,true);Q::Receipt initialReceipt,firstReceipt,attempt;
    CHECK(journal.append(access,initialBound->source->base,initialBound,initialReceipt)==Q::Status::Ok);
    CHECK(journal.append(access,bounds[0]->source->base,bounds[0],firstReceipt,Q::Fault::None,{},records[0])==Q::Status::Ok);
    CHECK(journal.append(access,bounds[0]->source->base,bounds[0],attempt,Q::Fault::None,{},records[0])==Q::Status::Duplicate&&attempt==firstReceipt);
    auto reused=records[1];reused.key.sequence=records[0].key.sequence;
    CHECK(journal.append(access,bounds[1]->source->base,bounds[1],attempt,Q::Fault::None,{},reused)==Q::Status::Conflict);
    auto altered=records[0];altered.payload[20]^=1;
    CHECK(journal.append(access,bounds[0]->source->base,bounds[0],attempt,Q::Fault::None,{},altered)==Q::Status::Conflict);
    auto after=journal.recover(access,&firstReceipt);
    CHECK(after.status==Q::Status::Ok&&after.root->transaction()==2&&after.highestRequest==1&&after.ledger==firstReceipt.ledger);
    CHECK(!Q::fs::exists(duplicateDir/"3.record")&&!Q::fs::exists(duplicateDir/"3.record.pending"));
    std::cout<<"R1 WAL duplicate exact receipt, altered payload and rekeyed sequence conflict PASS"<<std::endl;
 }
 // Explicit format denial, independent registry hash and predecessor digest.
 auto raw=bytes(dir/"2.record");auto bad=raw;bad[4]=3;bad.resize(bad.size()-32);W::Writer w;w.bytes=bad;Q::seal(w);
 auto previous=W::hash(bytes(dir/"1.record"));
 CHECK(Q::decode(raw,id,bounds[0]->source->base,previous));
 CHECK(!Q::decode(w.bytes,id,bounds[0]->source->base,previous));
 CHECK(!Q::decode(raw,id,bounds[0]->source->base,{}));
 auto wrongRegistry=id;wrongRegistry.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true},{123,3,1,1600,15,2,0,true}});
 CHECK(!Q::decode(raw,wrongRegistry,bounds[0]->source->base,previous));
 auto oldId=identity(false);auto oldOwner=makeOwner(oldId);
 {
    Q::Journal legacy(oldDir,policy,oldId,oldOwner->diagnosticRoot(),true);
    auto old=legacy.recover(access);CHECK(old.status==Q::Status::Ok&&old.root->transaction()==2&&!old.ledger.isV2());
    auto oldRaw=bytes(oldDir/"1.record");
    auto productMode=oldId;productMode.generalizedMaterials=true;
    CHECK(!Q::decode(oldRaw,productMode,oldOwner->diagnosticRoot()));
    CHECK(Q::decode(oldRaw,oldId,oldOwner->diagnosticRoot()));
    std::cout<<"R1 LEGACY original CP02 v1 read PASS; v2 mode rejects v1, unknown version/registry/chain reject PASS"<<std::endl;
 }
 std::cout<<"PASS_SCOPED R1 actual F5 v2: 4 Tx, 3 MaterialId, exact root/counts/ledger/highwater and cold replay"<<std::endl;
}
