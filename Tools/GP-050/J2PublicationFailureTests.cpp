// Exact CP40 J2 transport publication classification regression.
// Actual independently pinned I1K Tx1/Tx2 content; native publication is a
// simulated trusted owner callback, never a proof of native join or NP.
#include "Physics2D/GP020Terrain/J3GP050JoinTransport32.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include <fstream>
#include <iostream>
#include <source_location>
namespace X=d32::terrain::j3::gp050join;namespace T=d32::terrain::j3;
namespace C=X::C;namespace F=pwg::field;namespace Q=X::F;namespace W=X::W;namespace J=X::J;
using namespace std::chrono;
static size_t checks=0;
static void check(bool v,const std::source_location where=std::source_location::current()){
 if(!v)throw std::runtime_error("check "+std::to_string(checks+1)+" line "+std::to_string(where.line()));++checks;
}
static Q::Bytes read(const Q::fs::path& p){
 std::ifstream in(p,std::ios::binary);if(!in)throw std::runtime_error("input unavailable");return Q::Bytes(std::istreambuf_iterator<char>(in),{});
}
static J::Digest hex(std::string_view s){
 J::Digest d{};check(s.size()==64);auto nibble=[](char c){if(c>='0'&&c<='9')return unsigned(c-'0');if(c>='a'&&c<='f')return unsigned(c-'a'+10);throw std::runtime_error("hex");};
 for(size_t n=0;n<d.size();++n)d[n]=uint8_t(nibble(s[2*n])*16+nibble(s[2*n+1]));return d;
}
int main(int argc,char** argv){
 try{
  check(argc==2);Q::fs::path dir(argv[1]);
  auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
  F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
  auto active=F::a2::scaledfixture::SelectFixture(cfg,128);check(bool(reg)&&bool(active));
  W::Identity id{cfg,reg,1,1,{{0,0},1,2},*active,true};check(id.valid());
  const std::array<std::string_view,2> records{
   "e6e631d2acc47a81a1322d4a197a7a1ebe49b5d23064b44b8d3826db510b5e4d",
   "86cf7b5e37944f82626940cf8d5012f19e74c1e93261e17473be6f985706cd26"};
  const std::array<std::string_view,2> roots{
   "c6e8b0ff47dc28ce0eac56aa5416765cc2adec1969c067b8d12552bd4fd429f0",
   "35309459b875c3ebb35a1610fa680504bd5f3961fa9a6134e7f3644872c53036"};
  std::array<J::BoundLease,2> bounds;std::array<Q::Receipt,2> receipts;std::array<C::Payload,2> payloads;
  J::Root prior;J::Digest previous{};auto ledger=Q::emptyLedger(id);
  for(size_t n=0;n<2;++n){
   auto base=std::to_string(n+1);auto raw=read(dir/(base+".record"));
   check(W::hash(raw)==hex(records[n])&&Q::sealed(raw));
   W::Reader reader{std::span<const uint8_t>(raw).subspan(176)};
   auto size=reader.u(4);check(reader.ok&&size<=reader.bytes.size()-reader.pos);
   auto packet=reader.bytes.subspan(reader.pos,size_t(size));
   payloads[n]=std::make_shared<const Q::Bytes>(packet.begin(),packet.end());
   if(!prior){auto initial=C::Codec::decode(packet,id,{},true);check(initial.status==W::Status::Ok&&bool(initial.value));prior=initial.value->bound()->source->base;}
   auto decoded=Q::decode(raw,id,prior,previous);check(bool(decoded));bounds[n]=decoded->bound;
   check(W::rootHash(*bounds[n]->finalRoot)==hex(roots[n]));
   auto next=Q::accumulate(ledger,bounds[n]->source->sink,id);check(bool(next));ledger=*next;
   receipts[n]={uint64_t(n+1),hex(records[n]),hex(roots[n]),ledger};
   auto manifest=Q::decodeWitnessV2(read(dir/(base+".manifest")),*reg);check(manifest&&*manifest==receipts[n]);
   check(read(dir/(base+".commit"))==Q::marker(Q::CommitMagic,receipts[n].tx,receipts[n].record,receipts[n].root,ledger));
   prior=bounds[n]->finalRoot;previous=receipts[n].record;
  }
  auto account=[&](size_t n){J::FieldAccounting a{};a.rootCount=3;a.contentCount=1;
   a.rootChargeBytes=active->cells()*sizeof(F::MaterialId)*3;a.contentChargeBytes=bounds[n]->source->chargedBytes;return a;};
  const auto t=X::Clock::time_point{}+seconds(1000);
  const X::Pin pin{{pwg::gp050::ExactIdentity("J2-cp40-publication"),1,1,3,9},{1,{1,41},18},17,41,7,10};
  const Q::Bytes native{0x4e,0x50,0x39,1,2,3,4};
  const X::Ready ready{pin,receipts[0],bounds[0]->id,10};
  const X::Barrier grant{ready,bounds[0]->id.activationTick+1,19,bounds[0]->id.nativeOutputFrame+1,T::payloadHash(native)};
  auto stale=pin;stale.scope.generation--;auto other=pin;other.connection.incarnation++;
  auto wrongHead=receipts[0];wrongHead.root[0]^=1;
  auto wrongNative=grant;wrongNative.rosterRevision++;
  auto transfer=[&](X::Sender& s){
   unsigned sent=0;while(auto v=s.peek(pin,t)){
    const auto h=v->header;check(s.sent(pin,h,t));
    check(s.ack(pin,h.id.serial,h.index,t)==(h.index+1==h.count?T::AckProgress::Complete:T::AckProgress::Progress));++sent;
   }check(sent>0&&s.wireCapacity()==0);
  };
  auto capture=[&](C::Capture& cap,const X::Pin& p){
   check(cap.capture(p.scope,bounds[0],receipts[0],account(0))==C::Result::Accepted);
   check(cap.snapshot(p.scope,payloads[0])==C::Result::Accepted);
  };
  auto stage=[&](X::Sender& s){
   check(s.pumpContent(pin,t)==X::Result::Accepted);transfer(s);
   check(s.acceptReady(ready,receipts[0],t)==X::Result::Accepted);
   check(s.state()==X::State::ReadyForBarrier&&!s.ownerCommitted());
  };
  auto prepare=[&](X::Sender& s){
   check(s.prepareBarrier(grant,native,receipts[0],t));
   check(s.state()==X::State::BarrierPrepared&&!s.ownerCommitted()&&s.wireCapacity()>0);
   check(s.barrierPrepared(pin,grant,receipts[0],t)&&!s.barrierPrepared(other,grant,receipts[0],t)&&!s.barrierPrepared(pin,grant,wrongHead,t));
   check(!s.barrierPrepared(pin,wrongNative,receipts[0],t));
   check(!s.peek(pin,t)&&!s.sent(pin,{},t)&&s.ack(pin,11,0,t)==T::AckProgress::Invalid);
   check(s.ack(pin,10,0,t)==T::AckProgress::Ignored&&s.ack(pin,0,0,t)==T::AckProgress::Invalid);
   check(s.pumpContent(pin,t)==X::Result::Pending&&!s.finish(grant,t));
   check(!s.prepareBarrier(grant,native,receipts[0],t));
  };
  auto aborted=[&](X::Sender& s,C::Capture& cap,bool committed){
   check(s.state()==X::State::Aborted&&s.ownerCommitted()==committed&&!s.peek(pin,t)&&!s.wireCapacity());
   check(!cap.open()&&!cap.retainedMinTx()&&!cap.chargedBytes());
   check(!s.finish(grant,t)&&!s.completed());
  };
  // Actual successful preparation, no activation bytes precommit.
  {
   C::Capture cap(id,{32*1024*1024,512*1024,3});capture(cap,pin);X::Sender s(pin,id,cap,t);stage(s);prepare(s);
   check(s.ownerPublished(stale,&grant,receipts[0],t)==X::Result::Stale&&!s.ownerCommitted());
   check(s.ownerPublished(other,&grant,receipts[0],t)==X::Result::Stale&&!s.ownerCommitted());
   check(s.ownerPublished(pin,&grant,receipts[0],t)==X::Result::Accepted&&s.ownerCommitted());
   check(s.state()==X::State::ActivationSent&&!s.barrierPrepared(pin,grant,receipts[0],t)&&!s.finish(grant,t));
   auto first=s.peek(pin,t);check(first&&first->header.id.serial==11);
   check(s.ownerPublished(pin,&grant,wrongHead,t)==X::Result::Rejected&&s.ownerCommitted());
   check(s.ownerPublished(pin,&wrongNative,receipts[0],t)==X::Result::Rejected&&s.ownerCommitted());
   check(s.ownerPublished(pin,nullptr,receipts[0],t)==X::Result::Rejected&&s.ownerCommitted());
   check(s.ownerPublished(pin,&grant,receipts[0],t)==X::Result::Duplicate&&s.peek(pin,t)->header==first->header);
   transfer(s);
   check(!s.completed()); // full byte ACK is not owner finish
   check(s.finish(grant,t)&&s.state()==X::State::Finished&&s.ownerCommitted()&&!cap.open());
   const auto& done=s.completed();check(done&&done->terminal().id.serial==11&&done->terminal().id.transaction==1);
   T::gp050::SubscriptionFence f;
   check(f.BeginSubscription(1,1,*active,active->owners(),active->resident()));
   check(!done->adoptHost(pin,wrongNative,id,f)&&!f.highSerial());
   auto used=f;
   T::gp050::TransferEnvelope e{1,done->terminal().total,done->terminal().count,done->terminal().digest};
   check(used.observeWire(1,e)&&used.installedWire(1,true));
   check(!done->adoptHost(pin,grant,id,used)&&used.highSerial()==1);
   check(done->adoptHost(pin,grant,id,f)&&f.highSerial()==11&&f.generation()==pin.scope.generation);
   check(!s.abort(pin)&&!s.finish(grant,t)&&s.completed());
   check(s.ownerPublished(pin,&grant,receipts[0],t)==X::Result::Duplicate&&s.state()==X::State::Finished);
  }
  // Invalid precommit candidate does not become an owner commit.
  {
   C::Capture cap(id,{32*1024*1024,512*1024,3});capture(cap,pin);X::Sender s(pin,id,cap,t);stage(s);
   auto bad=grant;bad.ready.head.root[0]^=1;
   check(!s.prepareBarrier(bad,native,receipts[0],t)&&!s.ownerCommitted()&&!s.wireCapacity());
   bad=grant;bad.nativeDigest[0]^=1;
   check(!s.prepareBarrier(bad,native,receipts[0],t)&&!s.ownerCommitted()&&!s.wireCapacity());
   check(!s.prepareBarrier(grant,native,wrongHead,t)&&!s.ownerCommitted());
   check(!s.prepareBarrier(grant,native,receipts[0],t+seconds(30))&&!s.ownerCommitted());
   check(s.abort(pin));aborted(s,cap,false);
  }
  // All postcommit failure branches, including owner report after abort,
  // must retain irreversible classification, even if the package is lost.
  for(int variant=0;variant<9;++variant){
   C::Capture cap(id,{32*1024*1024,512*1024,3});capture(cap,pin);X::Sender s(pin,id,cap,t);
   if(variant!=0)stage(s);
   if(variant>=2)prepare(s);
   auto now=t;auto actual=receipts[0];
   if(variant==2)now=t+seconds(30); // deadline exactly expires
   if(variant==3)actual=wrongHead; // postcommit head changed
   if(variant==4)check(cap.release(pin.scope)); // lost exact capture
   if(variant==5)check(s.abort(pin)); // aborted before owner reports commit
   if(variant==6){ // actual capture advanced after preflight
    check(cap.observe(pin.scope,bounds[1],receipts[1],payloads[1])==C::Result::Accepted);
    actual=receipts[1];
    check(!s.barrierPrepared(pin,grant,actual,t));
   }
   const X::Barrier* proof=variant==7?&wrongNative:variant==8?nullptr:&grant;
   check(s.ownerPublished(other,proof,actual,now)==X::Result::Stale&&!s.ownerCommitted());
   check(s.ownerPublished(pin,proof,actual,now)==X::Result::Abort);
   aborted(s,cap,true);
   check(s.ownerPublished(pin,proof,actual,now)==X::Result::Abort&&s.ownerCommitted());
  }
  // Stale sender must not release a newer generation of the SAME Capture.
  {
   C::Capture cap(id,{32*1024*1024,512*1024,3});capture(cap,pin);X::Sender oldSender(pin,id,cap,t);stage(oldSender);prepare(oldSender);
   check(oldSender.abort(pin));auto newer=pin;newer.scope.generation++;newer.scope.serial++;newer.firstWireSerial=20;
   capture(cap,newer);X::Sender successor(newer,id,cap,t);
   check(successor.ownerPublished(pin,&grant,receipts[0],t)==X::Result::Stale&&!successor.ownerCommitted());
   check(oldSender.ownerPublished(pin,&grant,receipts[0],t)==X::Result::Abort&&oldSender.ownerCommitted());
   check(cap.open()&&cap.scope()==newer.scope&&cap.retainedMinTx()==1);
   check(successor.pumpContent(newer,t)==X::Result::Accepted);
   check(!successor.abort(pin)&&cap.open());
   check(successor.abort(newer)&&!cap.open()&&!successor.ownerCommitted());
  }
  // Actual publication and every byte ACK are still insufficient if the
  // retained cut disappeared or was replaced before owner finish.
  for(int variant=0;variant<3;++variant){
   C::Capture cap(id,{32*1024*1024,512*1024,3});capture(cap,pin);X::Sender s(pin,id,cap,t);stage(s);prepare(s);
   check(s.ownerPublished(pin,&grant,receipts[0],t)==X::Result::Accepted);transfer(s);
   auto next=pin;next.scope.generation++;next.scope.serial++;next.firstWireSerial=20;
   if(variant==2)check(cap.observe(pin.scope,bounds[1],receipts[1],payloads[1])==C::Result::Accepted);
   else{
    check(cap.release(pin.scope));
    if(variant==1)capture(cap,next);
   }
   check(!s.finish(grant,t)&&s.ownerCommitted()&&!s.completed()&&s.state()==X::State::Aborted);
   if(variant==1){check(cap.open()&&cap.scope()==next.scope);check(cap.release(next.scope));}
   else check(!cap.open());
  }
  // Owner abort after a successful publication is still ordinary retirement.
  {
   C::Capture cap(id,{32*1024*1024,512*1024,3});capture(cap,pin);X::Sender s(pin,id,cap,t);stage(s);prepare(s);
   check(s.ownerPublished(pin,&grant,receipts[0],t)==X::Result::Accepted);
   check(s.abort(pin));aborted(s,cap,true);
  }
  std::cout<<"J2_CP40_PUBLICATION_PASS "<<checks<<" checks; exact I1K Tx1/Tx2; 9 postcommit failures retain retirement, no precommit activation bytes; simulated owner callback only\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
