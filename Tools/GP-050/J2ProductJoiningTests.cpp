// CP41 changed-risk candidate: actual repository headers only.
// Requires the existing native owner build (CP35 C2039 still open).
// Fixture receipt is canonical but NOT a durable live F5/UE observation.
#define PWG_GP050_PORTABLE_TEST 1
#include "Physics2D/GP020Terrain/J3JoinAdmission32.h"
#include "Physics2D/GP020Terrain/J3DeveloperGrants32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include <iostream>
#include <cstdlib>
namespace D=d32;namespace J=D::terrain::j3;namespace G=J::developer;
namespace F=pwg::field;namespace A=F::a2;namespace C=pwg::j1;
namespace Q=A::f5;namespace W=A::j3wire;namespace X=J::gp050join;namespace O=J::j2owner;
struct H{uint64_t id=0,serial=0;bool live=true;bool valid()const noexcept{return id&&serial&&live;}
 bool operator==(const H& b)const noexcept{return id==b.id&&serial==b.serial;}};
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using R=A::J1RenderOwner;uint64_t count=0;
 C::RenderEvidence evidence()const noexcept override{return C::RenderEvidence::PortableMock;}
 R::Build buildHidden(const C::ContentLease&)override{return {C::Code::Ok,std::make_unique<Batch>()};}
 C::Code pollUpload(R::Batch&)override{return C::Code::Ok;}
 C::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return C::Code::Ok;}
 C::Code pollVisibility(R::Batch&)override{return C::Code::Ok;}
 C::Code beginRetire(R::Batch&)override{return C::Code::Ok;}
 C::Code pollRetired(R::Batch&)override{return C::Code::Ok;}
};
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
static void run(uint16_t side,bool publish){
 F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=42;cfg.seed=847;
 auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
 auto materials=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 const uint16_t scale=uint16_t(10/cfg.cellCmNumerator);
 auto chunks=A::j1prep::fixture(cfg,*materials,1,uint16_t(2*scale),scale,7,42,*active);CHECK(!chunks.empty());
 auto owner=A::J1FieldOwner::create(cfg,materials,std::move(chunks),1,
   [](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,*active);CHECK(owner);
 const auto anchor=owner->diagnosticRoot();
 auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
 D::World world(1);D::Key p1{1,1},p2{1,2};
 CHECK(world.capsule(p1,{-440,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
 CHECK(world.setPawn(p1)&&world.setPawn(p2));
 D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,1);
 D::terrain::JointRuntime rt(std::move(owner),std::move(renderer),anchor,
   [&](const C::ContentView& c){return A::admitContent(std::make_shared<const C::ContentView>(c),*active);},
   A::scaledfixture::FixtureLimits(*active),*active);
 const J::Participant host{1,1,p1,30,86,80},old{2,1,p2,30,86,80};
 J::Membership member(host,old);
 const auto until=O::Clock::now()+std::chrono::seconds(15);
 auto pump=[&](){auto s=rt.pump();CHECK(O::Clock::now()<until&&rt.healthy()&&
   (s==C::Code::Ok||s==C::Code::Pending||s==C::Code::NotReady));std::this_thread::sleep_for(std::chrono::milliseconds(2));};
 auto step=[&](){std::vector<D::Event> events;auto s=rt.step(clock.nextNative(),events);CHECK(s.stepped&&rt.healthy());};
 CHECK(rt.begin(1,1,{{0,0},1,2}));while(!rt.initialReady())pump();
 CHECK(rt.attach(clock));while(!rt.interactive()){pump();if(rt.initialStepReady())step();}
 J::RemovalAuthority ledger(rt,J::Roster{host,old},uint16_t(2*scale),scale,uint16_t(20*scale));
 CHECK(ledger.requestHighWater()==std::optional<uint64_t>(0));
 auto registry=[&](std::initializer_list<J::Participant> players){
   D::topology::Registry r;r.terrain=rt.bundle()->keys;r.transportProfile=rt.transportProfile();
   r.geometryRevision=rt.bundle()->bound->id.content.geometryRevision;r.originId=rt.bundle()->bound->id.content.origin.revision;
   for(const auto& p:players){
      const auto& used=clock.lastUsed();const auto at=std::find_if(used.begin(),used.end(),[&](const auto& u){return u.input.pawn==p.capsule;});
      CHECK(at!=used.end());r.bodies.push_back(p.capsule);
      r.members.push_back({p.player,p.generation,p.capsule,0,at->input,at->missing?0:clock.tick()});
   }
   return r;
 };
 CHECK(member.begin(clock,rt,old.player,old.generation,old.capsule));step();
 CHECK(member.finish(clock,rt)&&ledger.retire({old.player,old.generation,old.capsule},registry({host})));
 CHECK(!world.valid(p2)&&J::JoinAdmission::productSlotFree(member,rt,clock));
 W::Identity id{cfg,materials,1,1,{{0,0},1,2},*active,true};CHECK(id.valid());
 auto profile=J::gp050profile::make(id,9,2);CHECK(profile);
 G::Scope grantScope{G::Exact("session"),1,*profile};G::GrantRegistry<H> grants(grantScope,1,true);
 J::NativePeerRegistry<H> native(1,64,J::DeveloperNativePolicy{});
 const G::Time grantTime{1000,O::Clock::now()};
 std::string hex;for(auto b:*profile){hex+="0123456789abcdef"[b>>4];hex+="0123456789abcdef"[b&15];}
 auto row=[](std::string name,uint64_t serial){return "{\"id\":\""+name+"\",\"subject\":\"3\",\"generation\":\""+
   std::to_string(serial)+"\",\"previousPawnGeneration\":\"0\",\"expiresUtc\":\"1100\",\"kind\":\"JoinNew\",\"revoked\":false}";};
 CHECK(grants.load("{\"version\":1,\"session\":\"session\",\"domainEpoch\":\"1\",\"profile\":\""+hex+"\",\"grants\":["+
   row("new",1)+","+row("retry",2)+"]}",grantTime));
 auto hostNative=native.reserveDeveloperHost(grants,{1,1});
 CHECK(hostNative&&native.attach(*hostNative,{{1,1},{2,1},{3,1},{4,1}}));
 auto bind=[&](const char* name,uint64_t channel){
   return grants.bind(G::Exact(name),H{channel,1},grantScope,
       native.developerLifecycle<G::Lifecycle>({G::DeveloperIssuer,3},true),grantTime);
 };
 auto grant=bind("new",30);CHECK(grant.ticket);
 auto connection=native.reserveDeveloper(grants,*grant.ticket,{30,1},grantTime);CHECK(connection);
 auto pin=J::JoinAdmission::reserveProductLogin(member,rt,clock,native,*connection,H{30,1});CHECK(pin);
 J::NativeObjects<H> objects{{30,1},{31,1},{32,1},{33,1}};
 auto proof=native.attach(*connection,objects);CHECK(proof);
 CHECK(J::JoinAdmission::bindProductPossession(member,*pin,native,objects,*proof));
 auto expected=J::JoinAdmission::expect(rt);CHECK(expected);
 const J::Participant incoming{99,pin->generation,{1,expected->high+1},30,86,80};
 const D::PawnAdmission shape{incoming.capsule,{-240,126},{0,0},30,86,80};
 auto prepared=J::JoinAdmission::stageProductPrepared(member,rt,clock,*pin,*proof,*expected,incoming,shape);CHECK(prepared);
 auto bound=expected->bound;
 auto encoded=Q::encode(bound,id,{},C::Digest{});CHECK(encoded);
 auto l=Q::accumulate(Q::emptyLedger(id),bound->source->sink,id);CHECK(l);
 const Q::Receipt head{bound->id.content.nextTx,W::hash(*encoded),W::rootHash(*bound->finalRoot),*l};
 O::Scope scope{{pwg::gp050::ExactIdentity("session"),1,1,3,9},*proof,incoming.player,incoming.capsule.id,*pin};
 O::C::Capture capture(id,{32*1024*1024,512*1024,3});
 auto accounting=rt.accounting();CHECK(accounting&&capture.capture(scope.transfer,bound,head,*accounting)==O::C::Result::Accepted);
 auto snapshot=O::C::Codec::encode(bound,W::Kind::Snapshot,*active,true);CHECK(snapshot);
 CHECK(capture.snapshot(scope.transfer,std::make_shared<const Q::Bytes>(std::move(*snapshot)))==O::C::Result::Accepted);
 X::Pin transfer{scope.transfer,*connection,17,incoming.player,pin->generation,10};
 X::Sender sender(transfer,id,capture);X::Receiver receiver(transfer,id,head);
 CHECK(sender.pumpContent(transfer)==X::Result::Accepted);
 while(auto part=sender.peek(transfer)){
   const auto h=part->header;Q::Bytes bytes(part->bytes.begin(),part->bytes.end());
   CHECK(sender.sent(transfer,h));
   CHECK(receiver.part(transfer,h,bytes,[](const auto&,const auto&,auto){return false;})==
      (h.index+1==h.count?X::Result::Accepted:X::Result::Pending));
   const auto ack=sender.ack(transfer,h.id.serial,h.index);CHECK(ack==J::AckProgress::Progress||ack==J::AckProgress::Complete);
 }
 auto ready=receiver.ready(transfer);CHECK(ready&&sender.acceptReady(*ready,head)==X::Result::Accepted);
 auto cut=O::ContentPin::ready(scope,capture,sender,*ready,bound,head,id);CHECK(cut);
 std::vector<D::Event> events;
 auto wrong=scope;wrong.product->serial++;
 auto admit=[&](const O::Scope& exact){
   return J::JoinAdmission::admitProductBoundary(member,rt,clock,ledger,native,objects,*pin,*proof,*cut,exact,
       head,capture,sender,registry({host}),*expected,incoming,shape,clock.nextNative(),events);
 };
 CHECK(admit(wrong)==J::JoinResult::Rejected&&!world.valid(incoming.capsule));
 CHECK(admit(scope)==J::JoinResult::Admitted&&member.phase()==J::MembershipPhase::Joining);
 CHECK(world.bindingValid(incoming.capsule)&&clock.admissionPending(incoming.capsule));
 CHECK(clock.submit(clock.nextNative(),{incoming.capsule,100,0,true})==D::SubmitResult::Unknown);
 CHECK(!member.productPublishedPending());
 step();
 auto sealed=J::JoinAdmission::sealProductJoining(member,rt,clock,ledger,native,objects,*pin,*proof,*cut,scope,
     head,capture,sender,*active,registry({host,incoming}),clock.nextNative(),D::wire::TraversalReceipt::Version1);
 CHECK(sealed&&sealed->barrier.ready==*ready&&sealed->checkpoint.frame==clock.tick());
 CHECK(!sender.ownerCommitted()&&clock.admissionPending(incoming.capsule));
 CHECK(!J::JoinAdmission::cancel(member,rt,clock,{incoming.player,incoming.generation,incoming.capsule}));
 auto bad=*pin;bad.serial++;
 CHECK(!J::JoinAdmission::cancelProductJoining(member,rt,clock,ledger,bad,*proof));
 if(publish){
   auto reg=registry({host,incoming});
   auto candidate=J::JoinAdmission::prepareProductPublication(member,rt,clock,ledger,native,objects,*pin,*proof,*cut,scope,
     head,capture,sender,transfer,*active,reg,clock.nextNative(),D::wire::TraversalReceipt::Version1);
   CHECK(candidate&&!sender.peek(transfer)&&!sender.ownerCommitted());
   auto doPublish=[&](const O::ContentPin::ProductSeal& exact){
     return J::JoinAdmission::publishProductJoining(member,rt,clock,ledger,native,objects,*pin,*proof,*cut,scope,
       head,capture,sender,transfer,exact,*active,reg,clock.nextNative(),D::wire::TraversalReceipt::Version1);
   };
   auto forged=*candidate;forged.checkpoint.authority.back()^=1;
   CHECK(doPublish(forged)==J::ProductPublishResult::Rejected&&!sender.ownerCommitted());
   CHECK(grants.consume(*grant.ticket,H{30,1},grantTime));
   CHECK(doPublish(*candidate)==J::ProductPublishResult::Published);
   CHECK(native.publishDeveloper(*connection,objects));
   CHECK(sender.ownerCommitted()&&member.productPublishedPending()&&member.phase()==J::MembershipPhase::Pair);
   CHECK(clock.admissionPending(incoming.capsule)&&clock.submit(clock.nextNative(),{incoming.capsule,100,0,true})==D::SubmitResult::Unknown);
   CHECK(!J::JoinAdmission::cancelProductJoining(member,rt,clock,ledger,*pin,*proof));
   CHECK(!J::JoinAdmission::finishProductLogin(member,rt,clock,ledger,*pin,*proof,sender,transfer,candidate->barrier,
       clock.nextNative(),[](const auto&,const auto&,auto){return false;}));
   // Post-publication failure uses ordinary retirement even before AP ACK.
   CHECK(sender.abort(transfer));
   CHECK(!J::JoinAdmission::retirePublishedProduct(member,rt,clock,bad,*proof));
   CHECK(J::JoinAdmission::retirePublishedProduct(member,rt,clock,*pin,*proof));
   step();CHECK(member.finish(clock,rt)&&!world.valid(incoming.capsule));
   CHECK(!J::JoinAdmission::finishCancelledProductJoining(member,rt,clock,ledger,*pin,registry({host})));
   CHECK(!J::JoinAdmission::finishPublishedProductRetirement(member,rt,clock,ledger,bad,registry({host})));
   CHECK(J::JoinAdmission::finishPublishedProductRetirement(member,rt,clock,ledger,*pin,registry({host})));
   CHECK(!member.productPublishedPending());
   CHECK(native.close(*connection,{30,1,false})&&native.confirmDeveloperRetired(*connection,{30,1,false}));
 }else{
   CHECK(J::JoinAdmission::cancelProductJoining(member,rt,clock,ledger,*pin,*proof));
   step();CHECK(member.finish(clock,rt)&&!world.valid(incoming.capsule));
   CHECK(!J::JoinAdmission::finishCancelledProductJoining(member,rt,clock,ledger,bad,registry({host})));
   CHECK(J::JoinAdmission::finishCancelledProductJoining(member,rt,clock,ledger,*pin,registry({host})));
   CHECK(!J::JoinAdmission::finishCancelledProductJoining(member,rt,clock,ledger,*pin,registry({host})));
   CHECK(sender.abort(transfer)&&native.close(*connection,{30,1,false}));
 }
 CHECK(grants.revoke(*grant.ticket,{30,1,false}));
 CHECK(ledger.requestHighWater()==std::optional<uint64_t>(0)&&world.bindingValid(host.capsule));
 if(publish)return; // same subject now requires exact ReconnectExisting, not JoinNew
 auto retry=bind("retry",40);CHECK(retry.ticket);
 auto next=native.reserveDeveloper(grants,*retry.ticket,{40,1},grantTime);CHECK(next);
 auto fresh=J::JoinAdmission::reserveProductLogin(member,rt,clock,native,*next,H{40,1});
 CHECK(fresh&&fresh->generation>pin->generation&&fresh->serial>pin->serial);
 CHECK(J::JoinAdmission::cancelProductLogin(member,*fresh)&&native.close(*next,{40,1,false})&&grants.revoke(*retry.ticket,{40,1,false}));
 std::cout<<"CP41 product Joining/cancel "<<side<<" scoped PASS\n";
}
int main(){run(128,false);run(256,false);run(128,true);run(256,true);std::cout<<"PASS "<<checks<<" checks; NO real UE/F5/NP activation\n";}
