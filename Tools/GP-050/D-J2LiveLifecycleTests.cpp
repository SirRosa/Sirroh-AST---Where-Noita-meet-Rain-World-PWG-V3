#define PWG_GP050_PORTABLE_TEST 1
#include "D-J2-Generated/J3JoinAdmission32.h"
#include "D-J2-Generated/J3DeveloperLoginHandoff32.h"
#include "Physics2D/GP020Terrain/J3DeveloperGrants32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include <iostream>
#include <cstdlib>
namespace D=d32;namespace J=D::terrain::j3;namespace G=J::developer;namespace F=pwg::field;namespace A=F::a2;namespace C=pwg::j1;
struct H{uint64_t id=0,serial=0;bool live=true;bool valid()const noexcept{return id&&serial&&live;}bool operator==(const H& b)const noexcept{return id==b.id&&serial==b.serial;}};
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using R=A::J1RenderOwner;uint64_t count=0;
 C::RenderEvidence evidence()const noexcept override{return C::RenderEvidence::PortableMock;}
 R::Build buildHidden(const C::ContentLease&)override{return {C::Code::Ok,std::make_unique<::Batch>()};}
 C::Code pollUpload(R::Batch&)override{return C::Code::Ok;}
 C::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return C::Code::Ok;}
 C::Code pollVisibility(R::Batch&)override{return C::Code::Ok;}
 C::Code beginRetire(R::Batch&)override{return C::Code::Ok;}
 C::Code pollRetired(R::Batch&)override{return C::Code::Ok;}
};
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
static void test(uint16_t side){
 F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=42;cfg.seed=847;
 auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
 auto materials=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 const uint16_t scale=uint16_t(10/cfg.cellCmNumerator);
 auto chunks=A::j1prep::fixture(cfg,*materials,1,uint16_t(2*scale),scale,7,42,*active);CHECK(!chunks.empty());
 auto owner=A::J1FieldOwner::create(cfg,materials,std::move(chunks),1,[](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,*active);CHECK(owner);
 const auto anchor=owner->diagnosticRoot();
 auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
 D::World world(1);D::Key p1{1,1},p2{1,2};
 CHECK(world.capsule(p1,{-440,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
 CHECK(world.setPawn(p1)&&world.setPawn(p2));
 D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,1);
 D::terrain::JointRuntime rt(std::move(owner),std::move(renderer),anchor,
   [&](const C::ContentView& c){return A::admitContent(std::make_shared<const C::ContentView>(c),*active);},A::scaledfixture::FixtureLimits(*active),*active);
 J::Membership member({1,1,p1,30,86,80},{2,1,p2,30,86,80});
 auto pump=[&](){auto s=rt.pump();if(!rt.healthy()||(s!=C::Code::Ok&&s!=C::Code::Pending&&s!=C::Code::NotReady))std::cerr<<"pump status "<<int(s)<<" healthy "<<rt.healthy()<<" side "<<side<<"\n";CHECK(rt.healthy()&&(s==C::Code::Ok||s==C::Code::Pending||s==C::Code::NotReady));std::this_thread::sleep_for(std::chrono::milliseconds(2));};
 auto step=[&](){std::vector<D::Event> events;auto s=rt.step(clock.nextNative(),events);CHECK(s.stepped&&rt.healthy());};
 CHECK(rt.begin(1,1,{{0,0},1,2}));
 for(int i=0;i<5000&&!rt.initialReady();++i)pump();
 CHECK(rt.initialReady()&&rt.attach(clock));
 for(int i=0;i<5000&&!rt.interactive();++i){pump();if(rt.initialStepReady())step();}
 CHECK(rt.interactive()&&rt.bundle()->bound->finalRoot->transaction()==1);
 A::j3wire::Identity id{cfg,materials,1,1,{{0,0},1,2},*active,true};
 auto profile=J::gp050profile::make(id,9,2);CHECK(profile);
 G::Scope scope{G::Exact("session"),1,*profile};G::GrantRegistry<H> grants(scope,1,true);
 J::NativePeerRegistry<H> native(1,64,J::DeveloperNativePolicy{});
 const G::Time now{1000,G::Clock::time_point(std::chrono::seconds(100))};
 std::string hex;for(auto b:*profile){hex+="0123456789abcdef"[b>>4];hex+="0123456789abcdef"[b&15];}
 auto row=[](std::string id,uint64_t subject,uint64_t serial,uint64_t previous){
    return "{\"id\":\""+id+"\",\"subject\":\""+std::to_string(subject)+"\",\"generation\":\""+std::to_string(serial)+"\",\"previousPawnGeneration\":\""+std::to_string(previous)+"\",\"expiresUtc\":\"1100\",\"kind\":\""+(previous?"ReconnectExisting":"JoinNew")+"\",\"revoked\":false}";
 };
 auto doc=[&](std::string rows){return "{\"version\":1,\"session\":\"session\",\"domainEpoch\":\"1\",\"profile\":\""+hex+"\",\"grants\":["+rows+"]}";};
 auto rows=row("first",2,1,0);
 CHECK(grants.load(doc(rows),now));
 auto host=native.reserveDeveloperHost(grants,{1,1});CHECK(host&&native.attach(*host,{{1,1},{2,1},{3,1},{4,1}}));
 auto bind=[&](const char* name,uint64_t channel,uint64_t principal){
    return grants.bind(G::Exact(name),H{channel,1},scope,native.developerLifecycle<G::Lifecycle>({G::DeveloperIssuer,principal},true),now);
 };
 auto first=bind("first",10,2);CHECK(first.ticket);
 auto original=native.reserveDeveloper(grants,*first.ticket,{10,1},now);CHECK(original);
 J::NativeObjects<H> initial{{10,1},{11,1},{12,1},{13,1}};
 auto prior=native.attach(*original,initial);CHECK(prior);
 CHECK(grants.consume(*first.ticket,{10,1},now));
 CHECK(native.publishDeveloper(*original,initial));CHECK(!native.publishDeveloper(*original,initial));
 CHECK(!J::JoinAdmission::productSlotFree(member,rt,clock)); // still actual Pair
 rows+=","+row("reconnect",2,2,prior->pawn)+","+row("wrong",2,3,prior->pawn+1)+","+row("new",3,4,0)+","+row("retryNew",3,5,0)+","+row("notNew",2,6,0);
 CHECK(grants.load(doc(rows),now));
 CHECK(!bind("reconnect",20,2).ticket);
 CHECK(native.close(*original,{10,1,false}));
 CHECK(!bind("reconnect",20,2).ticket); // close alone not retired
 CHECK(member.begin(clock,rt,2,1,p2));
 step();CHECK(member.finish(clock,rt));
 CHECK(!world.valid(p2)&&world.bindingValid(p1));
 CHECK(native.confirmDeveloperRetired(*original,{10,1,false}));
 CHECK(!native.confirmDeveloperRetired(*original,{10,1,false}));
 CHECK(!bind("wrong",21,2).ticket&&!bind("notNew",22,2).ticket);
 CHECK(J::JoinAdmission::productSlotFree(member,rt,clock));
 auto reconnect=bind("reconnect",20,2);CHECK(reconnect.ticket);
 auto rc=native.reserveDeveloper(grants,*reconnect.ticket,{20,1},now);CHECK(rc);
 auto pin=J::JoinAdmission::reserveProductLogin(member,rt,clock,native,*rc,H{20,1},now.steady);CHECK(pin);
 CHECK(pin->generation>1&&!J::JoinAdmission::productSlotFree(member,rt,clock));
 // Logical owner generation is distinct from the native pawn watermark.
 G::LoginHandoff<H> carrier(*reconnect.ticket,*rc,G::LoginMode::LiveDomain,pin->serial,pin->generation,now.steady);
 CHECK(pin->generation<prior->pawn&&carrier.recordController(*rc,{20,1},{23,1},now.steady));
 CHECK(!J::JoinAdmission::reserveProductLogin(member,rt,clock,native,*rc,H{20,1},now.steady));
 const auto before=clock.tick();step();CHECK(clock.tick()==before+1&&world.bindingValid(p1));
 CHECK(J::JoinAdmission::productReserved(member,*pin,now.steady));
 CHECK(!J::JoinAdmission::productReserved(member,*pin,pin->deadline));
 J::NativeObjects<H> actual{{20,1},{23,1},{24,1},{25,1}};
 auto proof=native.attach(*rc,actual);CHECK(proof);
 auto oldProof=*proof;oldProof.pawn=prior->pawn;
 CHECK(!carrier.recordAttachment(*rc,actual,oldProof,now.steady));
 CHECK(carrier.recordAttachment(*rc,actual,*proof,now.steady));
 CHECK(carrier.handToOwner(*rc,actual));
 auto fake=*proof;fake.pawn++;
 CHECK(!J::JoinAdmission::bindProductPossession(member,*pin,native,actual,fake,now.steady));
 CHECK(J::JoinAdmission::bindProductPossession(member,*pin,native,actual,*proof,now.steady));
 CHECK(!J::JoinAdmission::bindProductPossession(member,*pin,native,actual,*proof,now.steady));
 auto expectation=J::JoinAdmission::expect(rt);CHECK(expectation);
 D::Key incoming{1,expectation->high+1};
 J::Participant participant{99,pin->generation,incoming,30,86,80};
 D::PawnAdmission shape{incoming,{-240,126},{0,0},30,86,80};
 auto buried=shape;buried.position.z=25;
 CHECK(!J::JoinAdmission::stageProductPrepared(member,rt,clock,*pin,*proof,*expectation,participant,buried,now.steady));
 CHECK(!J::JoinAdmission::stageProductPrepared(member,rt,clock,*pin,*proof,*expectation,participant,shape,pin->deadline));
 std::cerr<<"stage context side="<<side<<" clear="<<J::JoinAdmission::clearProductSpawn(expectation->bound,shape)<<" topology="<<clock.topologyStable()<<" expected high="<<expectation->high<<" frame="<<expectation->frame<<" phase="<<int(member.phase())<<" generation="<<pin->generation<<"\n";
 const auto prepared=J::JoinAdmission::stageProductPrepared(member,rt,clock,*pin,*proof,*expectation,participant,shape,now.steady);
 CHECK(prepared&&prepared->serial==pin->serial&&prepared->deadline==pin->deadline&&prepared->participant.generation==pin->generation);
 CHECK(!world.valid(incoming)); // no body before common barrier
 CHECK(!J::JoinAdmission::finishProductLogin(member,*pin,*proof,participant)); // READY cannot publish
 CHECK(J::JoinAdmission::cancelProductLogin(member,*pin));
 CHECK(native.close(*rc,{20,1,false})&&grants.revoke(*reconnect.ticket,{20,1,false}));
 CHECK(!J::JoinAdmission::cancelProductLogin(member,*pin));
 auto join=bind("new",30,3);CHECK(join.ticket);
 auto nc=native.reserveDeveloper(grants,*join.ticket,{30,1},now);CHECK(nc);
 auto next=J::JoinAdmission::reserveProductLogin(member,rt,clock,native,*nc,H{30,1},now.steady);CHECK(next&&next->serial>pin->serial&&next->generation>pin->generation);
 CHECK(!J::JoinAdmission::cancelProductLogin(member,*pin));
 CHECK(!native.confirmDeveloperRetired(*original,{10,1,false}));
 CHECK(J::JoinAdmission::productReserved(member,*next,now.steady));
 CHECK(J::JoinAdmission::cancelProductLogin(member,*next));
 CHECK(native.close(*nc,{30,1,false})&&grants.revoke(*join.ticket,{30,1,false}));
 CHECK(native.developerLifecycle<G::Lifecycle>({G::DeveloperIssuer,3},true).state==G::Life::NeverAdmitted);
 auto retry=bind("retryNew",31,3);CHECK(retry.ticket);
 auto r=native.reserveDeveloper(grants,*retry.ticket,{31,1},now);CHECK(r);
 auto last=J::JoinAdmission::reserveProductLogin(member,rt,clock,native,*r,H{31,1},now.steady);CHECK(last&&last->generation>next->generation);
 CHECK(J::JoinAdmission::cancelProductLogin(member,*last));CHECK(native.close(*r,{31,1,false}));CHECK(grants.revoke(*retry.ticket,{31,1,false}));
 CHECK(world.bindingValid(p1)&&!world.valid(p2)&&rt.bundle()->bound->finalRoot->transaction()==1);
 std::cout<<"J2 changed native pre-spawn / retirement seam "<<side<<" PASS\n";
}
int main(){test(128);test(256);std::cout<<"PASS "<<checks<<" checks; actual UE/common barrier NOT_RUN\n";}
