#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "WorldField/GP050/RecoveredOutcome.h"
#include "WorldField/GP050/RequestIdentity.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include <iostream>
#include <cstdlib>
#include <chrono>
#include <thread>
namespace F=pwg::field;namespace A=F::a2;namespace W=A::j3wire;
namespace J=pwg::j1;namespace Q=A::f5;namespace G=pwg::gp050;namespace P=PWGv3Persistence;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
constexpr auto serverAccess=P::Access::ServerInternal;
static bool policy(const Q::fs::path& p){
 auto a=::GetFileAttributesW(p.c_str());
 if(a==INVALID_FILE_ATTRIBUTES){auto e=::GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
 return !(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
static J::Digest hex(std::string_view s){
 J::Digest out{};CHECK(s.size()==64);
 auto nib=[](char c){CHECK((c>='0'&&c<='9')||(c>='a'&&c<='f'));return unsigned(c<='9'?c-'0':c-'a'+10);};
 for(size_t n=0;n<32;++n)out[n]=uint8_t(nib(s[2*n])*16+nib(s[2*n+1]));
 return out;
}
static Q::Bytes bytes(const Q::fs::path& p){
 std::ifstream in(p,std::ios::binary);CHECK(in);return Q::Bytes(std::istreambuf_iterator<char>(in),{});
}
static W::Identity identity(){
 W::Identity id;id.config.world=17;id.config.generatorVersion=1;id.config.generatorHash=F::visual::ShowcaseGeneratorHash;id.config.seed=847;
 id.fieldEpoch=1;id.domainEpoch=1;id.origin={{0,0},1,2};
 id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto active=A::scaledfixture::SelectFixture(id.config,256);CHECK(active);id.active=*active;
 id.generalizedMaterials=true;CHECK(id.valid());return id;
}
// Pinned independently from R07 host publication log and actual client
// outcome evidence, not calculated from the journal under recovery.
static const std::array<std::string_view,4> recordHashes{
 "3e8c5813fd5b9fba13783697a44bb068e7fff73868dc1d8fa8d1ddcdae6b128b",
 "b084fccdbdb3f891b4f92f019adcbad834c13f9a4d7d73de03ab906b15bcad74",
 "dc96d338d06eba61ff4f7d4729914552f7f46ac1834a5220d41a5665d50103b7",
 "d2a5629d4d23371622e2f3c4ec7ab5039aadaa4807b891caeeb14cd0a1c8f413"};
static const std::array<std::string_view,4> rootHashes{
 "f338fab2ec22f8688e869ccf1b9364bdee744590683f21e0107f173b02a6b696",
 "0107ea35db3fc1459520381eb1430dd7beb5c7001a318fa7da650aa3c5800efe",
 "b1ddd0f8e7dd3af46ea10137abab981676ee63f3b7c32b770c535822993b288a",
 "9eb5c154ca57707e35c05cdb0d7e6d84c90c3b45b19473d36b1146875908c02b"};
struct Source {
 W::Identity id=identity();
 J::Root anchor;
 std::array<Q::ReplayRecord,4> tx;
 explicit Source(const Q::fs::path& dir){
   auto raw=bytes(dir/"1.record");CHECK(W::hash(raw)==hex(recordHashes[0])&&Q::sealed(raw));
   W::Reader r{std::span<const uint8_t>(raw).first(raw.size()-32)};
   CHECK(r.u(4)==0x35465750u&&r.u(2)==2&&r.u(2)==W::version(id.active));
   CHECK(r.digest()==W::identityHash(id.config,*id.registry));CHECK(r.u(8)==id.fieldEpoch&&r.u(8)==id.domainEpoch);
   CHECK(r.u(8)==0&&r.u(8)==1&&r.u(8)==1);
   auto base=r.digest();CHECK(r.digest()==hex(rootHashes[0])&&r.digest()==J::Digest{});
   auto n=r.u(4);CHECK(r.ok&&n<=r.bytes.size()-r.pos);
   auto snapshot=A::J3FieldCodec::decode(r.bytes.subspan(r.pos,size_t(n)),id,{},true);
   CHECK(snapshot.status==W::Status::Ok&&snapshot.value);
   anchor=snapshot.value->bound()->source->base;CHECK(anchor&&W::rootHash(*anchor)==base&&!anchor->transaction());
   auto root=anchor;auto ledger=Q::emptyLedger(id);J::Digest prev{};
   for(size_t k=0;k<4;++k){
      auto b=bytes(dir/(std::to_string(k+1)+".record"));
      CHECK(W::hash(b)==hex(recordHashes[k]));
      auto e=Q::decode(b,id,root,prev);CHECK(e&&e->bound->finalRoot->transaction()==k+1);
      CHECK(W::rootHash(*e->bound->finalRoot)==hex(rootHashes[k]));
      auto next=Q::accumulate(ledger,e->bound->source->sink,id);CHECK(next);
      ledger=*next;prev=e->recordHash;root=e->bound->finalRoot;
      tx[k]={e->bound,Q::Receipt{k+1,prev,W::rootHash(*root),ledger},e->metadata};
      CHECK(bool(e->metadata)==bool(k));
      CHECK(Q::equal(bytes(dir/(std::to_string(k+1)+".commit")),Q::marker(Q::CommitMagic,k+1,*e,ledger)));
      CHECK(Q::equal(bytes(dir/(std::to_string(k+1)+".manifest")),Q::marker(Q::ManifestMagic,k+1,*e,ledger)));
   }
   CHECK(tx[3].metadata&&tx[3].metadata->request.id==3);
 }
};
static void prefix(const Q::fs::path& input,const Q::fs::path& dir,unsigned count){
 CHECK(!Q::fs::exists(dir)&&Q::fs::create_directory(dir));
 for(unsigned i=1;i<=count;++i)for(auto suffix:{".record",".commit",".manifest"}){
    auto f=std::to_string(i)+suffix;CHECK(Q::fs::copy_file(input/f,dir/f));
 }
}
static void sameHead(const Q::Recovery& r,const Q::ReplayRecord& target){
 CHECK(r.status==Q::Status::Ok&&r.root&&r.root->transaction()==target.receipt.tx);
 CHECK(W::rootHash(*r.root)==target.receipt.root&&r.lastRecord==target.receipt.record&&r.ledger==target.receipt.ledger);
 CHECK(r.highestRequest==target.bound->id.content.request.id);
}
static void verifyCommitted(const Q::Recovery& state,const Q::ReplayRecord& target){
 const auto& meta=*target.metadata;auto found=state.find(meta.key);
 CHECK(found&&found->metadata==meta&&found->receipt==target.receipt&&found->activation==target.bound->id);
 // Reconstructed trusted same-epoch admission watermark. Unknown cached
 // details are Expired, not a new execution. Exact receipt remains in WAL.
 G::RequestIdentity<> adapter(meta.request.world,meta.request.fieldEpoch,meta.key.scope.sessionEpoch,
      meta.key.scope.domainEpoch,state.highestRequest);
 CHECK(adapter.bind(meta.key.scope,state.sequenceHighwater(meta.key.scope)));
 for(int i=0;i<10;++i){
    auto a=adapter.admit(meta.key,meta.key.scope,meta.payload,meta.acceptedTick);
    CHECK(!a.execute&&a.outcome.status==G::RequestStatus::Expired);
 }
 CHECK(adapter.requestHighwater()==state.highestRequest);
}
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
static void jointRecovery(const Q::fs::path& dir,Source& source){
 namespace D=d32;
 const auto& id=source.id;auto& target=source.tx[3];auto meta=*target.metadata;
 auto field=A::J1FieldOwner::create(id.config,id.registry,source.anchor->chunks(),id.fieldEpoch,
    [](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,id.active);
 CHECK(field);auto initial=field->diagnosticRoot();auto* fieldPtr=field.get();
 CHECK(W::rootHash(*initial)==W::rootHash(*source.anchor));
 auto first=uint64_t(source.tx[0].bound->id.nativeOutputFrame);
 auto budget=target.bound->id.activationTick+30;
 CHECK(first<INT32_MAX&&budget<=uint64_t(INT32_MAX)-first);
 Q::AsyncCommitGate durable(dir,policy,id,initial,90);
 CHECK(durable.queueVerifiedReplay(serverAccess,initial,target.receipt,first,budget));
 using namespace std::chrono;
 auto until=steady_clock::now()+seconds(90);
 std::optional<Q::Recovery> opened;
 while(!(opened=durable.pollVerifiedReplay())){
   CHECK(steady_clock::now()<until);std::this_thread::sleep_for(milliseconds(1));
 }
 sameHead(*opened,target);
 auto pending=G::queryRecoveredOutcome(*opened,meta.key,meta.key.scope,meta.payload,{},durable);
 CHECK(!pending.execute&&pending.outcome.status==G::RequestStatus::Pending&&!pending.outcome.receipt);
 D::World world(id.domainEpoch);D::Key p1{1,1},p2{1,2};
 CHECK(world.capsule(p1,{-440,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
 CHECK(world.setPawn(p1)&&world.setPawn(p2));
 D::Session session(world,id.domainEpoch,{p1,p2});D::Coordinator clock(session,id.domainEpoch,int64_t(first));
 auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
 D::terrain::JointRuntime runtime(std::move(field),std::move(renderer),initial,
 [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},
 A::scaledfixture::FixtureLimits(id.active),id.active,&durable,budget);
 auto pump=[&](){auto s=runtime.pump();CHECK(runtime.healthy()&&(s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady));};
 CHECK(runtime.begin(id.domainEpoch,id.fieldEpoch,id.origin));
 while(!runtime.initialReady()){CHECK(steady_clock::now()<until);pump();std::this_thread::sleep_for(milliseconds(1));}
 CHECK(runtime.attach(clock));unsigned commits=0;std::vector<D::Event> events;
 while(durable.replaying()){
   CHECK(steady_clock::now()<until);pump();
   if(!durable.replaying())break;
   CHECK(!runtime.bundle()&&!runtime.interactive());
   if(!runtime.initialStepReady()){std::this_thread::sleep_for(milliseconds(1));continue;}
   auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());
   if(step.committed){++commits;std::cout<<"R2 JOINT replay commit "<<fieldPtr->diagnosticRoot()->transaction()<<" tick="<<clock.tick()<<std::endl;}
 }
 while(!runtime.interactive()){CHECK(steady_clock::now()<until);pump();std::this_thread::sleep_for(milliseconds(1));}
 auto active=runtime.bundle()->bound;
 CHECK(commits==4&&active&&durable.recoveredHead(active)&&durable.publishedReceipt(active)==target.receipt);
 CHECK(fieldPtr->diagnosticRoot()==active->finalRoot);
 for(size_t n=1;n<4;++n){
   auto& m=*source.tx[n].metadata;
   for(int i=0;i<10;++i){
     auto r=G::queryRecoveredOutcome(*opened,m.key,m.key.scope,m.payload,active,durable);
     CHECK(!r.execute&&r.outcome.status==G::RequestStatus::Success&&r.outcome.j1==m.request&&
       r.outcome.activation==source.tx[n].bound->id&&r.outcome.receipt==source.tx[n].receipt&&r.outcome.cost==m.cost);
   }
   auto changed=m.payload;changed[20]^=1;
   CHECK(G::queryRecoveredOutcome(*opened,m.key,m.key.scope,changed,active,durable).outcome.status==G::RequestStatus::Conflict);
   auto fresh=m.key.scope;++fresh.pawnGeneration;
   CHECK(G::queryRecoveredOutcome(*opened,m.key,fresh,m.payload,active,durable).outcome.status==G::RequestStatus::Expired);
   auto unrelated=m.key.scope;++unrelated.principal;
   CHECK(G::queryRecoveredOutcome(*opened,m.key,unrelated,m.payload,active,durable).outcome.status==G::RequestStatus::Reject);
 }
 CHECK(G::queryRecoveredOutcome(*opened,meta.key,meta.key.scope,meta.payload,
    std::make_shared<const J::BoundView>(*active),durable).outcome.status==G::RequestStatus::Pending);
 CHECK(!Q::fs::exists(dir/"5.record"));
 std::cout<<"PASS R2 JOINT historical active recovery: 4 actual J1/Box2D/F5 commits, 30 exact retained outcomes, no dispatch"<<std::endl;
}
static void lateIo(const Q::fs::path& dir,Source& source){
 namespace D=d32;
 const auto& id=source.id;auto meta=*source.tx[1].metadata;
 CHECK(!Q::fs::exists(dir)&&Q::fs::create_directory(dir));
 auto field=A::J1FieldOwner::create(id.config,id.registry,source.anchor->chunks(),id.fieldEpoch,
    [](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,id.active);
 CHECK(field);auto initial=field->diagnosticRoot();auto* fieldPtr=field.get();
 Q::Receipt initialReceipt;
 {
   using namespace std::chrono;
   Q::AsyncCommitGate gate(dir,policy,id,initial,3,milliseconds(1000));
   CHECK(gate.startNew(serverAccess,initial)==Q::Status::Ok);
   D::World world(id.domainEpoch);D::Key p1{1,1},p2{1,2};
   CHECK(world.capsule(p1,{-440,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
   CHECK(world.setPawn(p1)&&world.setPawn(p2));
   D::Session session(world,id.domainEpoch,{p1,p2});D::Coordinator clock(session,id.domainEpoch,1);
   auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
   D::terrain::JointRuntime runtime(std::move(field),std::move(renderer),initial,
      [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},
      A::scaledfixture::FixtureLimits(id.active),id.active,&gate);
   auto until=steady_clock::now()+seconds(30);
   auto pump=[&](){auto s=runtime.pump();CHECK(runtime.healthy()&&(s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady));return s;};
   CHECK(runtime.begin(id.domainEpoch,id.fieldEpoch,id.origin));
   while(!runtime.initialReady()){CHECK(steady_clock::now()<until);pump();std::this_thread::sleep_for(milliseconds(1));}
   CHECK(runtime.attach(clock));
   while(!runtime.initialStepReady()){CHECK(steady_clock::now()<until);pump();std::this_thread::sleep_for(milliseconds(1));}
   std::vector<D::Event> events;CHECK(runtime.step(clock.nextNative(),events).stepped);
   while(!runtime.interactive()){CHECK(steady_clock::now()<until);pump();std::this_thread::sleep_for(milliseconds(1));}
   auto base=runtime.bundle()->bound->finalRoot;
   auto receipt=gate.publishedReceipt(runtime.bundle()->bound);CHECK(receipt&&receipt->tx==1);initialReceipt=*receipt;
   auto adapterOwner=std::make_unique<G::RequestIdentity<>>(id.config.world,id.fieldEpoch,meta.key.scope.sessionEpoch,id.domainEpoch);
   auto& adapter=*adapterOwner;
   CHECK(adapter.bind(meta.key.scope));auto a=adapter.admit(meta.key,meta.key.scope,meta.payload,clock.tick());
   CHECK(a.execute&&a.outcome.j1.id==1&&adapter.beginDurable(meta.key,a.outcome.j1));
   auto staged=adapter.durableMetadata(meta.key,a.outcome.j1);CHECK(staged);meta=*staged;
   J::Request req;req.key=meta.request;req.authorityPlayer=meta.key.scope.principal;
   req.intentTick=meta.acceptedTick;req.baseTransaction=base->transaction();
   const auto& old=*source.tx[1].bound->source->base;const auto& next=*source.tx[1].bound->finalRoot;
   for(const auto& [key,ch]:old.chunks()){
      const auto& after=*next.chunks().at(key);
      for(uint16_t z=0;z<ch->side();++z)for(uint16_t x=0;x<ch->side();++x)
         if(ch->at(x,z)!=after.at(x,z)){CHECK(after.at(x,z)==0);req.cells.push_back({{key,x,z},base->chunks().at(key)->stamp(),ch->at(x,z)});}
   }
   CHECK(req.cells.size()==41&&gate.setRequestMetadata(meta));
   CHECK(runtime.submit(req).code==J::Code::Pending);
   while(pump()!=J::Code::Ok){CHECK(steady_clock::now()<until);std::this_thread::sleep_for(milliseconds(1));}
   // Give worker time to enter its deliberately slow I/O path, then consume
   // the reserved lead ticks well before the injected 1 s delay completes.
   std::this_thread::sleep_for(milliseconds(50));
   bool poisoned=false;
   for(int n=0;n<6;++n){
      auto step=runtime.step(clock.nextNative(),events);
      if(!runtime.healthy()){CHECK(step.code==J::Code::Poisoned);poisoned=true;break;}
      CHECK(step.stepped&&!step.committed);
   }
   CHECK(poisoned&&fieldPtr->diagnosticRoot()==base&&!runtime.bundle()&&!runtime.interactive()&&!gate.readyForAdmission());
   CHECK(!adapter.reject(meta.key,meta.request));
   CHECK(adapter.admit(meta.key,meta.key.scope,meta.payload,clock.tick()).outcome.status==G::RequestStatus::Pending);
   std::cout<<"R2 late IO missed seal: poisoned, live Tx1 unchanged, no Success/Cancelled"<<std::endl;
 }
 // Worker teardown joins the exact existing I/O job. Reopen separately:
 // the known ACK is Tx1; if the in-flight write reached disk, preserve Tx2.
 Q::Journal journal(dir,policy,id,initial,true);
 auto state=journal.recover(serverAccess,&initialReceipt);
 CHECK(state.status==Q::Status::Ok&&state.root&&state.root->transaction()==2&&!state.tail&&!state.needsManifest);
 CHECK(state.highestRequest==1&&state.find(meta.key)&&state.find(meta.key)->metadata==meta);
 auto found=state.find(meta.key);CHECK(found&&found->receipt.tx==2&&found->activation.content.request==meta.request);
 auto retryOwner=std::make_unique<G::RequestIdentity<>>(id.config.world,id.fieldEpoch,meta.key.scope.sessionEpoch,id.domainEpoch,state.highestRequest);
 auto& retry=*retryOwner;
 CHECK(retry.bind(meta.key.scope,state.sequenceHighwater(meta.key.scope)));
 for(int n=0;n<10;++n)CHECK(!retry.admit(meta.key,meta.key.scope,meta.payload,meta.acceptedTick).execute);
 CHECK(!Q::fs::exists(dir/"3.record"));
 std::cout<<"PASS late IO durable Tx2 preserved after poison; no double execution"<<std::endl;
}
int main(int argc,char** argv){
 CHECK(argc==4);
 const std::string mode=argv[1];const auto input=Q::fs::absolute(argv[2]).lexically_normal();
 const auto dir=Q::fs::absolute(argv[3]).lexically_normal();CHECK(input!=dir);
 Source source(input);auto& target=source.tx[3];auto& prior=source.tx[2];
 if(mode=="joint-recovery"){prefix(input,dir,4);jointRecovery(dir,source);return 0;}
 if(mode=="late-io"){lateIo(dir,source);return 0;}
 if(mode=="missing-ack-head"){
   prefix(input,dir,3);
   Q::Journal journal(dir,policy,source.id,source.anchor,true);
   CHECK(journal.recover(serverAccess,&target.receipt).status==Q::Status::Corrupt);
   CHECK(Q::fs::exists(dir/"3.commit")&&!Q::fs::exists(dir/"4.record"));
   std::cout<<"PASS missing acknowledged Tx4: fail closed against independently pinned receipt"<<std::endl;return 0;
 }
 if(mode=="baseline"){
   Q::Journal j(input,policy,source.id,source.anchor,true);
   auto state=j.recover(serverAccess,&target.receipt);sameHead(state,target);CHECK(!state.tail&&!state.needsManifest);
   CHECK(state.requests.size()==3);verifyCommitted(state,target);
   std::cout<<"R07 original archived WAL verified: Tx4, highwater3, exact external hashes and receipts"<<std::endl;return 0;
 }
 if(mode.rfind("crash-",0)==0){
   prefix(input,dir,3);
   Q::Fault fault=Q::Fault::None;
   if(mode=="crash-before")fault=Q::Fault::BeforePrepare;
   if(mode=="crash-partial")fault=Q::Fault::PartialRecord;
   if(mode=="crash-prepare")fault=Q::Fault::AfterPrepare;
   if(mode=="crash-durable")fault=Q::Fault::AfterCommit;
   if(mode=="crash-manifest")fault=Q::Fault::AfterManifest;
   if(fault!=Q::Fault::None){
      Q::Journal j(dir,policy,source.id,source.anchor,true);Q::Receipt receipt;
      auto status=j.append(serverAccess,target.bound->source->base,target.bound,receipt,fault,[&](Q::Fault point){
         CHECK(point==fault);std::cout<<"CRASH at F5 fault point "<<int(point)<<std::endl;
         std::_Exit(77); // no destructor/close/normal rollback
      },target.metadata);
      (void)status;CHECK(false);
   }
   CHECK(mode=="crash-published"||mode=="crash-ack");
   Q::DurableOwner owner(dir,policy,source.id,source.anchor,true);
   CHECK(owner.beginReplay(serverAccess,source.anchor,&prior.receipt)==Q::Status::Ok);
   auto live=source.anchor;
   for(uint64_t n=1;n<=3;++n){
      auto r=owner.nextReplay(serverAccess);CHECK(r&&r->bound->source->base==live);
      Q::Receipt receipt;CHECK(owner.persistBound(serverAccess,live,r->bound,receipt)==Q::Status::Ok);
      CHECK(owner.observePublished(serverAccess,r->bound,r->bound->finalRoot,receipt)==Q::Status::Ok);
      live=r->bound->finalRoot;
   }
   // Re-decode against the exact recovered live pointer, not a detached copy.
   auto raw=bytes(input/"4.record");auto e=Q::decode(raw,source.id,live,prior.receipt.record);CHECK(e);
   Q::Receipt receipt;CHECK(owner.persistBound(serverAccess,live,e->bound,receipt,Q::Fault::None,{},e->metadata)==Q::Status::Ok);
   CHECK(receipt==target.receipt&&owner.observePublished(serverAccess,e->bound,e->bound->finalRoot,receipt)==Q::Status::Ok);
   CHECK(owner.matchesPublished(serverAccess,e->bound));
   if(mode=="crash-ack"){
      auto b=Q::encodeWitnessV2(receipt,*source.id.registry);CHECK(b);
      // Independent, test-owned ACK witness outside TerrainJournal.
      auto ack=dir.parent_path()/(dir.filename().string()+".ack");
      CHECK(Q::writeFile(ack,*b));
   }
   std::cout<<"CRASH after F5 publication observation "<<(mode=="crash-ack"?"and external ACK witness":"before ACK")<<std::endl;
   std::_Exit(77);
 }
 if(mode=="corrupt-middle"){
   prefix(input,dir,4);
   auto p=dir/"2.record";auto raw=bytes(p);raw[200]^=1;
   {std::ofstream f(p,std::ios::binary|std::ios::trunc);CHECK(f.write(reinterpret_cast<const char*>(raw.data()),std::streamsize(raw.size())));}
   Q::Journal j(dir,policy,source.id,source.anchor,true);
   CHECK(j.recover(serverAccess,&target.receipt).status==Q::Status::Corrupt);
   CHECK(j.abort(serverAccess)==Q::Status::Corrupt&&j.finishCheckpoint(serverAccess)==Q::Status::Corrupt);
   CHECK(Q::fs::exists(dir/"4.commit")&&bytes(p)==raw);
   std::cout<<"PASS corrupted committed middle: fail closed, no rollback"<<std::endl;return 0;
 }
 CHECK(mode.rfind("recover-",0)==0);
 const bool pre=mode=="recover-before"||mode=="recover-partial"||mode=="recover-prepare";
 const bool noManifest=mode=="recover-durable";
 const bool ack=mode=="recover-ack";
 const auto& expected=pre?prior:target;
 {
   Q::Journal j(dir,policy,source.id,source.anchor,true);
   Q::Receipt witness=prior.receipt;
   if(ack){
      auto b=bytes(dir.parent_path()/(dir.filename().string()+".ack"));
      auto received=Q::decodeWitnessV2(b,*source.id.registry);CHECK(received&&*received==target.receipt);witness=*received;
   }
   auto state=j.recover(serverAccess,&witness);sameHead(state,expected);
   CHECK(state.tail==(mode=="recover-partial"||mode=="recover-prepare"));
   CHECK(state.needsManifest==noManifest);
   if(state.tail)CHECK(j.abort(serverAccess)==Q::Status::Ok);
   if(state.needsManifest)CHECK(j.finishCheckpoint(serverAccess)==Q::Status::Ok);
   state=j.recover(serverAccess,&witness);sameHead(state,expected);CHECK(!state.tail&&!state.needsManifest);
   if(pre){
      // A real uncommitted request may be retried under the same authenticated
      // scope, once, only after the journal proved the old head.
      auto& meta=*target.metadata;CHECK(!state.find(meta.key));
      G::RequestIdentity<> adapter(meta.request.world,meta.request.fieldEpoch,meta.key.scope.sessionEpoch,
         meta.key.scope.domainEpoch,state.highestRequest);
      CHECK(adapter.bind(meta.key.scope,state.sequenceHighwater(meta.key.scope)));
      auto a=adapter.admit(meta.key,meta.key.scope,meta.payload,meta.acceptedTick);
      CHECK(a.execute&&a.outcome.j1==meta.request);
      for(int n=0;n<10;++n)CHECK(!adapter.admit(meta.key,meta.key.scope,meta.payload,meta.acceptedTick).execute);
      Q::Receipt receipt;CHECK(j.append(serverAccess,target.bound->source->base,target.bound,receipt,Q::Fault::None,{},target.metadata)==Q::Status::Ok&&receipt==target.receipt);
   }else verifyCommitted(state,target);
   Q::Receipt duplicate;
   CHECK(j.append(serverAccess,target.bound->source->base,target.bound,duplicate,Q::Fault::None,{},target.metadata)==Q::Status::Duplicate&&duplicate==target.receipt);
   auto altered=*target.metadata;altered.payload[20]^=1;
   CHECK(j.append(serverAccess,target.bound->source->base,target.bound,duplicate,Q::Fault::None,{},altered)==Q::Status::Conflict);
   state=j.recover(serverAccess,&target.receipt);sameHead(state,target);verifyCommitted(state,target);
   CHECK(state.requests.size()==3&&!Q::fs::exists(dir/"5.record"));
 }
 std::cout<<"PASS "<<mode<<" head="<<expected.receipt.tx<<" finalTx4 exact root/ledger/request outcome; zero extra Tx"<<std::endl;
}
