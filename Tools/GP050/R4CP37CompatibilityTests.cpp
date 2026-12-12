#include "WorldField/GP050/CatchupCheckpoint.h"
#include "WorldField/GP050/DomainBoundaryRecord.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include <iostream>
#include <cstdlib>
namespace C=pwg::gp050::catchup;
namespace G=pwg::gp050;
namespace R=G::fresh;
namespace F=pwg::field;namespace Q=F::a2::f5;namespace W=F::a2::j3wire;namespace J=pwg::j1;
constexpr auto server=Q::P::Access::ServerInternal;
static unsigned checks=0;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}++checks;}while(false)
static bool policy(const Q::fs::path& p){
 auto a=::GetFileAttributesW(p.c_str());
 if(a==INVALID_FILE_ATTRIBUTES){auto e=::GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
 return !(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
static Q::Bytes bytes(const Q::fs::path& p){
 std::ifstream in(p,std::ios::binary);CHECK(in);return Q::Bytes(std::istreambuf_iterator<char>(in),{});
}
static J::Digest hex(std::string_view s){
 J::Digest d{};CHECK(s.size()==64);
 auto nib=[](char c){CHECK((c>='0'&&c<='9')||(c>='a'&&c<='f'));return unsigned(c<='9'?c-'0':c-'a'+10);};
 for(size_t n=0;n<32;++n)d[n]=uint8_t(nib(s[2*n])*16+nib(s[2*n+1]));
 return d;
}
static W::Identity identity(){
 F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
 auto active=F::a2::scaledfixture::SelectFixture(cfg,128);CHECK(active);
 auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 W::Identity id{cfg,reg,1,1,{{0,0},1,2},*active,true};CHECK(id.valid());return id;
}
// Actual J1B WAL, independently pinned CP23 report. Do not replay native pilot.
static const std::array<std::string_view,4> recordHashes{
 "99595806e0709635e86c6ef83b228703603c9c57587570b63dedf8b4cf83d71f",
 "f17bf41be5d4c7d87d9777a2d118fa307849560f1bcf9f6fa99eace5036cfe34",
 "1a49734238c61310ec0cacf2118cfe654fab9e3da6590b325e0c212862981fb7",
 "c186bf9a5dbe271a5779806378f31fa496ad8335631a41960bd43f9abe8c257a"};
static const std::array<std::string_view,4> rootHashes{
 "c6e8b0ff47dc28ce0eac56aa5416765cc2adec1969c067b8d12552bd4fd429f0",
 "e01b632fa02fe959205f2a4f5b264c5b24b3d2f0081387ec3a39daac7f40528e",
 "4a0e8e552d6f0843564574a02c3788e62234586997092e3bbba38bd5007570f8",
 "be6ccc4e612cd7dbf425507a9edfa5c130d989f57e797bc1033f37295a64423a"};
struct Source {
 W::Identity id=identity();J::Root anchor;std::array<Q::ReplayRecord,4> tx;
 explicit Source(const Q::fs::path& input){
   J::Root prior;J::Digest previous{};auto ledger=Q::emptyLedger(id);
   for(size_t n=0;n<4;++n){
      auto raw=bytes(input/(std::to_string(n+1)+".record"));CHECK(W::hash(raw)==hex(recordHashes[n]));
      if(!prior){
         W::Reader r{std::span<const uint8_t>(raw).subspan(176)};
         auto size=r.u(4);CHECK(r.ok&&size<=r.bytes.size()-r.pos);
         auto initial=C::Codec::decode(r.bytes.subspan(r.pos,size_t(size)),id,{},true);
         CHECK(initial.status==W::Status::Ok&&initial.value);
         anchor=prior=initial.value->bound()->source->base;
      }
      auto e=Q::decode(raw,id,prior,previous);CHECK(e&&W::rootHash(*e->bound->finalRoot)==hex(rootHashes[n]));
      auto next=Q::accumulate(ledger,e->bound->source->sink,id);CHECK(next);
      ledger=*next;previous=e->recordHash;prior=e->bound->finalRoot;
      tx[n]={e->bound,Q::Receipt{n+1,previous,W::rootHash(*prior),ledger},e->metadata};
      CHECK(Q::decodeWitnessV2(bytes(input/(std::to_string(n+1)+".manifest")),*id.registry)==tx[n].receipt);
   }
 }
};
static void prefix(const Q::fs::path& input,const Q::fs::path& dir,unsigned count){
 CHECK(!Q::fs::exists(dir)&&Q::fs::create_directory(dir));
 for(unsigned i=1;i<=count;++i)for(auto suffix:{".record",".commit",".manifest"}){
    auto f=std::to_string(i)+suffix;CHECK(Q::fs::copy_file(input/f,dir/f));
 }
}
template<class Poll>static auto wait(Poll poll){
 auto until=std::chrono::steady_clock::now()+std::chrono::seconds(30);
 for(;;){auto result=poll();if(result)return result;
    if(std::chrono::steady_clock::now()>=until){std::cerr<<"poll timeout"<<std::endl;std::exit(1);}
    std::this_thread::sleep_for(std::chrono::milliseconds(1));}
}
static J::BoundLease replay(Q::AsyncCommitGate& gate,Source& src,unsigned count){
 CHECK(gate.beginReplay(server,src.anchor,&src.tx[count-1].receipt)==Q::Status::Ok);
 J::BoundLease active;
 for(unsigned n=0;n<count;++n){
    auto row=gate.nextReplay();CHECK(row&&row->receipt==src.tx[n].receipt);
    CHECK(gate.schedule(row->bound));
    wait([&]()->std::optional<bool>{if(!gate.pollIO())std::exit(2);return gate.prepared(row->bound)?std::optional<bool>(true):std::nullopt;});
    CHECK(gate.published(row->bound,row->bound->finalRoot));
    wait([&]()->std::optional<bool>{if(!gate.pollIO())std::exit(2);return gate.publicationPending()?std::nullopt:std::optional<bool>(true);});
    active=row->bound;
 }
 CHECK(gate.publishedReceipt(active)==src.tx[count-1].receipt);return active;
}
static J::FieldAccounting accounting(const J::BoundLease& bound){
 J::FieldAccounting a{};a.rootCount=3;a.contentCount=1;
 a.rootChargeBytes=3*16*128*128*sizeof(F::MaterialId);a.contentChargeBytes=bound->source->chargedBytes;return a;
}
int main(int argc,char** argv){
 CHECK(argc==3);
 const auto input=Q::fs::absolute(argv[1]).lexically_normal();const auto scratch=Q::fs::absolute(argv[2]).lexically_normal();
 CHECK(input!=scratch&&Q::fs::create_directory(scratch));Source src(input);
 const auto dir=scratch/"compacted";prefix(input,dir,3);
 const auto head=src.tx[2].receipt;Q::RotationPin pin;Q::RotationTrustRecord activeTrust;
 {
    Q::AsyncCommitGate gate(dir,policy,src.id,src.anchor,90);
    auto active=replay(gate,src,3);
    auto fence=gate.retentionFence();CHECK(fence&&fence->matches(src.id));
    C::Budget budget{32*1024*1024,512*1024,3};
    C::Capture a(src.id,budget,fence),b(src.id,budget,fence),foreign(src.id,budget);
    C::TransferScope sa{G::ExactIdentity("actual-capture-A"),1,1,1,1},sb{G::ExactIdentity("actual-capture-B"),1,1,1,1};
    CHECK(a.capture(sa,src.tx[0].bound,src.tx[0].receipt,accounting(src.tx[0].bound))==C::Result::Accepted);
    CHECK(b.capture(sb,active,head,accounting(active))==C::Result::Accepted);
    CHECK(fence->retainedMinTx()==1&&!fence->freeze());
    auto wrong=foreign.freezeRetention();CHECK(wrong&&!gate.queueRotationPrepare(server,active,head,wrong));
    CHECK(a.release(sa)&&fence->retainedMinTx()==3&&!a.freezeRetention());
    auto detached=b.retentionHold();CHECK(detached&&detached->minimum()==3);
    CHECK(b.release(sb)&&!b.retainedMinTx()&&fence->retainedMinTx()==3&&!fence->freeze());
    // Detached worker release from another thread; the owner alone mutates fence.
    bool deniedOther=false;std::thread t([&]{deniedOther=!fence->freeze();detached.reset();});t.join();
    CHECK(deniedOther&&!fence->retainedMinTx());
    auto lease=fence->freeze();CHECK(lease&&fence->owns(lease)&&!fence->owns(wrong));
    ++sa.generation;++sa.serial;
    CHECK(a.capture(sa,active,head,accounting(active))==C::Result::Rejected);
    CHECK(gate.queueRotationPrepare(server,active,head,std::move(lease)));
    CHECK(gate.rotationPending()&&!gate.setRequestMetadata(*src.tx[3].metadata)&&!gate.schedule(active));
    auto prepared=wait([&]{return gate.pollRotationPrepared();});CHECK(prepared->status==Q::Status::Ok&&prepared->pin);pin=*prepared->pin;
    // Canonical durable EXTERNAL prepared pin (not inside TerrainJournal).
    Q::RotationTrustRecord record{1,{{},pin}};
    auto external=Q::encodeRotationTrust(record,src.id);CHECK(external);
    auto path=scratch/"supervisor-prepared.pin";CHECK(Q::writeFile(path,*external));
    CHECK(Q::decodeRotationTrust(bytes(path),src.id,1)==record);
    CHECK(!Q::decodeRotationTrust(*external,src.id,2));
    auto wrongIdentity=src.id;++wrongIdentity.domainEpoch;
    CHECK(!Q::decodeRotationTrust(*external,wrongIdentity,1));
    auto malformed=*external;malformed.back()^=1;CHECK(!Q::decodeRotationTrust(malformed,src.id,1));
    CHECK(!Q::encodeRotationTrust(Q::RotationTrustRecord{11,{pin,pin}},src.id));
    auto otherPin=record;otherPin.pins.prepared->checkpoint[0]^=1;CHECK(!gate.queueRotationCommit(server,otherPin));
    auto wrongSerial=record;++wrongSerial.generation;CHECK(!gate.queueRotationCommit(server,wrongSerial));
    CHECK(gate.queueRotationCommit(server,record));CHECK(wait([&]{return gate.pollRotationCommit();})==Q::Status::Ok);
    CHECK(gate.rotationPending()&&!gate.cancelRotation()&&!gate.setRequestMetadata(*src.tx[3].metadata)&&!fence->freeze());
    CHECK(a.capture(sa,active,head,accounting(active))==C::Result::Rejected);
    activeTrust={2,{pin,{}}};
    CHECK(!gate.confirmRotationActive(server,record)&&!gate.confirmRotationActive(server,Q::RotationTrustRecord{3,{pin,{}}}));
    auto activeBytes=Q::encodeRotationTrust(activeTrust,src.id);CHECK(activeBytes);
    auto activePath=scratch/"supervisor-active.pin";CHECK(Q::writeFile(activePath,*activeBytes));
    CHECK(Q::decodeRotationTrust(bytes(activePath),src.id,2)==activeTrust);
    CHECK(gate.confirmRotationActive(server,activeTrust));
    CHECK(!gate.rotationPending()&&gate.publishedReceipt(active)==head);
    CHECK(a.capture(sa,active,head,accounting(active))==C::Result::Accepted&&a.release(sa));
    std::cout<<"CP37 retention authority + external prepared pin PASS"<<std::endl;
 }
 // A crash before external promotion: PREPARED can inspect, but cannot
 // admit. Supervisor reconciles exact recovered rotation with durable pin.
 {
    auto pending=Q::decodeRotationTrust(bytes(scratch/"supervisor-prepared.pin"),src.id,1);CHECK(pending);
    Q::AsyncCommitGate gate(dir,policy,src.id,src.anchor,90,{}, {},*pending);
    auto state=gate.inspect(server,&head);CHECK(state.status==Q::Status::Ok&&state.rotation==pin);
    CHECK(!gate.queueCompactedInstall(server,head,state.compactedBound)&&!gate.readyForAdmission());
 }
 // Confirm only a worker-inspected exact compacted bound (not a copied pointer).
 {
    Q::AsyncCommitGate gate(dir,policy,src.id,src.anchor,90,{}, {},activeTrust);
    auto state=gate.inspect(server,&head);CHECK(state.status==Q::Status::Ok&&state.compactedBound&&state.rotation==pin);
    auto copy=std::make_shared<const J::BoundView>(*state.compactedBound);
    CHECK(!gate.queueCompactedInstall(server,head,copy)&&!gate.readyForAdmission());
    CHECK(gate.queueCompactedInstall(server,head,state.compactedBound));
    CHECK(wait([&]{return gate.pollCompactedInstall();})==Q::Status::Ok&&gate.publishedReceipt(state.compactedBound)==head);
 }
 // Actual CP37 R3 checkpoint contracts with compacted archived Tx3. Fresh
 // successor is intentionally synthetic, same canonical Tx4 raster; no UE.
 auto nextId=src.id;nextId.domainEpoch=2;
 R::Domain archived{src.tx[2].metadata->key.scope.sessionEpoch,1},live{G::ExactIdentity("CP37-R4-fresh"),2};
 const auto tick=src.tx[2].bound->finalRoot->tick(),base=tick+1;constexpr int64_t nativeBase=19;
 auto plan=R::VerifiedDomainBoundary::createExpected(head,src.id,nextId,archived,live,tick,base,nativeBase,src.tx[2].metadata->request.id);
 CHECK(plan&&plan->matchesCheckpoint(archived.session,1,live.session,2,base,nativeBase));
 Q::Receipt mixedReceipt;
 {
    Q::AsyncCommitGate gate(dir,policy,src.id,src.anchor,90,{},plan,activeTrust);
    CHECK(!gate.retentionFence()&&gate.checkpointScope(archived.session,1,live.session,2,base,nativeBase));
    CHECK(!gate.checkpointScope(archived.session,1,live.session,2,base,nativeBase+1));
    CHECK(gate.queueCheckpoint(server,head));auto state=wait([&]{return gate.pollCheckpoint();});
    CHECK(state->status==Q::Status::Ok&&state->rotation==pin&&state->boundaryPrior==state->compactedBound);
    auto b=state->boundaryPrior;CHECK(b&&gate.checkpointReady(b,head)&&!gate.readyForAdmission());
    auto wrong=std::make_shared<const J::BoundView>(*b);
    CHECK(!gate.checkpointReady(wrong,head)&&!gate.queueCheckpointInstall(server,head,src.tx[2].bound->finalRoot));
    CHECK(gate.queueCheckpointInstall(server,head,b->finalRoot));
    CHECK(wait([&]{return gate.pollCheckpointInstall();})==Q::Status::Ok);
    CHECK(gate.recoveredHead(b)&&gate.publishedReceipt(b)==head&&!gate.publishedMetadata(b));
    auto foreign=std::make_shared<Q::RetentionFence>(src.id);
    CHECK(!gate.queueRotationPrepare(server,b,head,foreign->freeze()));
    CHECK(!gate.queueRotationPrune(server,b,head,foreign->freeze()));
    auto content=std::make_shared<J::ContentView>(*src.tx[3].bound->source);
    content->base=b->finalRoot;content->id.request.domainEpoch=2;
    content->id.digest=F::a2::j1prep::canonicalDigest(*content);
    auto a=src.tx[3].bound->id;a.content=content->id;
    auto map=R::FrameMap::create(archived,live,tick,base,nativeBase);CHECK(map);
    auto native=map->native(live,a.completedDomainTick);CHECK(native);a.nativeOutputFrame=*native;
    J::BoundLease synthetic=std::make_shared<const J::BoundView>(J::BoundView{a,content,src.tx[3].bound->finalRoot});
    auto meta=*src.tx[3].metadata;meta.request=a.content.request;meta.key.scope.sessionEpoch=live.session;
    meta.key.scope.domainEpoch=2;meta.key.scope.connectionIncarnation=G::ExactIdentity("CP37-R4-conn");meta.key.scope.pawnGeneration=3;
    meta.key.sequence=1;meta.acceptedTick=std::max(base,meta.acceptedTick);
    auto outer=plan->encodeBoundary(b,synthetic,meta);CHECK(outer);
    auto decoded=plan->decodeBoundary(*outer,b);CHECK(decoded&&decoded->metadata==meta);
    CHECK(gate.setRequestMetadata(meta)&&gate.schedule(decoded->bound));
    wait([&]()->std::optional<bool>{if(!gate.pollIO())std::exit(2);return gate.prepared(decoded->bound)?std::optional<bool>(true):std::nullopt;});
    CHECK(gate.published(decoded->bound,decoded->bound->finalRoot));
    wait([&]()->std::optional<bool>{if(!gate.pollIO())std::exit(2);return gate.publicationPending()?std::nullopt:std::optional<bool>(true);});
    auto receipt=gate.publishedReceipt(decoded->bound);
    CHECK(receipt&&receipt->tx==4&&receipt->root==src.tx[3].receipt.root&&receipt->ledger==src.tx[3].receipt.ledger&&receipt->record==W::hash(*outer));
    mixedReceipt=*receipt;CHECK(gate.publishedMetadata(decoded->bound)==meta);
    CHECK(!gate.queueRotationPrepare(server,decoded->bound,*receipt,foreign->freeze()));
    CHECK(!gate.queueRotationPrune(server,decoded->bound,*receipt,foreign->freeze()));
 }
 {
    Q::Journal journal(dir,policy,src.id,src.anchor,true,plan,Q::RotationTrust{pin,{}});
    auto recovered=journal.recover(server,&mixedReceipt);
    CHECK(recovered.status==Q::Status::Ok&&recovered.rotation==pin&&recovered.root->transaction()==4&&recovered.lastRecord==mixedReceipt.record);
    CHECK(recovered.boundaryPrior==recovered.compactedBound&&recovered.highestRequest==src.tx[3].metadata->request.id);
    for(size_t n=0;n<3;++n)CHECK(recovered.witnesses[n]==src.tx[n].receipt);
    CHECK(recovered.witnesses.back()==mixedReceipt&&recovered.requests.back().metadata.key.scope.domainEpoch==2);
 }
 {
    auto unsupported=pin;unsupported.head=mixedReceipt;
    Q::Journal journal(dir,policy,src.id,src.anchor,true,plan,Q::RotationTrust{pin,unsupported});
    CHECK(journal.recover(server,&mixedReceipt).status==Q::Status::Corrupt);
 }
 {
    Q::Journal journal(dir,policy,src.id,src.anchor,true,{},Q::RotationTrust{pin,{}});
    CHECK(journal.recover(server,&mixedReceipt).status==Q::Status::Corrupt);
 }
 CHECK(Q::fs::exists(dir/"3.rotation")&&Q::fs::exists(dir/"4.record")&&!Q::fs::exists(dir/"4.rotation"));
 std::cout<<"CP37 archived compaction -> exact R3 checkpoint -> synthetic mixed successor; unsupported mixed rotation denied PASS; "<<checks<<" checks"<<std::endl;
}
