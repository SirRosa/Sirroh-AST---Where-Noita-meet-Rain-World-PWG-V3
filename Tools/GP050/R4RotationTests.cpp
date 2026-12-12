#include "WorldField/GP050/CatchupCheckpoint.h"
#include "WorldField/GP050/RecoveredOutcome.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include <iostream>
#include <cstdlib>
namespace C=pwg::gp050::catchup;
namespace F=pwg::field;namespace Q=F::a2::f5;namespace W=F::a2::j3wire;namespace J=pwg::j1;namespace P=PWGv3Persistence;
constexpr auto server=P::Access::ServerInternal;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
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
// Independent CP23/J1B report pins, not hashes derived from the disk under test.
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
   CHECK(tx[3].receipt.ledger.generalized()->count==2);
 }
};
static void prefix(const Q::fs::path& input,const Q::fs::path& dir,unsigned count){
 CHECK(!Q::fs::exists(dir)&&Q::fs::create_directory(dir));
 for(unsigned i=1;i<=count;++i)for(auto suffix:{".record",".commit",".manifest"}){
    auto f=std::to_string(i)+suffix;CHECK(Q::fs::copy_file(input/f,dir/f));
 }
}
static size_t files(const Q::fs::path& dir){
 size_t n=0;for(auto& x:Q::fs::directory_iterator(dir))if(x.path().filename()!=".writer.lock")++n;return n;
}
static uintmax_t diskBytes(const Q::fs::path& dir){
 uintmax_t n=0;for(auto& x:Q::fs::directory_iterator(dir))n+=x.file_size();return n;
}
static J::BoundLease replay(Q::DurableOwner& owner,Source& src,unsigned count){
 CHECK(owner.beginReplay(server,src.anchor,&src.tx[count-1].receipt)==Q::Status::Ok);
 auto live=src.anchor;J::BoundLease bound;
 for(unsigned n=0;n<count;++n){
    auto row=owner.nextReplay(server);CHECK(row&&row->receipt==src.tx[n].receipt&&row->bound->source->base==live);
    Q::Receipt receipt;CHECK(owner.persistBound(server,live,row->bound,receipt)==Q::Status::Ok&&receipt==row->receipt);
    CHECK(owner.observePublished(server,row->bound,row->bound->finalRoot,receipt)==Q::Status::Ok);
    bound=row->bound;live=bound->finalRoot;
 }
 CHECK(owner.matchesPublished(server,bound));return bound;
}
static void verify(const Q::Recovery& state,Source& src,unsigned count,bool rotated){
 CHECK(state.status==Q::Status::Ok&&state.root&&state.root->transaction()==count&&!state.tail&&!state.needsManifest);
 CHECK(W::rootHash(*state.root)==src.tx[count-1].receipt.root&&state.ledger==src.tx[count-1].receipt.ledger&&state.lastRecord==src.tx[count-1].receipt.record);
 CHECK(bool(state.rotation)==rotated&&state.highestRequest==count-1&&state.witnesses.size()==count&&state.requests.size()==count-1);
 for(unsigned n=0;n<count;++n){
    CHECK(state.witnesses[n]==src.tx[n].receipt);
    if(n){const auto& m=*src.tx[n].metadata;auto found=state.find(m.key);CHECK(found&&found->metadata==m&&found->receipt==src.tx[n].receipt&&found->activation==src.tx[n].bound->id);
       CHECK(state.sequenceHighwater(m.key.scope)>=m.key.sequence);}
 }
}
static Q::fs::path pinPath(const Q::fs::path& dir,unsigned tx){return dir.parent_path()/(dir.filename().string()+"-"+std::to_string(tx)+".trusted");}
static void savePin(const Q::fs::path& dir,const Q::RotationPin& pin){
 CHECK(Q::writeFile(pinPath(dir,unsigned(pin.head.tx)),pin.checkpoint));
}
static Q::RotationPin loadPin(const Q::fs::path& dir,Source& src,unsigned tx){
 auto data=bytes(pinPath(dir,tx));CHECK(data.size()==32);Q::RotationPin p{src.tx[tx-1].receipt,{}};
 std::copy(data.begin(),data.end(),p.checkpoint.begin());return p;
}
int main(int argc,char** argv){
 CHECK(argc==4);
 const std::string mode=argv[1];const auto input=Q::fs::absolute(argv[2]).lexically_normal();const auto dir=Q::fs::absolute(argv[3]).lexically_normal();
 CHECK(input!=dir);Source src(input);auto& last=src.tx[3].receipt;
 if(mode=="worker"){
   prefix(input,dir,4);
   Q::RotationPin pin;
   auto until=std::chrono::steady_clock::now()+std::chrono::seconds(30);
   auto pause=[&](){CHECK(std::chrono::steady_clock::now()<until);std::this_thread::sleep_for(std::chrono::milliseconds(1));};
   {
     Q::AsyncCommitGate gate(dir,policy,src.id,src.anchor,90);
     CHECK(gate.beginReplay(server,src.anchor,&last)==Q::Status::Ok);
     J::BoundLease active;
     for(unsigned n=0;n<4;++n){
       auto row=gate.nextReplay();CHECK(row&&row->receipt==src.tx[n].receipt);
       CHECK(gate.schedule(row->bound));
       while(!gate.prepared(row->bound)){CHECK(gate.pollIO());pause();}
       CHECK(gate.published(row->bound,row->bound->finalRoot));
       while(gate.publicationPending()){CHECK(gate.pollIO());pause();}
       active=row->bound;
     }
     CHECK(gate.publishedReceipt(active)==last&&gate.recoveredHead(active));
     C::Capture cap(src.id,{32*1024*1024,512*1024,3},gate.retentionFence());
     C::TransferScope scope{pwg::gp050::ExactIdentity("worker-R4"),1,1,1,1};
     J::FieldAccounting accounting{};accounting.rootCount=3;accounting.contentCount=1;
     accounting.rootChargeBytes=3*16*128*128*sizeof(F::MaterialId);accounting.contentChargeBytes=active->source->chargedBytes;
     auto lease=cap.freezeRetention();CHECK(lease);
     CHECK(gate.queueRotationPrepare(server,active,last,std::move(lease)));
     CHECK(gate.rotationPending()&&gate.publishedReceipt(active)==last);
     CHECK(!gate.setRequestMetadata(*src.tx[3].metadata)&&!gate.schedule(active));
     CHECK(!cap.freezeRetention()&&cap.capture(scope,active,last,accounting)==C::Result::Rejected);
     std::optional<Q::AsyncCommitGate::RotationPrepared> prepared;
     while(!(prepared=gate.pollRotationPrepared()))pause();
     CHECK(prepared->status==Q::Status::Ok&&prepared->pin);pin=*prepared->pin;
     auto wrong=pin;wrong.checkpoint[0]^=1;CHECK(!gate.queueRotationCommit(server,Q::RotationTrustRecord{1,{{},wrong}}));
     savePin(dir,pin);
     CHECK(gate.queueRotationCommit(server,Q::RotationTrustRecord{1,{{},pin}})&&!gate.cancelRotation());
     std::optional<Q::Status> status;while(!(status=gate.pollRotationCommit()))pause();
     CHECK(*status==Q::Status::Ok&&gate.rotationPending());
     CHECK(gate.confirmRotationActive(server,Q::RotationTrustRecord{2,{pin,{}}}));
     CHECK(!gate.rotationPending()&&gate.publishedReceipt(active)==last);
     CHECK(cap.capture(scope,active,last,accounting)==C::Result::Accepted);
     CHECK(cap.release(scope)&&files(dir)==2);
   }
   {
     Q::AsyncCommitGate gate(dir,policy,src.id,src.anchor,90,{}, {},Q::RotationTrustRecord{2,{pin,{}}});
     auto state=gate.inspect(server,&last);verify(state,src,4,true);
     CHECK(!gate.readyForAdmission()&&state.compactedBound);
     CHECK(gate.queueCompactedInstall(server,last,state.compactedBound));
     CHECK(!gate.readyForAdmission());
     std::optional<Q::Status> result;while(!(result=gate.pollCompactedInstall()))pause();
     CHECK(*result==Q::Status::Ok&&gate.publishedReceipt(state.compactedBound)==last&&gate.recoveredHead(state.compactedBound));
     C::Capture cap(src.id,{32*1024*1024,512*1024,3},gate.retentionFence());
     CHECK(gate.queueRotationPrune(server,state.compactedBound,last,cap.freezeRetention()));
     result.reset();while(!(result=gate.pollRotationCommit()))pause();
     CHECK(*result==Q::Status::Ok&&files(dir)==2);
   }
   std::cout<<"PASS sole F5 worker prepare/commit/prune, admission/capture fence, explicit compacted install"<<std::endl;return 0;
 }
 if(mode=="baseline"){
   Q::Journal j(input,policy,src.id,src.anchor,true);verify(j.recover(server,&last),src,4,false);std::cout<<"J1B pins PASS"<<std::endl;return 0;
 }
 if(mode.rfind("crash-",0)==0||mode=="rotate"||mode=="repeat"){
   const unsigned count=mode=="repeat"?3:4;auto& head=src.tx[count-1].receipt;
   prefix(input,dir,count);auto before=diskBytes(dir);
   C::Capture cap(src.id,{32*1024*1024,512*1024,3});
   Q::DurableOwner owner(dir,policy,src.id,src.anchor,true);
   CHECK(!owner.prepareRotation(server,src.tx[count-1].bound,head,cap.freezeRetention()));
   auto active=replay(owner,src,count);
   // Active base1 plus all tail through the chosen head prohibits rotation.
   C::TransferScope scope{pwg::gp050::ExactIdentity("J1B-R4"),1,1,1,1};
   J::FieldAccounting accounting{};accounting.rootCount=3;accounting.contentCount=1;
   accounting.rootChargeBytes=3*16*128*128*sizeof(F::MaterialId);accounting.contentChargeBytes=src.tx[0].bound->source->chargedBytes;
   CHECK(cap.capture(scope,src.tx[0].bound,src.tx[0].receipt,accounting)==C::Result::Accepted);
   for(unsigned n=1;n<count;++n){
      auto delta=C::Codec::encode(src.tx[n].bound,W::Kind::Delta,src.id.active,true);CHECK(delta);
      CHECK(cap.observe(scope,src.tx[n].bound,src.tx[n].receipt,std::make_shared<const Q::Bytes>(*delta))==C::Result::Accepted);
   }
   CHECK(cap.retainedMinTx()==1&&cap.head()==head&&!cap.freezeRetention());
   CHECK(!owner.prepareRotation(server,active,head,{})&&files(dir)==3*count);
   CHECK(cap.release(scope));auto lease=cap.freezeRetention();CHECK(lease);
   ++scope.generation;++scope.serial;CHECK(cap.capture(scope,active,head,accounting)==C::Result::Rejected);
   auto pin=owner.prepareRotation(server,active,head,lease);CHECK(pin&&pin->head==head);
   CHECK(files(dir)==3*count+1);verify(owner.inspect(server,&head),src,count,false);
   if(mode=="rotate"){
      auto altered=*pin;altered.checkpoint[0]^=1;CHECK(owner.commitRotation(server,active,altered,lease)==Q::Status::Corrupt);
      CHECK(files(dir)==3*count+1&&!Q::fs::exists(dir/"4.rotation"));
      std::cout<<"BAD PIN denied; preserved original files"<<std::endl;return 0;
   }
   savePin(dir,*pin);
   Q::RotationFault fault=Q::RotationFault::None;
   if(mode=="crash-before")fault=Q::RotationFault::BeforeMarker;
   if(mode=="crash-after")fault=Q::RotationFault::AfterMarker;
   if(mode=="crash-prune")fault=Q::RotationFault::DuringPrune;
   if(fault!=Q::RotationFault::None){
      owner.commitRotation(server,active,*pin,lease,fault,[&](Q::RotationFault point){
         CHECK(point==fault);std::cout<<"CRASH at rotation boundary "<<int(point)<<std::endl;std::_Exit(77);
      });
      CHECK(false);
   }
   CHECK(mode=="repeat");
   CHECK(owner.commitRotation(server,active,*pin,lease)==Q::Status::Ok);
   CHECK(files(dir)==2&&diskBytes(dir)<before);
   auto state=owner.inspect(server,&head);verify(state,src,3,true);CHECK(state.rotation==pin);
   for(unsigned n=0;n<3;++n)verify(owner.inspect(server,&src.tx[n].receipt),src,3,true);
   // Same existing owner can append the next actual J1B mutation with the
   // original F5 chain digest, not a fabricated new transaction.
   lease.reset();CHECK(cap.capture(scope,active,head,accounting)==C::Result::Accepted);
   auto e=Q::decode(bytes(input/"4.record"),src.id,active->finalRoot,head.record);CHECK(e&&e->metadata);
   Q::Receipt receipt;
   CHECK(owner.persistBound(server,active->finalRoot,e->bound,receipt,Q::Fault::None,{},e->metadata)==Q::Status::Ok&&receipt==last);
   CHECK(owner.observePublished(server,e->bound,e->bound->finalRoot,receipt)==Q::Status::Ok);active=e->bound;
   auto delta=C::Codec::encode(active,W::Kind::Delta,src.id.active,true);CHECK(delta);
   CHECK(cap.observe(scope,active,last,std::make_shared<const Q::Bytes>(*delta))==C::Result::Accepted);
   CHECK(!cap.freezeRetention()&&!owner.prepareRotation(server,active,last,{}));
   CHECK(cap.release(scope));lease=cap.freezeRetention();CHECK(lease);
   verify(owner.inspect(server,&last),src,4,true);
   auto nextPin=owner.prepareRotation(server,active,last,lease);CHECK(nextPin&&nextPin->head==last);
   savePin(dir,*nextPin);
   CHECK(owner.commitRotation(server,active,*nextPin,lease)==Q::Status::Ok);
   CHECK(files(dir)==2&&!Q::fs::exists(dir/"3.rotation")&&!Q::fs::exists(dir/"3.checkpoint"));
   auto recovered=owner.inspect(server,&last);verify(recovered,src,4,true);
   CHECK(recovered.rotation==nextPin&&recovered.highestRequest==3);
   std::cout<<"PASS repeated rotation Tx3 -> append Tx4 -> rotate Tx4; retained files="<<files(dir)<<" bytes="<<diskBytes(dir)<<std::endl;
   return 0;
 }
 if(mode.rfind("recover-",0)==0||mode=="recover-repeat"){
   const auto pin=loadPin(dir,src,4);
   const bool before=mode=="recover-before";
   Q::RotationTrust trust;
   if(mode=="recover-repeat")trust.active=pin;
   else trust.prepared=pin;
   {
      Q::Journal denied(dir,policy,src.id,src.anchor,true);
      auto v=denied.recover(server,&last);CHECK(v.status==(before?Q::Status::Ok:Q::Status::Corrupt));
   }
   C::Capture cap(src.id,{32*1024*1024,512*1024,3});
   Q::DurableOwner owner(dir,policy,src.id,src.anchor,true,{},trust);
   auto state=owner.inspect(server,&last);verify(state,src,4,!before);
   auto lease=cap.freezeRetention();CHECK(lease);
   CHECK(owner.pruneRotation(server,src.tx[3].bound,last,lease)==Q::Status::Denied);
   J::BoundLease active;
   if(before){
       CHECK(files(dir)==13&&!Q::fs::exists(dir/"4.rotation"));
       active=replay(owner,src,4);
       auto p=owner.prepareRotation(server,active,last,lease);CHECK(p==pin);
       CHECK(owner.commitRotation(server,active,pin,lease)==Q::Status::Ok);
   }else{
       CHECK(state.compactedBound&&state.compactedBound->id==src.tx[3].bound->id);
       CHECK(owner.beginReplay(server,src.anchor,&last)==Q::Status::NotReady);
       active=state.compactedBound;
       // Explicit portable confirmation seam; NOT evidence of native R3 activation.
       CHECK(owner.confirmCompacted(server,last,active)==Q::Status::Ok);
       CHECK(owner.pruneRotation(server,active,last,lease)==Q::Status::Ok);
   }
   CHECK(files(dir)==2);
   verify(owner.inspect(server,&last),src,4,true);
   for(unsigned n=0;n<4;++n)verify(owner.inspect(server,&src.tx[n].receipt),src,4,true);
   auto wrong=last;wrong.root[0]^=1;CHECK(owner.inspect(server,&wrong).status==Q::Status::Corrupt);
   std::cout<<"PASS "<<mode<<" exact Tx4, all original ACKs/metadata/highwater preserved, 2 retained files, "<<diskBytes(dir)<<" bytes"<<std::endl;
   return 0;
 }
 if(mode=="dedup"){
   auto pin=loadPin(dir,src,4);
   Q::Journal journal(dir,policy,src.id,src.anchor,true,{},Q::RotationTrust{pin,{}});
   auto state=journal.recover(server,&last);verify(state,src,4,true);
   for(unsigned n=1;n<4;++n){
      auto& row=src.tx[n];Q::Receipt duplicate;
      CHECK(journal.append(server,row.bound->source->base,row.bound,duplicate,Q::Fault::None,{},row.metadata)==Q::Status::Duplicate&&duplicate==row.receipt);
      auto changed=*row.metadata;changed.payload[20]^=1;
      CHECK(journal.append(server,row.bound->source->base,row.bound,duplicate,Q::Fault::None,{},changed)==Q::Status::Conflict);
   }
   CHECK(files(dir)==2&&!Q::fs::exists(dir/"5.record"));
   std::cout<<"PASS retired prefix exact duplicate receipts / changed payload Conflict"<<std::endl;return 0;
 }
 if(mode=="corrupt"){
   auto pin=loadPin(dir,src,4);
   auto raw=bytes(dir/"4.checkpoint");raw[100]^=1;raw.resize(raw.size()-32);
   W::Writer w;w.bytes=raw;Q::seal(w);
   // Re-sealed malicious change still fails external pin.
   {std::ofstream f(dir/"4.checkpoint",std::ios::binary|std::ios::trunc);CHECK(f.write(reinterpret_cast<const char*>(w.bytes.data()),std::streamsize(w.bytes.size())));}
   Q::Journal journal(dir,policy,src.id,src.anchor,true,{},Q::RotationTrust{pin,{}});
   CHECK(journal.recover(server,&last).status==Q::Status::Corrupt);
   CHECK(Q::fs::exists(dir/"4.rotation")&&files(dir)==2);
   std::cout<<"PASS resealed altered compacted checkpoint fail closed"<<std::endl;return 0;
 }
 return 3;
}
