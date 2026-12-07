#include "Physics2D/GP020Terrain/J3ReplicaDomain32.h"
#include "Physics2D/GP020Terrain/J3RecoveredInitial32.h"
#include "Physics2D/GP020Terrain/F5RecoveredStart32.h"
#include "WorldField/J3InitialPacing32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "Physics2D/GP020Terrain/J3RemovalAuthority32.h"
#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <charconv>
namespace F=pwg::field;namespace A=F::a2;namespace W=A::j3wire;
namespace J=pwg::j1;namespace D=d32;namespace S=PWGv3Persistence;namespace Q=A::f5;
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
static uint64_t number(std::string_view s){
 uint64_t n=0;auto r=std::from_chars(s.data(),s.data()+s.size(),n);
 CHECK(r.ec==std::errc{}&&r.ptr==s.data()+s.size());return n;
}
static Q::Digest unhex(std::string_view s){
 CHECK(s.size()==64);Q::Digest d{};
 for(size_t i=0;i<32;++i){unsigned n=0;auto a=s.data()+2*i;auto r=std::from_chars(a,a+2,n,16);
 CHECK(r.ec==std::errc{}&&r.ptr==a+2&&n<=255);d[i]=uint8_t(n);}
 return d;
}
static Q::Receipt witness(const char* path){
 std::ifstream in(path);std::string prefix,record,root,extra;Q::Receipt r{};
 for(uint64_t tx:{1ull,2ull}){
 CHECK(bool(in>>prefix>>r.tx>>record>>root>>r.ledger[0]>>r.ledger[1])&&prefix=="WITNESS"&&r.tx==tx);
 r.record=unhex(record);r.root=unhex(root);
 }
 CHECK(!(in>>extra));return r;
}
int main(int argc,char** argv){
 CHECK(argc==6);
 const auto dir=Q::fs::absolute(argv[1]).lexically_normal();
 const uint64_t side=number(argv[2]),first=number(argv[3]),budget=number(argv[4]);
 CHECK((side==128||side==256)&&first<INT32_MAX&&budget>0&&budget<=uint64_t(INT32_MAX)-first);
 const auto expected=witness(argv[5]);const auto access=S::Access::ServerInternal;
 W::Identity id;id.config.world=17;id.config.generatorVersion=1;id.config.generatorHash=F::visual::ShowcaseGeneratorHash;id.config.seed=847;
 id.fieldEpoch=1;id.domainEpoch=1;id.origin={{0,0},1,2};
 id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto active=A::scaledfixture::SelectFixture(id.config,uint16_t(side));CHECK(active);id.active=*active;
 const auto factor=uint16_t(10/id.config.cellCmNumerator);
 auto chunks=F::visual::showcase::chunks(id.config,*id.registry,1,id.active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
 auto owner=A::J1FieldOwner::create(id.config,id.registry,std::move(chunks),1,[](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,id.active);
 CHECK(owner);auto initial=owner->diagnosticRoot();auto* field=owner.get();
 Q::AsyncCommitGate durable(dir,policy,id,initial,90);
 auto wrong=expected;wrong.root[0]^=1;
 CHECK(durable.beginReplay(S::Access::Client,initial,&expected)==Q::Status::Denied);
 CHECK(durable.beginReplay(access,initial,&wrong)==Q::Status::Corrupt);
 CHECK(!durable.queueVerifiedReplay(S::Access::Client,initial,expected,first,budget));
 CHECK(durable.queueVerifiedReplay(access,initial,expected,first,budget));
 CHECK(!durable.queueVerifiedReplay(access,initial,expected,first,budget));
 CHECK(!durable.replaying()&&!durable.readyForAdmission()&&!durable.nextReplay());
 const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(30);
 std::optional<Q::Recovery> opened;
 while(!(opened=durable.pollVerifiedReplay())){
   CHECK(std::chrono::steady_clock::now()<deadline);
   CHECK(!durable.readyForAdmission()&&!durable.nextReplay());
   std::this_thread::sleep_for(std::chrono::milliseconds(1));
 }
 auto trusted=*opened;
 CHECK(durable.replaying()&&!durable.readyForAdmission()&&durable.nextReplay());
 std::cout<<"CP28_ASYNC_OPEN_PASS side="<<side<<" owner_poll_only=1 client_denied=1"<<std::endl;CHECK(trusted.status==Q::Status::Ok&&trusted.root&&trusted.root->transaction()==2&&trusted.root->tick()>3600&&trusted.highestRequest>0);
 std::cout<<"RECOVERY_TRUSTED_WAL side="<<side<<" tick="<<trusted.root->tick()<<" first="<<first<<" budget="<<budget<<" high="<<trusted.highestRequest<<std::endl;
 D::World world(1);D::Key p1{1,1},p2{1,2};
 // Terrain-only restart: fresh fixture capsules, no claim of historical player input or NP.
 CHECK(world.capsule(p1,{-440,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));
 CHECK(world.setPawn(p1)&&world.setPawn(p2));
 D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,int64_t(first));
 auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
 D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
 [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},A::scaledfixture::FixtureLimits(id.active),id.active,&durable
#ifdef CP21_BUDGET
 ,budget
#endif
 );
 using namespace std::chrono;
 auto until=steady_clock::now()+seconds(60);
 auto pump=[&](){auto s=runtime.pump();return s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady;};
 CHECK(runtime.begin(1,1,id.origin));
 CHECK(!runtime.initialReady());
 while(!runtime.initialReady()){CHECK(steady_clock::now()<until&&pump());std::this_thread::sleep_for(milliseconds(1));}
 CHECK(runtime.attach(clock));
 std::vector<D::Event> events;unsigned commits=0;
 while(durable.replaying()){
  if(!pump()){
   CHECK(!runtime.healthy()&&!runtime.bundle()&&!runtime.interactive());
   std::cout<<"RECOVERY_FAIL_CLOSED tick="<<clock.tick()<<" committed="<<field->diagnosticRoot()->transaction()<<std::endl;return 3;
  }
  if(!durable.replaying())break;
  CHECK(steady_clock::now()<until);
  CHECK(!runtime.bundle()&&!runtime.interactive()&&!runtime.authorityWorld());
  if(!runtime.initialStepReady()){std::this_thread::sleep_for(milliseconds(1));continue;}
  auto step=runtime.step(clock.nextNative(),events);
  CHECK(step.stepped&&runtime.healthy());
  if(step.committed){
   ++commits;std::cout<<"REPLAY_COMMIT tick="<<clock.tick()<<" native="<<clock.nextNative()-1<<" tx="<<field->diagnosticRoot()->transaction()<<std::endl;
   CHECK(!runtime.bundle()&&!runtime.interactive()&&!runtime.authorityWorld());
   CHECK(!runtime.captureForNativeFrame(clock,clock.nextNative()-1,{},1));
   CHECK(runtime.nativeCommittedKeys()&&!runtime.nativeCommittedKeys()->empty());
  }
 }
 CHECK(commits==2&&clock.tick()==trusted.root->tick());
 namespace R=D::terrain::f5recovered;
 const auto target=clock.nextNative();
 CHECK(R::decision(target-1,first,clock.tick(),true)==R::Decision::Wait);
 CHECK(R::decision(target,first,clock.tick(),false)==R::Decision::Deny);
 CHECK(R::decision(target+1,first,clock.tick(),true)==R::Decision::Deny);
 CHECK(R::decision(target,first,clock.tick(),true)==R::Decision::Release);
 for(auto key:{p1,p2}){
    auto pose=world.pose(key);auto ground=world.ground(key);
    double x=key==p1?-440:-240;
    std::cout<<"CP27_SPAWN_PROBE side="<<side<<" key="<<key.id<<" x="<<pose.p.x<<" z="<<pose.p.z<<" vx="<<pose.v.x<<" vz="<<pose.v.z<<" ground="<<ground.support.id<<" nz="<<ground.nz<<std::endl;
    CHECK(R::settledSpawn(x,126,0,0,pose.p.x,pose.p.z,pose.v.x,pose.v.z,86,30,bool(ground.support.id),ground.nz));
    CHECK(!R::settledSpawn(x+5,126,0,0,pose.p.x,pose.p.z,pose.v.x,pose.v.z,86,30,true,ground.nz));
    CHECK(!R::settledSpawn(x,126,0,0,pose.p.x,pose.p.z,pose.v.x,pose.v.z,86,30,false,ground.nz));
    CHECK(!R::settledSpawn(x,126,0,0,pose.p.x,pose.p.z-600,pose.v.x,pose.v.z,86,30,true,ground.nz));
 }
 std::cout<<"CP27_EXACT_BOUNDARY_PASS side="<<side<<" target="<<target<<" fresh_pose=1 clock_remap=0"<<std::endl;
 CHECK(runtime.bundle()&&runtime.interactive()&&runtime.bundle()->bound->finalRoot==field->diagnosticRoot());
 auto b=runtime.bundle()->bound;auto ack=durable.publishedReceipt(b);CHECK(ack&&*ack==expected);
 CHECK(durable.ioMetrics().flushes==0&&durable.ioMetrics().renames==0);
 CHECK(W::rootHash(*field->diagnosticRoot())==expected.root);
 CHECK(!durable.publishedReceipt(std::make_shared<const J::BoundView>(*b)));
 namespace K=D::terrain::j3;
 K::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
 K::RemovalAuthority restored(runtime,roster,uint16_t(2*factor),factor,uint16_t(12*factor));
 CHECK(restored.requestHighWater()==trusted.highestRequest);
 K::RemovalAuthority duplicate(runtime,roster,uint16_t(2*factor),factor,uint16_t(12*factor));
 CHECK(!duplicate.requestHighWater());
 // Existing full Snapshot codec can start a fresh replica at a verified
 // nonzero base. This uses archived logical coordinates only: never an
 // actual UE NP packet, never permission to bypass fresh roster admission.
 auto raw=A::J3FieldCodec::encode(b,W::Kind::Snapshot,id.active);CHECK(raw);
 auto decoded=A::J3FieldCodec::decode(*raw,id,{},true);CHECK(decoded.value);
 CHECK(decoded.value->bound()->id==b->id);
 CHECK(W::rootHash(*decoded.value->bound()->finalRoot)==expected.root);
 CHECK(!A::J3FieldCodec::decode(*raw,id,{},false).value);
 K::RecoveredInitialPin pin{first,budget,expected.root};
 CHECK(pin.valid()&&pin.matches(decoded.value->bound(),true));
 CHECK(!pin.matches(decoded.value->bound(),false));
 auto badPin=pin;badPin.root[0]^=1;CHECK(!badPin.matches(decoded.value->bound(),true));
 badPin=pin;++badPin.first;CHECK(!badPin.matches(decoded.value->bound(),true));
 badPin=pin;badPin.budget=1;CHECK(!badPin.matches(decoded.value->bound(),true));
 namespace P=pwg::j3pace;
 P::Key k;k.world=17;k.epoch=1;k.recipient=2;k.generation=1;k.total=100;k.serial=1;k.tx=2;k.count=1;k.digest=expected.root;k.profile=P::transport::Profile::Scaled;
 P::ProgressWindow fresh;CHECK(!fresh.observe(k,100,0,100,true,false));
 P::ProgressWindow recovered(P::ProgressWindow::Start::RecoveredTX2);
 auto badKey=k;badKey.tx=1;CHECK(!recovered.observe(badKey,100,0,100,true,false));
 badKey=k;badKey.serial=2;CHECK(!recovered.observe(badKey,100,0,100,true,false));
 CHECK(recovered.observe(k,100,0,100,true,false));CHECK(recovered.finish(2));
 badKey=k;badKey.tx=4;badKey.serial=2;CHECK(!recovered.observe(badKey,100,0,100,true,true));
 badKey.tx=3;CHECK(recovered.observe(badKey,100,0,100,true,true));CHECK(recovered.finish(3));
 std::cout<<"CP26_RECOVERED_PIN_PASS side="<<side<<" default_rejects_tx2=1 wrong_root_origin_budget_kind_serial_tx_rejected=1 successor_tx3=1"<<std::endl;
 auto packet=[&](){
    D::topology::Registry reg;reg.bodies={p1,p2};reg.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed()){
      const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
      reg.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    }
    auto p=runtime.capture(std::move(reg),2);CHECK(p);return *p;
 };
 auto receipt=packet();auto closure=K::GeometryClosure::deriveVerified(decoded.value->bound(),id.active);
 CHECK(closure&&closure->matches(receipt));
 auto wrongOrigin=receipt;wrongOrigin.seed.nativeOrigin+=1;
 CHECK(!closure->matches(wrongOrigin));
 CHECK(pin.authority(receipt)&&!pin.authority(wrongOrigin));
 auto encode=[&](const D::wire::Packet& p){
    auto bytes=D::wire::encode(p,D::wire::Profile::Legacy,runtime.transportProfile());CHECK(bytes);return *bytes;
 };
 auto client=std::make_unique<K::ClientReplica>(2,std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active),true,true,
    std::shared_ptr<const K::AttachedAdmission>{},D::wire::Profile::Legacy,D::wire::Profile::Legacy,id.active);
 CHECK(!client->interactive()&&!client->committedRoot());
 CHECK(client->stage(decoded.value,encode(wrongOrigin),roster)!=J::Code::Pending);
 CHECK(!client->interactive()&&!client->committedRoot());
 CHECK(client->stage(decoded.value,encode(receipt),roster)==J::Code::Pending);
 for(int i=0;i<20&&!client->presentationReady();++i){auto st=client->pump(roster);CHECK(st==J::Code::Ok||st==J::Code::Pending||st==J::Code::NotReady);}
 CHECK(client->presentationReady()&&!client->interactive()&&client->committedBound()->id==b->id);
 CHECK(runtime.step(clock.nextNative(),events).stepped);
 CHECK(client->alignAuthority(encode(packet()),roster)&&client->interactive());
 CHECK(W::rootHash(*client->committedRoot())==expected.root);
 std::cout<<"RECOVERED_TX2_FRESH_PORTABLE_REPLICA_PASS side="<<side<<" archived_origin="<<clock.origin()<<" snapshot_bytes="<<raw->size()<<" wrong_origin_denied=1 np_live=0"<<std::endl;
 std::cout<<"ACTUAL_NATIVE_WAL_REPLAY_PASS side="<<side<<" tick="<<clock.tick()<<" native="<<clock.nextNative()-1<<" high="<<trusted.highestRequest<<" no_writes=1 terrain_only=1 elapsed_ms="<<duration_cast<milliseconds>(steady_clock::now()-(until-seconds(60))).count()<<std::endl;
 return 0;
}
